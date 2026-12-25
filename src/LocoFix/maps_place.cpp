// Where a player's map lies (docs/dev/maps-folders.md): maps\<name>\... is the map's name and address everywhere -
// in its files, the lists, the match - and its folder lies in maps\custom_maps\<name>\ when it is there, else (a map
// not moved yet) at maps\<name>\. The rules are maps_place.h's; here the folders of custom_maps\ kept in memory and
// the two ways a path reaches the disk:
//  - the exe's two imports that can carry a map's path: CreateFileA (every open of the engine: the .map, the .vid,
//    the scripts and their includes, the scripts' FOpen / FCreate) and MoveFileA (Level_Save's rename of the level's
//    file aside). Installed after the language pack's hook and before options', mods' and the scripts' check: those
//    see the name's path; the pack's redirect and Windows see the folder's;
//  - LocoFix's own calls of Windows' file functions: LocoFix.dll's own import table (the entries of hook_own_imports),
//    so every one of its calls is placed and none can be missed - the ...A calls, and the wide ones with them, which
//    include the C runtime's fopen (linked in, it ends in CreateFileW). A wide path is placed through the system's
//    code page (a path it cannot spell is left as it is: no map's folder can have such a name). Not through it: a
//    file name handed to another DLL, which opens the file itself - SHFileOperationW (custom_maps.cpp's Recycle Bin)
//    and WIC (map_picture.cpp's map picture, editor_ground.cpp's and mods.cpp's pictures of a map's own mod) place
//    their path by hand (maps_place_path). tools/test_file_calls.py holds the list of such calls and of the kernel32
//    imports left unhooked, with the reason for each, and fails on a new one.
// A new folder directly in maps\ of a name a player's map may have - made (CreateDirectoryA) or moved in (MoveFileA,
// MoveFileExA) where neither place has it - is made in custom_maps\: a new map, a Save As, a Rename, an import, a
// zip's map all land there, their paths still maps\<name>\....
// The same two hooks hand out the numbered pages put together in one file a family (pages.h, changes.md 667): an open
// of maps\menu41.txt, maps\editor_help\edithelp8.txt ... that is not there as a file gets the page from
// lang\<code>\maps\menu.txt (the chosen pack's, the exe's opens) or maps\menu.txt, as a temporary file of its bytes.
#include "patch.h"
#include "maps_place.h"
#include "pages.h"
#include "custom_maps.h"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <string>
#include <vector>

std::string language_pack_folder();   // language.cpp: lang\<code>\ of the chosen pack, "" without packs

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_MoveFileA = 0x4750ec;
constexpr const char* FOLDER = "maps\\custom_maps";
// The marks of a folder of the game's at the old place: such a folder keeps its paths whatever custom_maps\ holds
// (the editor's scratch, a match map without enemies, a players' campaign at the old place).
constexpr const char* GAME_MARKS[] = {"editor_new.txt", "pvp_only.txt", "campaign.ini"};

std::shared_mutex g_lock;   // the engine's thread, the script check's, the editor's
maps_place::Places g_places;
std::string g_root;         // the game folder without its last backslash
bool g_log_places = false;  // test mode: every placed path once in LocoFix.log
std::set<std::string> g_said;
std::mutex g_said_lock;

// Windows' own functions (kernel32), for this file's calls and as the hooks' end.
struct Real {
    decltype(&CreateFileA) create_file = &CreateFileA;
    decltype(&GetFileAttributesA) attributes = &GetFileAttributesA;
    decltype(&GetFileAttributesExA) attributes_ex = &GetFileAttributesExA;
    decltype(&FindFirstFileA) find_first = &FindFirstFileA;
    decltype(&DeleteFileA) delete_file = &DeleteFileA;
    decltype(&RemoveDirectoryA) remove_directory = &RemoveDirectoryA;
    decltype(&CreateDirectoryA) create_directory = &CreateDirectoryA;
    decltype(&MoveFileA) move_file = &MoveFileA;
    decltype(&MoveFileExA) move_file_ex = &MoveFileExA;
    decltype(&CopyFileA) copy_file = &CopyFileA;
    decltype(&SetFileAttributesA) set_attributes = &SetFileAttributesA;
    decltype(&CreateFileW) create_file_w = &CreateFileW;
    decltype(&FindFirstFileW) find_first_w = &FindFirstFileW;
    decltype(&FindFirstFileExW) find_first_ex_w = &FindFirstFileExW;
    decltype(&DeleteFileW) delete_file_w = &DeleteFileW;
    decltype(&MoveFileExW) move_file_ex_w = &MoveFileExW;
    decltype(&RemoveDirectoryW) remove_directory_w = &RemoveDirectoryW;
    decltype(&CreateDirectoryW) create_directory_w = &CreateDirectoryW;
    decltype(&SetFileAttributesW) set_attributes_w = &SetFileAttributesW;
    decltype(&GetFileAttributesW) attributes_w = &GetFileAttributesW;
    decltype(&GetFileAttributesExW) attributes_ex_w = &GetFileAttributesExW;
    decltype(&CreateFile2) create_file_2 = &CreateFile2;
    decltype(&CopyFileW) copy_file_w = &CopyFileW;
    decltype(&FindFirstFileExA) find_first_ex = &FindFirstFileExA;
} g_real;   // filled before the import table is changed (install_maps_place)

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using MoveFileA_t = BOOL(WINAPI*)(LPCSTR, LPCSTR);
CreateFileA_t g_exe_create_file = nullptr;   // the exe's chain inside this hook: the language pack's, or Windows'
MoveFileA_t g_exe_move_file = nullptr;

bool is_dir(const std::string& path) {
    const DWORD a = g_real.attributes(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// The name of a folder of custom_maps\ as the ...A calls see it, or empty when the system's code page cannot spell it
// (the engine cannot reach such a folder; custom_maps.cpp lists it with its reason).
std::string ansi(const wchar_t* name) {
    BOOL lost = FALSE;
    const int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, name, -1, nullptr, 0, nullptr, &lost);
    if (n <= 1 || lost) return "";
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, name, -1, &out[0], n, nullptr, &lost);
    out.resize(static_cast<size_t>(n - 1));
    return lost ? "" : out;
}

// A name of custom_maps\ the game's paths may go to: not a game's name (maps_place.h), and its old place not a folder
// marked as the game's.
bool takes(const std::string& name) {
    if (name.empty() || maps_place::game_name(name)) return false;
    for (const char* mark : GAME_MARKS)
        if (g_real.attributes(("maps\\" + name + "\\" + mark).c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    return true;
}

std::vector<std::string> folders_in(const wchar_t* pattern) {   // the subfolders' names (those the code page spells)
    std::vector<std::string> names;
    WIN32_FIND_DATAW f;
    const HANDLE h = g_real.find_first_w(pattern, &f);
    if (h == INVALID_HANDLE_VALUE) return names;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L".."))
            continue;
        const std::string n = ansi(f.cFileName);
        if (!n.empty()) names.push_back(n);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return names;
}

std::vector<std::string> read_places() {
    std::vector<std::string> names;
    for (const std::string& n : folders_in(L"maps\\custom_maps\\*"))
        if (takes(n)) names.push_back(n);
    return names;
}

// The campaigns of custom_story\ a path maps\<campaign>\... goes to: those with a campaign.ini, of no game's name, whose
// old place holds no player's map of that name not moved yet (maps\<name>\<name>.map stays its own).
std::vector<std::string> read_stories() {
    std::vector<std::string> names;
    for (const std::string& n : folders_in(L"maps\\custom_story\\*"))
        if (!maps_place::game_name(n) &&
            g_real.attributes(("maps\\custom_story\\" + n + "\\campaign.ini").c_str()) != INVALID_FILE_ATTRIBUTES &&
            g_real.attributes(("maps\\" + n + "\\" + n + ".map").c_str()) == INVALID_FILE_ATTRIBUTES)
            names.push_back(n);
    return names;
}

std::string placed(const std::string& path) {
    std::shared_lock<std::shared_mutex> l(g_lock);
    return maps_place::place(path, g_places, g_root);
}

// Test mode (LOCOFIX_TEST=1; nothing of it otherwise): every path of maps\<name>\... a file call carries, once each -
// "maps place: <path> -> <folder's path>" when it is placed, "maps place: kept <path>" when it is not - so a run lists
// every redirect and every open under maps\ that was left alone. And the cost: the hooked calls counted and the time
// spent placing them, said at each open of a level's .map by the engine (the difference of two lines is one load's).
std::atomic<unsigned long long> g_calls{0}, g_placed{0}, g_place_ticks{0};
std::atomic<unsigned long long> g_again{0}, g_again_ticks{0};   // look_again: the failed opens looked at once more

void say(const std::string& from, const std::string& to) {
    if (!g_log_places) return;
    maps_place::Parts p;
    if (from == to && !maps_place::parts(from, g_root, p)) return;   // not under maps\: nothing to say
    {
        std::lock_guard<std::mutex> l(g_said_lock);
        if (!g_said.insert((from == to ? "=" : ">") + maps_place::key(from)).second) return;
    }
    if (from == to) patch::log("maps place: kept %s", from.c_str());
    else patch::log("maps place: %s -> %s", from.c_str(), to.c_str());
}

std::string place_said(const char* path) {
    if (!path) return "";
    if (!g_log_places) return placed(path);
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    const std::string to = placed(path);
    QueryPerformanceCounter(&b);
    ++g_calls;
    if (to != path) ++g_placed;
    g_place_ticks += static_cast<unsigned long long>(b.QuadPart - a.QuadPart);
    say(path, to);
    return to;
}

void log_cost(const char* when, const char* what) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    const double ms = 1000.0 / static_cast<double>(f.QuadPart);
    patch::log("maps place: %s %s - %llu file calls placed so far (%llu redirected), %.2f ms placing them; "
               "%llu failed opens looked at again, %.2f ms",
               when, what, g_calls.load(), g_placed.load(), ms * static_cast<double>(g_place_ticks.load()), g_again.load(),
               ms * static_cast<double>(g_again_ticks.load()));
}

void say_cost(const char* opened) {
    if (!g_log_places || !opened) return;
    const size_t n = std::strlen(opened);
    if (n < 4 || _stricmp(opened + n - 4, ".map") != 0) return;
    log_cost("the engine opens", opened);
}

// ---- the pages put together (pages.h) ----

std::mutex g_pages_lock;
struct Merged {
    FILETIME time{};
    DWORD size = 0;
    bool read = false;
    std::string data;
};
std::map<std::string, Merged> g_merged;   // by the file's path; read again when its time or size changed
std::atomic<unsigned> g_page_files{0};

// The page `page` of the merged file `file` (a full path): true and its bytes in `out` when the file has it.
bool merged_page(const std::string& file, const std::string& page, std::string& out) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!g_real.attributes_ex(file.c_str(), GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    std::lock_guard<std::mutex> l(g_pages_lock);
    Merged& m = g_merged[file];
    if (!m.read || CompareFileTime(&m.time, &a.ftLastWriteTime) != 0 || m.size != a.nFileSizeLow) {
        const HANDLE f = g_real.create_file(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                            OPEN_EXISTING, 0, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        std::string data(a.nFileSizeLow, '\0');
        DWORD got = 0;
        if (!data.empty() && !ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr)) got = 0;
        CloseHandle(f);
        data.resize(got);
        m.data = std::move(data);
        m.time = a.ftLastWriteTime;
        m.size = a.nFileSizeLow;
        m.read = true;
    }
    return pages::find(m.data, page, out);
}

// A temporary file of `data`, open for reading and writing at its start, gone when it is closed (a write of the
// game's goes into it and is lost: the pages are never written by the game). Windows' temporary folder, else logs\.
HANDLE page_handle(const std::string& data) {
    char folder[MAX_PATH + 1] = {};
    const DWORD n = GetTempPathA(MAX_PATH, folder);
    const std::string places[] = {n > 0 && n < MAX_PATH ? std::string(folder) : std::string(),
                                  (g_root.empty() ? std::string() : g_root + "\\") + "logs\\"};
    for (const std::string& place : places) {
        if (place.empty()) continue;
        const std::string path = place + "olpage" + std::to_string(GetCurrentProcessId()) + "_" +
                                 std::to_string(++g_page_files) + ".tmp";
        const HANDLE h = g_real.create_file(path.c_str(), GENERIC_READ | GENERIC_WRITE,
                                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_NEW,
                                            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        DWORD wrote = 0;
        if ((!data.empty() && (!WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &wrote, nullptr) ||
                               wrote != data.size())) ||
            SetFilePointer(h, 0, nullptr, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
            CloseHandle(h);
            continue;
        }
        return h;
    }
    return INVALID_HANDLE_VALUE;
}

// An open of a page by its own name (pages.h family) that is not there as a file: the page from the chosen pack's
// merged file (`pack`: the exe's opens, which the pack's copies answered before) or the game folder's. `served`
// false when it is not such an open, the file itself is there, or no merged file has the page - the call goes on.
HANDLE serve_page(const char* name, DWORD disposition, bool pack, bool& served) {
    served = false;
    if (!name || disposition != OPEN_EXISTING) return INVALID_HANDLE_VALUE;
    std::string rel = name;
    if (!g_root.empty() && rel.size() > g_root.size() + 1 && _strnicmp(rel.c_str(), g_root.c_str(), g_root.size()) == 0 &&
        (rel[g_root.size()] == '\\' || rel[g_root.size()] == '/'))
        rel = rel.substr(g_root.size() + 1);
    std::string merged, page;
    if (!pages::family(rel, merged, page)) return INVALID_HANDLE_VALUE;
    if (g_real.attributes(name) != INVALID_FILE_ATTRIBUTES) return INVALID_HANDLE_VALUE;   // the file itself: as it is
    const std::string base = g_root.empty() ? "" : g_root + "\\";
    const std::string folder = pack ? language_pack_folder() : "";
    if (!folder.empty() && g_real.attributes((base + folder + rel).c_str()) != INVALID_FILE_ATTRIBUTES)
        return INVALID_HANDLE_VALUE;   // the pack's own file of the page (a player's): language.cpp sends the open there
    std::string data, from;
    if (!folder.empty() && merged_page(base + folder + merged, page, data)) from = folder + merged;
    else if (merged_page(base + merged, page, data)) from = merged;
    else return INVALID_HANDLE_VALUE;
    const HANDLE h = page_handle(data);
    if (h == INVALID_HANDLE_VALUE) {
        patch::log("pages: %s from %s - no temporary file could be made (error %lu)", name, from.c_str(), GetLastError());
        return h;
    }
    served = true;
    if (g_log_places) {
        std::lock_guard<std::mutex> l(g_said_lock);
        if (g_said.insert("p" + maps_place::key(rel) + (pack ? "1" : "0")).second)
            patch::log("pages: %s read from %s", rel.c_str(), from.c_str());
    }
    return h;
}

// A path maps\<name>\... not sent anywhere whose folder is in custom_maps\ after all (copied there by hand since the
// last look, before the folder watch said so): the set is read again. The path's place now, or empty.
std::string look_once_more(const char* path);

std::string look_again(const char* path) {
    if (!g_log_places) return look_once_more(path);
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    const std::string to = look_once_more(path);
    QueryPerformanceCounter(&b);
    ++g_again;
    g_again_ticks += static_cast<unsigned long long>(b.QuadPart - a.QuadPart);
    return to;
}

std::string look_once_more(const char* path) {
    if (!path) return "";
    maps_place::Parts p;
    const std::string s = path;
    if (!maps_place::parts(s, g_root, p)) return "";
    const std::string name = s.substr(p.name_at, p.name_len);
    if (maps_place_custom(name) || !takes(name) || !is_dir(std::string(FOLDER) + "\\" + name)) return "";
    maps_place_refresh();
    const std::string to = place_said(path);
    return to != s ? to : "";
}

bool missing(DWORD e) { return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND; }

// A new folder directly in maps\ (folder_only) found at neither place: the name taken into the set, and its place in
// custom_maps\ given (custom_maps\ made when missing). Empty for any other path.
std::string fresh(const char* path) {
    std::string name;
    if (!path || !maps_place::folder_only(path, name, g_root) || maps_place_custom(name) || !takes(name)) return "";
    if (g_real.attributes(path) != INVALID_FILE_ATTRIBUTES) return "";   // at the old place: stays there
    g_real.create_directory((g_root.empty() ? std::string(FOLDER) : g_root + "\\" + FOLDER).c_str(), nullptr);
    maps_place_added(name);
    return place_said(path);
}

void after_removal(const char* path) {
    std::string name;
    if (path && maps_place::folder_only(path, name, g_root) && maps_place_custom(name)) maps_place_refresh();
}

// ---- LocoFix's own calls (its import table) ----

HANDLE WINAPI own_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                              DWORD flags, HANDLE template_file) {
    bool served = false;
    const HANDLE page = serve_page(name, disposition, false, served);   // the game folder's page (the English)
    if (served) return page;
    const std::string to = place_said(name);
    HANDLE h = g_real.create_file(name ? to.c_str() : nullptr, access, share, security, disposition, flags, template_file);
    if (h == INVALID_HANDLE_VALUE && name && to == name) {
        const DWORD e = GetLastError();
        const std::string again = missing(e) ? look_again(name) : "";
        if (!again.empty()) return g_real.create_file(again.c_str(), access, share, security, disposition, flags, template_file);
        SetLastError(e);
    }
    return h;
}

DWORD WINAPI own_GetFileAttributesA(LPCSTR name) {
    const std::string to = place_said(name);
    const DWORD a = g_real.attributes(name ? to.c_str() : nullptr);
    if (a == INVALID_FILE_ATTRIBUTES && name && to == name) {
        const DWORD e = GetLastError();
        const std::string again = missing(e) ? look_again(name) : "";
        if (!again.empty()) return g_real.attributes(again.c_str());
        SetLastError(e);
    }
    return a;
}

BOOL WINAPI own_GetFileAttributesExA(LPCSTR name, GET_FILEEX_INFO_LEVELS level, LPVOID info) {
    const std::string to = place_said(name);
    return g_real.attributes_ex(name ? to.c_str() : nullptr, level, info);
}

HANDLE WINAPI own_FindFirstFileA(LPCSTR name, LPWIN32_FIND_DATAA data) {
    const std::string to = place_said(name);
    return g_real.find_first(name ? to.c_str() : nullptr, data);
}

BOOL WINAPI own_DeleteFileA(LPCSTR name) {
    const std::string to = place_said(name);
    return g_real.delete_file(name ? to.c_str() : nullptr);
}

BOOL WINAPI own_RemoveDirectoryA(LPCSTR name) {
    const std::string to = place_said(name);
    const BOOL ok = g_real.remove_directory(name ? to.c_str() : nullptr);
    if (ok) after_removal(name);
    return ok;
}

BOOL WINAPI own_CreateDirectoryA(LPCSTR name, LPSECURITY_ATTRIBUTES security) {
    std::string to = fresh(name);
    if (to.empty()) to = place_said(name);
    return g_real.create_directory(name ? to.c_str() : nullptr, security);
}

std::string move_target(LPCSTR from, LPCSTR to) {   // a folder moved in as a new map's: into custom_maps\ (fresh)
    if (from && to && is_dir(placed(from))) {
        const std::string f = fresh(to);
        if (!f.empty()) return f;
    }
    return place_said(to);
}

BOOL WINAPI own_MoveFileA(LPCSTR from, LPCSTR to) {
    const std::string a = place_said(from), b = move_target(from, to);
    const BOOL ok = g_real.move_file(from ? a.c_str() : nullptr, to ? b.c_str() : nullptr);
    if (ok) after_removal(from);
    return ok;
}

BOOL WINAPI own_MoveFileExA(LPCSTR from, LPCSTR to, DWORD flags) {
    const std::string a = place_said(from), b = move_target(from, to);
    const BOOL ok = g_real.move_file_ex(from ? a.c_str() : nullptr, to ? b.c_str() : nullptr, flags);
    if (ok) after_removal(from);
    return ok;
}

BOOL WINAPI own_CopyFileA(LPCSTR from, LPCSTR to, BOOL fail_if_there) {
    const std::string a = place_said(from), b = place_said(to);
    return g_real.copy_file(from ? a.c_str() : nullptr, to ? b.c_str() : nullptr, fail_if_there);
}

BOOL WINAPI own_SetFileAttributesA(LPCSTR name, DWORD attributes) {
    const std::string to = place_said(name);
    return g_real.set_attributes(name ? to.c_str() : nullptr, attributes);
}

// The wide calls: the path through the system's code page, placed as above, back to wide. `fresh_dir`: a new folder
// directly in maps\ goes to custom_maps\ (fresh). A path the code page cannot spell, or without "maps", as it is.
struct Wide {
    std::string ansi;   // the path in the code page ("" when it is left as it is)
    std::wstring path;  // what Windows is given
    LPCWSTR given = nullptr;
    LPCWSTR c() const { return given ? path.c_str() : nullptr; }
};
Wide wide_place(LPCWSTR p, bool fresh_dir = false, LPCWSTR moved_from = nullptr) {
    Wide w;
    if (!p) return w;
    w.given = p;
    w.path = p;
    bool maps = false;   // the quick look: no "maps" in it, nothing to place
    for (const wchar_t* s = p; *s && !maps; ++s)
        maps = (s[0] | 0x20) == L'm' && (s[1] | 0x20) == L'a' && (s[2] | 0x20) == L'p' && (s[3] | 0x20) == L's';
    if (!maps) return w;
    const std::string a = ansi(p);
    if (a.empty()) return w;
    std::string to;
    if (fresh_dir) to = fresh(a.c_str());
    if (to.empty() && moved_from) {
        const std::string from = ansi(moved_from);
        if (!from.empty() && is_dir(placed(from))) to = fresh(a.c_str());
    }
    if (to.empty()) to = place_said(a.c_str());
    if (to == a) return w;
    w.ansi = a;
    const int n = MultiByteToWideChar(CP_ACP, 0, to.c_str(), -1, nullptr, 0);
    if (n <= 1) return w;
    w.path.assign(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_ACP, 0, to.c_str(), -1, &w.path[0], n);
    w.path.resize(static_cast<size_t>(n - 1));
    return w;
}

HANDLE WINAPI own_CreateFileW(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                              DWORD flags, HANDLE template_file) {
    const Wide w = wide_place(name);
    HANDLE h = g_real.create_file_w(w.c(), access, share, security, disposition, flags, template_file);
    if (h == INVALID_HANDLE_VALUE && name && w.ansi.empty()) {
        const DWORD e = GetLastError();
        const std::string a = missing(e) ? ansi(name) : "";
        const std::string again = a.empty() ? "" : look_again(a.c_str());
        if (!again.empty()) {
            const Wide w2 = wide_place(name);
            return g_real.create_file_w(w2.c(), access, share, security, disposition, flags, template_file);
        }
        SetLastError(e);
    }
    return h;
}

HANDLE WINAPI own_FindFirstFileW(LPCWSTR name, LPWIN32_FIND_DATAW data) {
    return g_real.find_first_w(wide_place(name).c(), data);
}

HANDLE WINAPI own_FindFirstFileExW(LPCWSTR name, FINDEX_INFO_LEVELS level, LPVOID data, FINDEX_SEARCH_OPS search,
                                   LPVOID filter, DWORD flags) {
    return g_real.find_first_ex_w(wide_place(name).c(), level, data, search, filter, flags);
}

BOOL WINAPI own_DeleteFileW(LPCWSTR name) { return g_real.delete_file_w(wide_place(name).c()); }

BOOL WINAPI own_RemoveDirectoryW(LPCWSTR name) {
    const Wide w = wide_place(name);
    const BOOL ok = g_real.remove_directory_w(w.c());
    if (ok && !w.ansi.empty()) after_removal(w.ansi.c_str());
    return ok;
}

BOOL WINAPI own_CreateDirectoryW(LPCWSTR name, LPSECURITY_ATTRIBUTES security) {
    return g_real.create_directory_w(wide_place(name, true).c(), security);
}

BOOL WINAPI own_MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD flags) {
    const Wide a = wide_place(from), b = wide_place(to, false, from);
    const BOOL ok = g_real.move_file_ex_w(a.c(), b.c(), flags);
    if (ok && !a.ansi.empty()) after_removal(a.ansi.c_str());
    return ok;
}

BOOL WINAPI own_SetFileAttributesW(LPCWSTR name, DWORD attributes) {
    return g_real.set_attributes_w(wide_place(name).c(), attributes);
}

HANDLE WINAPI own_CreateFile2(LPCWSTR name, DWORD access, DWORD share, DWORD disposition,
                              LPCREATEFILE2_EXTENDED_PARAMETERS extended) {
    return g_real.create_file_2(wide_place(name).c(), access, share, disposition, extended);
}

BOOL WINAPI own_CopyFileW(LPCWSTR from, LPCWSTR to, BOOL fail_if_there) {
    return g_real.copy_file_w(wide_place(from).c(), wide_place(to, false, from).c(), fail_if_there);
}

HANDLE WINAPI own_FindFirstFileExA(LPCSTR name, FINDEX_INFO_LEVELS level, LPVOID data, FINDEX_SEARCH_OPS search,
                                   LPVOID filter, DWORD flags) {
    const std::string to = place_said(name);
    return g_real.find_first_ex(name ? to.c_str() : nullptr, level, data, search, filter, flags);
}

DWORD WINAPI own_GetFileAttributesW(LPCWSTR name) {
    const Wide w = wide_place(name);
    const DWORD a = g_real.attributes_w(w.c());
    if (a == INVALID_FILE_ATTRIBUTES && name && w.ansi.empty()) {
        const DWORD e = GetLastError();
        const std::string n = missing(e) ? ansi(name) : "";
        if (!n.empty() && !look_again(n.c_str()).empty()) return g_real.attributes_w(wide_place(name).c());
        SetLastError(e);
    }
    return a;
}

BOOL WINAPI own_GetFileAttributesExW(LPCWSTR name, GET_FILEEX_INFO_LEVELS level, LPVOID info) {
    const Wide w = wide_place(name);
    const BOOL ok = g_real.attributes_ex_w(w.c(), level, info);
    if (!ok && name && w.ansi.empty()) {
        const DWORD e = GetLastError();
        const std::string n = missing(e) ? ansi(name) : "";
        if (!n.empty() && !look_again(n.c_str()).empty()) return g_real.attributes_ex_w(wide_place(name).c(), level, info);
        SetLastError(e);
    }
    return ok;
}

// ---- the exe's calls ----

HANDLE WINAPI exe_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                              DWORD flags, HANDLE template_file) {
    say_cost(name);
    bool served = false;
    const HANDLE page = serve_page(name, disposition, true, served);   // the chosen pack's page, else the game folder's
    if (served) return page;
    const std::string to = place_said(name);
    HANDLE h = g_exe_create_file(name ? to.c_str() : nullptr, access, share, security, disposition, flags, template_file);
    if (h == INVALID_HANDLE_VALUE && name && to == name) {
        const DWORD e = GetLastError();
        const std::string again = missing(e) ? look_again(name) : "";
        if (!again.empty()) return g_exe_create_file(again.c_str(), access, share, security, disposition, flags, template_file);
        SetLastError(e);
    }
    return h;
}

BOOL WINAPI exe_MoveFileA(LPCSTR from, LPCSTR to) {
    const std::string a = place_said(from), b = place_said(to);
    return g_exe_move_file(from ? a.c_str() : nullptr, to ? b.c_str() : nullptr);
}

// LocoFix.dll's own imports of kernel32 by these names given the hooks above. The count replaced.
int hook_own_imports() {
    struct Hook {
        const char* name;
        void* function;
    };
    const Hook hooks[] = {
        {"CreateFileA", reinterpret_cast<void*>(&own_CreateFileA)},
        {"GetFileAttributesA", reinterpret_cast<void*>(&own_GetFileAttributesA)},
        {"GetFileAttributesExA", reinterpret_cast<void*>(&own_GetFileAttributesExA)},
        {"FindFirstFileA", reinterpret_cast<void*>(&own_FindFirstFileA)},
        {"DeleteFileA", reinterpret_cast<void*>(&own_DeleteFileA)},
        {"RemoveDirectoryA", reinterpret_cast<void*>(&own_RemoveDirectoryA)},
        {"CreateDirectoryA", reinterpret_cast<void*>(&own_CreateDirectoryA)},
        {"MoveFileA", reinterpret_cast<void*>(&own_MoveFileA)},
        {"MoveFileExA", reinterpret_cast<void*>(&own_MoveFileExA)},
        {"CopyFileA", reinterpret_cast<void*>(&own_CopyFileA)},
        {"SetFileAttributesA", reinterpret_cast<void*>(&own_SetFileAttributesA)},
        {"CreateFileW", reinterpret_cast<void*>(&own_CreateFileW)},
        {"FindFirstFileW", reinterpret_cast<void*>(&own_FindFirstFileW)},
        {"FindFirstFileExW", reinterpret_cast<void*>(&own_FindFirstFileExW)},
        {"DeleteFileW", reinterpret_cast<void*>(&own_DeleteFileW)},
        {"RemoveDirectoryW", reinterpret_cast<void*>(&own_RemoveDirectoryW)},
        {"CreateDirectoryW", reinterpret_cast<void*>(&own_CreateDirectoryW)},
        {"MoveFileExW", reinterpret_cast<void*>(&own_MoveFileExW)},
        {"SetFileAttributesW", reinterpret_cast<void*>(&own_SetFileAttributesW)},
        {"GetFileAttributesW", reinterpret_cast<void*>(&own_GetFileAttributesW)},
        {"GetFileAttributesExW", reinterpret_cast<void*>(&own_GetFileAttributesExW)},
        {"CreateFile2", reinterpret_cast<void*>(&own_CreateFile2)},
        {"CopyFileW", reinterpret_cast<void*>(&own_CopyFileW)},
        {"FindFirstFileExA", reinterpret_cast<void*>(&own_FindFirstFileExA)},
    };
    HMODULE self = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(&hook_own_imports), &self))
        return 0;
    auto* base = reinterpret_cast<uint8_t*>(self);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return 0;
    int replaced = 0;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(base + d->Name), "kernel32.dll") != 0 || !d->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const char* n = reinterpret_cast<const char*>(
                reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name);
            for (const Hook& h : hooks)
                if (std::strcmp(n, h.name) == 0) {
                    patch::write(reinterpret_cast<uintptr_t>(&slots->u1.Function), &h.function, sizeof h.function);
                    ++replaced;
                }
        }
    }
    return replaced;
}

}  // namespace

std::string maps_place_path(const std::string& path) { return placed(path); }

void maps_place_say_cost(const char* loaded) {
    if (g_log_places && loaded) log_cost("the level is loaded:", loaded);
}

std::string maps_place_name(const std::string& path) {
    std::shared_lock<std::shared_mutex> l(g_lock);
    return maps_place::name(path, g_root);
}

bool maps_place_custom(const std::string& name) {
    std::shared_lock<std::shared_mutex> l(g_lock);
    return g_places.has(name);
}

void maps_place_refresh() {
    std::vector<std::string> names = read_places(), stories = read_stories();
    std::unique_lock<std::shared_mutex> l(g_lock);
    g_places.set(std::move(names));
    g_places.set_story(stories);
}

void maps_place_added(const std::string& name) {
    if (!takes(name)) return;
    std::unique_lock<std::shared_mutex> l(g_lock);
    g_places.add(name);
}

void install_maps_place() {
    char test[8] = {};
    g_log_places = GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1';
    g_root = patch::game_folder();
    while (!g_root.empty() && (g_root.back() == '\\' || g_root.back() == '/')) g_root.pop_back();
    maps_place_refresh();
    if (g_log_places && GetEnvironmentVariableA("LOCOFIX_NO_MAPS_PLACE", test, sizeof test) && test[0] == '1') {
        // the tests' baseline of the cost (a level load without the hooks); a map of custom_maps\ is not found then
        patch::log("maps place: OFF (LOCOFIX_NO_MAPS_PLACE, test mode) - %u map folder(s) in maps\\custom_maps not reachable",
                   static_cast<unsigned>(g_places.custom.size()));
        return;
    }
    const int own = hook_own_imports();
    g_exe_create_file = *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA);
    void* create_file = reinterpret_cast<void*>(&exe_CreateFileA);
    patch::write(IAT_CreateFileA, &create_file, sizeof create_file);
    g_exe_move_file = *reinterpret_cast<MoveFileA_t*>(IAT_MoveFileA);
    void* move_file = reinterpret_cast<void*>(&exe_MoveFileA);
    patch::write(IAT_MoveFileA, &move_file, sizeof move_file);
    std::shared_lock<std::shared_mutex> l(g_lock);
    patch::log("maps place: %u map folder(s) in maps\\custom_maps; LocoFix's %d file calls and the exe's CreateFileA, "
               "MoveFileA placed",
               static_cast<unsigned>(g_places.custom.size()), own);
}
