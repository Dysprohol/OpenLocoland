// Player options of the launcher: "Cheats" (the developer keys) and "All missions" (every
// mission of the campaign's strategic map playable). Both are off by default; the launcher gets
// a row of two boxes under the frame limit (launcher_layout.cpp moves the rows into place), OK
// saves them in the registry next to the game's settings (Cheats, UnlockMissions; DWORD 0/1) and
// the installer writes their first values.
//
// The scripts read the options at compile time, which is every level load: two files of ours
// in maps\script hold the "off" state - cheats.lgc defines nothing (the original game, whose
// dokeys.lgc tests #ifdef KEYS_ENABLE) and unlock.lgc sets option_unlock_all to 0 - and next to them
// cheats_on.lgc (#define KEYS_ENABLE 1) and unlock_on.lgc (option_unlock_all 1). constants.lgc includes
// cheats.lgc and menu.lgc unlock.lgc (game/ and lang/<code>/ patches); when an option is on, the
// game's CreateFileA of the "off" file opens the "on" one instead. Nothing the player saved is
// touched: the menu shows the later missions playable while the stored progress (l<player> under
// Players) stays what it was, and menuend.lgc advances it only for the next mission in line.
//
// The launcher's caption is the OpenLocoland version (version_text.h: LOCOFIX_VERSION, set by tools/release.py,
// "dev" for a build of build.py; the release first) in place of the exe's "Locoland v 1.02".
//
// Graphics, a second row: the drawing layer (draw_gateway.cpp) - LocoFixDraw, OpenLocoland's own and the default,
// then every layer the player put into draw\<name>\ by its name (an update of an install up to v0.2.14 put its
// dgVoodoo2 there). Picking another than LocoFixDraw says once that it is somebody else's program, which runs with the
// game's rights, and that only LocoFixDraw is supported; the "?" beside the list opens "Other drawing layers" of the
// guide. The list's last line, "...Try dgVoodoo2...", is no layer: it opens the window that puts the dgVoodoo2 the player
// downloaded into draw\dgVoodoo\ (draw_voodoo.cpp), then lists and picks it. The choice is DrawLayer next to the
// options, taken at OK, before the game makes its DirectDraw. dgVoodoo2's own
// settings are its dgVoodoo.conf in its folder: the launcher no longer writes it (the old choice of DirectX 11 / 12,
// GraphicsApi 1 / 2, is carried into draw\dgVoodoo\dgVoodoo.conf once, draw_gateway.cpp). LocoFix.log says which layer
// drew ("drawing layer: ...") and, at the first level load, which Direct3D.
#include "patch.h"
#include "version_text.h"

#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

void add_launcher_label(int id, const char* key);   // language.cpp
std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp
void add_launcher_relabel(void (*relabel)(HWND dialog));                // language.cpp
std::string wholes_file(const char* path);   // wholes.cpp: a whole's kind switched on for the level (wholes_<kind>_on.lgc)
std::string mods_scripts_file(const char* path);   // mods_scripts.cpp: the mods' joined scripts of the level, for maps\script\mods.lgc
std::string mod_bases_file(const char* path);      // mods.cpp: #define MOD_BASES for maps\script\mod_bases.lgc (578)
std::vector<std::pair<std::string, std::wstring>> draw_layer_list();   // draw_gateway.cpp: the layers, ours first
std::string draw_layer_chosen();                                      // draw_gateway.cpp: the one chosen
bool draw_layer_has_dgvoodoo();                                       // draw_gateway.cpp: a dgVoodoo2 is listed already
void draw_layer_choose(const std::string& id);                        // draw_gateway.cpp: the launcher's OK
std::string draw_layer_in_use();                                      // draw_gateway.cpp: for the log line
bool draw_layer_active(std::string* device);   // draw_layer.cpp: LocoFixDraw draws, on which device
bool add_dgvoodoo_window(HWND owner, std::string* id);   // draw_voodoo.cpp: the launcher's "...Try dgVoodoo2..."

bool mp_on();   // mp.cpp: the network mode - the scripts' PVP (maps\script\pvp.lgc opens as pvp_on.lgc)
bool script_check_as_match();   // script_check.cpp: a match map's script compiled as a match compiles it

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr int ID_CHEATS = 1120;
constexpr int ID_UNLOCK = 1121;
constexpr int ID_RESOLUTION = 1001;
constexpr int ID_GRAPHICS_LABEL = 1122;
constexpr int ID_GRAPHICS = 1123;
constexpr int ID_GRAPHICS_HELP = 1124;   // "?": the guide's "Other drawing layers"
constexpr int ROW_Y = 208;        // dialog units: under the frame limit's row (frame_limit.cpp, 194)
constexpr int GRAPHICS_Y = 222;   // the graphics row under it (mods.cpp's row follows at 236, update_check.cpp's at 250)
constexpr int ROW_HEIGHT = 28;    // dialog units added to the launcher: the two rows
constexpr UINT WM_ADD_DGVOODOO = WM_APP + 46;   // posted when the Graphics list's "...Try dgVoodoo2..." is picked

std::vector<std::pair<std::string, std::wstring>> g_layers;   // the Graphics list's lines: {id, name}; then "...Try dgVoodoo2..."
int g_pick = 0;          // the line of g_layers picked last (the list goes back to it from "...Try dgVoodoo2...")
bool g_warned = false;   // an outside layer's warning said once in this launcher
HFONT g_list_font = nullptr;   // the Graphics list's font: the dialog's in its TrueType form (add_launcher_row)
constexpr wchar_t GUIDE_EN[] = L"https://github.com/Dysprohol/OpenLocoland/blob/main/docs/GUIDE.md#other-drawing-layers";

struct Option {
    const char* value;   // registry value
    const char* file;    // the script file of the "off" state, relative to the game folder
    bool on;
    int said;            // LocoFix.log said which file the scripts got: -1 not yet, 0 outside a match, 1 in one
};

Option g_options[] = {
    {"Cheats", "maps\\script\\cheats.lgc", false, -1},
    {"UnlockMissions", "maps\\script\\unlock.lgc", false, -1},
};
Option& g_cheats = g_options[0];
Option& g_unlock = g_options[1];

bool read_option(const char* name) {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    DWORD value = 0, size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD && value != 0;
}

void save_options() {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS)
        return;
    for (const Option& o : g_options) {
        const DWORD value = o.on;
        RegSetValueExA(key, o.value, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof value);
    }
    RegCloseKey(key);
}

void log_options() {
    patch::log("options: cheats %s, all missions %s", g_cheats.on ? "on" : "off", g_unlock.on ? "on" : "off");
}

// The dropped list as wide as its longest line (the last one says what it is for and is longer than the box), never
// narrower than the box: the launcher itself keeps its size.
void fit_dropped_width(HWND list) {
    HDC dc = GetDC(list);
    HGDIOBJ old = SelectObject(dc, reinterpret_cast<HGDIOBJ>(SendMessageW(list, WM_GETFONT, 0, 0)));
    RECT box = {};
    GetWindowRect(list, &box);
    LONG widest = box.right - box.left;
    const LRESULT n = SendMessageW(list, CB_GETCOUNT, 0, 0);
    for (LRESULT i = 0; i < n; ++i) {
        const LRESULT len = SendMessageW(list, CB_GETLBTEXTLEN, i, 0);
        if (len <= 0 || len > 255) continue;
        wchar_t text[256] = {};
        SendMessageW(list, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(text));
        SIZE size = {};
        if (GetTextExtentPoint32W(dc, text, static_cast<int>(len), &size))
            widest = std::max<LONG>(widest, size.cx + GetSystemMetrics(SM_CXVSCROLL) + 2 * GetSystemMetrics(SM_CXEDGE) + 8);
    }
    SelectObject(dc, old);
    ReleaseDC(list, dc);
    SendMessageW(list, CB_SETDROPPEDWIDTH, static_cast<WPARAM>(widest), 0);
}

// The Graphics list filled from the layers (draw_gateway.cpp), the chosen one picked, and last the line that opens the
// window adding dgVoodoo2 ("Picture or stability problems? Try dgVoodoo2...") - only while the game has no dgVoodoo2:
// with one listed the line would offer what is there (the picker then never gives the index past the layers).
void fill_graphics(HWND list) {
    SendMessageW(list, CB_RESETCONTENT, 0, 0);
    g_layers = draw_layer_list();
    const std::string chosen = draw_layer_chosen();
    int pick = 0;
    for (size_t i = 0; i < g_layers.size(); ++i) {
        SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g_layers[i].second.c_str()));
        if (_stricmp(g_layers[i].first.c_str(), chosen.c_str()) == 0) pick = static_cast<int>(i);
    }
    if (!draw_layer_has_dgvoodoo())
        SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(launcher_text("voodoo_add", L"Picture or stability problems? Try dgVoodoo2...").c_str()));
    SendMessageW(list, CB_SETCURSEL, pick, 0);
    g_pick = pick;
    fit_dropped_width(list);
}

// "...Try dgVoodoo2..." picked: the window (draw_voodoo.cpp); a dgVoodoo2 put into draw\ is listed and picked - the window
// said already that it is somebody else's program, so warn_outside does not say it again.
void add_dgvoodoo(HWND dialog) {
    std::string id;
    if (!add_dgvoodoo_window(dialog, &id)) return;
    HWND list = GetDlgItem(dialog, ID_GRAPHICS);
    fill_graphics(list);
    for (size_t i = 0; i < g_layers.size(); ++i)
        if (_stricmp(g_layers[i].first.c_str(), id.c_str()) == 0) {
            SendMessageW(list, CB_SETCURSEL, static_cast<WPARAM>(i), 0);
            g_pick = static_cast<int>(i);
        }
    g_warned = true;
}

// An outside layer picked: said plainly, once.
void warn_outside(HWND dialog) {
    if (g_warned) return;
    g_warned = true;
    const std::wstring text = launcher_text(
        "draw_outside",
        L"This drawing layer is somebody else's program, not OpenLocoland's: it runs with the game's rights. Only "
        L"LocoFixDraw is supported - if something looks wrong with another layer, try LocoFixDraw first.");
    MessageBoxW(dialog, text.c_str(), L"OpenLocoland", MB_OK | MB_ICONINFORMATION);
}

// Test mode, LOCOFIX_TEST_LAUNCHER=1 in the game's environment: at the launcher's OK, before anything of it is taken,
// its Graphics list's lines go to LocoFix.log and two pictures to Screens\: the launcher as it is (launcher_<n>.bmp)
// and the list dropped down (launcher_list_<n>.bmp) - PrintWindow, so a quiet run gets them too.

bool launcher_shots_wanted() {
    char test[8] = {}, shot[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1' &&
           GetEnvironmentVariableA("LOCOFIX_TEST_LAUNCHER", shot, sizeof shot) && shot[0] == '1';
}

void write_window_bmp(HWND window, const char* prefix) {
    RECT r;
    if (!GetWindowRect(window, &r)) return;
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(dc, bitmap);
    PrintWindow(window, dc, 0);
    GdiFlush();
    static int count = 0;
    char name[MAX_PATH];
    CreateDirectoryA("Screens", nullptr);
    std::snprintf(name, sizeof name, "Screens\\%s_%03d.bmp", prefix, ++count);
    if (FILE* f = std::fopen(name, "wb")) {
        BITMAPFILEHEADER fh = {};
        fh.bfType = 0x4D42;
        fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader;
        fh.bfSize = fh.bfOffBits + static_cast<DWORD>(w) * h * 4;
        std::fwrite(&fh, sizeof fh, 1, f);
        std::fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f);
        std::fwrite(bits, 4, static_cast<size_t>(w) * h, f);
        std::fclose(f);
        patch::log("test: the launcher's picture written to %s (%dx%d)", name, w, h);
    }
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
}

void launcher_shots(HWND dialog) {
    HWND list = GetDlgItem(dialog, ID_GRAPHICS);
    if (!list) return;
    const LRESULT n = SendMessageW(list, CB_GETCOUNT, 0, 0), pick = SendMessageW(list, CB_GETCURSEL, 0, 0);
    for (LRESULT i = 0; i < n; ++i) {
        wchar_t text[128] = {};
        if (SendMessageW(list, CB_GETLBTEXTLEN, i, 0) < 127) SendMessageW(list, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(text));
        char utf8[256] = {};
        WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof utf8 - 1, nullptr, nullptr);
        patch::log("test: the launcher's Graphics line %d: %s%s", static_cast<int>(i), utf8, i == pick ? " (chosen)" : "");
    }
    write_window_bmp(dialog, "launcher");
    SendMessageW(list, CB_SHOWDROPDOWN, TRUE, 0);
    COMBOBOXINFO info = {};
    info.cbSize = sizeof info;
    if (GetComboBoxInfo(list, &info) && info.hwndList) {
        UpdateWindow(info.hwndList);
        write_window_bmp(info.hwndList, "launcher_list");
    }
    SendMessageW(list, CB_SHOWDROPDOWN, FALSE, 0);
}

// The guide's part in the pack's language where there is one (draw_guide_url: the Polish pack's PRZEWODNIK), else
// the English GUIDE.md.
void open_guide() {
    const std::wstring url = launcher_text("draw_guide_url", GUIDE_EN);
    ShellExecuteW(nullptr, L"open", url.rfind(L"https://github.com/Dysprohol/OpenLocoland/", 0) == 0 ? url.c_str() : GUIDE_EN, nullptr,
                  nullptr, SW_SHOWNORMAL);
}

// ---- files ----

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
CreateFileA_t g_create_file = nullptr;   // language.cpp's hook, or the system function

// `path` with "_on" before the extension when it names the file of an option that is on: the
// path the script compiler opens, relative to the game folder or absolute in it. In a network match
// the scripts get the "off" files whatever the options say: what the scripts compile goes into the
// match's step hash, so one player's Cheats would end the match at its first step (and the cheat
// keys do nothing in a match anyway, dokeys.lgc returns under PVP). The options themselves and the
// registry stay as the player set them; a match's game is started again for the menu when it ends.
std::string option_file(const char* path) {
    if (!path) return {};
    std::string p = path;
    for (char& c : p)
        if (c == '/') c = '\\';
    for (Option& o : g_options) {
        const size_t n = std::strlen(o.file);
        if (!o.on || p.size() < n || _stricmp(p.c_str() + p.size() - n, o.file) != 0) continue;
        if (p.size() > n && p[p.size() - n - 1] != '\\') continue;
        if (script_check_as_match()) return {};   // as in a match: the options' files not taken
        const bool match = mp_on();
        const std::string on_file = p.substr(0, p.size() - 4) + "_on" + p.substr(p.size() - 4);
        if (o.said != int(match)) {   // which file the scripts got: once, and again when a match begins
            o.said = int(match);
            patch::log(match ? "options: %s is on, but a network match's scripts get %s" : "options: %s is on - the scripts get %s",
                       o.value, match ? o.file : on_file.c_str());
        }
        if (match) return {};
        return on_file;
    }
    return {};
}

HANDLE WINAPI CreateFileA_options(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                  DWORD disposition, DWORD flags, HANDLE template_file) {
    std::string variant;
    if (disposition == OPEN_EXISTING) variant = option_file(name);
    if (disposition == OPEN_EXISTING && variant.empty() && name && (mp_on() || script_check_as_match())) {
        const size_t n = std::strlen(name);
        if (n >= 7 && _stricmp(name + n - 7, "pvp.lgc") == 0 && (n == 7 || name[n - 8] == '\\' || name[n - 8] == '/'))
            variant = std::string(name, n - 4) + "_on.lgc";
    }
    if (disposition == OPEN_EXISTING && variant.empty()) variant = wholes_file(name);
    if (disposition == OPEN_EXISTING && variant.empty()) variant = mods_scripts_file(name);
    if (disposition == OPEN_EXISTING && variant.empty()) variant = mod_bases_file(name);
    return g_create_file(variant.empty() ? name : variant.c_str(), access, share, security, disposition, flags,
                         template_file);
}

// ---- launcher ----

using DialogBoxParamA_t = INT_PTR(WINAPI*)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM);
DialogBoxParamA_t g_dialog_box = nullptr;   // frame_limit.cpp's hook
DLGPROC g_launcher_proc = nullptr;

RECT dialog_rect(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

HWND add_check_box(HWND dialog, const wchar_t* text, RECT r, int id, bool checked) {
    HWND box = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, r.left,
                               r.top, r.right - r.left, r.bottom - r.top, dialog,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                               reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE)), nullptr);
    SendMessageW(box, WM_SETFONT, SendMessageW(dialog, WM_GETFONT, 0, 0), FALSE);
    SendMessageW(box, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    return box;
}

// Moves a control down by `dy` pixels.
void move_down(HWND dialog, int id, int dy) {
    HWND control = GetDlgItem(dialog, id);
    RECT r;
    GetWindowRect(control, &r);
    MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&r), 2);
    SetWindowPos(control, nullptr, r.left, r.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

// A row under the frame limit's; OK, Cancel and the bottom of the window move down to make room.
void add_launcher_row(HWND dialog) {
    if (!GetDlgItem(dialog, ID_RESOLUTION)) return;
    const RECT row = dialog_rect(dialog, 0, 0, 0, ROW_HEIGHT);
    move_down(dialog, IDOK, row.bottom);
    move_down(dialog, IDCANCEL, row.bottom);
    RECT w;
    GetWindowRect(dialog, &w);
    SetWindowPos(dialog, nullptr, 0, 0, w.right - w.left, w.bottom - w.top + row.bottom, SWP_NOMOVE | SWP_NOZORDER);
    add_check_box(dialog, L"Cheat keys", dialog_rect(dialog, 7, ROW_Y, 82, 10), ID_CHEATS, g_cheats.on);
    add_check_box(dialog, L"All missions", dialog_rect(dialog, 98, ROW_Y, 82, 10), ID_UNLOCK, g_unlock.on);
    // Graphics: [LocoFixDraw | the layers of draw\] [?]
    const HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE));
    const HFONT font = reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0));
    RECT r = dialog_rect(dialog, 7, GRAPHICS_Y + 3, 72, 8);
    HWND label = CreateWindowExW(0, L"STATIC", L"Graphics:", WS_CHILD | WS_VISIBLE | SS_LEFT, r.left, r.top, r.right - r.left,
                                 r.bottom - r.top, dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_GRAPHICS_LABEL)),
                                 instance, nullptr);
    SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    r = dialog_rect(dialog, 80, GRAPHICS_Y, 100, 60);
    HWND list = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, r.left,
                                r.top, r.right - r.left, r.bottom - r.top, dialog,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_GRAPHICS)), instance, nullptr);
    // The dialog's MS Sans Serif in its TrueType form, as update_check.cpp's row: the bitmap font has the letters of
    // code page 1252 only, and the list's last line is in the player's language - in Russian its letters came out as bars.
    LOGFONTW lf = {};
    GetObjectW(font, sizeof lf, &lf);
    lstrcpyW(lf.lfFaceName, L"Microsoft Sans Serif");
    if (!g_list_font) g_list_font = CreateFontIndirectW(&lf);
    SendMessageW(list, WM_SETFONT, reinterpret_cast<WPARAM>(g_list_font ? g_list_font : font), FALSE);
    fill_graphics(list);
    r = dialog_rect(dialog, 182, GRAPHICS_Y, 12, 12);
    HWND help = CreateWindowExW(0, L"BUTTON", L"?", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, r.left, r.top, r.right - r.left,
                                r.bottom - r.top, dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_GRAPHICS_HELP)), instance, nullptr);
    SendMessageW(help, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);

    // the caption is OpenLocoland's version alone (version_text.h), not the exe's "Locoland v 1.02"
    SetWindowTextA(dialog, openlocoland_title().c_str());
}

void read_launcher_row(HWND dialog) {
    if (!GetDlgItem(dialog, ID_CHEATS)) return;
    g_cheats.on = IsDlgButtonChecked(dialog, ID_CHEATS) == BST_CHECKED;
    g_unlock.on = IsDlgButtonChecked(dialog, ID_UNLOCK) == BST_CHECKED;
    save_options();
    log_options();
    const LRESULT pick = SendDlgItemMessageW(dialog, ID_GRAPHICS, CB_GETCURSEL, 0, 0);
    if (pick >= 0 && pick < static_cast<LRESULT>(g_layers.size()))
        draw_layer_choose(g_layers[static_cast<size_t>(pick)].first);   // before the game creates its DirectDraw
}

// A language picked in the launcher: the list's lines in it (the names of the layers stay theirs).
void relabel_graphics(HWND dialog) {
    HWND list = GetDlgItem(dialog, ID_GRAPHICS);
    if (!list) return;
    const LRESULT pick = SendMessageW(list, CB_GETCURSEL, 0, 0);
    fill_graphics(list);
    if (pick >= 0 && pick < static_cast<LRESULT>(g_layers.size())) {
        SendMessageW(list, CB_SETCURSEL, pick, 0);
        g_pick = static_cast<int>(pick);
    }
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == IDOK && launcher_shots_wanted()) launcher_shots(dialog);
    if (m == WM_COMMAND && LOWORD(w) == IDOK) read_launcher_row(dialog);
    if (m == WM_COMMAND && LOWORD(w) == ID_GRAPHICS_HELP && HIWORD(w) == BN_CLICKED) {
        open_guide();
        return TRUE;
    }
    if (m == WM_COMMAND && LOWORD(w) == ID_GRAPHICS && HIWORD(w) == CBN_SELCHANGE) {
        const LRESULT pick = SendDlgItemMessageW(dialog, ID_GRAPHICS, CB_GETCURSEL, 0, 0);
        if (pick == static_cast<LRESULT>(g_layers.size())) {   // "...Try dgVoodoo2...": back to the layer, then the window
            SendDlgItemMessageW(dialog, ID_GRAPHICS, CB_SETCURSEL, static_cast<WPARAM>(g_pick), 0);
            PostMessageW(dialog, WM_ADD_DGVOODOO, 0, 0);
        } else if (pick >= 0 && pick < static_cast<LRESULT>(g_layers.size())) {
            g_pick = static_cast<int>(pick);
            if (pick > 0) warn_outside(dialog);
        }
    }
    if (m == WM_ADD_DGVOODOO) {
        add_dgvoodoo(dialog);
        return TRUE;
    }
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
    if (m == WM_DESTROY && g_list_font) {
        DeleteObject(g_list_font);
        g_list_font = nullptr;
    }
    if (m == WM_INITDIALOG) add_launcher_row(dialog);
    return result;
}

INT_PTR WINAPI DialogBoxParamA_options(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (!IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        g_launcher_proc = proc;
        proc = &launcher_proc;
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

}  // namespace

// After language.cpp and frame_limit.cpp: we take over their CreateFileA and DialogBoxParamA
// entries and call them in turn, so the pack lookup sees the option's file and their launcher
// procs wrap ours (the language one labels our boxes).
void install_options() {
    for (Option& o : g_options) o.on = read_option(o.value);
    log_options();

    g_create_file = *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA);
    void* create_file = reinterpret_cast<void*>(&CreateFileA_options);
    patch::write(IAT_CreateFileA, &create_file, sizeof create_file);

    g_dialog_box = *reinterpret_cast<DialogBoxParamA_t*>(IAT_DialogBoxParamA);
    void* dialog_box = reinterpret_cast<void*>(&DialogBoxParamA_options);
    patch::write(IAT_DialogBoxParamA, &dialog_box, sizeof dialog_box);
    add_launcher_label(ID_CHEATS, "cheats");
    add_launcher_label(ID_UNLOCK, "all_missions");
    add_launcher_label(ID_GRAPHICS_LABEL, "graphics");
    add_launcher_relabel(&relabel_graphics);
}

// restart.cpp's level load: once, the layer and which Direct3D it draws with (LocoFixDraw's device, or the DLLs an
// outside layer loaded into the process).
void log_graphics_backend() {
    static bool done = false;
    if (done) return;
    done = true;
    std::string device;
    if (draw_layer_active(&device)) {
        patch::log("graphics: drawn through LocoFixDraw (Direct3D 11, %s)", device.c_str());
        return;
    }
    const bool d3d12 = GetModuleHandleA("d3d12.dll") != nullptr, d3d11 = GetModuleHandleA("d3d11.dll") != nullptr;
    patch::log("graphics: drawn through %s - %s (d3d12.dll %s, d3d11.dll %s)", draw_layer_in_use().c_str(),
               d3d12 ? "Direct3D 12" : d3d11 ? "Direct3D 11" : "neither", d3d12 ? "loaded" : "not loaded", d3d11 ? "loaded" : "not loaded");
}
