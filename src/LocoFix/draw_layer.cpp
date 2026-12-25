// LocoFixDraw, LocoFix's own drawing layer: our own DirectDraw 7 and Direct3D 7 objects (draw_ddraw.cpp,
// draw_device.cpp), drawing through Direct3D 11 (draw_d3d11.cpp). Who answers the exe's two DDRAW imports - this layer
// or another one the player put into draw\<name>\ - is decided in draw_gateway.cpp; here are the layer's entry points
// for it (start_backend, create, enumerate) and the test helpers.
//
// LocoFix.log says which device the layer got: "LocoFixDraw: Direct3D 11 on graphics card: <name>, feature level
// 11.0" or "... on WARP (software) ...". Test mode only: DrawLayerWarp = 1 in the game's key asks for WARP even
// where a card is there, DrawLayerFail = 1 makes no device at all (draw_gateway.cpp's way to another layer).
#include <initguid.h>   // the interfaces' IDs defined here (LocoFix links no dxguid.lib)

#include "draw_layer.h"
#include "patch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace drawl {

namespace {

Backend* g_backend = nullptr;
std::set<std::string> g_unsupported;
GpuImage* g_presented = nullptr;   // the picture shown last, and its part shown
RECT g_presented_rect = {};
GpuImage* g_depth = nullptr;   // the z-buffer the engine's depth went into last

// A top-down 32-bit BMP of `bgra` pixels into Screens\<prefix>_<n>.bmp; the file's name, empty when it failed.
std::string write_bmp(const char* prefix, int& count, const std::vector<uint32_t>& bgra, int w, int h) {
    char name[MAX_PATH];
    CreateDirectoryA("Screens", nullptr);
    std::snprintf(name, sizeof name, "Screens\\%s_%03d.bmp", prefix, ++count);
    FILE* f = std::fopen(name, "wb");
    if (!f) return {};
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    ih.biSize = sizeof ih;
    ih.biWidth = w;
    ih.biHeight = -h;
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + static_cast<DWORD>(bgra.size() * 4);
    std::fwrite(&fh, sizeof fh, 1, f);
    std::fwrite(&ih, sizeof ih, 1, f);
    std::fwrite(bgra.data(), 4, bgra.size(), f);
    std::fclose(f);
    return name;
}

void rgba_to_bgra(std::vector<uint32_t>& p) {
    for (uint32_t& c : p) c = (c & 0xFF00FF00) | (c >> 16 & 0xFF) | (c & 0xFF) << 16;
}

// Test mode, LOCOFIX_TEST_LUMA=1: the brightness of every picture shown, a line each in logs\luma.txt, for the
// flashes' measurement (tools\flash_luma.py; WCAG 2.3.1: a flash is a pair of opposing changes of 0.1 or more of the
// relative luminance, the darker below 0.8, counted when it covers a quarter of a 10 degree field - 341 x 256 px of a
// 1024 x 768 screen, a third of the picture each way). A line: the time in ms, the picture's mean relative luminance,
// the largest share of one block whose pixels changed by 0.1 or more since the picture before (the darker below 0.8),
// then the mean of each of the 5 x 5 blocks a third of the picture wide and high, a sixth apart. Every 4th pixel of
// every 4th row is read.
void luma_log(GpuImage* image, const RECT& rect) {
    static const bool on = [] {
        char value[8] = {};
        return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1' &&
               GetEnvironmentVariableA("LOCOFIX_TEST_LUMA", value, sizeof value) && value[0] == '1';
    }();
    if (!on || !g_backend || !image) return;
    const int w = rect.right - rect.left, h = rect.bottom - rect.top;
    if (w < 24 || h < 24) return;
    static float linear[256];
    static bool made = false;
    if (!made) {
        for (int i = 0; i < 256; ++i) {
            const double c = i / 255.0;
            linear[i] = static_cast<float>(c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4));
        }
        made = true;
    }
    std::vector<uint32_t> rgba(static_cast<size_t>(w) * h);
    g_backend->read(image, rect, rgba.data(), w * 4);
    constexpr int STEP = 4;
    const int sw = w / STEP, sh = h / STEP;
    std::vector<float> l(static_cast<size_t>(sw) * sh);
    for (int y = 0; y < sh; ++y)
        for (int x = 0; x < sw; ++x) {
            const uint32_t c = rgba[static_cast<size_t>(y * STEP) * w + x * STEP];   // R in the low byte
            l[static_cast<size_t>(y) * sw + x] =
                0.2126f * linear[c & 0xff] + 0.7152f * linear[c >> 8 & 0xff] + 0.0722f * linear[c >> 16 & 0xff];
        }
    static std::vector<float> before;
    static FILE* f = nullptr;
    if (!f) {
        CreateDirectoryA("logs", nullptr);
        fopen_s(&f, "logs\\luma.txt", "w");
        if (!f) return;
        std::fprintf(f, "# ms mean changed_share block_means[5x5] (picture %dx%d)\n", w, h);
    }
    const bool compare = before.size() == l.size();
    double total = 0;
    for (float v : l) total += v;
    char line[512];
    int n = 0;
    double blocks[25];
    double worst_changed = 0;
    for (int by = 0; by < 5; ++by)
        for (int bx = 0; bx < 5; ++bx) {
            const int x0 = sw * bx / 6, x1 = sw * (bx + 2) / 6, y0 = sh * by / 6, y1 = sh * (by + 2) / 6;
            double sum = 0;
            int changed = 0, count = 0;
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x) {
                    const size_t i = static_cast<size_t>(y) * sw + x;
                    sum += l[i];
                    ++count;
                    if (compare && std::fabs(l[i] - before[i]) >= 0.1f && (std::min)(l[i], before[i]) < 0.8f) ++changed;
                }
            blocks[by * 5 + bx] = count ? sum / count : 0;
            if (count) worst_changed = (std::max)(worst_changed, static_cast<double>(changed) / count);
        }
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    n = std::snprintf(line, sizeof line, "%.1f %.4f %.3f", now.QuadPart * 1000.0 / freq.QuadPart, total / l.size(), worst_changed);
    for (double b : blocks) n += std::snprintf(line + n, sizeof line - n, " %.3f", b);
    std::fprintf(f, "%s\n", line);
    std::fflush(f);
    before.swap(l);
}

}  // namespace

Backend* backend() { return g_backend; }

void note_presented(GpuImage* image, const RECT& rect) {
    g_presented = image;
    g_presented_rect = rect;
    luma_log(image, rect);
    // test mode's c40093: the window's picture of this present, if one was asked for
    std::vector<uint32_t> window;
    int w = 0, h = 0;
    if (g_backend && g_backend->take_window_picture(window, w, h)) {
        static int count = 0;
        rgba_to_bgra(window);
        const std::string name = write_bmp("window", count, window, w, h);
        patch::log("LocoFixDraw: the window's picture written to %s (%dx%d)", name.c_str(), w, h);
    }
}

void note_depth(GpuImage* depth) { g_depth = depth; }

void unsupported(const char* name) {
    if (g_unsupported.insert(name).second) patch::log("LocoFixDraw: %s is not done by the layer - refused", name);
}

namespace {

bool test_mode() {
    char value[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
}

DWORD read_dword(const char* name) {
    HKEY key;
    DWORD value = 0, size = sizeof value, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Gromada\\Locoland", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS || type != REG_DWORD)
        value = 0;
    RegCloseKey(key);
    return value;
}

bool g_failed = false;   // no Direct3D 11 device could be made

}  // namespace

// The device, made at the layer's first use; false when none can be made at all, not even WARP (`why` says what).
bool start_backend(std::string* why) {
    if (g_backend) return true;
    if (g_failed) return false;
    std::string reason;
    if (test_mode() && read_dword("DrawLayerFail") == 1) {   // test mode: as on a computer with no Direct3D 11 at all
        g_failed = true;
        reason = "no Direct3D 11 device (test: DrawLayerFail)";
        if (why) *why = reason;
        patch::log("LocoFixDraw: %s", reason.c_str());
        return false;
    }
    g_backend = make_d3d11_backend(test_mode() && read_dword("DrawLayerWarp") == 1, reason);
    if (!g_backend) {
        g_failed = true;
        if (why) *why = reason;
        patch::log("LocoFixDraw: %s", reason.c_str());
        return false;
    }
    patch::log("LocoFixDraw: Direct3D 11 on %s", g_backend->device_name().c_str());
    return true;
}

HRESULT create(GUID*, LPVOID* out, REFIID iid, IUnknown* outer) {
    if (!out) return DDERR_INVALIDPARAMS;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!IsEqualIID(iid, IID_IDirectDraw7)) {
        unsupported("DirectDrawCreateEx of an interface other than IDirectDraw7");
        return DDERR_INVALIDPARAMS;
    }
    *out = static_cast<IDirectDraw7*>(new DirectDraw());
    return DD_OK;
}

HRESULT enumerate(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD) {
    if (!callback) return DDERR_INVALIDPARAMS;
    char description[] = "LocoFixDraw";
    char name[] = "display";
    callback(nullptr, description, name, context, nullptr);   // one device: the primary display (its GUID null)
    return DD_OK;
}

}  // namespace drawl

bool draw_gateway_ours();   // draw_gateway.cpp: LocoFixDraw answers the game's DirectDraw

namespace {
bool g_on() { return draw_gateway_ours(); }
}  // namespace

// Whether the game draws through the layer, and on which device (options.cpp's line at the first level load).
bool draw_layer_active(std::string* device) {
    if (!g_on() || !drawl::g_backend) return false;
    if (device) *device = drawl::g_backend->device_name();
    return true;
}
// Test mode's c40092 (test.cpp): the device taken as lost at the next present (draw_d3d11.cpp recover).
bool draw_layer_lose_device() {
    if (!g_on() || !drawl::g_backend) return false;
    drawl::g_backend->simulate_device_lost();
    patch::log("test: the drawing layer's device is to be lost at the next present");
    return true;
}


// Test mode's c40093 (test.cpp): the window's picture of the next present (as it goes to the screen: stretched, the
// bars round it) written as Screens\window_<n>.bmp - what a quiet test run cannot get from PrintWindow.
bool draw_layer_capture_window() {
    if (!g_on() || !drawl::g_backend) return false;
    drawl::g_backend->capture_next_present();
    return true;
}

// Test mode's c40090 (test.cpp): the picture the layer showed last, as the card holds it (8 bits a channel, before
// any stretch to the window), written as Screens\layer_<n>.bmp - what the game's own screenshot cannot show, since it
// is a lock and cuts the colours to 16 bits.
bool draw_layer_dump() {
    using namespace drawl;
    if (!g_on() || !g_backend || !g_presented) return false;
    const RECT r = g_presented_rect;
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return false;
    std::vector<uint32_t> rgba(static_cast<size_t>(w) * h);
    g_backend->read(g_presented, r, rgba.data(), w * 4);
    rgba_to_bgra(rgba);
    static int count = 0;
    const std::string name = write_bmp("layer", count, rgba, w, h);
    if (name.empty()) return false;
    patch::log("LocoFixDraw: the picture shown last written to %s (%dx%d)", name.c_str(), w, h);
    return true;
}
// Test mode's c40091 (test.cpp): the z-buffer the engine's depth went into last, as the card holds it, written as
// Screens\layer_z_<n>.bmp in grey (the top 8 of the 16 bits), and the size of the surface it belongs to.
bool draw_layer_dump_depth(int w, int h) {
    using namespace drawl;
    if (!g_on() || !g_backend || !g_depth || w <= 0 || h <= 0) return false;
    std::vector<uint16_t> z(static_cast<size_t>(w) * h);
    if (!g_backend->read_depth(g_depth, {0, 0, w, h}, z.data(), w * 2)) return false;
    std::vector<uint32_t> grey(z.size());
    for (size_t i = 0; i < z.size(); ++i) grey[i] = 0xFF000000u | (z[i] >> 8) * 0x010101u;
    static int count = 0;
    const std::string name = write_bmp("layer_z", count, grey, w, h);
    if (name.empty()) return false;
    patch::log("LocoFixDraw: the z-buffer written to %s", name.c_str());
    return true;
}
