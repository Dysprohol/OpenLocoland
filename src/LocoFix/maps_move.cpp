// The move of the players' maps into their own folder (docs/dev/maps-folders.md "The move at the update", stage 3):
// a map lying directly in maps\ goes into maps\custom_maps\<name>\, a players' campaign at the old place
// (maps\<campaign>\ with campaign.ini) into maps\custom_story\<campaign>\. Done by the game, at the start (after the
// test mode's registry key and maps_place are in place, before the mods, the menu or the editor read maps\) and again when the custom maps
// page sees maps\ change, so a map put into maps\ later out of habit goes too.
//  - Which: maps_place.h what_moves - a map (<name>.map, or the one .map of a folder renamed by hand) or a campaign,
//    not of the game's names, not the editor's scratch, not a link (a match map without enemies moves too since
//    the game's own match maps lie in custom_maps\, changes.md 665).
//  - How: the folder renamed (MoveFileExW without MOVEFILE_COPY_ALLOWED: within the disk, nothing copied, no file
//    opened or changed - every byte as it was, so its paths, hashes and zips stay right; maps_place finds it by name).
//    Nothing is ever deleted or overwritten: when the new place has a folder of that name already, both stay (the
//    new place's is the map or the campaign) and the log says so. A folder written to in the last 3 s (a copy under
//    way) waits; one that cannot be moved (a file open, no rights) stays and plays from the old place, and the next
//    look tries again.
//  - Kernel32's own functions, not LocoFix's import table: the hooks of maps_place.cpp would place these paths.
//  - Written down: logs\maps-moved.txt (appended when something moved: the time, the version, each folder from where
//    to where, and each that stayed and why) and LocoFix.log (a folder that stays: once a run - an old Setup's campaign
//    kept at the old place for a file of the player's in it stays so at every start, and the file must not grow). The notice (menu_version.cpp) says it once in the main menu's corner: the move's number
//    (its time) and counts in the registry (MapsMovedLast: a move not shown yet is added to, so nothing is lost
//    when the player is in a mission or the editor, or closes the game first), the number shown last (MapsMovedShown).
//  - A folder of the player's that stays (two .map none its own, none, the scratch, a
//    link, a name both places have, one that could not be moved): why, in logs\\maps-moved.txt once (maps_place.h
//    stays_why), so a player asking where a map is can be answered from that file.
#include "patch.h"
#include "maps_place.h"
#include "custom_maps.h"
#include "editor_text.h"
#include "version_text.h"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

constexpr DWORD QUIET_MS = 3000;
constexpr char KEY[] = "SOFTWARE\\Gromada\\Locoland";   // test mode: Locoland-test (test_registry.cpp)

struct Kernel {
    decltype(&FindFirstFileW) find_first = nullptr;
    decltype(&FindNextFileW) find_next = nullptr;
    decltype(&FindClose) find_close = nullptr;
    decltype(&GetFileAttributesW) attributes = nullptr;
    decltype(&CreateDirectoryW) create_directory = nullptr;
    decltype(&MoveFileExW) move = nullptr;
    bool load() {
        const HMODULE k = GetModuleHandleW(L"kernel32.dll");
        if (!k) return false;
        find_first = reinterpret_cast<decltype(find_first)>(GetProcAddress(k, "FindFirstFileW"));
        find_next = reinterpret_cast<decltype(find_next)>(GetProcAddress(k, "FindNextFileW"));
        find_close = reinterpret_cast<decltype(find_close)>(GetProcAddress(k, "FindClose"));
        attributes = reinterpret_cast<decltype(attributes)>(GetProcAddress(k, "GetFileAttributesW"));
        create_directory = reinterpret_cast<decltype(create_directory)>(GetProcAddress(k, "CreateDirectoryW"));
        move = reinterpret_cast<decltype(move)>(GetProcAddress(k, "MoveFileExW"));
        return find_first && find_next && find_close && attributes && create_directory && move;
    }
} g_k;

std::string utf8(const std::wstring& w) {   // for the logs: every name readable whatever its letters
    if (w.empty()) return "";
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

// The name as maps_place.h judges it: ASCII as it is, any other letter as a byte no game's name has.
std::string judged(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) s += c < 128 ? static_cast<char>(c) : '\x80';
    return s;
}

bool there(const std::wstring& path) { return g_k.attributes(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

ULONGLONG now_ft() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return (static_cast<ULONGLONG>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

// A look at the folder maps\<name>: maps_place.h's FolderLook, and whether a file of it was written in the last 3 s.
maps_place::FolderLook look(const std::wstring& name, DWORD attributes, bool& busy) {
    maps_place::FolderLook f;
    f.name = judged(name);
    f.link = (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    busy = false;
    const std::wstring dir = L"maps\\" + name + L"\\";
    const ULONGLONG now = now_ft();
    WIN32_FIND_DATAW d;
    const HANDLE h = g_k.find_first((dir + L"*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return f;
    do {
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::wstring file = d.cFileName;
        const ULONGLONG t = (static_cast<ULONGLONG>(d.ftLastWriteTime.dwHighDateTime) << 32) | d.ftLastWriteTime.dwLowDateTime;
        if (now < t + QUIET_MS * 10000ULL) busy = true;
        if (_wcsicmp(file.c_str(), L"campaign.ini") == 0) f.campaign = true;
        else if (_wcsicmp(file.c_str(), L"editor_new.txt") == 0) f.scratch = true;
        else if (_wcsicmp(file.c_str(), L"pvp_only.txt") == 0) f.pvp = true;
        if (file.size() > 4 && _wcsicmp(file.c_str() + file.size() - 4, L".map") == 0) {
            ++f.maps;
            if (_wcsicmp(file.c_str(), (name + L".map").c_str()) == 0) f.own_map = true;
        }
    } while (g_k.find_next(h, &d));
    g_k.find_close(h);
    return f;
}

void registry_write(const char* value, const std::string& text) {
    HKEY k = nullptr;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(k, value, 0, REG_SZ, reinterpret_cast<const BYTE*>(text.c_str()), static_cast<DWORD>(text.size() + 1));
    RegCloseKey(k);
}

std::string registry_read(const char* value) {
    HKEY k = nullptr;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return "";
    char buffer[128] = {};
    DWORD size = sizeof buffer - 1, type = 0;
    const LONG r = RegQueryValueExA(k, value, nullptr, &type, reinterpret_cast<BYTE*>(buffer), &size);
    RegCloseKey(k);
    return r == ERROR_SUCCESS && type == REG_SZ ? std::string(buffer) : "";
}

// logs\\maps-moved.txt as it is (a line of why a folder stays is written there once, not at every start).
std::string read_log() {
    FILE* f = nullptr;
    std::string s;
    if (_wfopen_s(&f, L"logs\\maps-moved.txt", L"rb") != 0 || !f) return s;
    char buffer[4096];
    size_t n;
    while ((n = std::fread(buffer, 1, sizeof buffer, f)) > 0 && s.size() < (8u << 20)) s.append(buffer, n);
    std::fclose(f);
    return s;
}

void append_log(const std::vector<std::string>& lines) {
    CreateDirectoryW(L"logs", nullptr);
    FILE* f = nullptr;
    if (_wfopen_s(&f, L"logs\\maps-moved.txt", L"ab") != 0 || !f) return;
    for (const std::string& l : lines) std::fprintf(f, "%s\r\n", l.c_str());
    std::fclose(f);
}

bool g_waiting = false;   // a folder waited (a copy under way): looked at again later
int g_moves = 0;          // the moves of this run that moved something (menu_version.cpp looks for a new one)

// custom_maps\_README.txt, once: what the folder is and the way back (the files are as they were).
void readme() {
    const wchar_t* path = L"maps\\custom_maps\\_README.txt";
    if (there(path)) return;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") != 0 || !f) return;
    std::fprintf(f, "The players' maps: one folder each, found by the game by the folder's name. %s moved the maps "
                    "that lay directly in maps\\ here (logs\\maps-moved.txt); their files are as they were, so moving "
                    "a folder back into maps\\ is all an older version needs. The game's own maps, their folders "
                    "in capitals - SANDBOX, PERMAFROST and CLIFFWOOD - and the match maps' list pvp.lst lie here too; "
                    "every update writes them again, and keeps a copy you changed beside them (PERMAFROST_OLD) and the "
                    "lines you added to the list."
                    "\r\n",
                 openlocoland_title().c_str());
    std::fclose(f);
}
std::vector<std::wstring> g_told;   // the folders that stayed, said once a run

bool told(const std::wstring& name) {
    for (const std::wstring& t : g_told)
        if (_wcsicmp(t.c_str(), name.c_str()) == 0) return true;
    g_told.push_back(name);
    return false;
}

}  // namespace

// The move (see above). `start`: the look at the start (said in LocoFix.log even when nothing moves). True when a
// folder waited for a copy under way (the caller looks again in 3 s).
bool maps_move_run(bool start) {
    static bool ready = g_k.load();
    if (!ready) {
        if (start) patch::log("maps move: kernel32's functions not found - nothing moved");
        return false;
    }
    int maps = 0, campaigns = 0, stayed = 0;
    std::vector<std::string> lines;
    g_waiting = false;
    WIN32_FIND_DATAW d;
    const HANDLE h = g_k.find_first(L"maps\\*", &d);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::vector<std::pair<std::wstring, DWORD>> folders;
    do {
        if ((d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && wcscmp(d.cFileName, L".") != 0 && wcscmp(d.cFileName, L"..") != 0)
            folders.emplace_back(d.cFileName, d.dwFileAttributes);
    } while (g_k.find_next(h, &d));
    g_k.find_close(h);
    for (const auto& [name, attributes] : folders) {
        bool busy = false;
        const maps_place::FolderLook f = look(name, attributes, busy);
        const maps_place::Move m = maps_place::what_moves(f);
        const std::wstring from = L"maps\\" + name;
        if (m == maps_place::Move::Stays) {
            const std::string why = maps_place::stays_why(f);
            if (!why.empty() && !told(name)) lines.push_back("  " + utf8(from) + " stays: " + why);
            continue;
        }
        const std::wstring parent = m == maps_place::Move::Map ? L"maps\\custom_maps" : L"maps\\custom_story";
        const std::wstring to = parent + L"\\" + name;
        if (busy) {
            g_waiting = true;
            patch::log("maps move: %s is being written to - looked at again later", utf8(from).c_str());
            continue;
        }
        if (there(to)) {   // never over another folder: both stay, the new place's is the map / campaign
            if (told(name)) continue;
            lines.push_back("  " + utf8(from) + " stays: " + utf8(to) + " is there already (" +
                            (m == maps_place::Move::Map ? "that one is the map" : "that one is the campaign") +
                            "); rename one of them to keep both");
            continue;
        }
        g_k.create_directory(parent.c_str(), nullptr);
        if (!g_k.move(from.c_str(), to.c_str(), 0)) {
            const DWORD e = GetLastError();
            if (told(name)) continue;
            lines.push_back("  " + utf8(from) + " stays: it could not be moved (Windows error " + std::to_string(e) +
                            (e == ERROR_SHARING_VIOLATION || e == ERROR_ACCESS_DENIED ? ": a file of it is open, or no rights" : "") +
                            ") - it plays from where it is; the next start tries again");
            continue;
        }
        (m == maps_place::Move::Map ? maps : campaigns) += 1;
        lines.push_back("  " + utf8(from) + " -> " + utf8(to));
    }
    if (maps || campaigns) {
        maps_place_refresh();
        ++g_moves;
    }
    if (maps) readme();
    // the file: every move, and a folder's "stays" line only the first time it is said (the same line is in it already:
    // nothing new); LocoFix.log: all of this run's look
    const std::string written = read_log();
    std::vector<std::string> file;
    for (const std::string& l : lines)
        if (l.find(" stays: ") == std::string::npos) file.push_back(l);
        else if (written.find(l + "\r\n") == std::string::npos) {
            file.push_back(l);
            ++stayed;
        }
    if (!lines.empty()) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char stamp[32];
        std::snprintf(stamp, sizeof stamp, "%04u%02u%02u%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        char head[256];
        std::snprintf(head, sizeof head, "%04u-%02u-%02u %02u:%02u:%02u %s: %d map(s) moved to maps\\custom_maps, %d campaign(s) to "
                      "maps\\custom_story, %d left where they are", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
                      openlocoland_title().c_str(), maps, campaigns, stayed);
        lines.insert(lines.begin(), head);
        if (!file.empty()) {
            file.insert(file.begin(), head);
            // the way back, where a player who went back to an older version and misses the maps looks
            if (maps)
                file.push_back("  An older version (v0.2.15-beta.4 and before) does not look into maps\\custom_maps: to play these "
                               "maps there, move their folders back into maps\\ - their files are as they were.");
            if (campaigns)   // custom_story\ is the campaigns' place since v0.2.15-beta.2 (campaigns.cpp of those versions)
                file.push_back("  The campaigns: v0.2.15-beta.2 to beta.4 find them in maps\\custom_story as they are; an older "
                               "version (v0.2.14, v0.2.15-beta.1) needs each campaign's folder moved back into maps\\ "
                               "(maps\\custom_story\\<name> to maps\\<name>).");
            append_log(file);
        }
        for (const std::string& l : lines) patch::log("maps move: %s", l.c_str());
        if (maps || campaigns) {
            // kept until the main menu has shown it (a move while the player is in a mission or the editor waits for
            // the menu; the game closed first - the next start shows it): one not shown yet is added to
            int shown_maps = 0, shown_campaigns = 0;
            const std::string last = registry_read("MapsMovedLast");
            if (!last.empty() && last.substr(0, last.find(' ')) != registry_read("MapsMovedShown") &&
                sscanf_s(last.c_str(), "%*s %d %d", &shown_maps, &shown_campaigns) == 2) {
                maps += shown_maps;
                campaigns += shown_campaigns;
            }
            registry_write("MapsMovedLast", std::string(stamp) + " " + std::to_string(maps) + " " + std::to_string(campaigns));
        }
    } else if (start) {
        patch::log("maps move: nothing to move in maps\\");
    }
    return g_waiting;
}

int maps_move_count() { return g_moves; }

// The notice of the last move not yet shown (menu_version.cpp): its line in the pack's words, or "".
std::string maps_moved_notice() {
    const std::string last = registry_read("MapsMovedLast");
    if (last.empty() || last.substr(0, last.find(' ')) == registry_read("MapsMovedShown")) return "";
    int maps = 0, campaigns = 0;
    if (sscanf_s(last.c_str(), "%*s %d %d", &maps, &campaigns) != 2) return "";
    // the second line (after '\n'): the way back, which only this version can tell a player who goes back to an older one
    const std::string older =
        maps ? std::string("\n") + ui_text("MapsMovedOlder", "An older version finds them only after they are moved back into maps\\") : "";
    if (campaigns)   // its line has no room for the log's path: a line of its own after
        return ui_printf(ui_format("MapsMovedCampaigns", "Moved - maps: %d to maps\\custom_maps, campaigns: %d to custom_story"),
                         maps, campaigns) + older + "\n" +
               ui_text("MapsMovedList", "The list and the way back: logs\\maps-moved.txt");
    return ui_printf(ui_format("MapsMoved", "Maps moved to maps\\custom_maps: %d (logs\\maps-moved.txt)"), maps) + older;
}

// The notice shown in full: not again for that move.
void maps_moved_notice_shown() {
    const std::string last = registry_read("MapsMovedLast");
    if (!last.empty()) registry_write("MapsMovedShown", last.substr(0, last.find(' ')));
}

void install_maps_move() {
    maps_move_run(true);
}
