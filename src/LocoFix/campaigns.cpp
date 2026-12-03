// The players' own campaigns: the menu's CUSTOM CAMPAIGNS page (docs/dev/formats.md "Campaigns").
//
// A campaign is one folder of maps\ that holds campaign.ini (UTF-8): its title (title=, and title_<code>=
// for a language pack's own), the number of its places (places=, the missions planned) and, for each
// mission made, the folder of its map (map<n>=) and its author's nick (by<n>=). Each map is a custom map
// in a subfolder - maps\<campaign>\<map>\<map>.map with its script, texts and brief.lst, its paths naming
// that folder. A place without a map is "not made yet"; a map whose folder is not there is shown as
// missing, nothing else.
//
// The menu's script cannot list folders or read an ini, so it asks here (the hook of Script_CallExtern,
// restart.cpp; numbers the engine leaves free, export.lgc): CampaignCount() 234 looks through maps\ again,
// CampaignPlaces(n) 235, and CampaignText(n, m, what) 236 the texts - what 0 the campaign's folder, 1 its
// title, 2 the folder of mission m's map ("" for a place not made), 3 the mission's title, 4 its author's
// nick (white), 5 why the map cannot be played ("" when it can: custom_maps.cpp's checks), 6 its .map's game
// path. A mission's script asks CampaignOfLevel() 232 and CampaignMissionOfLevel() 233 at its
// start (initdefault.lgc): the campaign and the place of the level being played, from the path the level
// was loaded by (custom_maps_level_guard), "" and 0 for any other level - so a win is written to the
// player's progress of that campaign (menuend.lgc: c<player>_<campaign>, the places won in order) and the
// menu comes back on the campaign's page.
#include "patch.h"

#include "custom_maps.h"
#include "editor_text.h"
#include "script_value.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

std::string language_code();     // language.cpp
unsigned language_codepage();    // language.cpp

namespace {

constexpr const char* INI = "campaign.ini";
const std::string WHITE = "\x1b\x07", GREEN = "\x1b\x02";   // the menu font's switches (Text_Draw: ESC and a font VID)
constexpr int MAX_PLACES = 40;
// An extern's number is one byte of the bytecode (0x41-0xfe); the engine's export.lgc declares most of 65-254,
// 232-238 are free (240-254 are its own: FirstTrain, SetPushLine ...).
constexpr int EXTERN_OF_LEVEL = 232, EXTERN_MISSION_OF_LEVEL = 233, EXTERN_COUNT = 234, EXTERN_PLACES = 235,
              EXTERN_TEXT = 236;
enum Text { FOLDER = 0, TITLE = 1, MISSION = 2, MISSION_TITLE = 3, MISSION_AUTHOR = 4, MISSION_PROBLEM = 5, MISSION_MAP = 6 };
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);

struct Campaign {
    std::string folder;                 // its folder in maps\, as spelled on disk
    std::string title;                  // in the pack's code page, capitals
    int places = 0;
    std::vector<std::string> maps;      // [place - 1]: the map's folder, "" for a place not made
    std::vector<std::string> authors;   // [place - 1]: the nick as written (UTF-8)
};

std::vector<Campaign> g_campaigns;
std::string g_level_campaign;   // the campaign of the level last loaded (the menu's level leaves it)
int g_level_place = 0;

bool exists(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool same(const std::string& a, const std::string& b) { return lstrcmpiA(a.c_str(), b.c_str()) == 0; }

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string read_file(const std::string& path) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    const DWORD size = GetFileSize(f, nullptr);
    std::string data(size < 65536 ? size : 0, '\0');
    DWORD got = 0;
    if (!data.empty() && (!ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()))
        data.clear();
    CloseHandle(f);
    return data;
}

// UTF-8 -> the pack's code page (a letter it has not becomes '?').
std::string pack_text(const std::string& utf8) {
    if (utf8.empty()) return "";
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &w[0], n);
    const unsigned cp = language_codepage();
    const int m = WideCharToMultiByte(cp, 0, w.data(), n, nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(m), '\0');
    WideCharToMultiByte(cp, 0, w.data(), n, &out[0], m, nullptr, nullptr);
    return out;
}

// The [campaign] section of campaign.ini: key (small letters) -> value (UTF-8, a BOM dropped).
std::vector<std::pair<std::string, std::string>> read_ini(const std::string& path) {
    std::string text = read_file(path);
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    std::vector<std::pair<std::string, std::string>> out;
    bool in = false;
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        const std::string line = trim(text.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            in = same(line, "[campaign]");
            continue;
        }
        const size_t eq = line.find('=');
        if (in && eq != std::string::npos) out.emplace_back(lower(trim(line.substr(0, eq))), trim(line.substr(eq + 1)));
    }
    return out;
}

std::string value_of(const std::vector<std::pair<std::string, std::string>>& ini, const std::string& key) {
    for (const auto& kv : ini)
        if (kv.first == key) return kv.second;
    return "";
}

// A map's folder named in campaign.ini: one plain folder name (no path, no dots alone).
bool plain_name(const std::string& name) {
    if (name.empty() || name == "." || name == ".." || name.size() > 64) return false;
    for (char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || u > 126 || std::strchr("\\/:*?\"<>|", c)) return false;
    }
    return true;
}

bool read_campaign(const std::string& folder, Campaign& c) {
    const std::string dir = "maps\\" + folder;
    if (!exists(dir + "\\" + INI)) return false;
    const auto ini = read_ini(dir + "\\" + INI);
    c.folder = folder;
    std::string title = value_of(ini, "title_" + lower(language_code()));
    if (title.empty()) title = value_of(ini, "title");
    if (title.empty()) title = folder;
    c.title = ui_upper(pack_text(title));
    int places = std::atoi(value_of(ini, "places").c_str());
    int last = 0;
    for (int n = 1; n <= MAX_PLACES; ++n)
        if (!value_of(ini, "map" + std::to_string(n)).empty()) last = n;
    if (places < last) places = last;
    if (places > MAX_PLACES) places = MAX_PLACES;
    c.places = places;
    c.maps.assign(places, "");
    c.authors.assign(places, "");
    for (int n = 1; n <= places; ++n) {
        const std::string map = value_of(ini, "map" + std::to_string(n));
        if (!map.empty() && !plain_name(map)) {
            patch::log("campaigns: %s\\%s: map%d=%s is not a folder's name - the place is shown as not made", dir.c_str(), INI, n, map.c_str());
            continue;
        }
        c.maps[n - 1] = map;
        c.authors[n - 1] = value_of(ini, "by" + std::to_string(n));
    }
    return true;
}

void scan() {
    g_campaigns.clear();
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA("maps\\*", &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || f.cFileName[0] == '.') continue;
        Campaign c;
        if (read_campaign(f.cFileName, c)) g_campaigns.push_back(c);
    } while (FindNextFileA(h, &f));
    FindClose(h);
    std::sort(g_campaigns.begin(), g_campaigns.end(),
              [](const Campaign& a, const Campaign& b) { return lstrcmpiA(a.title.c_str(), b.title.c_str()) < 0; });
    std::string names;
    for (const Campaign& c : g_campaigns) names += (names.empty() ? "" : ", ") + c.folder + " (" + std::to_string(c.places) + ")";
    patch::log("campaigns: %u found%s%s", static_cast<unsigned>(g_campaigns.size()), names.empty() ? "" : ": ", names.c_str());
}

const Campaign* campaign_at(int n) {
    return n >= 1 && n <= static_cast<int>(g_campaigns.size()) ? &g_campaigns[n - 1] : nullptr;
}

std::string mission_of(const Campaign* c, int m) {
    return c && m >= 1 && m <= c->places ? c->maps[m - 1] : "";
}

// maps\<campaign>\<map>\<map>.map of a campaign's place, any case: the campaign's folder and the place (1 ...);
// false for any other path.
bool place_of_path(const std::string& path, std::string& campaign, int& place) {
    if (path.size() < 6 || !same(path.substr(0, 5), "maps\\")) return false;
    const std::string rest = path.substr(5);
    const size_t a = rest.find('\\');
    if (a == std::string::npos || a == 0) return false;
    const size_t b = rest.find('\\', a + 1);
    if (b == std::string::npos || rest.find('\\', b + 1) != std::string::npos) return false;
    const std::string folder = rest.substr(0, a), map = rest.substr(a + 1, b - a - 1);
    if (!same(rest.substr(b + 1), map + ".map")) return false;
    Campaign c;
    if (!read_campaign(folder, c)) return false;
    for (int n = 1; n <= c.places; ++n)
        if (!c.maps[n - 1].empty() && same(c.maps[n - 1], map)) {
            campaign = c.folder;
            place = n;
            return true;
        }
    return false;
}

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

void push_int(uint8_t* world, int v) { reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, v); }

void push_text(uint8_t* world, std::string text) {
    char* p = text.empty() ? const_cast<char*>("") : &text[0];
    reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(world + WORLD_SCRIPT, nullptr, &p);
}

}  // namespace

bool campaign_folder_named(const std::string& folder) {
    return !folder.empty() && plain_name(folder) && exists("maps\\" + folder + "\\" + INI);
}

bool campaign_map_path(const std::string& path) {
    if (path.size() < 6 || !same(path.substr(0, 5), "maps\\")) return false;
    const size_t a = path.find('\\', 5);
    return a != std::string::npos && campaign_folder_named(path.substr(5, a - 5));
}

bool campaign_mission_path(const std::string& path) {
    std::string campaign;
    int place = 0;
    return place_of_path(path, campaign, place);
}

void campaigns_level_loading(const char* map) {
    if (!map || same(map, "maps\\menu.map")) return;   // the menu keeps the campaign it came back from
    std::string campaign;
    int place = 0;
    if (place_of_path(map, campaign, place)) {
        g_level_campaign = campaign;
        g_level_place = place;
        patch::log("campaigns: %s is place %d of the campaign %s", map, place, campaign.c_str());
    } else {
        g_level_campaign.clear();
        g_level_place = 0;
    }
}

bool campaigns_extern(uint8_t* world, int function) {
    if (function < EXTERN_OF_LEVEL || function > EXTERN_TEXT) return false;
    switch (function) {
    case EXTERN_OF_LEVEL: push_text(world, g_level_campaign); return true;
    case EXTERN_MISSION_OF_LEVEL: push_int(world, g_level_place); return true;
    case EXTERN_COUNT:
        scan();
        push_int(world, static_cast<int>(g_campaigns.size()));
        return true;
    case EXTERN_PLACES: {
        const Campaign* c = campaign_at(pop_int(world));
        push_int(world, c ? c->places : 0);
        return true;
    }
    default: break;
    }
    const int what = pop_int(world);   // the arguments: the last on top
    const int m = pop_int(world);
    const Campaign* c = campaign_at(pop_int(world));
    const std::string map = mission_of(c, m);
    const std::string dir = map.empty() ? "" : "maps\\" + c->folder + "\\" + map;
    switch (what) {
    case FOLDER: push_text(world, c ? c->folder : ""); break;
    case TITLE: push_text(world, c ? c->title : ""); break;
    case MISSION: push_text(world, map); break;
    case MISSION_TITLE: push_text(world, map.empty() ? "" : custom_map_name_title(map)); break;
    case MISSION_AUTHOR:   // the nick in its own letters, white (ESC 07 ... ESC 02), as the thanks pages show nicks
        push_text(world, map.empty() || c->authors[m - 1].empty() ? "" : WHITE + pack_text(c->authors[m - 1]) + GREEN);
        break;
    case MISSION_PROBLEM: push_text(world, map.empty() ? "" : map_folder_problem(dir, map, true)); break;
    case MISSION_MAP: push_text(world, map.empty() ? "" : dir + "\\" + map + ".map"); break;
    default: push_text(world, ""); break;
    }
    return true;
}
