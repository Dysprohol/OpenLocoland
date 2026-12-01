// The player's mods (docs/dev/mods.md): folders of <game>\mods with a mod.ini, whose tables change
// objects.res or add object types to it, with their names in each language and their place in the
// editor's palette.
//
// The game's own objects.res - the one Setup built - is never written. When LocoFix starts it reads that
// file and applies the mods to it (mods_merge.h: the order of the folders' names; a mod with an error or
// a conflict with an earlier one is left out whole), and when the game opens objects.res (CreateFileA,
// after the launcher) it gets mods\.merged\objects.res instead - written only when its bytes change. The
// launcher has a row for it: a box "Mods" (on by default; the registry's Mods next to the other options)
// and a line with the mods in use and how many were left out; unticked, the game opens its own file, as
// without mods. What was applied and why a mod was left out is in logs\mods.txt (written as the game
// opens objects.res, so it goes into a problem report), the short form in LocoFix.log.
//
// Names: a mod's lang\<code>\strings.ini (UTF-8, [Units] <nvid>=name) names the object types it added,
// in the chosen language or else English, else the name in its objects.tsv; the game and the editor ask
// strings.ini's [Units] through GetPrivateProfileStringA, so those keys are answered here. The palette
// (editor_panel.cpp) gets the new types from mods_palette(): the group and army of the mod's palette.tsv,
// the group MODS and army 0 by default.
#include "patch.h"

#include "mods.h"
#include "mods_merge.h"

#include <cstdio>
#include <map>

void add_launcher_label(int id, const char* key);                        // language.cpp
std::wstring launcher_text(const char* key, const wchar_t* fallback);    // language.cpp
void add_launcher_relabel(void (*relabel)(HWND dialog));                 // language.cpp
std::string language_code();                                             // language.cpp
unsigned language_codepage();                                            // language.cpp

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_GetPrivateProfileStringA = 0x475118;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr char REG_VALUE[] = "Mods";
constexpr int ID_RESOLUTION = 1001;
constexpr int ID_MODS = 1160;          // launcher_layout.cpp puts them in the game's part
constexpr int ID_MODS_STATUS = 1161;
constexpr int ROW_Y = 236;        // dialog units: under the options' graphics row (options.cpp, 222); launcher_layout.cpp moves it
constexpr int ROW_HEIGHT = 14;    // dialog units added to the launcher (update_check.cpp's rows follow at 250)
constexpr char MERGED[] = "mods\\.merged\\objects.res";

struct Mod {
    std::string folder;
    std::string name;   // mod.ini's name= (UTF-8), else the folder
    std::string line;   // the report's line
    bool applied = false;
    std::vector<int> objects;
};

struct ObjectName {
    std::string chosen, english;   // UTF-8, from the mod's strings.ini of the chosen language and of English
    std::string own;               // CP1251, objects.tsv's name
    std::string folder;
};

std::string g_folder;   // the game folder, with a trailing backslash
bool g_enabled = true;  // the launcher's box
std::vector<Mod> g_mods;
std::string g_merged;   // objects.res with the mods; empty when no mod applies
std::string g_problem;  // objects.res could not be read
std::map<int, ObjectName> g_names;
std::vector<ModPaletteObject> g_palette;

bool read_enabled() {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return true;
    DWORD value = 1, size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, REG_VALUE, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r != ERROR_SUCCESS || type != REG_DWORD || value != 0;
}

void save_enabled() {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    const DWORD value = g_enabled;
    RegSetValueExA(key, REG_VALUE, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof value);
    RegCloseKey(key);
}

std::wstring wide(const std::string& s, unsigned codepage) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(codepage, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(codepage, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w, unsigned codepage) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(codepage, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(codepage, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

// [Units] of a mod's lang\<code>\strings.ini (UTF-8): nvid -> name.
std::map<int, std::string> read_units(const std::string& path) {
    std::map<int, std::string> out;
    std::string text, section;
    if (!mods_merge::read_file(path, text)) return out;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        const std::string line = mods_merge::trim(text.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == ';') continue;
        if (line[0] == '[') {
            section = mods_merge::lower(line);
            continue;
        }
        const size_t eq = line.find('=');
        long long nvid = 0;
        if (section == "[units]" && eq != std::string::npos && mods_merge::parse_int(line.substr(0, eq), nvid))
            out[static_cast<int>(nvid)] = mods_merge::trim(line.substr(eq + 1));
    }
    return out;
}

// A mod's palette.tsv: nvid, group (empty: GroupMods), army.
void read_palette(const Mod& mod, const std::string& path) {
    std::map<int, std::pair<std::string, int>> rows;
    mods_merge::Tsv tsv;
    std::string why;
    if (mods_merge::is_file(path + "\\palette.tsv") && mods_merge::read_tsv(path + "\\palette.tsv", "palette.tsv", tsv, why)) {
        const auto at = [&](const char* c) {
            return static_cast<int>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin());
        };
        const int n = at("nvid"), g = at("group"), a = at("army");
        for (const auto& [line, cells] : tsv.rows) {
            long long nvid = 0, army = 0;
            if (n >= static_cast<int>(cells.size()) || !mods_merge::parse_int(cells[n], nvid)) continue;
            const std::string group = g < static_cast<int>(cells.size()) ? mods_merge::trim(cells[g]) : "";
            if (a < static_cast<int>(cells.size()) && !mods_merge::parse_int(cells[a], army)) army = 0;
            rows[static_cast<int>(nvid)] = {group, static_cast<int>(army)};
        }
    } else if (!why.empty()) {
        patch::log("mods: %s - %s", mod.folder.c_str(), why.c_str());
    }
    for (int nvid : mod.objects) {
        const auto row = rows.find(nvid);
        const ObjectName& name = g_names[nvid];
        std::string english = !name.english.empty() ? name.english
                            : !name.own.empty()     ? narrow(wide(name.own, 1251), CP_UTF8)
                                                    : mod.folder + " " + std::to_string(nvid);
        g_palette.push_back({nvid, row != rows.end() && !row->second.first.empty() ? row->second.first : "GroupMods",
                             row != rows.end() ? (std::max)(0, (std::min)(3, row->second.second)) : 0, english});
    }
}

void merge() {
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(g_folder + "objects.res", data)) {
        g_problem = "the game's objects.res cannot be read";
        return;
    }
    if (!mods_merge::read_res(data, res, why)) {
        g_problem = "the game's objects.res: " + why;
        return;
    }
    const std::vector<mods_merge::ModResult> results = mods_merge::apply_mods(res, g_folder + "mods");
    bool any = false;
    for (const mods_merge::ModResult& r : results) {
        Mod m;
        m.folder = r.folder;
        m.line = r.line;
        m.applied = r.applied;
        m.objects = r.objects;
        const auto ini = mods_merge::read_mod_ini(g_folder + "mods\\" + r.folder + "\\mod.ini");
        const auto name = ini.find("name");
        m.name = name != ini.end() && !name->second.empty() ? name->second : r.folder;
        g_mods.push_back(m);
        any = any || r.applied;
    }
    if (any) g_merged = mods_merge::write_res(res);
    for (const Mod& m : g_mods) {
        if (!m.applied) continue;
        const std::string path = g_folder + "mods\\" + m.folder;
        const auto chosen = read_units(path + "\\lang\\" + language_code() + "\\strings.ini");
        const auto english = read_units(path + "\\lang\\en\\strings.ini");
        for (int nvid : m.objects) {
            ObjectName& n = g_names[nvid];
            n.folder = m.folder;
            const auto c = chosen.find(nvid), e = english.find(nvid);
            if (c != chosen.end()) n.chosen = c->second;
            if (e != english.end()) n.english = e->second;
            for (const mods_merge::Object& ob : res.objects)
                if (ob.nvid == nvid) n.own = ob.name;
        }
        read_palette(m, path);
    }
}

bool in_use() { return g_enabled && !g_merged.empty(); }

// mods\.merged\objects.res with the merged bytes (written only when they differ); false when it fails.
bool write_merged() {
    static int done = 0;   // 1 written or the same, -1 failed
    if (done) return done > 0;
    const std::string path = g_folder + MERGED;
    std::string old;
    if (mods_merge::read_file(path, old) && old == g_merged) {
        done = 1;
        return true;
    }
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);
    const std::string dir = g_folder + "mods\\.merged";
    CreateDirectoryA(dir.c_str(), nullptr);
    SetFileAttributesA(dir.c_str(), FILE_ATTRIBUTE_HIDDEN);
    const std::string temp = path + ".new";
    FILE* f = std::fopen(temp.c_str(), "wb");
    const bool written = f && std::fwrite(g_merged.data(), 1, g_merged.size(), f) == g_merged.size();
    if (f) std::fclose(f);
    if (!written || !MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(temp.c_str());
        patch::log("mods: %s could not be written - the game's own objects.res is used", MERGED);
        done = -1;
        return false;
    }
    done = 1;
    return true;
}

// logs\mods.txt: what each mod folder gave, as the game opens objects.res.
void write_report(bool used) {
    FILE* f = std::fopen((patch::log_folder() + "mods.txt").c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "Mods of this game - the folders of mods\\ with a mod.ini, in the order they are applied.\r\n");
    if (!g_problem.empty()) std::fprintf(f, "None applied: %s.\r\n", g_problem.c_str());
    else if (g_mods.empty()) std::fprintf(f, "No mods.\r\n");
    else std::fprintf(f, "The launcher's box Mods is %s; the game %s.\r\n", g_enabled ? "ticked" : "not ticked",
                      used ? "uses " "mods\\.merged\\objects.res" : "uses its own objects.res");
    for (const Mod& m : g_mods) std::fprintf(f, "%s: %s\r\n", m.folder.c_str(), m.line.c_str());
    for (const auto& [nvid, n] : g_names)
        std::fprintf(f, "object %d of %s: %s\r\n", nvid, n.folder.c_str(),
                     !n.chosen.empty() ? n.chosen.c_str() : !n.english.empty() ? n.english.c_str() : "(no name in its lang\\)");
    std::fclose(f);
}

// ---- files ----

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
CreateFileA_t g_create_file = nullptr;   // options.cpp's hook, or the one before it

bool is_objects_res(const char* name) {
    if (!name) return false;
    std::string p = name;
    for (char& c : p)
        if (c == '/') c = '\\';
    if (p.size() > 1 && (p[1] == ':' || (p[0] == '\\' && p[1] == '\\'))) {
        if (_strnicmp(p.c_str(), g_folder.c_str(), g_folder.size()) != 0) return false;
        p = p.substr(g_folder.size());
    }
    while (p.compare(0, 2, ".\\") == 0) p.erase(0, 2);
    return _stricmp(p.c_str(), "objects.res") == 0;
}

HANDLE WINAPI CreateFileA_mods(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                               DWORD flags, HANDLE template_file) {
    if (disposition == OPEN_EXISTING && is_objects_res(name)) {
        const bool used = in_use() && write_merged();
        static bool told = false;
        if (!told) {
            told = true;
            write_report(used);
            int applied = 0;
            for (const Mod& m : g_mods) applied += m.applied;
            patch::log("mods: the game opens %s (%d of %u mods applied%s)", used ? MERGED : "its own objects.res", applied,
                       static_cast<unsigned>(g_mods.size()), g_enabled ? "" : ", off in the launcher");
        }
        if (used) return g_create_file((g_folder + MERGED).c_str(), access, share, security, disposition, flags, template_file);
    }
    return g_create_file(name, access, share, security, disposition, flags, template_file);
}

using GetString_t = DWORD(WINAPI*)(LPCSTR, LPCSTR, LPCSTR, LPSTR, DWORD, LPCSTR);
GetString_t g_get_string = nullptr;

bool is_strings_ini(const char* file) {
    if (!file) return false;
    const size_t n = std::strlen(file);
    return n >= 11 && _stricmp(file + n - 11, "strings.ini") == 0 && (n == 11 || file[n - 12] == '\\' || file[n - 12] == '/');
}

DWORD WINAPI GetPrivateProfileStringA_mods(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR file) {
    if (in_use() && app && key && out && size > 0 && _stricmp(app, "Units") == 0 && is_strings_ini(file)) {
        long long nvid = 0;
        const auto it = mods_merge::parse_int(key, nvid) ? g_names.find(static_cast<int>(nvid)) : g_names.end();
        if (it != g_names.end()) {
            const ObjectName& n = it->second;
            const std::string text = !n.chosen.empty()  ? narrow(wide(n.chosen, CP_UTF8), language_codepage())
                                   : !n.english.empty() ? narrow(wide(n.english, CP_UTF8), language_codepage())
                                                        : n.own;
            if (!text.empty()) {
                const DWORD copied = (std::min)(static_cast<DWORD>(text.size()), size - 1);
                std::memcpy(out, text.data(), copied);
                out[copied] = '\0';
                return copied;
            }
        }
    }
    return g_get_string(app, key, def, out, size, file);
}

// ---- launcher ----

using DialogBoxParamA_t = INT_PTR(WINAPI*)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM);
DialogBoxParamA_t g_dialog_box = nullptr;
DLGPROC g_launcher_proc = nullptr;

RECT dialog_rect(HWND dialog, int x, int y, int w, int h) {
    RECT r = {x, y, x + w, y + h};
    MapDialogRect(dialog, &r);
    return r;
}

void move_down(HWND dialog, int id, int dy) {
    HWND control = GetDlgItem(dialog, id);
    if (!control) return;
    RECT r;
    GetWindowRect(control, &r);
    MapWindowPoints(nullptr, dialog, reinterpret_cast<POINT*>(&r), 2);
    SetWindowPos(control, nullptr, r.left, r.top + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

// The line beside the box: the mods in use by their names, and how many were left out.
std::wstring status_text() {
    int left_out = 0;
    std::wstring names;
    for (const Mod& m : g_mods) {
        if (m.applied) names += (names.empty() ? L"" : L", ") + wide(m.name, CP_UTF8);
        else if (m.line.compare(0, 10, "not loaded") == 0) ++left_out;
    }
    std::wstring text = names.empty() && !left_out ? launcher_text("mods_none", L"none in use") : names;
    if (left_out) {
        std::wstring failed = launcher_text("mods_failed", L"%1 not loaded - see logs\\mods.txt");
        const size_t at = failed.find(L"%1");
        if (at != std::wstring::npos) failed.replace(at, 2, std::to_wstring(left_out));
        text += (text.empty() ? L"" : L"; ") + failed;
    }
    return text;
}

void relabel(HWND dialog) {
    if (GetDlgItem(dialog, ID_MODS_STATUS)) SetDlgItemTextW(dialog, ID_MODS_STATUS, status_text().c_str());
}

void add_row(HWND dialog) {
    if (!GetDlgItem(dialog, ID_RESOLUTION)) return;
    const RECT row = dialog_rect(dialog, 0, 0, 0, ROW_HEIGHT);
    move_down(dialog, IDOK, row.bottom);
    move_down(dialog, IDCANCEL, row.bottom);
    RECT w;
    GetWindowRect(dialog, &w);
    SetWindowPos(dialog, nullptr, 0, 0, w.right - w.left, w.bottom - w.top + row.bottom, SWP_NOMOVE | SWP_NOZORDER);
    const HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog, GWLP_HINSTANCE));
    const WPARAM font = SendMessageW(dialog, WM_GETFONT, 0, 0);
    RECT r = dialog_rect(dialog, 7, ROW_Y, 50, 10);
    HWND box = CreateWindowExW(0, L"BUTTON", L"Mods", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, r.left, r.top,
                               r.right - r.left, r.bottom - r.top, dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_MODS)),
                               instance, nullptr);
    SendMessageW(box, WM_SETFONT, font, FALSE);
    SendMessageW(box, BM_SETCHECK, g_enabled ? BST_CHECKED : BST_UNCHECKED, 0);
    r = dialog_rect(dialog, 60, ROW_Y + 1, 120, 9);
    HWND line = CreateWindowExW(0, L"STATIC", status_text().c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS,
                                r.left, r.top, r.right - r.left, r.bottom - r.top, dialog,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_MODS_STATUS)), instance, nullptr);
    SendMessageW(line, WM_SETFONT, font, FALSE);
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == IDOK && GetDlgItem(dialog, ID_MODS)) {
        g_enabled = IsDlgButtonChecked(dialog, ID_MODS) == BST_CHECKED;
        save_enabled();
        patch::log("mods: %s in the launcher", g_enabled ? "on" : "off");
    }
    const INT_PTR result = g_launcher_proc(dialog, m, w, l);
    if (m == WM_INITDIALOG) add_row(dialog);
    return result;
}

INT_PTR WINAPI DialogBoxParamA_mods(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (!IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        g_launcher_proc = proc;
        proc = &launcher_proc;
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

}  // namespace

std::vector<ModPaletteObject> mods_palette() {
    return in_use() ? g_palette : std::vector<ModPaletteObject>();
}

// After options.cpp: takes its CreateFileA and DialogBoxParamA entries (and language.cpp's
// GetPrivateProfileStringA) and calls them in turn; restart.cpp, update_check.cpp and report.cpp take
// the launcher after it, so their rows and buttons come under this row.
void install_mods() {
    g_folder = patch::game_folder();
    g_enabled = read_enabled();
    merge();
    for (const Mod& m : g_mods) patch::log("mods: %s: %s", m.folder.c_str(), m.line.c_str());
    if (!g_problem.empty()) patch::log("mods: %s - no mods", g_problem.c_str());

    g_create_file = *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA);
    void* create_file = reinterpret_cast<void*>(&CreateFileA_mods);
    patch::write(IAT_CreateFileA, &create_file, sizeof create_file);
    g_get_string = *reinterpret_cast<GetString_t*>(IAT_GetPrivateProfileStringA);
    void* get_string = reinterpret_cast<void*>(&GetPrivateProfileStringA_mods);
    patch::write(IAT_GetPrivateProfileStringA, &get_string, sizeof get_string);
    g_dialog_box = *reinterpret_cast<DialogBoxParamA_t*>(IAT_DialogBoxParamA);
    void* dialog_box = reinterpret_cast<void*>(&DialogBoxParamA_mods);
    patch::write(IAT_DialogBoxParamA, &dialog_box, sizeof dialog_box);
    add_launcher_label(ID_MODS, "mods");
    add_launcher_relabel(&relabel);
}
