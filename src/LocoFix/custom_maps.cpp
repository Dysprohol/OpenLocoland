// The maps of the custom maps page (DEVELOPERS.md "The custom maps page", "Map files").
//
// A custom map is a folder of maps\ that holds <folder>.map - with its script <folder>.lgc, its
// texts, brief.lst and, when it has a picture of its own, <folder>.vid. Nothing else makes it one:
// the page lists every such folder, wherever it came from (saved in the editor, imported, copied
// by hand, renamed in Explorer), and drops a folder that is gone. The menu's script cannot list a
// folder, so LocoFix writes maps\custom_maps\custom.lst (two lines a map: its folder, its title) before the
// page reads it - the script function ListCustomMaps() (extern 204) when the page is made, and
// CustomMapsChanged() (205) tells the page when something in maps\ was added, removed or renamed
// while it is open (a change notification), so it is made again. CustomMapProblem(folder) (206)
// says why a map cannot be opened (gone, no ground image, no script ...) before the page starts
// it or opens it in the editor; the page shows it on its last line. A custom map whose script does
// not compile is not loaded outside the editor (custom_maps_level_guard): the main menu comes
// instead, and CustomMapScriptError() (209) gives the page why.
//
// The list is a cache: the try-out map SANDBOX (maps\SANDBOX) first, then the maps by their titles,
// A to Z (the folder's name
// where two titles are the same); a folder is written as it is spelled on disk and compared without case, so a
// folder is never listed twice. A map has one name: its title is the folder's name in ASCII
// capitals (the menu's font, the same list in every language), and the editor writes the same into
// its script's "// title:" and BRIEF_HEADER on every save, rename and import - the maps of the release too (SANDBOX,
// PERMAFROST, CLIFFWOOD: their folders are written in capitals). Two maps of the same title get " 2", " 3" ... on the page.
//
// A folder whose files or paths carry another name - renamed or copied by hand: maps\<new>\<old>.map,
// or its script's CUSTOM_MAP naming maps\<old>\ - is brought in line as an import under a new name
// does it (editor_exchange.cpp: the files <old>.* renamed, the paths in the script, the lists, the
// texts and the ground record), once its files have not changed for a few seconds (a copy may be
// still under way). Renaming in the editor is the same: the folder copied under the new name with
// its files renamed, the old one going to the Recycle Bin only when the new one is complete.
//
// The names: only what is needed - Windows' rules for a file name, ASCII (the script and the list
// keep the name as bytes, which another code page would read as other letters), short enough for
// the paths, and not a folder of the game (map_name_problem).
#include "patch.h"
#include "custom_maps.h"
#include "editor_exchange.h"
#include "editor_text.h"
#include "maps_place.h"
#include "script_check.h"
#include "script_value.h"

#include <shellapi.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

std::string map_ground_image_of(const std::string& map_bytes);                // editor_newmap.cpp
bool set_map_ground_image(const std::string& map, const std::string& image);  // editor_newmap.cpp
bool editor_mode_on();                                                         // editor.cpp
std::string restart_briefing_take();                                           // restart.cpp: EditorBriefing()
std::string restart_briefing_map();                                            // restart.cpp: EditorBriefing(1)
bool campaign_folder_named(const std::string& folder);                         // campaigns.cpp
bool campaign_mission_path(const std::string& path);                           // campaigns.cpp
void campaigns_level_loading(const char* map);                                 // campaigns.cpp
bool script_path_network(const std::string& path);                             // script_safety.cpp

namespace {

constexpr const char* LIST = "maps\\custom_maps\\custom.lst";   // in custom_maps\ since changes.md 665 (maps\ before)
constexpr const char* SCRATCH_MARK = "editor_new.txt";   // editor.cpp's scratch folders
constexpr const char* PVP_MARK = "pvp_only.txt";         // a map for network matches only (maps\pvp.lst): not listed
constexpr size_t NAME_LENGTH = 64;    // maps\<name>\<name>.map and its texts stay far below MAX_PATH
constexpr size_t TITLE_LENGTH = 24;   // the page's row (editor_mission.cpp writes titles as long)
constexpr size_t MESSAGE_WIDTH = 44;  // characters of the menu font in a line under the list (8 px each)
constexpr DWORD QUIET_MS = 3000;      // a folder renamed or copied by hand is brought in line after this
constexpr int EXTERN_LIST = 204, EXTERN_CHANGED = 205, EXTERN_PROBLEM = 206, EXTERN_SCRIPT_ERROR = 209;
constexpr int EXTERN_IMPORT = 216, EXTERN_DELETE = 217;   // ImportCustomMap(), DeleteCustomMap(string folder): the page's bar and icons
constexpr int EXTERN_EDITOR_BRIEFING = 210, EXTERN_TITLE = 211;   // EditorBriefing(int what), CustomMapTitle(string folder):
// export.lgc declares 210 and 211 as GetStatistics and CalcStatistics, but the engine does not implement them
// (engine.md, "Unknown extern"), so nothing is taken from a script; players' editor maps already carry these numbers
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
constexpr uintptr_t CRT_NEW = 0x456b11;
constexpr uintptr_t CRT_DELETE = 0x456a00;
constexpr uintptr_t EMPTY_STRING = 0x4a9d6c;
constexpr size_t WORLD_SCRIPT = 0x14c;
constexpr size_t WORLD_SCRIPT_COUNT = 0x150;
constexpr size_t WORLD_SCRIPT_VALUES = 0x158;

using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);
using New_t = char*(__cdecl*)(size_t size);
using Delete_t = void(__cdecl*)(const void* memory);

std::string g_level_script;   // the script of the custom map played outside the editor ("" for any other level)
HANDLE g_watch = nullptr;  // the change notification of maps\ (made with the first list)
DWORD g_retry_at = 0;       // a folder to bring in line was still changing: look again then

// ---- files ----

// A name a map's files give (its ground image) is never looked for on another computer (script_safety.cpp's rule).
bool exists(const std::string& path) { return !script_path_network(path) && GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string read_file(const std::string& path) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    std::string data(GetFileSize(f, nullptr), '\0');
    DWORD got = 0;
    if (!data.empty() && (!ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()))
        data.clear();
    CloseHandle(f);
    return data;
}

bool write_file(const std::string& path, const std::string& data) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                                     written == data.size());
    CloseHandle(f);
    return ok;
}

bool same(const std::string& a, const std::string& b) { return lstrcmpiA(a.c_str(), b.c_str()) == 0; }

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool starts_with_ci(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && same(s.substr(0, prefix.size()), prefix);
}

// Run the level's copy: _run, or _run2, _run3 ... of another game running from the same folder (editor.cpp)
bool run_folder(const std::string& f) {
    if (!starts_with_ci(f, "_run")) return false;
    for (size_t i = 4; i < f.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(f[i]))) return false;
    return true;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
        a = b + 1;
    }
    return out;
}

// The entries of a folder (a game path): its subfolders or its files, as spelled on disk.
std::vector<std::string> entries(const std::string& folder, bool folders) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((folder + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const bool dir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (dir == folders && std::strcmp(f.cFileName, ".") != 0 && std::strcmp(f.cFileName, "..") != 0) out.push_back(f.cFileName);
    } while (FindNextFileA(h, &f));
    FindClose(h);
    return out;
}

// No file of the folder was written in the last QUIET_MS (a copy into it has ended).
bool quiet(const std::string& folder) {
    FILETIME now_ft;
    GetSystemTimeAsFileTime(&now_ft);
    const ULONGLONG now = (static_cast<ULONGLONG>(now_ft.dwHighDateTime) << 32) | now_ft.dwLowDateTime;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((folder + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return true;
    bool still = true;
    do {
        const ULONGLONG t = (static_cast<ULONGLONG>(f.ftLastWriteTime.dwHighDateTime) << 32) | f.ftLastWriteTime.dwLowDateTime;
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && now < t + QUIET_MS * 10000ULL) still = false;
    } while (still && FindNextFileA(h, &f));
    FindClose(h);
    return still;
}

void remove_files(const std::string& folder) {
    for (const std::string& file : entries(folder, false)) DeleteFileA((folder + "\\" + file).c_str());
    RemoveDirectoryA(folder.c_str());
}

// ---- names and titles ----

// The campaign's missions, maps\l01 ... maps\l20 - mission_folder, the one rule (until 2026-12-22 any "l" with two
// digits: a player's map named l21 or l00 was left off the page without a word, and the editor took it for a mission).
bool campaign_folder(const std::string& f) { return mission_folder(f); }

bool scratch_folder(const std::string& f) {
    return starts_with_ci(f, "_new") || run_folder(f) || exists("maps\\" + f + "\\" + SCRATCH_MARK);
}

// A map of network matches that has no enemy of its own (game/maps.new/permafrost): the page does not list it and
// the editor does not save over it.
bool pvp_folder(const std::string& f) {
    return exists("maps\\" + f + "\\" + PVP_MARK);
}

// The characters of a name: Windows' rules and ASCII. Empty when they are fine.
const char* name_chars_problem(const std::string& name) {
    if (name.empty() || name.size() > NAME_LENGTH)
        return ui_text("NameLength", "The name: 1 to 64 characters.");
    for (char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || u > 126)
            return ui_text("NameAscii", "The name: English letters, digits, spaces and signs - no letters with marks (another "
                                        "system's code page would read them as other letters).");
        if (std::strchr("\\/:*?\"<>|", c)) return ui_text("NameSign", "The name cannot hold \\ / : * ? \" < > | (Windows).");
    }
    if (name.front() == ' ' || name.back() == ' ' || name.back() == '.')
        return ui_text("NameEnds", "The name cannot begin or end with a space, nor end with a dot (Windows).");
    static const char* const DEVICES[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6",
                                          "com7", "com8", "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7",
                                          "lpt8", "lpt9"};
    const std::string base = lower(trim(name.substr(0, name.find('.'))));
    for (const char* d : DEVICES)
        if (base == d) return ui_text("NameDevice", "CON, PRN, AUX, NUL, COM1-9 and LPT1-9 are names of Windows' devices.");
    return "";
}

// A title for the page and the script: ASCII capitals without quotes, at most TITLE_LENGTH.
std::string clean_title(const std::string& text) {
    std::string out;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 32 && u < 127 && c != '"' && c != '\\') out += static_cast<char>(std::toupper(u));
    }
    out = trim(out);
    if (out.size() > TITLE_LENGTH) out = trim(out.substr(0, TITLE_LENGTH));
    return out;
}

std::string script_of(const std::string& folder) { return "maps\\" + folder + "\\" + folder + ".lgc"; }

// The value of `#define <name> "..."` in a script, the backslashes undoubled; empty when none.
std::string define_text(const std::string& script, const char* name) {
    for (const std::string& raw : lines_of(script)) {
        const std::string line = trim(raw);
        if (line.compare(0, 7, "#define") != 0) continue;
        const std::string rest = trim(line.substr(7));
        if (rest.compare(0, std::strlen(name), name) != 0 || rest.size() == std::strlen(name) ||
            (rest[std::strlen(name)] != ' ' && rest[std::strlen(name)] != '\t'))
            continue;
        const size_t a = rest.find('"'), b = rest.rfind('"');
        if (a == std::string::npos || b <= a) return "";
        std::string out;
        for (size_t i = a + 1; i < b; ++i) {
            if (rest[i] == '\\' && i + 1 < b && rest[i + 1] == '\\') ++i;
            out += rest[i];
        }
        return out;
    }
    return "";
}

bool game_folder(const std::string& f) {
    return campaign_folder(f) || same(f, "script") || same(f, "outro") || same(f, "template") ||
           scratch_folder(f) || same(f, CAMPAIGNS_FOLDER) || campaign_folder_named(f) || pvp_folder(f);
}

// The try-out map's folder (docs/dev/tryout-map.md "The name"): first on the page. Its title is its folder's name, as
// every map's.
constexpr const char* TRYOUT_FOLDER = "SANDBOX";

std::string name_title(const std::string& name) {
    const std::string t = clean_title(name);
    return t.empty() ? "MAP" : t;
}

// The map's title: a custom map's name in capitals; a folder of the game's its script's
// "// title:" line, else its BRIEF_HEADER, else the folder's name.
std::string title_of(const std::string& folder) {
    if (!game_folder(folder)) return name_title(folder);
    const std::string script = read_file(script_of(folder));
    for (const std::string& raw : lines_of(script)) {
        const std::string line = trim(raw);
        if (line.compare(0, 9, "// title:") == 0) {
            const std::string t = clean_title(line.substr(9));
            if (!t.empty()) return t;
            break;
        }
    }
    std::string t = clean_title(define_text(script, "BRIEF_HEADER"));
    if (t.empty()) t = clean_title(folder);
    return t.empty() ? "MAP" : t;
}

// ---- bringing a folder in line ----

// The name the map's files and paths carry when it is not the folder's: the one .map of a folder
// without <folder>.map, or the folder its script's CUSTOM_MAP names. Empty when they agree.
std::string carried_name(const std::string& folder) {
    const std::string dir = "maps\\" + folder;
    if (!exists(dir + "\\" + folder + ".map")) {
        std::vector<std::string> maps;
        for (const std::string& file : entries(dir, false))
            if (file.size() > 4 && same(file.substr(file.size() - 4), ".map")) maps.push_back(file.substr(0, file.size() - 4));
        return maps.size() == 1 ? maps[0] : "";
    }
    const std::string own = define_text(read_file(script_of(folder)), "CUSTOM_MAP");   // maps\<name>\<name>.map
    if (!starts_with_ci(own, "maps\\")) return "";
    const size_t slash = own.find('\\', 5);
    const std::string name = slash == std::string::npos ? "" : own.substr(5, slash - 5);
    return same(name, folder) ? "" : name;
}

}  // namespace

// The script's title and header become the name's, whatever they were (each line keeps its own
// line end; a script without them stays without them).
std::string custom_map_retitled(const std::string& script, const std::string& name) {
    const std::string title = name_title(name);
    std::string out;
    for (size_t a = 0; a < script.size();) {
        size_t b = script.find('\n', a);
        b = b == std::string::npos ? script.size() : b + 1;
        const std::string raw = script.substr(a, b - a), t = trim(raw);
        const std::string eol = raw.substr(raw.find_last_not_of("\r\n") + 1);
        if (t.compare(0, 9, "// title:") == 0) out += "// title: " + title + eol;
        else if (t.compare(0, 7, "#define") == 0 && trim(t.substr(7)).compare(0, 13, "BRIEF_HEADER ") == 0)
            out += "#define BRIEF_HEADER \"" + title + "\"" + eol;
        else out += raw;
        a = b;
    }
    return out;
}

bool custom_map_named(const std::string& folder) { return !folder.empty() && !game_folder(folder); }

std::string custom_map_name_title(const std::string& name) { return name_title(name); }

namespace {

// A folder whose files carry another name gets them renamed and its paths fixed, in place: the new
// files first, then the old names go.
void bring_in_line(const std::string& folder) {
    const std::string name = carried_name(folder);
    if (name.empty()) return;
    const std::string dir = "maps\\" + folder;
    if (!quiet(dir)) {
        g_retry_at = GetTickCount() + QUIET_MS;
        return;
    }
    Package p;
    std::string error;
    if (!exchange_read_folder(dir, name, p, error)) {
        patch::log("custom maps: %s carries the name %s, not read: %s", dir.c_str(), name.c_str(), error.c_str());
        return;
    }
    const std::vector<PackageFile> files = exchange_renamed(p, folder);
    for (const PackageFile& f : files)
        if (!write_file(dir + "\\" + f.name, f.data)) {
            patch::log("custom maps: %s could not be written", (dir + "\\" + f.name).c_str());
            return;
        }
    for (const PackageFile& f : p.files) {
        bool kept = false;
        for (const PackageFile& n : files) kept |= same(n.name, f.name);
        if (!kept) DeleteFileA((dir + "\\" + f.name).c_str());
    }
    // a ground of its own still named after the old folder (the files kept the folder's name): here
    const std::string map = dir + "\\" + folder + ".map", image = map_ground_image_of(read_file(map));
    if (starts_with_ci(image, "maps\\" + name + "\\")) {
        std::string base = image.substr(name.size() + 6);
        if (starts_with_ci(base, name + ".")) base = folder + base.substr(name.size());
        if (exists(dir + "\\" + base)) set_map_ground_image(map, dir + "\\" + base);
    }
    patch::log("custom maps: %s carried the name %s - its files and paths renamed after the folder", dir.c_str(), name.c_str());
}

// ---- the list ----

struct Entry {
    std::string folder, title, own;   // `own`: the script's, before " 2" ...
};

std::vector<Entry> scan(bool fix = true) {
    std::vector<std::string> found;
    // the players' maps' own folder first (maps_place: a name there is the map, one of that name at the old place
    // is not listed again), then the maps not moved there yet
    for (const std::string& folder : entries("maps\\custom_maps", true)) {
        if (!maps_place_custom(folder)) continue;   // a game's name, or one the system's code page cannot spell
        if (fix) bring_in_line(folder);   // a match map's too (Setup moves a changed copy of ours in as <NAME>_OLD, changes.md 665)
        if (pvp_folder(folder)) continue;           // a match map without enemies (PERMAFROST, CLIFFWOOD, a player's)
        if (custom_map_exists(folder)) found.push_back(folder);
    }
    for (const std::string& folder : entries("maps", true)) {
        if (maps_place::reserved(folder) || maps_place_custom(folder)) continue;   // custom_maps, .zips ...; listed above
        if (campaign_folder(folder) || same(folder, "script") || same(folder, "outro") || same(folder, "template") ||
            scratch_folder(folder) || same(folder, CAMPAIGNS_FOLDER) ||   // the players' campaigns: the campaigns page's
            campaign_folder_named(folder) ||                             // one at the old place too
            pvp_folder(folder))
            continue;
        if (fix) bring_in_line(folder);
        if (custom_map_exists(folder)) found.push_back(folder);
    }
    // SANDBOX first (below), then the others by their titles as the page shows them, A to Z (a suggestion of paulevs on the
    // project's Discord, 2026-12-06: before, the maps kept the order of the list as it was and only new ones came
    // after it by folder name, so a page of many maps had no order a player could follow); the same title by folder
    std::vector<Entry> list;
    for (const std::string& folder : found) {
        bool listed = false;
        for (const Entry& e : list) listed |= same(e.folder, folder);
        if (!listed) {
            const std::string t = title_of(folder);
            list.push_back({folder, t, t});
        }
    }
    // the try-out map SANDBOX first
    const auto rank = [](const Entry& e) { return same(e.folder, TRYOUT_FOLDER) ? 0 : 1; };
    std::stable_sort(list.begin(), list.end(), [&rank](const Entry& a, const Entry& b) {
        const int ra = rank(a), rb = rank(b);
        if (ra != rb) return ra < rb;
        const int by_title = lstrcmpiA(a.title.c_str(), b.title.c_str());
        return by_title != 0 ? by_title < 0 : lstrcmpiA(a.folder.c_str(), b.folder.c_str()) < 0;
    });
    for (size_t i = 0; i < list.size(); ++i) {   // the same title twice: " 2", " 3" ...
        int n = 1;
        for (size_t j = 0; j < i; ++j) n += same(list[j].own, list[i].own) ? 1 : 0;
        if (n > 1) list[i].title = trim(list[i].title.substr(0, TITLE_LENGTH - 3)) + " " + std::to_string(n);
    }
    return list;
}

void watch() {
    if (g_watch) return;
    g_watch = FindFirstChangeNotificationA((patch::game_folder() + "maps").c_str(), TRUE,
                                           FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
    if (g_watch == INVALID_HANDLE_VALUE) patch::log("custom maps: maps\\ cannot be watched (error %lu)", GetLastError());
}

bool changed() {
    watch();
    bool any = false;
    if (g_watch != INVALID_HANDLE_VALUE)
        while (WaitForSingleObject(g_watch, 0) == WAIT_OBJECT_0) {
            any = true;
            if (!FindNextChangeNotification(g_watch)) break;
        }
    if (g_retry_at && static_cast<int>(GetTickCount() - g_retry_at) >= 0) {
        g_retry_at = 0;
        any = true;
    }
    if (any) {
        patch::log("custom maps: maps\\ changed - the page is made again");
        if (maps_move_run(false)) g_retry_at = GetTickCount() + QUIET_MS;   // a map put into maps\ goes to custom_maps
        maps_place_refresh();
    }
    return any;
}

std::string pop_text(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return "";
    const sv::Value& top = values[--count];
    return (top.flags & 1) && top.text ? top.text : "";
}

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

std::string menu_text(const char* text) {   // capitals in the pack's code page: the menu's fonts have no small letters
    return ui_upper(text);
}

// The compiler's error as the page shows it, in two lines of the menu font: the script's file without
// its folder and no `0 ` / `0x0 ` value (what the editor shows, made to fit the page) -
// "LOGIC 'maps\a\a.lgc' line 12: 0 Missing )" -> "a.lgc line 12: Missing )",
// "maps\a\a.lgc: LOGIC: 'pop, but not push' stack error" -> "a.lgc: 'pop, but not push' stack error".
// The whole line is in error.log and LocoFix.log.
std::string short_error(std::string s) {
    auto base = [](const std::string& path) {
        const size_t slash = path.find_last_of('\\');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    };
    if (s.compare(0, 7, "LOGIC '") == 0) {
        const size_t quote = s.find('\'', 7);
        if (quote != std::string::npos) s = base(s.substr(7, quote - 7)) + s.substr(quote + 1);
    } else {
        const size_t logic = s.find(": LOGIC: ");
        if (logic != std::string::npos) s = base(s.substr(0, logic)) + ": " + s.substr(logic + 9);
    }
    const size_t colon = s.find(": ");
    if (colon != std::string::npos) {
        if (s.compare(colon + 2, 2, "0 ") == 0) s.erase(colon + 2, 2);
        else if (s.compare(colon + 2, 4, "0x0 ") == 0) s.erase(colon + 2, 4);
    }
    return s;
}

// `text` in lines of at most `width` characters, broken after a space or a backslash where it can,
// at most `count` of them (the last one cut with "..." when the text goes on): the page's lines under
// the list are as wide as the picture.
std::string menu_lines(const std::string& text, size_t width, int count) {
    std::string out, rest = text;
    for (int n = 0; n < count && !rest.empty(); ++n) {
        if (n) out += "\n";
        if (rest.size() <= width) {
            out += rest;
            rest.clear();
            break;
        }
        if (n == count - 1) {
            out += rest.substr(0, width - 3) + "...";
            rest.clear();
            break;
        }
        size_t cut = rest.find_last_of(" \\", width - 1);
        cut = cut == std::string::npos || cut < width / 2 ? width : cut + 1;
        out += rest.substr(0, cut);
        rest = rest.substr(cut);
        while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
    }
    return out;
}

}  // namespace

std::string map_name_problem(const std::string& name) {
    const char* chars = name_chars_problem(name);
    if (*chars) return chars;
    if (campaign_folder(name) || same(name, "script") || same(name, "outro") || custom_map_release_folder(name) ||
        starts_with_ci(name, "_new") || run_folder(name))
        return ui_text("NameGame", "This is the name of a folder of the game (the campaign's l01-l20, script, outro, "
                                   "template) or of the editor's scratch (_new..., _run).");
    if (same(name, CAMPAIGNS_FOLDER))
        return ui_text("NameCampaigns", "custom_story is the folder of the players' campaigns.");
    if (pvp_folder(name))
        return ui_text("NamePvp", "This is the folder of a map for network matches (maps\\custom_maps\\pvp.lst).");
    if (campaign_folder_named(name))
        return ui_text("NameCampaign", "This is the folder of a campaign (its campaign.ini): its maps are in its subfolders.");
    return "";
}

const char* map_name_rule() {
    return ui_text("NameRule", "The name is the map's folder and files: up to 64 English letters, digits, spaces and signs but "
                               "\\ / : * ? \" < > |, not a folder of the game.");
}

bool custom_map_exists(const std::string& folder) {
    return !folder.empty() && exists("maps\\" + folder + "\\" + folder + ".map");
}

bool mission_folder(const std::string& folder) { return maps_place::mission(folder); }

bool mission_path(const std::string& path) {
    return path.size() >= 9 && starts_with_ci(path, "maps\\") && path[8] == '\\' && mission_folder(path.substr(5, 3));
}

std::string custom_map_title(const std::string& folder) {
    // a folder deeper in maps\ (a campaign's map played from the editor, custom_story\<campaign>\<map>): its name's
    // title, as the campaign's page gives it
    const size_t slash = folder.find_last_of('\\');
    return slash == std::string::npos ? title_of(folder) : name_title(folder.substr(slash + 1));
}

bool game_map_folder(const std::string& folder) { return game_folder(folder); }

bool custom_map_release_folder(const std::string& folder) {
    return maps_place::release_name(folder);   // the one list (maps_place.h): the template, SANDBOX
}

void custom_maps_list() {
    watch();
    maps_place_refresh();   // a folder of custom_maps\ made, renamed or deleted since the last look
    const std::vector<Entry> list = scan();
    std::string data;
    for (const Entry& e : list) data += e.folder + "\r\n" + e.title + "\r\n";
    const bool same_list = read_file(LIST) == data && exists(LIST);
    if (!same_list) CreateDirectoryA("maps\\custom_maps", nullptr);   // the list's folder (gone only by hand)
    if (!same_list && !write_file(LIST, data)) patch::log("custom maps: %s cannot be written", LIST);
    else patch::log("custom maps: %u maps on the page%s", static_cast<unsigned>(list.size()), same_list ? "" : " (the list written anew)");
}

std::vector<std::pair<std::string, std::string>> custom_maps_found() {
    std::vector<std::pair<std::string, std::string>> out;
    for (const Entry& e : scan(false)) out.emplace_back(e.folder, e.title);
    return out;
}

std::string custom_map_problem(const std::string& folder, bool menu) {
    // a folder deeper in maps\ (a campaign's map played from the editor): its map is named after its last part
    return map_folder_problem("maps\\" + folder, folder.substr(folder.find_last_of('\\') + 1), menu);
}

std::string map_folder_problem(const std::string& dir, const std::string& folder, bool menu) {
    const char* problem = "";
    const std::string map = dir + "\\" + folder + ".map";
    if (folder.empty() || !exists(map)) {
        problem = ui_text("MapGone", "This map is no longer in the maps folder.");
    } else if (*name_chars_problem(folder)) {
        problem = ui_text("MapBadName", "Its folder's name needs English letters.");
    } else {
        const std::string bytes = read_file(map);
        const std::string ground = bytes.size() >= 12 ? map_ground_image_of(bytes) : "";
        if (bytes.size() < 12 || bytes.compare(0, 4, "RES ") != 0 || bytes.compare(8, 4, "MAP ") != 0)
            problem = ui_text("MapBroken", "Its .map file cannot be read.");
        else if (!ground.empty() && !exists(ground))
            problem = ui_text("MapNoGround", "Its ground image (.vid) is missing.");
        else if (!exists(dir + "\\" + folder + ".lgc"))
            problem = ui_text("MapNoScript", "Its script (.lgc) is missing.");
    }
    if (*problem) patch::log("custom maps: %s cannot be opened: %s", map.c_str(), problem);
    return menu && *problem ? menu_text(problem) : problem;
}

void custom_maps_keep_grounds(const std::string& folder) {
    const std::string prefix = "maps\\" + folder + "\\";
    std::vector<std::string> others = entries("maps", true);   // both places (maps_place): the names' paths reach either
    for (const std::string& f : entries("maps\\custom_maps", true))
        if (maps_place_custom(f)) others.push_back(f);
    for (const std::string& other : others) {
        if (same(other, folder) || !custom_map_exists(other)) continue;
        const std::string map = "maps\\" + other + "\\" + other + ".map";
        const std::string image = map_ground_image_of(read_file(map));
        if (!starts_with_ci(image, prefix) || !exists(image)) continue;
        const std::string own = "maps\\" + other + "\\" + other + ".vid";
        if (CopyFileA(image.c_str(), own.c_str(), FALSE) && set_map_ground_image(map, own))
            patch::log("custom maps: %s keeps its ground as %s (it was %s)", map.c_str(), own.c_str(), image.c_str());
    }
}

bool custom_map_rename(const std::string& from, const std::string& to, bool remove_old, std::string& error) {
    error = map_name_problem(to);
    if (error.empty() && same(from, to)) error = ui_text("RenameSame", "That is its name already.");
    if (error.empty() && exists("maps\\" + to))
        error = ui_printf(ui_format("RenameTaken", "There is a folder maps\\%s already."), to.c_str());
    if (error.empty() && !custom_map_exists(from)) error = ui_text("MapGone", "This map is no longer in the maps folder.");
    if (!error.empty()) return false;
    const std::string old_dir = "maps\\" + from, new_dir = "maps\\" + to;
    Package p;
    std::string why;
    if (!exchange_read_folder(old_dir, from, p, why)) {
        error = ui_printf(ui_format("RenameFailed", "The map could not be renamed: %s"), why.c_str());
        return false;
    }
    const std::vector<PackageFile> files = exchange_renamed(p, to);
    if (!CreateDirectoryA(new_dir.c_str(), nullptr)) {
        error = ui_printf(ui_format("RenameFailed", "The map could not be renamed: %s"), (new_dir + " cannot be made").c_str());
        return false;
    }
    for (const PackageFile& f : files)
        if (!exchange_write(new_dir, f) || read_file(new_dir + "\\" + f.name) != f.data) {
            remove_files(new_dir);   // the old folder stays as it was
            error = ui_printf(ui_format("RenameFailed", "The map could not be renamed: %s"), (new_dir + "\\" + f.name + " cannot be written").c_str());
            return false;
        }
    patch::log("custom maps: %s copied as %s (%u files)", old_dir.c_str(), new_dir.c_str(), static_cast<unsigned>(files.size()));
    {   // the list says the new folder at once (the page sorts it by its new title when it is made again)
        std::vector<std::string> lines = lines_of(read_file(LIST));
        std::string data;
        for (size_t i = 0; i < lines.size(); ++i) data += (i % 2 == 0 && same(trim(lines[i]), from) ? to : lines[i]) + "\r\n";
        write_file(LIST, data);
    }
    custom_maps_keep_grounds(from);
    if (remove_old) {
        std::string ignored;
        custom_map_delete(from, ignored);
    }
    custom_maps_list();
    return true;
}

namespace {

// The files of a map's folder deleted - what the move's copy carries (exchange_read_folder: the
// folder's files and its mods\ tree) - and the folder itself when nothing else is in it. A subfolder of
// another name is not the map's: it stays, named in `left`, with each file that could not be deleted.
void delete_tree(const std::string& folder, const std::string& under, std::vector<std::string>& left) {
    for (const std::string& sub : entries(folder, true)) {
        if (under.empty() && !same(sub, "mods")) {
            left.push_back(sub + "\\");
            continue;
        }
        delete_tree(folder + "\\" + sub, under + sub + "\\", left);
    }
    for (const std::string& file : entries(folder, false)) {
        const std::string path = folder + "\\" + file;
        SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);   // a read-only file too
        if (!DeleteFileA(path.c_str())) {
            patch::log("custom maps: %s could not be deleted (error %lu)", path.c_str(), GetLastError());
            left.push_back(under + file);
        }
    }
    RemoveDirectoryA(folder.c_str());
}

}  // namespace

bool custom_map_delete(const std::string& folder, std::string& left) {
    left.clear();
    if (folder.empty() || game_map_folder(folder) || custom_map_release_folder(folder) || !exists("maps\\" + folder))
        return true;   // nothing of it there, or a map of the release (kept)
    custom_maps_keep_grounds(folder);
    std::vector<std::string> files;
    delete_tree("maps\\" + folder, "", files);
    const bool gone = !exists("maps\\" + folder);
    if (gone) {
        patch::log("custom maps: maps\\%s deleted", folder.c_str());
    } else {
        for (size_t i = 0; i < files.size() && i < 8; ++i) left += (i ? ", " : "") + files[i];
        if (files.size() > 8) left += ", ...";
        if (files.empty()) left = "maps\\" + folder;   // the folder alone (in use as a current folder)
        patch::log("custom maps: maps\\%s not deleted completely - left: %s", folder.c_str(), left.c_str());
    }
    custom_maps_list();
    return gone;
}

bool custom_map_remove(const std::string& folder, std::string& error) {
    if (folder.empty() || game_map_folder(folder) || custom_map_release_folder(folder) || !exists("maps\\" + folder)) {
        error = ui_text("MapGone", "This map is no longer in the maps folder.");
        return false;
    }
    custom_maps_keep_grounds(folder);
    std::wstring path = ui_wide(patch::game_folder() + maps_place_path("maps\\" + folder));   // a wide path: placed by hand
    path.push_back(L'\0');   // the list ends with two
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = path.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    const int result = SHFileOperationW(&op);
    if (result != 0 || op.fAnyOperationsAborted || exists("maps\\" + folder)) {
        patch::log("custom maps: maps\\%s could not be removed (%d)", folder.c_str(), result);
        error = ui_printf(ui_format("RemoveFailed", "The folder maps\\%s could not be removed (is a file of it open?)."), folder.c_str());
        return false;
    }
    patch::log("custom maps: maps\\%s moved to the Recycle Bin", folder.c_str());
    custom_maps_list();
    return true;
}

namespace {

// Level_Load's name (a String of the game's heap, which it frees) replaced by the main menu's.
const char* load_menu_instead(const char* map) {
    static const char MENU[] = "maps\\menu.map";
    char* menu = reinterpret_cast<New_t>(CRT_NEW)(sizeof MENU);
    if (!menu) return map;
    std::memcpy(menu, MENU, sizeof MENU);
    reinterpret_cast<Delete_t>(CRT_DELETE)(map);
    return menu;
}

// The folder of maps\<folder>\<folder>.map when that is a custom map - not the campaign's lNN,
// script, outro, nor the menu (maps\menu.map) -, else "".
std::string custom_folder_of(const std::string& map) {
    if (!starts_with_ci(map, "maps\\")) return "";
    const std::string rest = map.substr(5);
    const size_t slash = rest.find('\\');
    if (slash == std::string::npos || slash == 0) return "";
    const std::string folder = rest.substr(0, slash);
    if (!same(rest.substr(slash + 1), folder + ".map")) return "";
    if (campaign_folder(folder) || same(folder, "script") || same(folder, "outro")) return "";
    return folder;
}

// The same for a map of a players' campaign (maps\custom_story\<campaign>\<map>\<map>.map, or maps\<campaign>\... of
// the old place: campaigns.cpp): its folder, else "".
std::string campaign_map_folder_of(const std::string& map) {
    if (!campaign_mission_path(map)) return "";
    const size_t slash = map.find_last_of('\\');
    return map.substr(slash + 1, map.size() - slash - 5);
}

}  // namespace

const char* custom_maps_level_guard(const char* map) {
    g_level_script.clear();
    if (!map || reinterpret_cast<uintptr_t>(map) == EMPTY_STRING || !*map) return map;
    campaigns_level_loading(map);   // a campaign's mission: which campaign and place (CampaignOfLevel)
    const size_t n = std::strlen(map);
    if (n < 4 || lstrcmpiA(map + n - 4, ".map") != 0) return map;
    const bool absolute = n > 1 && (map[1] == ':' || map[0] == '\\');
    if (!exists(absolute ? std::string(map) : patch::game_folder() + map)) {
        patch::log("custom maps: %s is not there - the main menu instead", map);
        return load_menu_instead(map);
    }
    // A custom map played outside the editor (the custom maps page, the restart of its Esc menu):
    // its script compiled first, as the editor does it (script_check.cpp) - the engine's compiler
    // ends the game on almost every error. One that does not compile is not loaded: the main menu
    // comes instead, on the custom maps page, and says why (CustomMapScriptError). The editor
    // checks its own loads and runs; a mission of the game's campaign loads as before, a mission of a
    // players' campaign (campaigns.cpp) is checked as a custom map.
    if (editor_mode_on() || (custom_folder_of(map).empty() && campaign_map_folder_of(map).empty())) return map;
    const std::string lgc = std::string(map, n - 4) + ".lgc";
    const ScriptCheck check = script_check(lgc);
    if (check.ok || check.missing) {   // a missing script: the level runs without one, as before
        g_level_script = lgc;
        return map;
    }
    script_error_pending('c', check.line);
    patch::log("custom maps: the script of %s does not compile - the main menu instead", map);
    return load_menu_instead(map);
}

std::string custom_maps_level_script() { return g_level_script; }

int menu_import_map();                          // editor.cpp: the page's IMPORT MAP
int menu_delete_map(const std::string& folder);  // editor.cpp: a map row's delete icon, after two questions
std::string menu_map_waits(const std::string& folder);   // editor.cpp: its mods come with the next start (asks to start again)

bool custom_maps_extern(uint8_t* world, int function) {
    uint8_t* script = world + WORLD_SCRIPT;
    if (function == EXTERN_IMPORT) {   // ImportCustomMap(): 1 when a map was imported
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(script, nullptr, menu_import_map());
        return true;
    }
    if (function == EXTERN_DELETE) {   // DeleteCustomMap(string folder): 1 when it went to the Recycle Bin
        const std::string folder = pop_text(world);
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(script, nullptr, menu_delete_map(folder));
        return true;
    }
    if (function == EXTERN_LIST) {   // ListCustomMaps(): maps\custom_maps\custom.lst written anew
        custom_maps_list();
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(script, nullptr, 0);
        return true;
    }
    if (function == EXTERN_CHANGED) {   // CustomMapsChanged(): 1 when maps\ changed since
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(script, nullptr, changed() ? 1 : 0);
        return true;
    }
    if (function == EXTERN_PROBLEM) {   // CustomMapProblem(string folder): "" or why it cannot be opened
        const std::string folder = pop_text(world);
        std::string text = custom_map_problem(folder, true);
        if (text.empty())
            if (const std::string wait = menu_map_waits(folder); !wait.empty()) text = menu_text(wait.c_str());   // a map imported with mods after the start
        // in lines as wide as the picture, as the script error's (a longer reason ran past the panel's right edge); the
        // page gives a reason longer than one line the script error's three lines (menu.lgc.patch, CUSTOM_MSG_CHARS)
        text = menu_lines(text, MESSAGE_WIDTH, 3);
        char* p = &text[0];
        if (text.empty()) p = const_cast<char*>("");
        reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(script, nullptr, &p);
        return true;
    }
    if (function == EXTERN_EDITOR_BRIEFING || function == EXTERN_TITLE) {
        // EditorBriefing(what): the map File > Play the map plays (restart.cpp --briefing) - what 0 its folder under
        // maps\, once: the menu opens its briefing; what 1 its file; CustomMapTitle(folder): the title the page gives
        // a map, over that briefing
        std::string text = function == EXTERN_TITLE ? custom_map_title(pop_text(world))
                           : pop_int(world) == 1   ? restart_briefing_map()
                                                   : restart_briefing_take();
        char* p = &text[0];
        if (text.empty()) p = const_cast<char*>("");
        reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(script, nullptr, &p);
        return true;
    }
    if (function == EXTERN_SCRIPT_ERROR) {   // CustomMapScriptError(): "" or why the map last played is not
        char kind = 0;
        std::string line, text;
        if (script_error_take(kind, line)) {
            const char* why = kind == 'r' ? ui_text("MenuScriptStopped", "The map's script stopped on an error:")
                                          : ui_text("MenuScriptError", "The map's script does not compile:");
            text = menu_text((std::string(why) + "\n" + menu_lines(short_error(line), MESSAGE_WIDTH, 2)).c_str());
            patch::log("custom maps: the menu says why: %s %s", why, line.c_str());
        }
        char* p = &text[0];
        if (text.empty()) p = const_cast<char*>("");
        reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(script, nullptr, &p);
        return true;
    }
    return false;
}
