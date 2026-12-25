// The players' own campaigns: the menu's CUSTOM CAMPAIGNS page (docs/dev/formats.md "Campaigns").
//
// A campaign is one folder of maps\custom_story\ that holds campaign.ini (UTF-8): its title (title=, and
// title_<code>= for a language pack's own), the number of its places (places=, the missions planned) and, for
// each mission made, the folder of its map (map<n>=) and its author's nick (by<n>=). Each map is a custom map
// in a subfolder - maps\custom_story\<campaign>\<map>\<map>.map with its script, texts and brief.lst, its
// paths naming that folder. A place without a map is "not made yet"; a map whose folder is not there is shown
// as missing, nothing else. Up to v0.2.15-beta.1 a campaign was a folder of maps\ itself: one copied there by
// hand is still found and played from there (old_place), unless maps\custom_story\ has one of the same folder
// name - a campaign is the player's by that name (its progress c<player>_<campaign>, its page's way), so one
// name is one campaign, the new place's.
//
// The menu's script cannot list folders or read an ini, so it asks here (the hook of Script_CallExtern,
// restart.cpp; numbers the engine leaves free, export.lgc): CampaignCount() 234 looks through maps\ again,
// CampaignPlaces(n) 235, and CampaignText(n, m, what) 236 the texts - what 0 the campaign's folder, 1 its
// title, 2 the folder of mission m's map ("" for a place not made), 3 the mission's title, 4 its author's
// nick (white), 5 why the map cannot be played ("" when it can: custom_maps.cpp's checks), 6 its .map's game
// path, 7 its folder's game path (its brief.lst there). A mission's script asks CampaignOfLevel() 232 and
// CampaignMissionOfLevel() 233 at its start (initdefault.lgc): the campaign and the place of the level being played, from the path the level
// was loaded by (custom_maps_level_guard), "" and 0 for any other level - so a win is written to the
// player's progress of that campaign (menuend.lgc: c<player>_<campaign>, the places won in order) and the
// menu comes back on the campaign's page.
#include "patch.h"

#include "campaign_way.h"
#include "custom_maps.h"
#include "editor_text.h"
#include "script_value.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <climits>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

std::string language_code();     // language.cpp
unsigned language_codepage();    // language.cpp

namespace {

constexpr const char* INI = "campaign.ini";
const std::string WHITE = "\x1b\x07", GREEN = "\x1b\x02";   // the menu font's switches (Text_Draw: ESC and a font VID)
constexpr size_t TITLE_LETTERS = 20;   // the header's big letters: 20 of them reach the page's frame
constexpr int MAX_PLACES = 100;   // five pages of the map
// An extern's number is one byte of the bytecode (0x41-0xfe); the engine's export.lgc declares most of 65-254,
// 232-238 are free (240-254 are its own: FirstTrain, SetPushLine ...).
constexpr int EXTERN_OF_LEVEL = 232, EXTERN_MISSION_OF_LEVEL = 233, EXTERN_COUNT = 234, EXTERN_PLACES = 235,
              EXTERN_TEXT = 236, EXTERN_LAYOUT = 237, EXTERN_SHOWN = 238;
constexpr int POINT_VID = 970, RING_VID = 972;   // the map page's points and the rings of places not made (game/objects.override)
enum Text { FOLDER = 0, TITLE = 1, MISSION = 2, MISSION_TITLE = 3, MISSION_AUTHOR = 4, MISSION_PROBLEM = 5, MISSION_MAP = 6,
            MISSION_DIR = 7 };
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);

struct Campaign {
    std::string folder;                 // its folder's name, as spelled on disk: the campaign's name for the progress
    std::string dir;                    // its folder's game path: maps\custom_story\<folder> (maps\<folder> at the old place)
    std::string title;                  // in the pack's code page, capitals
    int places = 0;
    std::vector<std::string> maps;      // [place - 1]: the map's folder, "" for a place not made
    std::vector<std::string> authors;   // [place - 1]: the nick as written (UTF-8)
    std::vector<std::pair<int, int>> given;   // [place - 1]: point<n>=x,y of campaign.ini, (INT_MIN, 0) when none
};

// The campaign's map page (menu.lgc CreateCampMenu): its missions are points on a way across the page, laid
// out from their number as the game's own campaign map lays its twenty (campaign_way.h).
struct Point {
    int x = 0, y = 0;   // from the centre of the page's picture, as the game's xmaps / ymaps
};
struct Layout {
    std::vector<Point> points;                // [place - 1]
    std::vector<std::vector<Point>> route;    // [page]: the line's dots between the points
    int per = campaign_way::PAGE_POINTS;      // points a page: the pages share the places evenly
};
using campaign_way::AREA_LEFT;
using campaign_way::AREA_RIGHT;
using campaign_way::AREA_TOP;
using campaign_way::AREA_BOTTOM;
using campaign_way::PAGE_POINTS;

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

const std::string CAMPAIGNS = std::string("maps\\") + CAMPAIGNS_FOLDER;   // maps\custom_story

// The campaign of the folder `dir` (a game path) named `folder`: false when it holds no campaign.ini.
bool read_campaign(const std::string& dir, const std::string& folder, Campaign& c) {
    if (!exists(dir + "\\" + INI)) return false;
    const auto ini = read_ini(dir + "\\" + INI);
    c.folder = folder;
    c.dir = dir;
    std::string title = value_of(ini, "title_" + lower(language_code()));
    if (title.empty()) title = value_of(ini, "title");
    if (title.empty()) title = folder;
    c.title = ui_upper(pack_text(title));
    if (c.title.size() > TITLE_LETTERS) c.title = trim(c.title.substr(0, TITLE_LETTERS));   // the page's header: within the page
    int places = std::atoi(value_of(ini, "places").c_str());
    int last = 0;
    for (int n = 1; n <= MAX_PLACES; ++n)
        if (!value_of(ini, "map" + std::to_string(n)).empty()) last = n;
    if (places < last) places = last;
    if (places > MAX_PLACES) places = MAX_PLACES;
    c.places = places;
    c.maps.assign(places, "");
    c.authors.assign(places, "");
    c.given.assign(places, {INT_MIN, 0});
    for (int n = 1; n <= places; ++n) {
        int x = 0, y = 0;   // point<n>=x,y: the place's own point on its page (from the picture's centre)
        if (std::sscanf(value_of(ini, "point" + std::to_string(n)).c_str(), "%d , %d", &x, &y) == 2 &&
            x >= AREA_LEFT && x <= AREA_RIGHT && y >= AREA_TOP && y <= AREA_BOTTOM)
            c.given[n - 1] = {x, y};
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

// The page's points and line: campaign_way.h (the same code tools/test_campaign_way.cpp checks).
Layout layout_of(const Campaign& c) {
    using namespace campaign_way;
    Layout l;
    const int pages = pages_of(c.places);
    l.per = per_page(c.places);
    for (int page = 0; page < pages; ++page) {
        const int first = page * l.per, count = (std::max)(0, (std::min)(l.per, c.places - first));
        std::vector<PointF> pts, way;
        int tries = 0;
        if (count == 1) pts.push_back({0, 0});
        else if (count > 1 && !free_page(c.folder, page, count, pts, way, tries))
            patch::log("campaigns: %s page %d: no free way in %d tries - its points in rows", c.folder.c_str(), page + 1, tries);
        bool given = false;   // a campaign's own points (point<n>=x,y): the way a smooth curve through them all
        for (int k = 0; k < count; ++k)
            if (c.given[first + k].first != INT_MIN) {
                pts[k] = {double(c.given[first + k].first), double(c.given[first + k].second)};
                given = true;
            }
        if (given) way = curve_through(pts);
        for (const PointF& p : pts) l.points.push_back({static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y))});
        std::vector<Point> dots;
        for (const PointF& d : line_dots(way, pts)) dots.push_back({static_cast<int>(d.x), static_cast<int>(d.y)});
        l.route.push_back(dots);
    }
    return l;
}

// What the menu shows now (CampaignShown): the mouse tips of the points name its missions.
int g_shown = 0, g_shown_page = 0, g_shown_won = 0;
// The layouts made, by what makes them (the folder, the places, the points given): a page's way takes up to a
// few hundred tries, so it is made once a run, not at every look of the page.
std::map<std::string, Layout> g_layouts;

// The folders of `dir` (a game path), as spelled on disk.
std::vector<std::string> folders_of(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != '.') out.push_back(f.cFileName);
    while (FindNextFileA(h, &f));
    FindClose(h);
    return out;
}

// A campaign at the old place, maps\<folder>\ (up to v0.2.15-beta.1): one copied there by hand still plays.
bool old_place(const std::string& folder) { return !same(folder, CAMPAIGNS_FOLDER); }

void scan() {
    g_campaigns.clear();
    for (const std::string& folder : folders_of(CAMPAIGNS)) {
        Campaign c;
        if (read_campaign(CAMPAIGNS + "\\" + folder, folder, c)) g_campaigns.push_back(c);
    }
    for (const std::string& folder : folders_of("maps")) {   // the old place
        if (!old_place(folder)) continue;
        bool taken = false;
        for (const Campaign& c : g_campaigns) taken |= same(c.folder, folder);
        Campaign c;
        if (!read_campaign("maps\\" + folder, folder, c)) continue;
        if (taken) patch::log("campaigns: maps\\%s is not listed - %s\\%s has the campaign of that name", folder.c_str(), CAMPAIGNS.c_str(), folder.c_str());
        else g_campaigns.push_back(c);
    }
    std::sort(g_campaigns.begin(), g_campaigns.end(),
              [](const Campaign& a, const Campaign& b) { return lstrcmpiA(a.title.c_str(), b.title.c_str()) < 0; });
    std::string names;
    for (const Campaign& c : g_campaigns)
        names += (names.empty() ? "" : ", ") + c.folder + " (" + std::to_string(c.places) + (same(c.dir, "maps\\" + c.folder) ? ", the old place" : "") + ")";
    patch::log("campaigns: %u found%s%s", static_cast<unsigned>(g_campaigns.size()), names.empty() ? "" : ": ", names.c_str());
}

const Campaign* campaign_at(int n) {
    return n >= 1 && n <= static_cast<int>(g_campaigns.size()) ? &g_campaigns[n - 1] : nullptr;
}

std::string mission_of(const Campaign* c, int m) {
    return c && m >= 1 && m <= c->places ? c->maps[m - 1] : "";
}

// The folder of the campaign a game path lies in: maps\custom_story\<campaign>\... (`dir` that folder's game
// path, `rest` what follows it), or maps\<campaign>\... of the old place when that folder holds a campaign.ini;
// false for any other path.
bool campaign_of_path(const std::string& path, std::string& dir, std::string& folder, std::string& rest) {
    const std::string root = CAMPAIGNS + "\\";
    std::string base;
    if (path.size() > root.size() && same(path.substr(0, root.size()), root)) base = root;
    else if (path.size() > 5 && same(path.substr(0, 5), "maps\\")) base = "maps\\";
    else return false;
    const size_t a = path.find('\\', base.size());
    if (a == std::string::npos || a == base.size()) return false;
    folder = path.substr(base.size(), a - base.size());
    dir = path.substr(0, a);
    rest = path.substr(a + 1);
    if (base.size() == 5 && !old_place(folder)) return false;
    return exists(dir + "\\" + INI);
}

// <campaign folder>\<map>\<map>.map of a campaign's place, any case: the campaign's folder name and the place
// (1 ...); false for any other path.
bool place_of_path(const std::string& path, std::string& campaign, int& place) {
    std::string dir, folder, rest;
    if (!campaign_of_path(path, dir, folder, rest)) return false;
    const size_t b = rest.find('\\');
    if (b == std::string::npos || b == 0 || rest.find('\\', b + 1) != std::string::npos) return false;
    const std::string map = rest.substr(0, b);
    if (!same(rest.substr(b + 1), map + ".map")) return false;
    Campaign c;
    if (!read_campaign(dir, folder, c)) return false;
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

// A folder of maps\ that holds a campaign at the old place (maps\<folder>\campaign.ini): not a custom map.
bool campaign_folder_named(const std::string& folder) {
    return !folder.empty() && plain_name(folder) && old_place(folder) && exists("maps\\" + folder + "\\" + INI);
}

// A file of the players' campaigns: anything in maps\custom_story\, or in a campaign's folder at the old place.
bool campaign_map_path(const std::string& path) {
    const std::string root = CAMPAIGNS + "\\";
    if (path.size() > root.size() && same(path.substr(0, root.size()), root)) return true;
    std::string dir, folder, rest;
    return campaign_of_path(path, dir, folder, rest);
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

namespace {

const Layout* layout_for(int n) {
    const Campaign* c = campaign_at(n);
    if (!c) return nullptr;
    std::string key = lower(c->folder) + "#" + std::to_string(c->places);
    for (const auto& g : c->given) key += "#" + std::to_string(g.first) + "," + std::to_string(g.second);
    auto it = g_layouts.find(key);
    if (it == g_layouts.end()) it = g_layouts.emplace(key, layout_of(*c)).first;
    return &it->second;
}

// CampaignLayout(n, i, what): what 0 - the pages; 1, 2 - the x, y of mission i's point (from the page's
// centre); 3 - the page of mission i (from 0); 4 - the way's dots on page i; 5, 6 - the x, y of dot k of page p,
// i = p * 1000 + k; 7 - the first mission of page i; 8 - the missions on page i.
int layout_value(int n, int i, int what) {
    const Layout* l = layout_for(n);
    if (!l) return 0;
    const int places = static_cast<int>(l->points.size());
    switch (what) {
    case 0: return (std::max)(1, static_cast<int>(l->route.size()));
    case 1: case 2: return i >= 1 && i <= places ? (what == 1 ? l->points[i - 1].x : l->points[i - 1].y) : 0;
    case 3: return i >= 1 ? (i - 1) / l->per : 0;
    case 7: return i * l->per + 1;   // the first mission of page i
    case 8: return i >= 0 && i < static_cast<int>(l->route.size()) ? (std::max)(0, (std::min)(l->per, places - i * l->per)) : 0;
    case 4: return i >= 0 && i < static_cast<int>(l->route.size()) ? static_cast<int>(l->route[i].size()) : 0;
    case 5: case 6: {
        // any map's script may call it: i -1 ... -999 is page 0 with a negative dot, which read before the page's dots
        const int page = i / 1000, k = i % 1000;
        if (i < 0 || page >= static_cast<int>(l->route.size()) || k >= static_cast<int>(l->route[page].size())) return 0;
        return what == 5 ? l->route[page][k].x : l->route[page][k].y;
    }
    default: return 0;
    }
}

}  // namespace

// The mouse tip over the map page's point of direction `dir` (POINT_VID) or over a place not made (RING_VID,
// dir 1 ...): the mission's number and title, as the game's map names its missions ("Misja 4: Cytadela") - the
// page's line under the map gives the rest (the author, won, missing, the editor's icon), so the same words are
// never on the screen twice. The point is kept for campaigns_tip_place, which puts the tip where it hides
// neither the point nor the page's lines.
bool g_tip_pending = false;
std::vector<campaign_way::PointF> g_tip_points, g_tip_dots;   // the page's points and line, for campaign_way::tip_place
size_t g_tip_own = 0;                                         // the tip's point among them

bool campaigns_tip(const char* app, const char* key, std::string& out) {
    if (!g_shown || _stricmp(app, "MouseTips") != 0) return false;
    int nvid = 0, dir = 0;
    char tail[8] = "";
    if (std::sscanf(key, "MenuVid%dDir%d%7s", &nvid, &dir, tail) != 2 || (nvid != POINT_VID && nvid != RING_VID)) return false;
    if (nvid == RING_VID && dir == 0) return false;
    const Campaign* c = campaign_at(g_shown);
    const Layout* l = layout_for(g_shown);
    const int m = g_shown_page * (l ? l->per : PAGE_POINTS) + dir + (nvid == POINT_VID ? 1 : 0);
    if (!c || !l || m < 1 || m > c->places) return false;
    const std::string map = c->maps[m - 1];
    char line[400];
    if (map.empty()) std::snprintf(line, sizeof line, ui_format("CampaignTipNotMade", "Mission %d: not made yet"), m);
    else std::snprintf(line, sizeof line, ui_format("CampaignTip", "Mission %d: %s"), m, custom_map_name_title(map).c_str());
    out = line;
    const int first = g_shown_page * l->per, last = (std::min)(c->places, first + l->per);
    g_tip_points.clear();
    for (int i = first; i < last && i < static_cast<int>(l->points.size()); ++i)
        g_tip_points.push_back({static_cast<double>(l->points[i].x), static_cast<double>(l->points[i].y)});
    g_tip_dots.clear();
    if (g_shown_page < static_cast<int>(l->route.size()))
        for (const Point& d : l->route[g_shown_page]) g_tip_dots.push_back({static_cast<double>(d.x), static_cast<double>(d.y)});
    g_tip_own = static_cast<size_t>(m - 1 - first);
    g_tip_pending = g_tip_own < g_tip_points.size();
    return true;
}

// The place of the mouse tip just made over a point of the map page (interface_texts.cpp's hook of MouseTip_Update;
// the view and the tip's size in the screen's pixels, `x` / `y` its left and top as the engine keeps them): beside
// its point where it hides none of the page's other points and the least of the line (campaign_way::tip_place),
// held inside the page's map (its edges from the picture's centre, the centre where menu.lgc puts it: MAIN_X /
// MAIN_Y of a 1024 x 768 menu, so at the view's middle +22, -18). The engine puts every tip 5 px right of the
// cursor and 10 px above it, pushed left only at the screen's edge: over the page's points it hid the line under
// the map and ran out of the page. False when the tip is not a point's.
bool campaigns_tip_place(float view_left, float view_top, float view_right, float view_bottom, float width, float height,
                         float& x, float& y) {
    if (!g_tip_pending) return false;
    g_tip_pending = false;
    static const double FIELD[4] = {-186, -80, 186, 92};   // bottom: above the line under the map (its letters from 98)
    const float cx = (view_left + view_right) / 2 + 22, cy = (view_top + view_bottom) / 2 - 18;
    const campaign_way::PointF at = campaign_way::tip_place(g_tip_points, g_tip_dots, g_tip_own, width, height, FIELD);
    x = cx + static_cast<float>(at.x);
    y = cy + static_cast<float>(at.y);
    return true;
}

namespace {

// A nick for the page's line: in the pack's code page, cut to NICK_LETTERS with "..." when longer, so the line never
// runs into the state's column.
constexpr size_t NICK_LETTERS = 16;
std::string nick_text(const std::string& utf8) {
    std::string t = pack_text(utf8);
    if (language_codepage() != CP_UTF8 && t.size() > NICK_LETTERS) t = t.substr(0, NICK_LETTERS - 3) + "...";
    return t;
}

}  // namespace

bool campaigns_extern(uint8_t* world, int function) {
    if (function < EXTERN_OF_LEVEL || function > EXTERN_SHOWN) return false;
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
    case EXTERN_SHOWN: {   // CampaignShown(n, page, won): what the map page shows, for its mouse tips
        g_shown_won = pop_int(world);
        g_shown_page = pop_int(world);
        g_shown = pop_int(world);
        return true;
    }
    case EXTERN_LAYOUT: {   // CampaignLayout(n, i, what): the map page's layout, layout_text below
        const int what = pop_int(world), i = pop_int(world), n = pop_int(world);
        push_int(world, layout_value(n, i, what));
        return true;
    }
    default: break;
    }
    const int what = pop_int(world);   // the arguments: the last on top
    const int m = pop_int(world);
    const Campaign* c = campaign_at(pop_int(world));
    const std::string map = mission_of(c, m);
    const std::string dir = map.empty() ? "" : c->dir + "\\" + map;
    switch (what) {
    case FOLDER: push_text(world, c ? c->folder : ""); break;
    case TITLE: push_text(world, c ? c->title : ""); break;
    case MISSION: push_text(world, map); break;
    case MISSION_TITLE: push_text(world, map.empty() ? "" : custom_map_name_title(map)); break;
    case MISSION_AUTHOR:   // the nick in its own letters, white (ESC 07 ... ESC 02), as the thanks pages show nicks
        push_text(world, map.empty() || c->authors[m - 1].empty() ? "" : WHITE + nick_text(c->authors[m - 1]) + GREEN);
        break;
    case MISSION_PROBLEM: push_text(world, map.empty() ? "" : map_folder_problem(dir, map, true)); break;
    case MISSION_MAP: push_text(world, map.empty() ? "" : dir + "\\" + map + ".map"); break;
    case MISSION_DIR: push_text(world, dir); break;
    default: push_text(world, ""); break;
    }
    return true;
}
