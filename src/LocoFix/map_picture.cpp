// The editor's Menu, SAVE A MAP PICTURE (changes.md 414, docs/dev/editor-ui.md "A picture of the whole map"): the whole
// map as one PNG at 1:1 - a pixel of the picture a pixel of the map -, as the game draws it in the editor now (its light,
// its time of day): the ground, the waters, the rails, the objects; not the editor's marks, the selection, the tools'
// previews, the map's frame, the interface or the cursor. Saved as the map's preview in its own folder,
// maps\<name>\<name>.png, put in place of the one before only once whole (written as <name>.png.part first); a map not
// saved yet (no folder) to Screens\<map>-<date> <time>.png (the maintainer, 2026-12-19: "a preview in the map's folder,
// not a new folder").
//
// How: the game's own drawing, a tile a frame. The map is cut into tiles of the view's size less EDGE px on every side
// (the logical screen's: under a zoom or on a small map the map's pixels too, before the stretch). On each frame while a picture is made, right before
// the engine's Graphics_DrawScene (editor_edit.cpp's DrawScene_editor) the camera goes to the tile (SetPosition, as a
// scroll does), and right after it - before the editor's frame, marks, overlay and interface are drawn - the back buffer
// is read (a lock for reading) and the tile's part of the map copied, then the camera and what SetPosition moved with it
// (the cursor, the objects bound to the screen, the world's two scroll sums) are put back exactly, so between the frames
// the view, the mouse and the clicks are the author's own. The game's cursor (a sprite of the scene) is left out of
// those frames (zoom_draw_filter). The held level does not move, so the tiles meet without a seam; an animated picture
// (a flag, a fire) shows the frame it had when its tile was drawn.
//
// The PNG is written by Windows' own WIC encoder (windowscodecs, as the editor's ground textures are read), a row of
// tiles at a time, so the memory is one band (the map's width x the view's height x 3 bytes: 4096 x 1080 13 MB; 32767,
// the longest side the engine has, 106 MB), not the picture's. A 4096 x 3072 map on 1920 x 1080 is 9 tiles - 9 frames
// and the band's compression, under a second -; nothing of the map changes, nothing is saved or marked changed, no
// step of the history is made.
#include "patch.h"
#include "custom_maps.h"

#include <ddraw.h>
#include <psapi.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <string>
#include <vector>

std::string editor_map_file();   // editor.cpp: the map the editor holds ("maps\<name>\<name>.map", or the level's file)

namespace {

constexpr uintptr_t G_GRAPHICS = 0x4a9a14, G_CURSOR = 0x4a9d44;
constexpr uintptr_t SET_POSITION = 0x41c680;   // World SetPosition(x, y, mode): the view's middle, clamped
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;  // Object_MoveTo(x, y, z)
constexpr size_t W_BOUND_SUMS = 0x238;          // two floats SetPosition adds the move to
constexpr size_t W_CAMERA = 0x44;               // the view's top left on the map (x, y)
constexpr size_t W_BOUND_COUNT = 0x250, W_BOUND = 0x258;   // the objects SetPosition moves with the view
constexpr size_t G_SCREEN_W = 0x20c, G_SCREEN_H = 0x210;
constexpr size_t G_VIEW = 0x220;                // left, right, top, bottom
constexpr size_t G_BACK_BUFFER = 0xc04;
constexpr size_t O_POS = 0x30, O_LINK = 0x40;
// A tile is read this far inside the view's every edge: the scene's last rows at the view's bottom (and under a zoom its
// right edge) are drawn otherwise than the same place further in - in the test rig a red band 5 px high across mission
// 13 at each tile's bottom (the camera goes as far past the map's edges, which the held level's margin allows)
constexpr int EDGE = 32;

using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);
using MoveTo_t = void(__fastcall*)(void* object, void* edx, float x, float y, float z);

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

struct Moved {   // an object SetPosition moves with the view, where it was
    void* object;
    float x, y, z;
};

struct Job {
    bool on = false;
    int map_w = 0, map_h = 0, tile_w = 0, tile_h = 0, cols = 0, rows = 0, tile = 0;
    std::vector<uint8_t> band;   // the band of rows of the tiles' row under way, BGR
    std::wstring path;           // the file written (the preview's .part until it is whole)
    std::wstring final_path;     // the preview it becomes (empty: path is the file)
    std::string name;            // as the status line says it ("maps\<name>\<name>.png" or "Screens\...")
    IWICImagingFactory* wic = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    bool com = false;
    DWORD began = 0;
    // the frame's own: the author's view, put back after the tile is read
    bool moved = false;
    float camera[2] = {}, sums[2] = {};
    std::vector<Moved> objects;
    int cam_x = 0, cam_y = 0;    // the tile's camera as SetPosition left it (rounded)
};

Job g;
bool g_drawing = false;   // between the tile's camera and its reading: the game's cursor left out (map_picture_hides)

// The process's private bytes in MB (LocoFix.log: what a picture costs).
unsigned memory_mb() {
    PROCESS_MEMORY_COUNTERS_EX m = {};
    m.cb = sizeof m;
    if (!K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m)) return 0;
    return static_cast<unsigned>(m.PrivateUsage >> 20);
}

template <typename T> void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

void close(bool keep) {
    release(g.frame);
    release(g.encoder);
    release(g.stream);
    release(g.wic);
    if (g.com) CoUninitialize();
    g.com = false;
    if (!keep && !g.path.empty()) DeleteFileW(g.path.c_str());
    std::vector<uint8_t>().swap(g.band);
    g.on = false;
    g_drawing = false;
}

// the camera of a tile: its part of the map EDGE px inside the view
int tile_x(int c) { return c * g.tile_w - EDGE; }
int tile_y(int r) { return r * g.tile_h - EDGE; }

void keep_view(uint8_t* w) {
    g.camera[0] = at<float>(w, W_CAMERA);
    g.camera[1] = at<float>(w, W_CAMERA + 4);
    g.sums[0] = at<float>(w, W_BOUND_SUMS);
    g.sums[1] = at<float>(w, W_BOUND_SUMS + 4);
    g.objects.clear();
    auto keep = [](void* o) {
        if (o) g.objects.push_back({o, at<float>(o, O_POS), at<float>(o, O_POS + 4), at<float>(o, O_POS + 8)});
    };
    const int n = at<int>(w, W_BOUND_COUNT);
    void** list = at<void**>(w, W_BOUND);
    for (int i = 0; list && i < n; ++i) keep(list[i]);
    keep(*reinterpret_cast<void**>(G_CURSOR));
}

void put_view_back(uint8_t* w, uint8_t* gr) {
    if (!g.moved) return;
    g.moved = false;
    // SetPosition moves the bound objects back by the same sums; then each exactly where it was
    reinterpret_cast<SetPosition_t>(SET_POSITION)(w, nullptr, g.camera[0] + at<float>(gr, G_SCREEN_W) * 0.5f,
                                                  g.camera[1] + at<float>(gr, G_SCREEN_H) * 0.5f, 0);
    for (const Moved& m : g.objects)
        if (at<float>(m.object, O_POS) != m.x || at<float>(m.object, O_POS + 4) != m.y || at<float>(m.object, O_POS + 8) != m.z)
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(m.object, nullptr, m.x, m.y, m.z);
    at<float>(w, W_CAMERA) = g.camera[0];
    at<float>(w, W_CAMERA + 4) = g.camera[1];
    at<float>(w, W_BOUND_SUMS) = g.sums[0];
    at<float>(w, W_BOUND_SUMS + 4) = g.sums[1];
}

// A pixel of the back buffer into B, G, R by its masks (16-bit 565 / 555 or 32-bit).
struct Format {
    uint32_t mask[3];   // r, g, b
    int shift[3], bits[3];
    int bytes;
};

bool format_of(const DDPIXELFORMAT& p, Format& f) {
    if (!(p.dwFlags & DDPF_RGB) || (p.dwRGBBitCount != 16 && p.dwRGBBitCount != 32)) return false;
    f.bytes = static_cast<int>(p.dwRGBBitCount / 8);
    const uint32_t m[3] = {p.dwRBitMask, p.dwGBitMask, p.dwBBitMask};
    for (int i = 0; i < 3; ++i) {
        if (!m[i]) return false;
        f.mask[i] = m[i];
        f.shift[i] = 0;
        while (!(m[i] >> f.shift[i] & 1)) ++f.shift[i];
        f.bits[i] = 0;
        while (f.bits[i] < 32 && (m[i] >> (f.shift[i] + f.bits[i]) & 1)) ++f.bits[i];
    }
    return true;
}

uint8_t channel(uint32_t px, const Format& f, int i) {
    const uint32_t v = (px & f.mask[i]) >> f.shift[i];
    if (f.bits[i] >= 8) return static_cast<uint8_t>(v >> (f.bits[i] - 8));
    return static_cast<uint8_t>((v * 255 + ((1u << f.bits[i]) - 1) / 2) / ((1u << f.bits[i]) - 1));
}

// The tile's part of the map from the back buffer into the band; false with `why` when it cannot be read.
bool read_tile(uint8_t* gr, int c, int r, std::string& why) {
    auto* back = at<IDirectDrawSurface7*>(gr, G_BACK_BUFFER);
    if (!back) return why = "no picture to read", false;
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    const HRESULT locked = back->Lock(nullptr, &d, DDLOCK_WAIT | DDLOCK_READONLY | DDLOCK_SURFACEMEMORYPTR, nullptr);
    if (FAILED(locked) || !d.lpSurface) {
        char text[64];
        std::snprintf(text, sizeof text, "the picture could not be read (%08lX)", static_cast<unsigned long>(locked));
        return why = text, false;
    }
    Format f;
    bool ok = format_of(d.ddpfPixelFormat, f);
    if (!ok) why = "the picture's colours are of an unknown kind";
    const int vl = static_cast<int>(std::ceil(at<float>(gr, G_VIEW))), vr = static_cast<int>(at<float>(gr, G_VIEW + 4));
    const int vt = static_cast<int>(std::ceil(at<float>(gr, G_VIEW + 8))), vb = static_cast<int>(at<float>(gr, G_VIEW + 12));
    const int left = (std::max)(0, vl), right = (std::min)(static_cast<int>(d.dwWidth), vr);
    const int top = (std::max)(0, vt), bottom = (std::min)(static_cast<int>(d.dwHeight), vb);
    const int x0 = c * g.tile_w, x1 = (std::min)(x0 + g.tile_w, g.map_w);
    const int y0 = r * g.tile_h, y1 = (std::min)(y0 + g.tile_h, g.map_h);
    // the map's pixel (x, y) is the screen's (x - camera): the part needed must lie in the view
    if (ok && (x0 - g.cam_x < left + EDGE || x1 - g.cam_x > right - EDGE || y0 - g.cam_y < top + EDGE || y1 - g.cam_y > bottom - EDGE)) {
        char text[160];
        std::snprintf(text, sizeof text, "the view did not reach the tile %d,%d (map %d-%d x %d-%d, camera %d,%d, view %d-%d x %d-%d)",
                      c, r, x0, x1, y0, y1, g.cam_x, g.cam_y, left, right, top, bottom);
        why = text;
        ok = false;
    }
    if (ok) {
        const auto* bits = static_cast<const uint8_t*>(d.lpSurface);
        for (int y = y0; y < y1; ++y) {
            const uint8_t* src = bits + static_cast<size_t>(y - g.cam_y) * d.lPitch + static_cast<size_t>(x0 - g.cam_x) * f.bytes;
            uint8_t* dst = g.band.data() + (static_cast<size_t>(y - y0) * g.map_w + x0) * 3;
            for (int x = x0; x < x1; ++x, src += f.bytes, dst += 3) {
                const uint32_t px = f.bytes == 2 ? *reinterpret_cast<const uint16_t*>(src) : *reinterpret_cast<const uint32_t*>(src);
                dst[0] = channel(px, f, 2);
                dst[1] = channel(px, f, 1);
                dst[2] = channel(px, f, 0);
            }
        }
    }
    back->Unlock(nullptr);
    return ok;
}

std::string file_title() {
    std::string map = editor_map_file();
    const size_t slash = map.find_last_of("\\/");
    if (slash != std::string::npos) map = map.substr(slash + 1);
    const size_t dot = map.find_last_of('.');
    if (dot != std::string::npos) map = map.substr(0, dot);
    std::string out;
    for (char ch : map)
        if (static_cast<unsigned char>(ch) >= 32 && !std::strchr("\\/:*?\"<>|", ch)) out += ch;
    return out.empty() ? "map" : out;
}

}  // namespace

// Begins a picture of the map (`map_w` x `map_h` pixels); false with `why` when it cannot (the status line says it).
bool map_picture_start(int map_w, int map_h, std::string& why) {
    if (g.on) return why = "a picture is being made already", false;
    uint8_t* gr = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (!gr || map_w <= 0 || map_h <= 0) return why = "no map", false;
    const float vw = at<float>(gr, G_VIEW + 4) - at<float>(gr, G_VIEW), vh = at<float>(gr, G_VIEW + 12) - at<float>(gr, G_VIEW + 8);
    g = Job();
    g.map_w = map_w;
    g.map_h = map_h;
    g.tile_w = (std::min)(map_w, static_cast<int>((std::min)(vw, at<float>(gr, G_SCREEN_W))) - 2 * EDGE);
    g.tile_h = (std::min)(map_h, static_cast<int>((std::min)(vh, at<float>(gr, G_SCREEN_H))) - 2 * EDGE);
    if (g.tile_w < 16 || g.tile_h < 16) return why = "the view is too small", false;
    g.cols = (map_w + g.tile_w - 1) / g.tile_w;
    g.rows = (map_h + g.tile_h - 1) / g.tile_h;
    try {
        g.band.assign(static_cast<size_t>(map_w) * g.tile_h * 3, 0);
    } catch (const std::bad_alloc&) {
        return why = "not enough memory for a band of the picture", false;
    }
    std::string folder = editor_map_file();
    const size_t cut = folder.find_last_of("\\/");
    folder = cut == std::string::npos ? std::string() : folder.substr(0, cut);
    const DWORD attributes = folder.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesA(folder.c_str());
    g.final_path.clear();
    // a map not saved yet lies in the editor's scratch folder (maps\_new\, marked editor_new.txt: editor.cpp AUTO_MARK),
    // which goes when the editor leaves the map - its picture with it; such a map's picture goes to Screens\ instead
    const bool scratch = !folder.empty() && GetFileAttributesA((folder + "\\editor_new.txt").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!scratch && attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        // placed by hand (maps_place.cpp): WIC opens the file inside windowscodecs, past LocoFix's import table, so the
        // name's path maps\\<name>\\ of a map in custom_maps\\ would miss its folder
        g.name = maps_place_path(folder + "\\" + file_title() + ".png");
        wchar_t wide[MAX_PATH] = {};
        if (!MultiByteToWideChar(CP_ACP, 0, g.name.c_str(), -1, wide, MAX_PATH)) return close(false), why = "no file name", false;
        g.final_path = wide;
        g.path = g.final_path + L".part";
    } else {
        CreateDirectoryA("Screens", nullptr);
        const std::time_t now = std::time(nullptr);
        std::tm t = {};
        localtime_s(&t, &now);
        char stamp[32];
        std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", &t);
        g.name = "Screens\\" + file_title() + "-" + stamp + ".png";
        wchar_t wide[MAX_PATH] = {};
        if (!MultiByteToWideChar(CP_ACP, 0, g.name.c_str(), -1, wide, MAX_PATH)) return close(false), why = "no file name", false;
        g.path = wide;
    }
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    g.com = SUCCEEDED(com);
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g.wic));
    if (SUCCEEDED(hr)) hr = g.wic->CreateStream(&g.stream);
    if (SUCCEEDED(hr)) hr = g.stream->InitializeFromFilename(g.path.c_str(), GENERIC_WRITE);
    if (SUCCEEDED(hr)) hr = g.wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &g.encoder);
    if (SUCCEEDED(hr)) hr = g.encoder->Initialize(g.stream, WICBitmapEncoderNoCache);
    IPropertyBag2* props = nullptr;
    if (SUCCEEDED(hr)) hr = g.encoder->CreateNewFrame(&g.frame, &props);
    if (SUCCEEDED(hr)) hr = g.frame->Initialize(props);
    if (props) props->Release();
    if (SUCCEEDED(hr)) hr = g.frame->SetSize(static_cast<UINT>(map_w), static_cast<UINT>(map_h));
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    if (SUCCEEDED(hr)) hr = g.frame->SetPixelFormat(&format);
    if (SUCCEEDED(hr) && !IsEqualGUID(format, GUID_WICPixelFormat24bppBGR)) hr = E_FAIL;
    if (FAILED(hr)) {
        char text[96];
        std::snprintf(text, sizeof text, "the file %s could not be written (%08lX)", g.name.c_str(), static_cast<unsigned long>(hr));
        why = text;
        close(false);
        return false;
    }
    g.on = true;
    g.began = GetTickCount();
    patch::log("map picture: %d x %d in %d x %d tiles of %d x %d into %s, memory %u MB", map_w, map_h, g.cols, g.rows, g.tile_w,
               g.tile_h, g.name.c_str(), memory_mb());
    return true;
}

bool map_picture_busy() { return g.on; }

// The game's cursor and what hangs on it (its link) are left out of a tile's drawing (zoom_view.cpp's filter).
bool map_picture_hides(const uint8_t* object) {
    if (!g_drawing) return false;
    for (const uint8_t* o = *reinterpret_cast<uint8_t* const*>(G_CURSOR); o; o = *reinterpret_cast<uint8_t* const*>(o + O_LINK))
        if (o == object) return true;
    return false;
}

// Right before Graphics_DrawScene of a held level's frame: the camera on the next tile.
void map_picture_before(uint8_t* w) {
    if (!g.on || !w) return;
    uint8_t* gr = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    keep_view(w);
    const int c = g.tile % g.cols, r = g.tile / g.cols;
    reinterpret_cast<SetPosition_t>(SET_POSITION)(w, nullptr, tile_x(c) + at<float>(gr, G_SCREEN_W) * 0.5f,
                                                  tile_y(r) + at<float>(gr, G_SCREEN_H) * 0.5f, 0);
    g.moved = true;
    g.cam_x = static_cast<int>(std::lround(at<float>(w, W_CAMERA)));
    g.cam_y = static_cast<int>(std::lround(at<float>(w, W_CAMERA + 4)));
    g_drawing = true;
}

// Right after it: the tile read, the view put back; a row of tiles done goes into the file. 0: on, 1: the picture is
// saved (`said` its file and size), -1: it failed (`said` why; nothing is left of it).
int map_picture_after(uint8_t* w, std::string& said) {
    if (!g.on || !g_drawing) return 0;
    g_drawing = false;
    uint8_t* gr = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    const int c = g.tile % g.cols, r = g.tile / g.cols;
    std::string why;
    const bool ok = read_tile(gr, c, r, why);
    put_view_back(w, gr);
    if (!ok) {
        patch::log("map picture: failed at tile %d,%d - %s", c, r, why.c_str());
        said = why;
        close(false);
        return -1;
    }
    if (c == g.cols - 1) {   // the band into the file
        const int y0 = r * g.tile_h, lines = (std::min)(g.tile_h, g.map_h - y0);
        const HRESULT hr = g.frame->WritePixels(static_cast<UINT>(lines), static_cast<UINT>(g.map_w * 3),
                                                static_cast<UINT>(static_cast<size_t>(lines) * g.map_w * 3), g.band.data());
        if (FAILED(hr)) {
            char text[96];
            std::snprintf(text, sizeof text, "the file %s could not be written (%08lX)", g.name.c_str(), static_cast<unsigned long>(hr));
            said = text;
            patch::log("map picture: %s", text);
            close(false);
            return -1;
        }
    }
    if (++g.tile < g.cols * g.rows) return 0;
    HRESULT hr = g.frame->Commit();
    if (SUCCEEDED(hr)) hr = g.encoder->Commit();
    if (FAILED(hr)) {
        char text[96];
        std::snprintf(text, sizeof text, "the file %s could not be finished (%08lX)", g.name.c_str(), static_cast<unsigned long>(hr));
        said = text;
        patch::log("map picture: %s", text);
        close(false);
        return -1;
    }
    said = g.name;
    patch::log("map picture: saved %s, %d x %d, %d tiles, %lu ms, memory %u MB with the band", g.name.c_str(), g.map_w, g.map_h,
               g.cols * g.rows, static_cast<unsigned long>(GetTickCount() - g.began), memory_mb());
    close(true);
    if (!g.final_path.empty() && !MoveFileExW(g.path.c_str(), g.final_path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        char text[96];
        std::snprintf(text, sizeof text, "%s could not take the new picture (%lu)", g.name.c_str(), GetLastError());
        said = text;
        patch::log("map picture: %s", text);
        DeleteFileW(g.path.c_str());
        return -1;
    }
    patch::log("map picture: memory %u MB after", memory_mb());
    return 1;
}

// A level goes or the editor stops holding it: a picture under way is dropped with its file.
void map_picture_cancel() {
    if (!g.on) return;
    patch::log("map picture: dropped at tile %d of %d", g.tile, g.cols * g.rows);
    close(false);
}
