// The goals' block: up to eight lines a map's script gives, drawn at the top right of the picture under the speed and
// money plates, right-aligned, in the game's own font of the objectives (VID 14, fonts\font-Objectives.bmp, the
// messages' font) - white an open goal, its -green copy one met, its -red copy one failed; no box under them.
//
// Two script functions (docs/dev/engine.md "LocoFix's own script functions"), both pushing nothing, like the
// engine's MessageText - so a game without them (an older LocoFix, or none) logs "Unknown extern Function 95 / 129",
// leaves the script's stack as it is and plays the map on, without the block:
//   SetGoalsShown(int mode) 95 - 2 the block is drawn, anything else not (1 is the map's "at the start only": its
//                                  script prints the goals as messages itself);
//   SetGoal(int slot, int state, string text) 129 - slot 0-3 the goals to win, 4-7 the ways to lose (drawn in the
//                                  order of the slots, the empty ones left out); state 0 hidden, 1 open, 2 met,
//                                  3 failed; an empty text hides the slot too.
// A new level (a restart too) starts with no lines and mode 0 (frame_limit.cpp's Level_Load wrapper).
//
// Only a view: the script decides every state on the simulation's time, the same on both machines of a network
// match; this keeps the last values and draws them, nothing goes back into the game (docs/dev/determinism-rules.md).
// Drawn with the controls card, the chat and the FPS counter on the picture just before it is presented
// (frame_limit.cpp), so in both drawing layers, in a game, a network match and the editor's Run the level; under
// the card, which is drawn over it. Its size follows the player's interface size and the window's zoom: the font's
// pixels times both, nearest pixel.
#include "patch.h"
#include "editor_text.h"
#include "script_value.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

bool controls_card_in_level();   // controls_card.cpp: a level is being played (not the menus, the editor, the outro)
bool editor_level_running();     // editor.cpp: the editor's Run the level (the editor's mode stays on through it)
bool menu_open();                // mp.cpp: the Esc menu
bool menu_background_shown();    // screen_scaling.cpp: a menu's picture on the screen (VID 465 / 466: the end of a mission)
int interface_scale();           // interface_scale.cpp
std::string language_code();     // language.cpp
unsigned language_codepage();    // language.cpp: the pack's code page

namespace {

constexpr int EXTERN_GOALS_SHOWN = 95, EXTERN_GOAL = 129;   // numbers the engine does not implement
constexpr size_t WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
constexpr int SLOTS = 8, MODE_ALWAYS = 2;
constexpr int TOP = 26, RIGHT = 8;   // px (times the size) from the picture's top - below the plates - and right edge
const char* const FONT_FILES[4] = {nullptr, "fonts\\font-objectives.bmp", "fonts\\font-objectives-green.bmp",
                                   "fonts\\font-objectives-red.bmp"};

struct Goal {
    int state = 0;
    std::string text;   // in capitals, the pack's code page
};

SRWLOCK g_lock = SRWLOCK_INIT;   // the script (the simulation) writes, the presenting thread reads
Goal g_goals[SLOTS];
int g_mode = 0;
unsigned g_version = 0;   // one more at every change: the block's picture is made again

// A font of 16 x 16 cells, each a letter and a grid line on its right and bottom (the engine's letter is the cell
// less that line, and a text steps by it); black is its paper, left out.
struct Font {
    bool tried = false;
    int w = 0, h = 0, cell_w = 0, cell_h = 0;
    std::vector<uint32_t> pixels;   // 0x00RRGGBB, top row first
};
Font g_fonts[4];

bool exists(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// The chosen pack's copy (lang\<code>\fonts\..., its letters with marks), else the game folder's - as the game reads it.
std::string font_path(const char* rel) {
    const std::string pack = patch::game_folder() + "lang\\" + language_code() + "\\" + rel;
    return exists(pack) ? pack : patch::game_folder() + rel;
}

const Font& font(int state) {
    Font& f = g_fonts[state];
    if (f.tried) return f;
    f.tried = true;
    const std::string path = font_path(FONT_FILES[state]);
    HBITMAP bitmap = static_cast<HBITMAP>(LoadImageA(nullptr, path.c_str(), IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    if (!bitmap) {
        patch::log("goals: no font %s", path.c_str());
        return f;
    }
    BITMAP info = {};
    GetObject(bitmap, sizeof info, &info);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = info.bmWidth;
    bi.bmiHeader.biHeight = -info.bmHeight;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    std::vector<uint32_t> px(static_cast<size_t>(info.bmWidth) * info.bmHeight);
    HDC dc = GetDC(nullptr);
    const int rows = GetDIBits(dc, bitmap, 0, info.bmHeight, px.data(), &bi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(bitmap);
    if (rows != info.bmHeight || info.bmWidth < 32 || info.bmHeight < 32 || info.bmWidth % 16 || info.bmHeight % 16) {
        patch::log("goals: font %s not a 16 x 16 grid", path.c_str());
        return f;
    }
    for (uint32_t& p : px) p &= 0xffffff;
    f.w = info.bmWidth;
    f.h = info.bmHeight;
    f.cell_w = f.w / 16;
    f.cell_h = f.h / 16;
    f.pixels = std::move(px);
    return f;
}

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

std::string pop_text(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return "";
    const sv::Value& top = values[--count];
    if (top.flags & 1) return top.text ? top.text : "";
    return std::to_string(top.value);
}

// A letter the font has no picture for is drawn as the one it is written for: the Russian Ё (CP1251 A8) as Е (C5) -
// the objectives' font of the Russian pack has no Ё, as the game's own texts do not use it.
bool cell_empty(const Font& f, unsigned char code) {
    const int cx = (code % 16) * f.cell_w, cy = (code / 16) * f.cell_h;
    for (int y = 0; y < f.cell_h - 1; ++y)
        for (int x = 0; x < f.cell_w - 1; ++x)
            if (f.pixels[static_cast<size_t>(cy + y) * f.w + cx + x]) return false;
    return true;
}

unsigned char drawn_code(const Font& f, unsigned char code) {
    if (code == 0xa8 && language_codepage() == 1251 && cell_empty(f, code)) return 0xc5;
    return code;
}

struct Line {
    int state;
    std::string text;
};

}  // namespace

// restart.cpp's hook of Script_CallExtern: SetGoalsShown 95 and SetGoal 129; both push nothing.
bool goals_extern(uint8_t* world, int function) {
    if (function == EXTERN_GOALS_SHOWN) {
        const int mode = pop_int(world);
        AcquireSRWLockExclusive(&g_lock);
        const bool changed = mode != g_mode;
        g_mode = mode;
        if (changed) ++g_version;
        ReleaseSRWLockExclusive(&g_lock);
        if (changed) patch::log("goals: SetGoalsShown(%d) - the block %s", mode, mode == MODE_ALWAYS ? "drawn" : "not drawn");
        return true;
    }
    if (function != EXTERN_GOAL) return false;
    const std::string text = pop_text(world);   // the arguments: the last on top
    const int state = pop_int(world), slot = pop_int(world);
    if (slot < 0 || slot >= SLOTS || state < 0 || state > 3) {
        patch::log("goals: SetGoal(%d, %d, ...) left out: slot 0-7, state 0-3", slot, state);
        return true;
    }
    const std::string upper = ui_upper(text);   // the font has capitals only
    AcquireSRWLockExclusive(&g_lock);
    Goal& g = g_goals[slot];
    const bool changed = g.state != state || g.text != upper;
    g.state = state;
    g.text = upper;
    if (changed) ++g_version;
    ReleaseSRWLockExclusive(&g_lock);
    if (changed) patch::log("goals: slot %d state %d \"%s\"", slot, state, upper.c_str());
    return true;
}

// frame_limit.cpp's Level_Load wrapper: every level, and a restart of one, starts with none.
void goals_level_loading() {
    AcquireSRWLockExclusive(&g_lock);
    for (Goal& g : g_goals) g = Goal{};
    g_mode = 0;
    ++g_version;
    ReleaseSRWLockExclusive(&g_lock);
}

bool goals_visible() {
    AcquireSRWLockShared(&g_lock);
    bool any = g_mode == MODE_ALWAYS;
    if (any) {
        any = false;
        for (const Goal& g : g_goals) any = any || (g.state && !g.text.empty());
    }
    ReleaseSRWLockShared(&g_lock);
    // not over the screens of a mission's end (VICTORY, a defeat: menuend.lgc, MENU_STATE_END - not MENU_STATE) nor
    // over any other menu: only the drawing, the goals stay as they are
    return any && (controls_card_in_level() || editor_level_running()) && !menu_open() && !menu_background_shown();
}

namespace {

// The block's picture at the font's own size (black left out), made again only when a line or the width changes.
struct Block {
    bool made = false;
    unsigned version = 0;
    int max_letters = 0, w = 0, h = 0;
    HBITMAP bitmap = nullptr;
};
Block g_block;

void make_block(int max_letters, unsigned version, const std::vector<Line>& source) {
    if (g_block.bitmap) DeleteObject(g_block.bitmap);
    g_block = Block{};
    g_block.made = true;
    g_block.version = version;
    g_block.max_letters = max_letters;
    std::vector<Line> lines = source;
    if (lines.empty()) return;
    const Font& base = font(1);
    if (base.pixels.empty()) return;
    const int letter_w = base.cell_w - 1, letter_h = base.cell_h - 1, step = base.cell_h;
    int width = 0;
    for (Line& l : lines) {   // at most half the picture's width: a longer line is cut, ".." at its end
        if (max_letters > 2 && static_cast<int>(l.text.size()) > max_letters) l.text = l.text.substr(0, max_letters - 2) + "..";
        if (static_cast<int>(l.text.size()) * letter_w > width) width = static_cast<int>(l.text.size()) * letter_w;
    }
    const int height = static_cast<int>(lines.size()) * step;
    if (width <= 0) return;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = width;
    bi.bmiHeader.biHeight = -height;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) {
        if (bitmap) DeleteObject(bitmap);
        return;
    }
    auto* out = static_cast<uint32_t*>(bits);
    std::fill(out, out + static_cast<size_t>(width) * height, 0u);
    for (size_t i = 0; i < lines.size(); ++i) {
        const Font& f = font(lines[i].state).pixels.empty() ? base : font(lines[i].state);
        if (f.cell_w != base.cell_w || f.cell_h != base.cell_h) continue;
        const std::string& t = lines[i].text;
        const int x0 = width - static_cast<int>(t.size()) * letter_w, y0 = static_cast<int>(i) * step;
        for (size_t c = 0; c < t.size(); ++c) {
            const unsigned char code = drawn_code(f, static_cast<unsigned char>(t[c]));
            const int cx = (code % 16) * f.cell_w, cy = (code / 16) * f.cell_h;
            for (int y = 0; y < letter_h; ++y)
                for (int x = 0; x < letter_w; ++x) {
                    const uint32_t v = f.pixels[static_cast<size_t>(cy + y) * f.w + cx + x];
                    if (v) out[static_cast<size_t>(y0 + y) * width + x0 + static_cast<int>(c) * letter_w + x] = v;
                }
        }
    }
    GdiFlush();
    g_block.bitmap = bitmap;
    g_block.w = width;
    g_block.h = height;
}

}  // namespace

// frame_limit.cpp, on the picture just before it is presented; `scale` the window's zoom of the picture.
void goals_draw(HDC dc, const RECT& picture, double scale) {
    const double s = scale * (interface_scale() > 1 ? interface_scale() : 1);
    const Font& base = font(1);
    if (base.pixels.empty()) return;
    const int max_letters = static_cast<int>((picture.right - picture.left) / 2 / ((base.cell_w - 1) * s));
    AcquireSRWLockShared(&g_lock);
    const unsigned version = g_version;
    const bool again = !g_block.made || g_block.version != version || g_block.max_letters != max_letters;
    std::vector<Line> lines;
    if (again)
        for (const Goal& g : g_goals)
            if (g.state && !g.text.empty()) lines.push_back({g.state, g.text});
    ReleaseSRWLockShared(&g_lock);
    if (again) make_block(max_letters, version, lines);
    if (!g_block.bitmap) return;
    using Transparent_t = BOOL(WINAPI*)(HDC, int, int, int, int, HDC, int, int, int, int, UINT);
    static const auto transparent =
        reinterpret_cast<Transparent_t>(GetProcAddress(GetModuleHandleA("gdi32.dll"), "GdiTransparentBlt"));
    if (!transparent) return;
    HDC mem = CreateCompatibleDC(dc);
    if (!mem) return;
    const HGDIOBJ old = SelectObject(mem, g_block.bitmap);
    const int w = static_cast<int>(g_block.w * s + 0.5), h = static_cast<int>(g_block.h * s + 0.5);
    const int x = picture.right - static_cast<int>(RIGHT * s + 0.5) - w, y = picture.top + static_cast<int>(TOP * s + 0.5);
    const int mode = SetStretchBltMode(dc, COLORONCOLOR);   // the nearest pixel: the font's letters stay sharp
    transparent(dc, x, y, w, h, mem, 0, 0, g_block.w, g_block.h, RGB(0, 0, 0));
    SetStretchBltMode(dc, mode);
    SelectObject(mem, old);
    DeleteDC(mem);
}
