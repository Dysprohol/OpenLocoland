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
// Graphics, a second row: how dgVoodoo2 draws - Automatic (dgVoodoo's own choice, `bestavailable`: Direct3D 11
// on the machines we know), DirectX 11 or DirectX 12. A reporter's AMD Radeon RX 580 (Discord, 2026-11-27) drew the
// textures white (the ground, the bar's icons, the editor's ground) with Automatic and with DirectX 11 and right
// with DirectX 12 only; on the test rig's card DirectX 12 looks the same and is about 6 % slower in a window. So
// Automatic stays the default and the launcher lets a player pick another. The choice is GraphicsApi (DWORD
// 0/1/2) next to the options; dgVoodoo reads `OutputAPI` of dgVoodoo.conf (the game folder's) when the game
// creates its DirectDraw, after the launcher, so the line is written on OK and again at every start - Setup
// puts the file back on an update, the registry keeps the choice. LocoFix.log says which Direct3D the game drew
// with (the d3d11 / d3d12 DLLs loaded once the first level loads).
// A fourth line, "LocoFixDraw (test)" (GraphicsApi 3), draws without dgVoodoo, through LocoFix's own DirectDraw
// on Direct3D 11 (draw_layer.cpp); dgVoodoo.conf is then left as it is. An older LocoFix reads 3 as Automatic.
#include "patch.h"
#include "version_text.h"

#include <cstdio>
#include <string>

void add_launcher_label(int id, const char* key);   // language.cpp
std::wstring launcher_text(const char* key, const wchar_t* fallback);   // language.cpp
void add_launcher_relabel(void (*relabel)(HWND dialog));                // language.cpp
std::string wholes_file(const char* path);   // wholes.cpp: a whole's kind switched on for the level (wholes_<kind>_on.lgc)
std::string mods_scripts_file(const char* path);   // mods_scripts.cpp: the mods' joined scripts of the level, for maps\script\mods.lgc
void draw_layer_choose(bool on);             // draw_layer.cpp: the launcher's choice of our own drawing layer
bool draw_layer_active(std::string* device);   // draw_layer.cpp: the game draws through it, on which device

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr int ID_CHEATS = 1120;
constexpr int ID_UNLOCK = 1121;
constexpr int ID_RESOLUTION = 1001;
constexpr int ID_GRAPHICS_LABEL = 1122;
constexpr int ID_GRAPHICS = 1123;
constexpr int ROW_Y = 208;        // dialog units: under the frame limit's row (frame_limit.cpp, 194)
constexpr int GRAPHICS_Y = 222;   // the graphics row under it (mods.cpp's row follows at 236, update_check.cpp's at 250)
constexpr int ROW_HEIGHT = 28;    // dialog units added to the launcher: the two rows

// dgVoodoo2's OutputAPI for GraphicsApi 0, 1, 2; 3 is our own layer
const char* const OUTPUT_API[] = {"bestavailable", "d3d11_fl11_0", "d3d12_fl11_0"};
constexpr DWORD GRAPHICS_OWN = 3;
DWORD g_graphics = 0;

struct Option {
    const char* value;   // registry value
    const char* file;    // the script file of the "off" state, relative to the game folder
    bool on;
};

Option g_options[] = {
    {"Cheats", "maps\\script\\cheats.lgc", false},
    {"UnlockMissions", "maps\\script\\unlock.lgc", false},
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

DWORD read_graphics() {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return 0;
    DWORD value = 0, size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, "GraphicsApi", nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD && value <= GRAPHICS_OWN ? value : 0;
}

void save_graphics() {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return;
    RegSetValueExA(key, "GraphicsApi", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&g_graphics), sizeof g_graphics);
    RegCloseKey(key);
}

// The OutputAPI line of the game folder's dgVoodoo.conf set to the choice; the file is written only when the line
// differs (its other lines and line ends as they are).
void apply_graphics() {
    if (g_graphics == GRAPHICS_OWN) {
        patch::log("graphics: LocoFixDraw, our own drawing layer (dgVoodoo.conf left as it is)");
        return;
    }
    const std::string path = patch::game_folder() + "dgVoodoo.conf";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        patch::log("graphics: %s not found - dgVoodoo's own choice", path.c_str());
        return;
    }
    std::string text;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, n);
    std::fclose(f);
    const size_t at = text.find("OutputAPI");
    const size_t eq = at == std::string::npos ? at : text.find('=', at);
    if (eq == std::string::npos) {
        patch::log("graphics: no OutputAPI line in dgVoodoo.conf - left as it is");
        return;
    }
    size_t end = text.find_first_of("\r\n", eq);
    if (end == std::string::npos) end = text.size();
    const std::string want = std::string(" ") + OUTPUT_API[g_graphics];
    if (text.compare(eq + 1, end - eq - 1, want) == 0) {
        patch::log("graphics: %s (dgVoodoo OutputAPI %s)", g_graphics == 0 ? "automatic" : g_graphics == 1 ? "DirectX 11" : "DirectX 12",
                   OUTPUT_API[g_graphics]);
        return;
    }
    text.replace(eq + 1, end - eq - 1, want);
    f = std::fopen(path.c_str(), "wb");
    if (!f || std::fwrite(text.data(), 1, text.size(), f) != text.size()) {
        if (f) std::fclose(f);
        patch::log("graphics: dgVoodoo.conf could not be written");
        return;
    }
    std::fclose(f);
    patch::log("graphics: dgVoodoo OutputAPI set to %s", OUTPUT_API[g_graphics]);
}

// ---- files ----

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
CreateFileA_t g_create_file = nullptr;   // language.cpp's hook, or the system function

// `path` with "_on" before the extension when it names the file of an option that is on: the
// path the script compiler opens, relative to the game folder or absolute in it.
std::string option_file(const char* path) {
    if (!path) return {};
    std::string p = path;
    for (char& c : p)
        if (c == '/') c = '\\';
    for (const Option& o : g_options) {
        const size_t n = std::strlen(o.file);
        if (!o.on || p.size() < n || _stricmp(p.c_str() + p.size() - n, o.file) != 0) continue;
        if (p.size() > n && p[p.size() - n - 1] != '\\') continue;
        return p.substr(0, p.size() - 4) + "_on" + p.substr(p.size() - 4);
    }
    return {};
}

HANDLE WINAPI CreateFileA_options(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                  DWORD disposition, DWORD flags, HANDLE template_file) {
    std::string variant;
    if (disposition == OPEN_EXISTING) variant = option_file(name);
    if (disposition == OPEN_EXISTING && variant.empty()) variant = wholes_file(name);
    if (disposition == OPEN_EXISTING && variant.empty()) variant = mods_scripts_file(name);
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
    // Graphics: [Automatic | DirectX 11 | DirectX 12]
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
    SendMessageW(list, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(launcher_text("graphics_auto", L"Automatic").c_str()));
    SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"DirectX 11"));
    SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"DirectX 12"));
    SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"LocoFixDraw (test)"));
    SendMessageW(list, CB_SETCURSEL, g_graphics, 0);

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
    if (pick >= 0 && pick <= static_cast<LRESULT>(GRAPHICS_OWN)) {
        g_graphics = static_cast<DWORD>(pick);
        save_graphics();
        apply_graphics();
        draw_layer_choose(g_graphics == GRAPHICS_OWN);   // before the game creates its DirectDraw (draw_layer.cpp)
    }
}

// A language picked in the launcher: the list's first line in it.
void relabel_graphics(HWND dialog) {
    HWND list = GetDlgItem(dialog, ID_GRAPHICS);
    if (!list) return;
    const LRESULT pick = SendMessageW(list, CB_GETCURSEL, 0, 0);
    SendMessageW(list, CB_DELETESTRING, 0, 0);
    SendMessageW(list, CB_INSERTSTRING, 0, reinterpret_cast<LPARAM>(launcher_text("graphics_auto", L"Automatic").c_str()));
    SendMessageW(list, CB_SETCURSEL, pick, 0);
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == IDOK) read_launcher_row(dialog);
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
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
    g_graphics = read_graphics();
    apply_graphics();   // before the game creates its DirectDraw; the launcher's OK writes it again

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

// restart.cpp's level load: once, which Direct3D dgVoodoo draws with (its DLLs in the process).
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
    patch::log("graphics: drawn through %s (d3d12.dll %s, d3d11.dll %s)", d3d12 ? "Direct3D 12" : d3d11 ? "Direct3D 11" : "neither",
               d3d12 ? "loaded" : "not loaded", d3d11 ? "loaded" : "not loaded");
}
