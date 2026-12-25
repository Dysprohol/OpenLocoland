// Pictures of ours in the bottom right corner of the window, drawn on the final picture just before
// it is presented (screen_scaling.cpp, where the FPS counter is drawn too): the menus are a 1024x768
// picture stretched over a bigger window keeping its proportions, so the window's corner - the black
// bar beside the picture on a wide screen - exists only in the final picture, out of reach of the
// menus' own sprites. Each picture is made once into a surface of its own and put on with a Blt keyed
// on its transparent colour: a GetDC or a lock of the window-sized picture every frame makes dgVoodoo
// copy it to memory and back (the main menu fell from 438 to 200 fps at 1920x1080 and from 432 to
// 138 at 2560x1440 with the version drawn that way).
//
// On the main menu: "OpenLocoland v0.2.x" (version_text.h: the release first, a build's tail in brackets;
// "OpenLocoland dev" for a build of build.py) in the menu's own font - VID 2, fonts\font8x13.bmp, the green 8 x 13 letters of the
// menu's lists - at half its brightness, so the version can be seen in full screen too (the
// launcher's caption and the window's title bar have it, options.cpp and screen_scaling.cpp). It goes
// into the window's corner when a bar there has room for it (beside the picture on a wide screen,
// under it on a 5:4 one), else into the picture's own corner: the menu's background (VID 465, a metal
// wall) fills the whole picture, and that corner has only the wall's dark lower rim - the panel of the
// pages, the buttons and every text of the menu stay far from it in all six languages (looked at at
// 1024x768; the "Help" button is in the top left corner, a pipe in the bottom left one). Only on the
// main menu: the map whose script (menu.lgc) makes the seven buttons of VID 467 down its left side,
// and not while a briefing is open there (its picture is VID 501). A mission, its Esc menu (buttons
// VID 471, menutact.lgc), the end-of-mission screen and the editor have no 467.
//
// While the settings page is open - the main menu's or the Esc menu's, while the arrows of its
// minimap row (VID 952, game/maps/script/optfields.lgc) exist - the bottom of the window shows the
// interface as the game will put it there, in real pixels, as one picture: the state bar across the
// window at the interface's size the game would use on this window (interface_scale.cpp; from
// vid\barpreview.bmp, patch_data.make_bar_preview: the bar's own pictures laid out as the game lays them
// out, made bigger pixel by pixel as the bigger VIDs are), and on it, in the bottom right corner, the
// minimap's frame at the size the game would use (minimap.cpp: the player's choice as far as it fits),
// from vid\464preview1-3.bmp (patch_data.make_minimap_previews, the same frame as VIDs 464/950/951).
// It follows a click on either row at once and goes with the page. The version gives way meanwhile. (A mission on a small map
// - mission 1, whose logical screen is stretched - has the normal size, stretched; the preview shows a
// big map's.) In the Esc menu the engine has the bar hidden and given up while the menu is open, so the
// real bar cannot show the change behind it; it is built with the new size when the menu closes.
//
// Beside the metal wall of the main menu (VID 465, also the end screens' and the intro board's), in a
// window wider than its stretched picture, the bars are not black: draw_menu_wall puts the wall going on
// there, vid\465wide.bmp (patch_data.make_menu_background), before the picture and the version.
#include "patch.h"
#include "version_text.h"
#include <ddraw.h>
#include <algorithm>
#include <vector>

#pragma comment(lib, "gdi32.lib")

int minimap_size_for_screen(int screen_w);    // minimap.cpp
int interface_scale_for_window();             // interface_scale.cpp
std::string language_code();                  // language.cpp
std::string maps_moved_notice();              // maps_move.cpp: the line(s, '\n') of a move of the players' maps not shown yet
void maps_moved_notice_shown();
int maps_move_count();                        // maps_move.cpp: this run's moves so far

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr int VID_MENU_BUTTONS = 467;
constexpr int VID_BRIEFING = 501;
constexpr int VID_MINIMAP_ROW = 952;   // the settings page's minimap row (its left arrow)
constexpr int MENU_HEIGHT = 768;
// fonts\font8x13.bmp: 16 x 16 cells of 9 x 14 px (a grey line right and below each), the letter
// in the top left 8 x 13 of its cell by its code (the pack's code page)
constexpr int CELL_W = 9, CELL_H = 14, GLYPH_W = 8, GLYPH_H = 13;
constexpr int MARGIN = 8;              // px from the window's (or the picture's) edges, times the size
constexpr uint32_t KEY_BLACK = 0, KEY_MAGENTA = 0xff00ff;   // patch_data.PREVIEW_KEY
constexpr int VID_MENU_BACKGROUND = 465;   // the metal wall: the main menu, the end screens, the intro
constexpr int WALL_WING = 448;             // patch_data.MENU_WING
constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t G_REAL_TIME = 0x4a9d68;   // timeGetTime() at the start of the step (the effects' clock)
constexpr int EFFECT_START = 0xb20, EFFECT_DURATION = 0xb60;   // Graphics.effectStart[16], effectDuration[16]
constexpr int EFF_ALPHAAPPEAR = 5, EFF_FADE = 3, EFF_FADE_IN = 9, EFF_FADE_OUT = 10;

int vid_count(int nvid) {
    auto* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!world || nvid >= *reinterpret_cast<int*>(world + 0x290)) return 0;
    auto* vid = reinterpret_cast<uint8_t**>(world + 0x294)[nvid];
    if (!vid) return 0;
    const int* count = reinterpret_cast<int*>(vid + 0x358);   // Vid.count, per army
    return count[0] + count[1] + count[2] + count[3];
}

bool main_menu_on_screen() { return vid_count(VID_MENU_BUTTONS) > 0 && vid_count(VID_BRIEFING) == 0; }
bool settings_page_open() { return vid_count(VID_MINIMAP_ROW) > 0; }

// The pack's own copy of a file (its font has its code page's letters: the notice is in the pack's words), else the
// game's.
std::string pack_file(const char* rel) {
    const std::string pack = patch::game_folder() + "lang\\" + language_code() + "\\" + rel;
    return GetFileAttributesA(pack.c_str()) != INVALID_FILE_ATTRIBUTES ? pack : patch::game_folder() + rel;
}

// A picture as 0x00RRGGBB, `key` where it is transparent.
struct Picture {
    int w = 0, h = 0;
    std::vector<uint32_t> pixels;
    uint32_t key = KEY_BLACK;
};

// A BMP file's pixels, top row first; empty when it cannot be read.
std::vector<uint32_t> load_bmp(const std::string& path, int& w, int& h) {
    std::vector<uint32_t> out;
    HBITMAP bitmap = static_cast<HBITMAP>(
        LoadImageA(nullptr, path.c_str(), IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    if (!bitmap) return out;
    BITMAP info = {};
    GetObject(bitmap, sizeof info, &info);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = info.bmWidth;
    bi.bmiHeader.biHeight = -info.bmHeight;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    out.resize(static_cast<size_t>(info.bmWidth) * info.bmHeight);
    HDC dc = GetDC(nullptr);
    const int rows = GetDIBits(dc, bitmap, 0, info.bmHeight, out.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(bitmap);
    if (rows != info.bmHeight) return {};
    for (uint32_t& p : out) p &= 0xffffff;
    w = info.bmWidth;
    h = info.bmHeight;
    return out;
}

// `text` (bytes of the font's code page) in font8x13 at `percent` of its colour, black around it.
Picture text_picture(const std::string& text, const std::string& font_file, int percent) {
    Picture p;
    int fw = 0, fh = 0;
    const std::vector<uint32_t> font = load_bmp(font_file, fw, fh);
    if (font.empty() || fw < 16 * CELL_W || fh < 16 * CELL_H) {
        patch::log("menu corner: no usable font %s", font_file.c_str());
        return p;
    }
    p.w = GLYPH_W * static_cast<int>(text.size());
    p.h = GLYPH_H;
    p.pixels.assign(static_cast<size_t>(p.w) * p.h, 0);
    for (size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        const int cx = (c % 16) * CELL_W, cy = (c / 16) * CELL_H;
        for (int y = 0; y < GLYPH_H; ++y)
            for (int x = 0; x < GLYPH_W; ++x) {
                const uint32_t v = font[static_cast<size_t>(cy + y) * fw + cx + x];
                const uint32_t r = (v >> 16 & 0xff) * percent / 100, g = (v >> 8 & 0xff) * percent / 100,
                               b = (v & 0xff) * percent / 100;
                p.pixels[static_cast<size_t>(y) * p.w + i * GLYPH_W + x] = r << 16 | g << 8 | b;
            }
    }
    return p;
}

Picture bmp_picture(const std::string& path) {
    Picture p;
    p.pixels = load_bmp(path, p.w, p.h);
    p.key = KEY_MAGENTA;
    if (p.pixels.empty()) patch::log("menu corner: no %s", path.c_str());
    return p;
}

const GUID IID_DirectDraw7_ = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};

// One channel of 0xRRGGBB (shift 16, 8, 0) into the bits of `mask`, rounded to the nearest step: cut down,
// a 16-bit screen loses a step of every channel - the menu's wall beside its picture came out about a fifth
// darker than the picture's own pixels of the same colours.
uint32_t channel(uint32_t rgb, int shift, uint32_t mask) {
    if (!mask) return 0;
    int low = 0, bits = 0;
    while (!(mask >> low & 1)) ++low;
    while (low + bits < 32 && (mask >> (low + bits) & 1)) ++bits;
    const uint32_t v = ((rgb >> shift & 0xff) * ((1u << bits) - 1) + 127) / 255;
    return v << low & mask;
}

uint32_t convert(uint32_t rgb, const DDPIXELFORMAT& f) {
    return channel(rgb, 16, f.dwRBitMask) | channel(rgb, 8, f.dwGBitMask) | channel(rgb, 0, f.dwBBitMask);
}

// A Picture made into a surface once (`size` times, pixel by pixel) and put on with one keyed Blt.
struct Overlay {
    Picture picture;
    const Picture* source = nullptr;   // another Overlay's picture, made `dim` / 256 as bright
    int dim = 256;
    bool loaded = false;
    IDirectDrawSurface7* surface = nullptr;
    int size = 0;
    DDPIXELFORMAT format = {};
    int failures = 0;

    const Picture& pic() const { return source ? *source : picture; }

    void release() {
        if (surface) surface->Release();
        surface = nullptr;
        size = 0;
    }

    bool fill() {
        DDSURFACEDESC2 desc = {};
        desc.dwSize = sizeof desc;
        if (FAILED(surface->Lock(nullptr, &desc, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr))) return false;
        const DDPIXELFORMAT& f = desc.ddpfPixelFormat;
        const int bytes = static_cast<int>(f.dwRGBBitCount) / 8;
        const Picture& p = pic();
        for (int y = 0; y < p.h * size; ++y) {
            auto* row = static_cast<uint8_t*>(desc.lpSurface) + static_cast<size_t>(y) * desc.lPitch;
            for (int x = 0; x < p.w * size; ++x) {
                uint32_t c = p.pixels[static_cast<size_t>(y / size) * p.w + x / size];
                if (dim < 256)
                    c = ((c >> 16 & 0xff) * dim + 128) / 256 << 16 | ((c >> 8 & 0xff) * dim + 128) / 256 << 8 |
                        ((c & 0xff) * dim + 128) / 256;
                const uint32_t v = convert(c, f);
                if (bytes == 2) reinterpret_cast<uint16_t*>(row)[x] = static_cast<uint16_t>(v);
                else if (bytes == 4) reinterpret_cast<uint32_t*>(row)[x] = v;
            }
        }
        surface->Unlock(nullptr);
        return bytes == 2 || bytes == 4;
    }

    IDirectDrawSurface7* ready(IDirectDrawSurface7* target, int wanted) {
        const Picture& p = pic();
        if (failures >= 3 || p.pixels.empty()) return nullptr;
        DDPIXELFORMAT f = {};
        f.dwSize = sizeof f;
        if (FAILED(target->GetPixelFormat(&f))) return nullptr;
        if (surface && size == wanted && std::memcmp(&f, &format, sizeof f) == 0) return surface;
        release();
        IUnknown* unknown = nullptr;
        if (FAILED(target->GetDDInterface(reinterpret_cast<void**>(&unknown))) || !unknown) return nullptr;
        IDirectDraw7* dd = nullptr;
        unknown->QueryInterface(IID_DirectDraw7_, reinterpret_cast<void**>(&dd));
        unknown->Release();
        if (!dd) return nullptr;
        DDSURFACEDESC2 desc = {};
        desc.dwSize = sizeof desc;
        desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_CKSRCBLT;
        desc.dwWidth = p.w * wanted;
        desc.dwHeight = p.h * wanted;
        desc.ddpfPixelFormat = f;
        desc.ddckCKSrcBlt.dwColorSpaceLowValue = desc.ddckCKSrcBlt.dwColorSpaceHighValue = convert(p.key, f);
        desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY;
        HRESULT hr = dd->CreateSurface(&desc, &surface, nullptr);
        if (FAILED(hr)) {
            desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
            hr = dd->CreateSurface(&desc, &surface, nullptr);
        }
        dd->Release();
        size = wanted;
        if (FAILED(hr) || !fill()) {
            if (FAILED(hr)) surface = nullptr;
            release();
            if (++failures == 3) patch::log("menu corner: cannot make a surface (%08X)", static_cast<unsigned>(hr));
            return nullptr;
        }
        format = f;
        return surface;
    }

    // Puts the part `part` of the picture (at its own size) stretched over `to`.
    void stretch(IDirectDrawSurface7* target, RECT to, RECT part) {
        IDirectDrawSurface7* s = ready(target, 1);
        if (!s) return;
        const HRESULT hr = s->IsLost() == DDERR_SURFACELOST ? DDERR_SURFACELOST
                                                            : target->Blt(&to, s, &part, DDBLT_WAIT, nullptr);
        if (SUCCEEDED(hr)) {
            failures = 0;
        } else if (hr == DDERR_SURFACELOST) {
            if (FAILED(s->Restore()) || !fill()) release();
        } else {
            release();
            if (++failures == 3) patch::log("menu wall: cannot draw (%08X)", static_cast<unsigned>(hr));
        }
    }

    // Puts the picture with its top left at (x, y).
    void draw(IDirectDrawSurface7* target, int x, int y, int wanted) {
        draw_part(target, x, y, wanted, 0, picture.w * wanted);
    }

    // Puts `width` px of the picture (`wanted` times bigger) from its column `from` with their top left at (x, y).
    void draw_part(IDirectDrawSurface7* target, int x, int y, int wanted, int from, int width) {
        IDirectDrawSurface7* s = ready(target, wanted);
        if (!s) return;
        RECT to = {x, y, x + width, y + picture.h * wanted};
        RECT part = {from, 0, from + width, picture.h * wanted};
        const HRESULT hr = s->IsLost() == DDERR_SURFACELOST
                               ? DDERR_SURFACELOST
                               : target->Blt(&to, s, &part, DDBLT_WAIT | DDBLT_KEYSRC, nullptr);
        if (SUCCEEDED(hr)) {
            failures = 0;
        } else if (hr == DDERR_SURFACELOST) {   // a lost surface (Alt+Tab in full screen): filled again
            if (FAILED(s->Restore()) || !fill()) release();
        } else {
            release();
            if (++failures == 3) patch::log("menu corner: cannot draw (%08X)", static_cast<unsigned>(hr));
        }
    }
};

Overlay g_version;
Overlay g_preview[3];   // the minimap's frame at sizes 1-3
Overlay g_bar[3];       // the bottom of the screen with the state bar, for the interface's sizes 1-3
// The notice of a move of the players' maps (maps_move.cpp, docs/dev/maps-folders.md "The notice"): its lines above
// the version - what moved where, an older version finding the maps only once moved back, the log's path when the
// first line has no room for it -, in the pack's words and font, only while the main menu itself is on screen (never in a mission, a match,
// the editor, a briefing or the settings page) - NOTICE_MS of it, then it fades out over NOTICE_FADE_MS, and that
// move's notice is not shown again. Nothing to click.
constexpr int NOTICE_LINES = 3;
Overlay g_notice[NOTICE_LINES];
constexpr ULONGLONG NOTICE_MS = 12000, NOTICE_FADE_MS = 1000;
constexpr int NOTICE_STEPS = 4;        // the fade: 3/4, 2/4, 1/4 as bright, then gone
int g_notice_state = 0;                // 0 not looked at, 1 shown, 2 done (or none) - till a move of this run more
int g_notice_moves = -1;               // maps_move_count() when it was last looked at
ULONGLONG g_notice_shown_ms = 0, g_notice_last_tick = 0;
Overlay g_wall;         // the wall beyond the menu picture's sides (vid\465wide.bmp)
constexpr int WALL_STEPS = 16;
Overlay g_dim_wall[WALL_STEPS - 1];   // the same, 1/16 ... 15/16 as bright, while a fade runs

void release_dim_walls() {
    for (Overlay& o : g_dim_wall) o.release();
}

// How much of its light the game's picture keeps under the screen effects running now, 0 ... 256: the
// darkening of EFF_FADE (3; to black over 4/9 of its time, black, back over the last 4/9), EFF_FADE_IN (9; to
// black over 4/5) and EFF_FADE_OUT (10; from black), each Graphics_DarkenRect by the value Graphics_DrawEffects
// computes, and EFF_ALPHAAPPEAR (5), the snapshot of the screen before (the loading's black) over the picture,
// going from whole to nothing over its time.
int fade_light() {
    auto* g = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (!g) return 256;
    const uint32_t now = *reinterpret_cast<uint32_t*>(G_REAL_TIME);
    const auto* start = reinterpret_cast<const uint32_t*>(g + EFFECT_START);
    const auto* length = reinterpret_cast<const uint32_t*>(g + EFFECT_DURATION);
    auto running = [&](int e, uint32_t& t, uint32_t& d) {
        if (!start[e]) return false;
        t = now - start[e];
        d = length[e];
        return d > 0 && t < d;
    };
    double keep = 1.0;
    uint32_t t = 0, d = 0;
    auto darken = [&](uint64_t v) { keep *= 1.0 - (v > 255 ? 255 : static_cast<double>(v)) / 255.0; };
    if (running(EFF_FADE, t, d))
        darken(t < d * 4 / 9 ? t * 0x900ull / (d * 4ull) : t > d * 5 / 9 ? (d - t) * 0x900ull / (d * 4ull) : 255);
    if (running(EFF_FADE_IN, t, d)) darken(t < d * 4 / 5 ? t * 0x500ull / (d * 4ull) : 255);
    if (running(EFF_FADE_OUT, t, d)) darken((d - t) * 0x100ull / d);
    if (running(EFF_ALPHAAPPEAR, t, d)) keep *= static_cast<double>(t) / d;
    return static_cast<int>(keep * 256 + 0.5);
}

void load_once() {
    static bool done = false;
    if (done) return;
    done = true;
    // vid\465wide.bmp (patch_data.make_menu_background): the wall left of the background's picture, then the
    // wall right of it, each WALL_WING px wide at the picture's own scale
    g_wall.picture = bmp_picture(patch::game_folder() + "vid\\465wide.bmp");
    if (g_wall.picture.w != 2 * WALL_WING || g_wall.picture.h != MENU_HEIGHT) g_wall.picture = {};
    g_version.picture = text_picture(openlocoland_title(),
                                     patch::game_folder() + "fonts\\font8x13.bmp", 50);
    for (int k = 0; k < 3; ++k) {
        char name[64];
        wsprintfA(name, "vid\\464preview%d.bmp", k + 1);
        g_preview[k].picture = bmp_picture(patch::game_folder() + name);
    }
    // vidarpreview.bmp (patch_data.make_bar_preview): the bar at the normal size on a screen 3840 px wide; for
    // the size s its middle 3840 / s px, which the Overlay makes s times bigger
    const Picture bar = bmp_picture(patch::game_folder() + "vid\\barpreview.bmp");
    for (int k = 0; k < 3 && bar.w > 0; ++k) {
        Picture& p = g_bar[k].picture;
        p.key = bar.key;
        p.w = (bar.w + k) / (k + 1);
        p.h = bar.h;
        const int from = (bar.w - p.w) / 2;
        p.pixels.resize(static_cast<size_t>(p.w) * p.h);
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w; ++x) p.pixels[static_cast<size_t>(y) * p.w + x] = bar.pixels[static_cast<size_t>(y) * bar.w + from + x];
    }
}

}  // namespace

// screen_scaling.cpp, after the bars around the stretched menu are cleared: while the metal wall (VID 465)
// is the background, the bars left and right of it get the wall going on (patch_data.make_menu_background),
// stretched as the picture is - at most WALL_WING px of the picture's scale each side (21:9 is covered), black
// beyond. The in-mission menu (VID 466) is its machine on black and keeps its black bars.
//
// The game's screen effects darken its own picture only (Graphics_DrawEffects, on the 4:3 frame before it is
// stretched), so the wall beside it follows them here - the menu comes up out of black (Effect(eff_alphaappear)
// in menu.lgc, after the black of the loading) and goes to black (eff_fade before the editor or a mission) with
// the wall beside it, not before or after it: fade_light, and the wall drawn from one of WALL_STEPS darker
// copies (made as the fade reaches them, given up when it ends).
void draw_menu_wall(IDirectDrawSurface7* target, const RECT& window, const RECT& picture) {
    if (!target || vid_count(VID_MENU_BACKGROUND) <= 0) return release_dim_walls();
    load_once();
    const int th = picture.bottom - picture.top;
    if (g_wall.picture.pixels.empty() || th <= 0) return;
    const int light = fade_light();
    const int step = (light * WALL_STEPS + 128) / 256;   // 0 black ... WALL_STEPS the wall itself
    static const bool testing = GetEnvironmentVariableA("LOCOFIX_TEST", nullptr, 0) > 0;
    static int logged = -1;
    if (testing && step != logged) {   // for the test rig: the wall follows the game's fade
        patch::log("menu wall: %d/%d light at %u ms", step, WALL_STEPS, *reinterpret_cast<uint32_t*>(G_REAL_TIME));
        logged = step;
    }
    if (step >= WALL_STEPS) release_dim_walls();
    if (step <= 0) return;
    Overlay& wall = step >= WALL_STEPS ? g_wall : g_dim_wall[step - 1];
    if (&wall != &g_wall && !wall.source) {
        wall.source = &g_wall.picture;
        wall.dim = step * 256 / WALL_STEPS;
    }
    const int left = picture.left - window.left, right = window.right - picture.right;
    for (int side = 0; side < 2; ++side) {
        int bar = side ? right : left;
        if (bar <= 0) continue;
        int from = (bar * MENU_HEIGHT + th - 1) / th;   // its width in the picture's pixels
        if (from > WALL_WING) {
            from = WALL_WING;
            bar = WALL_WING * th / MENU_HEIGHT;
        }
        const RECT to = side ? RECT{picture.right, picture.top, picture.right + bar, picture.bottom}
                             : RECT{picture.left - bar, picture.top, picture.left, picture.bottom};
        const RECT part = side ? RECT{WALL_WING, 0, WALL_WING + from, MENU_HEIGHT}
                               : RECT{WALL_WING - from, 0, WALL_WING, MENU_HEIGHT};
        wall.stretch(target, to, part);
    }
}

namespace {

// The notice's line, right-aligned to `right`, its bottom at `bottom` (above the version), while it is due.
void draw_notice(IDirectDrawSurface7* target, int left, int right, int bottom, int size) {
    if (g_notice_state == 2 && g_notice_moves == maps_move_count()) return;
    if (g_notice_state == 2) g_notice_state = 0;   // a map moved since (one put into maps\\ while the game runs)
    const ULONGLONG tick = GetTickCount64();
    if (g_notice_state == 0) {
        g_notice_moves = maps_move_count();
        const std::string text = maps_moved_notice();
        if (text.empty()) {
            g_notice_state = 2;
            return;
        }
        size_t from = 0;
        for (Overlay& line : g_notice) {   // a line each, up to '\n'
            const size_t nl = from == std::string::npos ? from : text.find('\n', from);
            line.picture = from == std::string::npos ? Picture()
                                                     : text_picture(text.substr(from, nl == std::string::npos ? nl : nl - from),
                                                                    pack_file("fonts\\font8x13.bmp"), 100);
            line.dim = 256;
            from = nl == std::string::npos ? nl : nl + 1;
        }
        g_notice_state = 1;
        g_notice_shown_ms = 0;
        g_notice_last_tick = tick;
        std::string said = text;   // the lines on one line of the log
        std::replace(said.begin(), said.end(), '\n', '|');
        patch::log("menu corner: the notice \"%s\" shown", said.c_str());
    }
    // only the main menu's own time counts: a frame long after the last one (a mission, the editor between) adds none
    const ULONGLONG step = tick - g_notice_last_tick;
    g_notice_last_tick = tick;
    if (step < 500) g_notice_shown_ms += step;
    if (g_notice_shown_ms >= NOTICE_MS + NOTICE_FADE_MS) {
        g_notice_state = 2;
        for (Overlay& line : g_notice) line.release();
        maps_moved_notice_shown();
        patch::log("menu corner: the notice ended");
        return;
    }
    const int k = g_notice_shown_ms <= NOTICE_MS ? NOTICE_STEPS
                : NOTICE_STEPS - 1 - static_cast<int>((g_notice_shown_ms - NOTICE_MS) * (NOTICE_STEPS - 1) / NOTICE_FADE_MS);
    const int dim = 256 * (k < 1 ? 1 : k) / NOTICE_STEPS;
    if (dim != g_notice[0].dim) {
        for (Overlay& line : g_notice) {
            line.dim = dim;
            line.release();   // filled again at that brightness
        }
    }
    // from the last line up: the last right above the version
    for (int i = NOTICE_LINES - 1; i >= 0; --i) {
        Overlay& line = g_notice[i];
        if (line.picture.pixels.empty()) continue;
        const int w = line.picture.w * size, h = line.picture.h * size;
        line.draw(target, max(left, right - w), bottom - h, size);
        bottom -= h;
    }
}

}  // namespace

// screen_scaling.cpp, before the frame is presented: `target` holds the final picture of the
// window `window`, the menu's 1024x768 picture (stretched or not) at `picture`.
void draw_menu_version(IDirectDrawSurface7* target, const RECT& window, const RECT& picture) {
    if (!target) return;
    const bool page = settings_page_open();
    if (!page && !main_menu_on_screen()) return;
    load_once();
    // whole steps of the menu's stretch, so the letters stay sharp
    int size = (picture.bottom - picture.top) / MENU_HEIGHT;
    if (size < 1) size = 1;
    const int margin = MARGIN * size;
    if (page) {
        // the bar as it will stand across the window's bottom, at the interface's size the game would use there
        const int window_w = window.right - window.left;
        const int s = interface_scale_for_window();
        Overlay& bar = g_bar[(s >= 1 && s <= 3 ? s : 1) - 1];
        if (!bar.picture.pixels.empty()) {
            const int full = bar.picture.w * s, shown = full < window_w ? full : window_w;
            bar.draw_part(target, window.left + (window_w - shown) / 2, window.bottom - bar.picture.h * s, s,
                          (full - shown) / 2, shown);
        }
        // and on it, in the corner, the minimap's frame at its own size
        const int k = minimap_size_for_screen(window_w);
        Overlay& frame = g_preview[(k >= 1 && k <= 3 ? k : 1) - 1];
        if (frame.picture.pixels.empty()) return;
        frame.draw(target, window.right - frame.picture.w, window.bottom - frame.picture.h, 1);
        return;
    }
    const int w = g_version.picture.w * size, h = g_version.picture.h * size;
    const bool right_bar = window.right - picture.right >= w + 2 * margin;
    const bool bottom_bar = window.bottom - picture.bottom >= h + 2 * margin;
    // never left of the window: the text reads from its start (the release) on any width
    const int left = window.left + margin;
    const int right = right_bar || bottom_bar ? static_cast<int>(window.right) : static_cast<int>(picture.right);
    const int bottom = right_bar || bottom_bar ? static_cast<int>(window.bottom) : static_cast<int>(picture.bottom);
    g_version.draw(target, max(left, right - margin - w), bottom - margin - h, size);
    draw_notice(target, left, right - margin, bottom - margin - h - margin / 2, size);
}
