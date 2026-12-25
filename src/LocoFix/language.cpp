// Language packs: the game reads its texts from lang\<code>\ of the chosen language.
//
// The language versions of the game differ only in data files (texts, fonts, logo; the
// exe and objects.res are the same), so a pack is a folder that mirrors the game folder
// with just those files plus language.ini (name and launcher labels, UTF-8). When the
// game opens an existing file (CreateFileA - the C runtime goes through it too) or
// reads an .ini (GetPrivateProfileStringA/IntA - strings.ini), and the chosen pack has
// that file, the pack's copy is used.
//
// The launcher gets a "Language" list next to the full screen box; changing it switches
// the launcher labels at once and OK saves the choice in the registry next to the game's
// own settings. Without a saved choice the system language is used when there is a pack
// for it, else English; a saved choice whose pack is gone (not assembled) falls back to English
// too, or without it to the language of the game's own files (lang\root.txt, written by
// build.py: Steam's language when there is no English capture). A fan translation (base=
// another language) has the [launcher] label unofficial= after its name in the open list.
// Other modules' launcher controls are labelled the same way (add_launcher_label, and
// add_launcher_relabel / launcher_text for texts they change while the dialog is open).
// language.ini also names the pack's code page ([language] codepage=, 1252 when missing): the
// one of its strings.ini, texts and fonts - the editor converts its texts with it.
#include "patch.h"
#include "maps_place.h"
#include <cctype>
#include <cstdlib>
#include <map>
#include <mutex>
#include <set>
#include <vector>

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_GetPrivateProfileStringA = 0x475118;
constexpr uintptr_t IAT_GetPrivateProfileIntA = 0x47511c;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr char REG_VALUE[] = "Language";
constexpr int ID_FULL_SCREEN = 1005;
constexpr int ID_LANGUAGE = 1100;
constexpr int ID_LANGUAGE_LABEL = 1101;

struct Pack {
    std::string code;
    std::wstring name;
    std::map<std::string, std::wstring> launcher;   // labels from [launcher]
    unsigned codepage = 1252;                       // [language] codepage
    bool fan = false;                               // [language] base= another language
};

std::vector<Pack> g_packs;
int g_current = -1;
std::string g_folder;   // game folder with a trailing backslash

std::wstring from_utf8(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool read_pack(const std::string& code, Pack& pack) {
    FILE* f = std::fopen((g_folder + "lang\\" + code + "\\language.ini").c_str(), "rb");
    if (!f) return false;
    pack.code = code;
    std::string section;
    char buffer[512];
    while (std::fgets(buffer, sizeof buffer, f)) {
        std::string line = buffer;
        if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        line = trim(line);
        if (line.empty() || line[0] == ';') continue;
        if (line[0] == '[') {
            section = line;
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::wstring value = from_utf8(trim(line.substr(eq + 1)));
        if (section == "[language]" && key == "name") pack.name = value;
        if (section == "[language]" && key == "codepage") pack.codepage = std::strtoul(trim(line.substr(eq + 1)).c_str(), nullptr, 10);
        if (section == "[language]" && key == "base") {
            const std::string base = trim(line.substr(eq + 1));
            pack.fan = !base.empty() && _stricmp(base.c_str(), code.c_str()) != 0;
        }
        if (section == "[launcher]") pack.launcher[key] = value;
    }
    std::fclose(f);
    if (pack.name.empty()) pack.name = from_utf8(code);
    return true;
}

void find_packs() {
    WIN32_FIND_DATAA found;
    HANDLE h = FindFirstFileA((g_folder + "lang\\*").c_str(), &found);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || found.cFileName[0] == '.') continue;
        Pack pack;
        if (read_pack(found.cFileName, pack)) g_packs.push_back(pack);
    } while (FindNextFileA(h, &found));
    FindClose(h);
}

int pack_index(const std::string& code) {
    for (size_t i = 0; i < g_packs.size(); ++i)
        if (_stricmp(g_packs[i].code.c_str(), code.c_str()) == 0) return static_cast<int>(i);
    return -1;
}

// The language of the game's own files (lang\root.txt), or an empty string.
std::string root_language() {
    FILE* f = std::fopen((g_folder + "lang\\root.txt").c_str(), "rb");
    if (!f) return {};
    char buffer[32] = {};
    const bool read = std::fgets(buffer, sizeof buffer, f) != nullptr;
    std::fclose(f);
    return read ? trim(buffer) : std::string();
}

std::string saved_language() {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return {};
    char value[32] = {};
    DWORD size = sizeof value - 1, type = 0;
    const LONG r = RegQueryValueExA(key, REG_VALUE, nullptr, &type, reinterpret_cast<BYTE*>(value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_SZ ? value : "";
}

void save_language(const std::string& code) {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS)
        return;
    RegSetValueExA(key, REG_VALUE, 0, REG_SZ, reinterpret_cast<const BYTE*>(code.c_str()),
                   static_cast<DWORD>(code.size() + 1));
    RegCloseKey(key);
}

// ---- files ----

// The pack's copy of `path`, or an empty string when the pack has none. A map's file is looked up by the name's path
// (maps_place.h name): the exe's opens come here placed - maps\custom_maps\SANDBOX\brief.txt for SANDBOX, whose
// folder lies in custom_maps\ since changes.md 665 -, LocoFix's (language_file) with the name's path, and the pack
// keeps a map's texts at lang\<code>\maps\<name>\ for both.
std::string redirect(const char* path) {
    if (g_current < 0 || !path || !*path) return {};
    std::string p = path;
    for (char& c : p)
        if (c == '/') c = '\\';
    std::string rel;
    if (p.size() > 1 && (p[1] == ':' || (p[0] == '\\' && p[1] == '\\'))) {
        if (_strnicmp(p.c_str(), g_folder.c_str(), g_folder.size()) != 0) return {};
        rel = p.substr(g_folder.size());
    } else {
        rel = p;   // relative to the current folder, which is the game folder
    }
    while (rel.compare(0, 2, ".\\") == 0) rel.erase(0, 2);
    while (!rel.empty() && rel[0] == '\\') rel.erase(0, 1);
    const std::string named = maps_place::name(rel);
    if (named != rel && named.find('\\', 5) != std::string::npos) rel = named;   // a file in a map's folder, not a list
    const std::string candidate = g_folder + "lang\\" + g_packs[g_current].code + "\\" + rel;
    const DWORD attributes = GetFileAttributesA(candidate.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return {};
    return candidate;
}

// In test mode (LOCOFIX_TEST=1) every file the game opens for reading goes to LocoFix.log,
// so tests can tell what the game is doing, e.g. that a mission briefing was opened.
bool g_log_opens = false;

// Test mode: a read the pack's copy answered, said once for each path ("language: <path> read from lang\<code>\...") -
// so a run shows which of the pack's files were used (a map's briefing in lang\<code>\maps\<name>\).
std::mutex g_redirect_said_lock;
std::set<std::string> g_redirect_said;

std::string said_redirect(const char* name, std::string copy) {
    if (g_log_opens && name && !copy.empty()) {
        std::string key = name;
        for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        bool fresh;
        {
            std::lock_guard<std::mutex> l(g_redirect_said_lock);
            fresh = g_redirect_said.insert(key).second;
        }
        if (fresh) patch::log("language: %s read from %s", name, copy.c_str() + (copy.compare(0, g_folder.size(), g_folder) == 0 ? g_folder.size() : 0));
    }
    return copy;
}

HANDLE WINAPI CreateFileA_language(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                   DWORD disposition, DWORD flags, HANDLE template_file) {
    // Every open of an existing file, also for writing: script FOpen (the mission texts:
    // objectives, win, loss) opens with "r+t", which asks for GENERIC_WRITE too - left out, those
    // texts came from the game folder's language whatever pack was chosen. Files the game
    // creates (CREATE_ALWAYS, OPEN_ALWAYS: high scores, logs, saved maps) stay where they are.
    std::string pack_copy;
    if (disposition == OPEN_EXISTING) {
        pack_copy = said_redirect(name, redirect(name));
        if (g_log_opens && name) patch::log("open %s", name);
    }
    return CreateFileA(pack_copy.empty() ? name : pack_copy.c_str(), access, share, security, disposition, flags,
                       template_file);
}

DWORD WINAPI GetPrivateProfileStringA_language(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR out, DWORD size,
                                               LPCSTR file) {
    const std::string pack_copy = said_redirect(file, redirect(file));
    return GetPrivateProfileStringA(app, key, def, out, size, pack_copy.empty() ? file : pack_copy.c_str());
}

UINT WINAPI GetPrivateProfileIntA_language(LPCSTR app, LPCSTR key, INT def, LPCSTR file) {
    const std::string pack_copy = said_redirect(file, redirect(file));
    return GetPrivateProfileIntA(app, key, def, pack_copy.empty() ? file : pack_copy.c_str());
}

// ---- launcher ----

DLGPROC g_launcher_proc = nullptr;
std::vector<std::pair<int, std::string>> g_other_labels;   // add_launcher_label
std::vector<void (*)(HWND)> g_relabels;                     // add_launcher_relabel

void set_label(HWND dialog, int id, const char* key) {
    const auto& labels = g_packs[g_current].launcher;
    const auto it = labels.find(key);
    HWND control = GetDlgItem(dialog, id);
    if (it == labels.end() || !control) return;
    if (IsWindowUnicode(control)) {
        SetWindowTextW(control, it->second.c_str());
    } else {
        // the game's own controls (Full screen, Cancel) are ANSI windows: SetWindowTextW went through
        // the system's code page and a pack's letters outside it came out as "?" (Russian on a Polish
        // Windows); DefWindowProcW keeps the text as it is, and the control draws it from there
        DefWindowProcW(control, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(it->second.c_str()));
        InvalidateRect(control, nullptr, TRUE);
    }
}

// The mark after a fan translation's name, in the chosen pack's language.
std::wstring unofficial_mark() {
    const auto& labels = g_packs[g_current].launcher;
    const auto it = labels.find("unofficial");
    return it != labels.end() ? it->second : L"(unofficial)";
}

std::wstring list_text(int index, bool closed) {
    const Pack& p = g_packs[index];
    return p.fan && !closed ? p.name + L" " + unofficial_mark() : p.name;
}

// The open list is as wide as its longest line (the closed box shows the names only).
void fit_list(HWND list) {
    const HDC dc = GetDC(list);
    const HGDIOBJ old = SelectObject(dc, reinterpret_cast<HGDIOBJ>(SendMessageW(list, WM_GETFONT, 0, 0)));
    RECT box;
    GetWindowRect(list, &box);
    int width = box.right - box.left;
    for (int i = 0; i < static_cast<int>(g_packs.size()); ++i) {
        const std::wstring text = list_text(i, false);
        SIZE size;
        if (GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &size) && size.cx + 12 > width)
            width = size.cx + 12;
    }
    SelectObject(dc, old);
    ReleaseDC(list, dc);
    SendMessageW(list, CB_SETDROPPEDWIDTH, width, 0);
    InvalidateRect(list, nullptr, TRUE);
}

void apply_labels(HWND dialog) {
    if (g_current < 0) return;
    set_label(dialog, ID_FULL_SCREEN, "full_screen");
    set_label(dialog, IDCANCEL, "cancel");
    set_label(dialog, ID_LANGUAGE_LABEL, "language");
    for (const auto& label : g_other_labels) set_label(dialog, label.first, label.second.c_str());
    for (auto relabel : g_relabels) relabel(dialog);
    if (HWND list = GetDlgItem(dialog, ID_LANGUAGE)) fit_list(list);
}

void measure_item(HWND dialog, MEASUREITEMSTRUCT* item) {
    const HDC dc = GetDC(dialog);
    const HGDIOBJ old = SelectObject(dc, reinterpret_cast<HGDIOBJ>(SendMessageW(dialog, WM_GETFONT, 0, 0)));
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, old);
    ReleaseDC(dialog, dc);
    item->itemHeight = metrics.tmHeight + 2;
}

void draw_item(const DRAWITEMSTRUCT* item) {
    const bool selected = (item->itemState & ODS_SELECTED) != 0;
    FillRect(item->hDC, &item->rcItem, GetSysColorBrush(selected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
    if (item->itemID < g_packs.size()) {
        const int index = static_cast<int>(item->itemID);
        RECT r = item->rcItem;
        r.left += 3;
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, GetSysColor(selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
        const std::wstring& name = g_packs[index].name;
        DrawTextW(item->hDC, name.c_str(), static_cast<int>(name.size()), &r,
                  DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        const std::wstring text = list_text(index, (item->itemState & ODS_COMBOBOXEDIT) != 0);
        if (text.size() > name.size()) {   // the mark, greyed unless the line is highlighted
            SIZE size;
            GetTextExtentPoint32W(item->hDC, name.c_str(), static_cast<int>(name.size()), &size);
            r.left += size.cx;
            const std::wstring mark = text.substr(name.size());
            if (!selected) SetTextColor(item->hDC, GetSysColor(COLOR_GRAYTEXT));
            DrawTextW(item->hDC, mark.c_str(), static_cast<int>(mark.size()), &r,
                      DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
    }
    if (item->itemState & ODS_FOCUS) DrawFocusRect(item->hDC, &item->rcItem);
}

// Places a control at a rectangle given in dialog units, like the dialog template does.
RECT dialog_rect(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

void add_language_list(HWND dialog) {
    if (g_packs.empty()) return;
    const HFONT font = reinterpret_cast<HFONT>(SendMessageW(dialog, WM_GETFONT, 0, 0));
    const HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE));

    // The full screen box (7,166,120,10 after patch_exe.py) gets narrower to make room.
    RECT r = dialog_rect(dialog, 7, 166, 72, 10);
    MoveWindow(GetDlgItem(dialog, ID_FULL_SCREEN), r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);

    r = dialog_rect(dialog, 80, 167, 40, 8);
    HWND label = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT, r.left, r.top,
                                 r.right - r.left, r.bottom - r.top, dialog,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LANGUAGE_LABEL)), instance, nullptr);
    r = dialog_rect(dialog, 122, 164, 58, 80);
    // owner-drawn: the open list adds the mark after a fan translation's name (draw_item)
    HWND list = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST |
                                CBS_OWNERDRAWFIXED | CBS_HASSTRINGS,
                                r.left, r.top, r.right - r.left, r.bottom - r.top, dialog,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LANGUAGE)), instance, nullptr);
    SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    SendMessageW(list, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    for (const Pack& p : g_packs) SendMessageW(list, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p.name.c_str()));
    SendMessageW(list, CB_SETCURSEL, g_current, 0);
    apply_labels(dialog);
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MEASUREITEM && w == ID_LANGUAGE) {
        measure_item(dialog, reinterpret_cast<MEASUREITEMSTRUCT*>(l));
        return TRUE;
    }
    if (m == WM_DRAWITEM && w == ID_LANGUAGE) {
        draw_item(reinterpret_cast<const DRAWITEMSTRUCT*>(l));
        return TRUE;
    }
    if (m == WM_COMMAND && LOWORD(w) == ID_LANGUAGE) {
        if (HIWORD(w) == CBN_SELCHANGE) {
            const int selected = static_cast<int>(SendDlgItemMessageW(dialog, ID_LANGUAGE, CB_GETCURSEL, 0, 0));
            if (selected >= 0) g_current = selected;
            apply_labels(dialog);
        }
        return TRUE;
    }
    if (m == WM_COMMAND && LOWORD(w) == IDOK && g_current >= 0) save_language(g_packs[g_current].code);
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
    if (m == WM_INITDIALOG) add_language_list(dialog);
    return result;
}

INT_PTR WINAPI DialogBoxParamA_language(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (!IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        g_launcher_proc = proc;
        proc = &launcher_proc;
    }
    return DialogBoxParamA(instance, name, parent, proc, param);
}

// Replaces an import of the game if it points where expected.
bool replace_iat(uintptr_t entry, const void* expected, void* function, const char* name) {
    if (*reinterpret_cast<const void* const*>(entry) != expected) {
        patch::log("skipped %s @ %08X: unexpected import", name, static_cast<unsigned>(entry));
        return false;
    }
    patch::write(entry, &function, sizeof function);
    return true;
}

}  // namespace

// Launcher controls added by other modules (created in their WM_INITDIALOG, which runs
// before ours) get their labels from [launcher] too.
void add_launcher_label(int id, const char* key) {
    g_other_labels.emplace_back(id, key);
}

// Launcher texts that change while the dialog is open (update_check.cpp's result line): the
// callback sets them again whenever the labels are set - at the start and on a language change.
void add_launcher_relabel(void (*relabel)(HWND dialog)) {
    g_relabels.push_back(relabel);
}

// A label of [launcher] in the chosen pack, or `fallback` (the English) when it has none.
std::wstring launcher_text(const char* key, const wchar_t* fallback) {
    if (g_current < 0) return fallback;
    const auto& labels = g_packs[g_current].launcher;
    const auto it = labels.find(key);
    return it != labels.end() && !it->second.empty() ? it->second : fallback;
}

// The chosen pack's code ("en" without packs).
std::string language_code() {
    return g_current >= 0 ? g_packs[g_current].code : "en";
}

// The chosen pack's folder, lang\<code>\ ("" without packs): maps_place.cpp's pages (pages.h) look there first.
std::string language_pack_folder() {
    return g_current >= 0 ? "lang\\" + g_packs[g_current].code + "\\" : "";
}

// The chosen pack's code page (1252 without packs).
unsigned language_codepage() {
    return g_current >= 0 ? g_packs[g_current].codepage : 1252;
}

// The chosen pack's copy of a game file (a path relative to the game folder or in it), or the
// path itself - for files LocoFix reads on its own, not through the game's imports.
std::string language_file(const std::string& path) {
    const std::string copy = redirect(path.c_str());
    return copy.empty() ? path : copy;
}

void install_language() {
    char test[8] = {};
    g_log_opens = GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1';
    g_folder = patch::game_folder();
    find_packs();
    if (g_packs.empty()) return;

    const std::string saved = saved_language();
    g_current = pack_index(saved);
    if (g_current < 0 && saved.empty()) {   // the system's language when there is a pack for it
        const LANGID system = PRIMARYLANGID(GetUserDefaultUILanguage());
        const char* code = system == LANG_POLISH ? "pl" : system == LANG_GERMAN ? "de" : system == LANG_HUNGARIAN ? "hu"
                         : system == LANG_RUSSIAN ? "ru" : system == LANG_CZECH ? "cs" : "en";
        g_current = pack_index(code);
    }
    if (g_current < 0) g_current = pack_index("en");
    if (g_current < 0) g_current = pack_index(root_language());
    if (g_current < 0) g_current = 0;
    patch::log("language: %s (code page %u)%s", g_packs[g_current].code.c_str(), g_packs[g_current].codepage,
               !saved.empty() && _stricmp(saved.c_str(), g_packs[g_current].code.c_str()) != 0 ? " - the saved pack is not there"
                                                                                               : "");

    replace_iat(IAT_CreateFileA, reinterpret_cast<const void*>(&CreateFileA),
                reinterpret_cast<void*>(&CreateFileA_language), "CreateFileA");
    replace_iat(IAT_GetPrivateProfileStringA, reinterpret_cast<const void*>(&GetPrivateProfileStringA),
                reinterpret_cast<void*>(&GetPrivateProfileStringA_language), "GetPrivateProfileStringA");
    replace_iat(IAT_GetPrivateProfileIntA, reinterpret_cast<const void*>(&GetPrivateProfileIntA),
                reinterpret_cast<void*>(&GetPrivateProfileIntA_language), "GetPrivateProfileIntA");
    replace_iat(IAT_DialogBoxParamA, reinterpret_cast<const void*>(&DialogBoxParamA),
                reinterpret_cast<void*>(&DialogBoxParamA_language), "DialogBoxParamA");
}
