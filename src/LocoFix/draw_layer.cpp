// LocoFixDraw, LocoFix's own drawing layer: the launcher's Graphics choice "LocoFixDraw (test)" (GraphicsApi 3, options.cpp).
//
// The engine reaches DirectDraw only through the exe's two DDRAW imports, DirectDrawCreateEx and
// DirectDrawEnumerateExA (Direct3D 7 through QueryInterface on the DirectDraw object). With the choice made, the
// two import slots point here and the engine gets our own objects (draw_ddraw.cpp, draw_device.cpp), which draw
// through Direct3D 11 (draw_d3d11.cpp). The DDraw.dll beside the exe (dgVoodoo's) is still loaded by the exe's
// import, but nothing of it is called. Without the choice nothing here is installed: the import slots stay as they
// are and the game draws through dgVoodoo exactly as before.
//
// The choice is read when LocoFix loads; changed in the launcher, it takes effect at its OK, before the game makes
// its DirectDraw (the device list and modes the launcher showed came from the other side). When no Direct3D 11
// device can be made at all - not even WARP - the layer says so in LocoFix.log and the game draws through dgVoodoo.
//
// LocoFix.log says which device the layer got: "LocoFixDraw: Direct3D 11 on graphics card: <name>, feature level
// 11.0" or "... on WARP (software) ...". Test mode only: DrawLayerWarp = 1 in the game's key asks for WARP even
// where a card is there.
#include <initguid.h>   // the interfaces' IDs defined here (LocoFix links no dxguid.lib)

#include "draw_layer.h"
#include "patch.h"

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

}  // namespace

Backend* backend() { return g_backend; }

void note_presented(GpuImage* image, const RECT& rect) {
    g_presented = image;
    g_presented_rect = rect;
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

}  // namespace drawl

namespace {

constexpr uintptr_t IAT_DirectDrawCreateEx = 0x47501c;
constexpr uintptr_t IAT_DirectDrawEnumerateExA = 0x475020;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";

using DirectDrawCreateEx_t = HRESULT(WINAPI*)(GUID*, LPVOID*, REFIID, IUnknown*);
using DirectDrawEnumerateExA_t = HRESULT(WINAPI*)(LPDDENUMCALLBACKEXA, LPVOID, DWORD);
DirectDrawCreateEx_t g_create = nullptr;          // the DDraw beside the exe (until we are chosen)
DirectDrawEnumerateExA_t g_enumerate = nullptr;
bool g_installed = false;   // the import slots point here
bool g_on = false;          // our objects are handed out
bool g_failed = false;      // no Direct3D 11 device: the game draws through the DDraw beside the exe

DWORD read_dword(const char* name) {
    HKEY key;
    DWORD value = 0, size = sizeof value, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS || type != REG_DWORD)
        value = 0;
    RegCloseKey(key);
    return value;
}

bool test_mode() {
    char value[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
}

bool start_backend() {
    if (drawl::g_backend) return true;
    if (g_failed) return false;
    std::string why;
    drawl::g_backend = drawl::make_d3d11_backend(test_mode() && read_dword("DrawLayerWarp") == 1, why);
    if (!drawl::g_backend) {
        g_failed = true;
        patch::log("LocoFixDraw: %s - the game draws through the DDraw beside the exe", why.c_str());
        return false;
    }
    patch::log("LocoFixDraw: Direct3D 11 on %s", drawl::g_backend->device_name().c_str());
    return true;
}

HRESULT WINAPI create_ex(GUID* guid, LPVOID* out, REFIID iid, IUnknown* outer) {
    if (!g_on || !start_backend()) return g_create(guid, out, iid, outer);
    if (!out) return DDERR_INVALIDPARAMS;
    if (outer) return CLASS_E_NOAGGREGATION;
    if (!IsEqualIID(iid, IID_IDirectDraw7)) {
        drawl::unsupported("DirectDrawCreateEx of an interface other than IDirectDraw7");
        return DDERR_INVALIDPARAMS;
    }
    *out = static_cast<IDirectDraw7*>(new drawl::DirectDraw());
    return DD_OK;
}

HRESULT WINAPI enumerate_ex(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD flags) {
    if (!g_on || !start_backend()) return g_enumerate(callback, context, flags);
    if (!callback) return DDERR_INVALIDPARAMS;
    char description[] = "LocoFixDraw";
    char name[] = "display";
    callback(nullptr, description, name, context, nullptr);   // one device: the primary display (its GUID null)
    return DD_OK;
}

// The one place that decides who answers the exe's two DDRAW imports: today LocoFixDraw (create_ex / enumerate_ex) or
// the DDraw.dll the exe's import loaded (g_create / g_enumerate, dgVoodoo beside the exe). A later choice of another
// layer from a folder of its own (draw\<name>\, with a short description for the launcher's list) would load that DLL
// by its full path and put its DirectDrawCreateEx / DirectDrawEnumerateExA here in place of g_create / g_enumerate;
// the launcher's list (options.cpp) would be filled from the same providers.
void install_slots() {
    if (g_installed) return;
    g_create = *reinterpret_cast<DirectDrawCreateEx_t*>(IAT_DirectDrawCreateEx);
    g_enumerate = *reinterpret_cast<DirectDrawEnumerateExA_t*>(IAT_DirectDrawEnumerateExA);
    void* create = reinterpret_cast<void*>(&create_ex);
    void* enumerate = reinterpret_cast<void*>(&enumerate_ex);
    patch::write(IAT_DirectDrawCreateEx, &create, sizeof create);
    patch::write(IAT_DirectDrawEnumerateExA, &enumerate, sizeof enumerate);
    g_installed = true;
}

}  // namespace

// Before the census and the surface log (draw_census.cpp, surface_log.cpp): they answer the imports in front of ours.
void install_draw_layer() {
    if (read_dword("GraphicsApi") != 3) return;
    install_slots();
    g_on = true;
    patch::log("LocoFixDraw: chosen - the game draws through LocoFix's own DirectDraw on Direct3D 11");
}

// The launcher's OK (options.cpp), before the game makes its DirectDraw.
void draw_layer_choose(bool on) {
    if (on == g_on) return;
    if (on) install_slots();
    g_on = on;
    patch::log("LocoFixDraw: %s in the launcher", on ? "chosen" : "no longer chosen - dgVoodoo draws");
}

// Whether the game draws through the layer, and on which device (options.cpp's line at the first level load).
bool draw_layer_active(std::string* device) {
    if (!g_on || !drawl::g_backend) return false;
    if (device) *device = drawl::g_backend->device_name();
    return true;
}

// Test mode's c40092 (test.cpp): the device taken as lost at the next present (draw_d3d11.cpp recover).
bool draw_layer_lose_device() {
    if (!g_on || !drawl::g_backend) return false;
    drawl::g_backend->simulate_device_lost();
    patch::log("test: the drawing layer's device is to be lost at the next present");
    return true;
}


// Test mode's c40093 (test.cpp): the window's picture of the next present (as it goes to the screen: stretched, the
// bars round it) written as Screens\window_<n>.bmp - what a quiet test run cannot get from PrintWindow.
bool draw_layer_capture_window() {
    if (!g_on || !drawl::g_backend) return false;
    drawl::g_backend->capture_next_present();
    return true;
}

// Test mode's c40090 (test.cpp): the picture the layer showed last, as the card holds it (8 bits a channel, before
// any stretch to the window), written as Screens\layer_<n>.bmp - what the game's own screenshot cannot show, since it
// is a lock and cuts the colours to 16 bits.
bool draw_layer_dump() {
    using namespace drawl;
    if (!g_on || !g_backend || !g_presented) return false;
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
    if (!g_on || !g_backend || !g_depth || w <= 0 || h <= 0) return false;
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