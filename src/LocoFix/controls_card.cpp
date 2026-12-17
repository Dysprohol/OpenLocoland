// The controls card: a small table of the keys on a dark see-through box at the top centre of the picture.
//
// A network match shows it at its start for 12 s; F1 (without Shift, Ctrl or Alt) shows it for 8 s anywhere in a
// level, and F1 again while it is shown hides it at once - except while a factory's build list is open, where F1
// builds its first car as ever (Player_HandleInput reads F1-F12 only then). A game of one player shows it only on
// F1. Not in the editor, the menus, the intro, nor while the Esc menu is open; F1 while the chat is being written
// is left to the chat's line (mp.cpp's chat takes the keys first).
//
// F1, not a letter: with the launcher's Cheats on the scripts read letters as developer keys (dokeys.lgc: h, x, W,
// B, A, K, D, M, #) and the cheats' build mode reads every lowercase letter as a vehicle, 1-9 and Page Up / Down
// too. Each of F1-F12 builds a car of the factory's list (VIDs 5 10 20 25 80 85 45 30 35 82 97 90), and each of
// them is in a player's factory in the campaign, so none is free all the time; outside a factory's list the
// engine, the scripts (the authors' F1 help in menutact.lgc is commented out), the cheats and the rest of LocoFix
// (the editor's F1 Help is the editor's only) read F1 nowhere.
//
// Only a view: it reads the wall clock and the keyboard, never the simulation's state, and changes nothing of it
// (docs/dev/determinism-rules.md). It is drawn with the FPS counter and the chat, on the picture just before it is
// presented (frame_limit.cpp), so in both drawing layers; its size follows the player's interface size and the
// window's zoom, and a pack's long words make the box wider, down to a smaller font when it would not fit.
//
// The texts are the language pack's ([Editor] ControlsCard*, in the words of the game's own help pages), drawn in
// Tahoma as the chat is, the pack's code page turned into Unicode.
#include "patch.h"
#include "editor_text.h"

#include <cstdint>
#include <cstring>
#include <string>

bool editor_mode_on();           // editor.cpp
bool menu_open();                // mp.cpp: the Esc menu (MENU_STATE)
bool mp_on();                    // mp.cpp: a network match
bool mp_net();                   // mp.cpp: ... with another machine (the chat)
bool mp_chat_typing();           // mp.cpp: the chat's line is being written
int interface_scale();           // interface_scale.cpp
unsigned language_codepage();    // language.cpp
bool factory_list_open();        // depot_rows.cpp: F1-F12 build (Player_HandleInput)

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t WORLD_LEVEL_FILE = 0x014;   // the World's level file (a char*), as editor.cpp reads it
constexpr DWORD START_MS = 12000, KEY_MS = 8000;

const char* level_file() {
    const uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    return w ? *reinterpret_cast<const char* const*>(w + WORLD_LEVEL_FILE) : "";
}
DWORD g_until = 0;       // GetTickCount when it goes; 0 not shown
DWORD g_since = 0;       // ... when it was shown (the log says how long it stayed)
bool g_was_shown = false;

bool ends_with_ci(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && lstrcmpiA(s.c_str() + s.size() - n, tail) == 0;
}

// A level being played: not the menu's map, the intro's logo, the outro, nor the editor.
bool in_level() {
    if (editor_mode_on()) return false;
    const char* file = level_file();
    if (!file || !*file) return false;
    const std::string map = file;
    if (ends_with_ci(map, "menu.map") || ends_with_ci(map, "logo.map")) return false;
    char lower[MAX_PATH] = {};
    lstrcpynA(lower, file, MAX_PATH);
    CharLowerA(lower);
    return std::strstr(lower, "\\outro\\") == nullptr;
}

bool shown_now() {
    if (!g_until) return false;
    if (static_cast<LONG>(GetTickCount() - g_until) >= 0 || !in_level()) {
        g_until = 0;
        if (g_was_shown) patch::log("controls card: gone after its time (%.1f s shown)", (GetTickCount() - g_since) / 1000.0);
        g_was_shown = false;
        return false;
    }
    return true;
}

void show(DWORD ms, const char* why) {
    g_since = GetTickCount();
    g_until = g_since + ms;
    if (!g_until) g_until = 1;
    g_was_shown = true;
    patch::log("controls card: shown %s (%u s)", why, ms / 1000);
}

std::wstring wide(const char* text) {
    const unsigned cp = language_codepage();
    const int n = MultiByteToWideChar(cp ? cp : CP_ACP, 0, text, -1, nullptr, 0);
    if (n <= 1) return L"";
    std::wstring out(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(cp ? cp : CP_ACP, 0, text, -1, &out[0], n);
    return out;
}

struct Row {
    const char* key;
    const char* english;   // "<keys>\t<what they do>"
};
const Row ROWS[] = {
    {"ControlsCard1", "LMB\tselect"},
    {"ControlsCard2", "RMB\tmove / attack / couple"},
    {"ControlsCard3", "SHIFT+RMB\tram, fire at a place"},
    {"ControlsCard4", "CTRL+RMB\tpatrol"},
    {"ControlsCard5", "1-9\tselect an engine"},
    {"ControlsCard6", "CTRL+1-9\tgive it a number"},
    {"ControlsCard7", "SPACE\tstop the train"},
    {"ControlsCard8", "R\tto the repair point"},
    {"ControlsCard9", "M\trepair car: lay a mine"},
    {"ControlsCard10", "0 / HOME\tyour factory"},
    {"ControlsCard11", "F1-F12, [ ]\tfactory: build a car"},
    {"ControlsCard12", "C\tcentre on it"},
    {nullptr, nullptr},   // TAB: the chat in a match, the info panel in a game of one player
    {"ControlsCard14", "F1\tthis card (no factory open)"},
    {"ControlsCardPause", "P\tpause (both players agree)"},   // in a network match only: the last row
};
constexpr int COUNT = sizeof ROWS / sizeof ROWS[0];

HFONT font(int height) {
    return CreateFontW(-height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Tahoma");
}

void text(HDC dc, int x, int y, const std::wstring& s, COLORREF colour, int shadow) {
    SetTextColor(dc, RGB(0, 0, 0));
    TextOutW(dc, x + shadow, y + shadow, s.c_str(), static_cast<int>(s.size()));
    SetTextColor(dc, colour);
    TextOutW(dc, x, y, s.c_str(), static_cast<int>(s.size()));
}

// The box: black at 150 of 255 over the picture (GdiAlphaBlend of a pixel); without it, nothing under the text.
void dark_box(HDC dc, int x, int y, int w, int h) {
    using Blend_t = BOOL(WINAPI*)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
    static const auto blend = reinterpret_cast<Blend_t>(GetProcAddress(GetModuleHandleA("gdi32.dll"), "GdiAlphaBlend"));
    if (!blend) return;
    HDC mem = CreateCompatibleDC(dc);
    if (!mem) return;
    HBITMAP pixel = CreateCompatibleBitmap(dc, 1, 1);
    const HGDIOBJ old = SelectObject(mem, pixel);
    PatBlt(mem, 0, 0, 1, 1, BLACKNESS);
    blend(dc, x, y, w, h, mem, 0, 0, 1, 1, BLENDFUNCTION{AC_SRC_OVER, 0, 150, 0});
    SelectObject(mem, old);
    DeleteObject(pixel);
    DeleteDC(mem);
}

}  // namespace

// mp.cpp: the same box under the chat's lines
void ui_dark_box(HDC dc, int x, int y, int w, int h) { dark_box(dc, x, y, w, h); }

// The match begins (mp.cpp, once the other machine is connected): the card for 12 s.
void controls_card_match_start() { show(START_MS, "at the match's start"); }

// The game window's WM_KEYDOWN (screen_scaling.cpp's window procedure). The game gets every key as ever, F1 too:
// with a factory's build list open it builds, and then the card leaves it alone.
void controls_card_key(WPARAM w, LPARAM l) {
    if (w != VK_F1 || (l & 0x40000000)) return;   // a held key's repeats left out
    if (GetKeyState(VK_SHIFT) < 0 || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0) return;
    if (mp_chat_typing() || !in_level() || menu_open() || factory_list_open()) return;
    if (shown_now()) {
        g_until = 0;
        g_was_shown = false;
        patch::log("controls card: hidden by F1 (%.1f s shown)", (GetTickCount() - g_since) / 1000.0);
    } else {
        show(KEY_MS, "by F1");
    }
}

// goals_block.cpp: the goals' block is drawn in the same levels as the card
bool controls_card_in_level() { return in_level(); }

bool controls_card_visible() { return shown_now() && !menu_open(); }

// frame_limit.cpp, on the picture just before it is presented; `scale` the window's zoom of the picture.
void controls_card_draw(HDC dc, const RECT& picture, double scale) {
    const double ui = interface_scale() > 1 ? interface_scale() : 1;
    double s = scale * ui;
    std::wstring keys[COUNT], what[COUNT];
    const bool chat = mp_on() && mp_net();
    const int n = chat ? COUNT : COUNT - 1;   // the pause's row (mp.cpp, P) only in a network match
    for (int i = 0; i < n; ++i) {
        const std::wstring row = ROWS[i].key ? wide(ui_text(ROWS[i].key, ROWS[i].english))
                                 : chat      ? wide(ui_text("ControlsCardChat", "TAB\tchat"))
                                             : wide(ui_text("ControlsCardInfo", "TAB\tinfo panel on / off"));
        const size_t tab = row.find(L'\t');
        keys[i] = tab == std::wstring::npos ? row : row.substr(0, tab);
        what[i] = tab == std::wstring::npos ? L"" : row.substr(tab + 1);
    }
    const std::wstring title = wide(ui_text("ControlsCardTitle", "CONTROLS"));
    const int half = (n + 1) / 2;
    const int picture_w = picture.right - picture.left;
    for (int attempt = 0; attempt < 4; ++attempt) {   // a pack's long words: a smaller font until it fits
        const int row_h = static_cast<int>(17 * s + 0.5), pad = static_cast<int>(14 * s + 0.5), gap = static_cast<int>(12 * s + 0.5);
        HFONT row_font = font(static_cast<int>(13 * s + 0.5)), title_font = font(static_cast<int>(14 * s + 0.5));
        const HGDIOBJ old = SelectObject(dc, row_font);
        int key_w[2] = {0, 0}, what_w[2] = {0, 0};
        for (int i = 0; i < n; ++i) {
            SIZE k = {}, t = {};
            GetTextExtentPoint32W(dc, keys[i].c_str(), static_cast<int>(keys[i].size()), &k);
            GetTextExtentPoint32W(dc, what[i].c_str(), static_cast<int>(what[i].size()), &t);
            const int c = i / half;
            if (k.cx > key_w[c]) key_w[c] = k.cx;
            if (t.cx > what_w[c]) what_w[c] = t.cx;
        }
        const int col_w[2] = {key_w[0] + gap + what_w[0], key_w[1] + gap + what_w[1]};
        const int w = pad + col_w[0] + 2 * pad + col_w[1] + pad;
        if (w > picture_w - 2 * gap && attempt < 3) {
            SelectObject(dc, old);
            DeleteObject(row_font);
            DeleteObject(title_font);
            s *= static_cast<double>(picture_w - 2 * gap) / w;
            continue;
        }
        const int h = static_cast<int>(26 * s + 0.5) + row_h * half + static_cast<int>(10 * s + 0.5);
        const int x0 = picture.left + (picture_w - w) / 2, y0 = picture.top + static_cast<int>(30 * s + 0.5);
        const int shadow = s >= 2 ? 2 : 1;
        dark_box(dc, x0, y0, w, h);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, title_font);
        SIZE ts = {};
        GetTextExtentPoint32W(dc, title.c_str(), static_cast<int>(title.size()), &ts);
        text(dc, x0 + (w - ts.cx) / 2, y0 + static_cast<int>(6 * s + 0.5), title, RGB(255, 255, 255), shadow);
        SelectObject(dc, row_font);
        for (int i = 0; i < n; ++i) {
            const int c = i / half, r = i % half;
            const int x = x0 + pad + c * (col_w[0] + 2 * pad), y = y0 + static_cast<int>(26 * s + 0.5) + r * row_h;
            text(dc, x, y, keys[i], RGB(255, 210, 90), shadow);
            text(dc, x + key_w[c] + gap, y, what[i], RGB(128, 208, 255), shadow);
        }
        SelectObject(dc, old);
        DeleteObject(row_font);
        DeleteObject(title_font);
        return;
    }
}
