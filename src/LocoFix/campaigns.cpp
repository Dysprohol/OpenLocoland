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
#include <climits>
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
constexpr int MAX_PLACES = 100;   // five pages of the map
// An extern's number is one byte of the bytecode (0x41-0xfe); the engine's export.lgc declares most of 65-254,
// 232-238 are free (240-254 are its own: FirstTrain, SetPushLine ...).
constexpr int EXTERN_OF_LEVEL = 232, EXTERN_MISSION_OF_LEVEL = 233, EXTERN_COUNT = 234, EXTERN_PLACES = 235,
              EXTERN_TEXT = 236, EXTERN_LAYOUT = 237, EXTERN_SHOWN = 238;
constexpr int POINT_VID = 970, RING_VID = 972;   // the map page's points and the rings of places not made (game/objects.override)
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
    std::vector<std::pair<int, int>> given;   // [place - 1]: point<n>=x,y of campaign.ini, (INT_MIN, 0) when none
};

// The campaign's map page (menu.lgc CreateCampMenu): its missions are points on a way across the page, laid
// out from their number as the game's own campaign map lays its twenty - PAGE_POINTS a page, more pages after.
struct Point {
    int x = 0, y = 0;   // from the centre of the page's picture, as the game's xmaps / ymaps
};
constexpr int PAGE_POINTS = 20;           // at most this many a page: the game's map holds its 20 missions on one
struct Layout {
    std::vector<Point> points;                // [place - 1]
    std::vector<std::vector<Point>> route;    // [page]: the way's dots between the points
    int per = PAGE_POINTS;                    // points a page: the pages share the places evenly
};
constexpr int AREA_LEFT = -150, AREA_RIGHT = 150, AREA_TOP = -62, AREA_BOTTOM = 58;   // the points: above the page's two lines
constexpr int ROW_POINTS = 5;             // at most this many a row
constexpr int WOBBLE = 9;                 // every other point of a row this much up and down: a way, not a grid
constexpr int ROUTE_STEP = 5;             // between the way's dots
constexpr int ROUTE_GAP = 10;             // no dot this near a point (the way goes under it)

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
    c.given.assign(places, {INT_MIN, 0});
    for (int n = 1; n <= places; ++n) {
        int x = 0, y = 0;   // point<n>=x,y: the place's own point on its page (from the picture's centre)
        if (std::sscanf(value_of(ini, "point" + std::to_string(n)).c_str(), "%d , %d", &x, &y) == 2 &&
            x >= AREA_LEFT - 40 && x <= AREA_RIGHT + 40 && y >= AREA_TOP - 20 && y <= AREA_BOTTOM + 20)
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

// The points of one page's `count` missions: rows of at most ROW_POINTS from the bottom of the area up, each
// the other way than the one before (the way turns at the ends as the game's map's does), the points of a row
// evenly apart and every other one WOBBLE up or down; one row lies in the middle of the area. A row shorter
// than the others starts at its side with their spacing.
std::vector<Point> page_points(int count) {
    std::vector<Point> out;
    if (count <= 0) return out;
    const int rows = (count + ROW_POINTS - 1) / ROW_POINTS;
    const int per = (count + rows - 1) / rows;
    const double step = per > 1 ? double(AREA_RIGHT - AREA_LEFT) / (per - 1) : 0;
    for (int i = 0; i < count; ++i) {
        const int row = i / per, j = i % per;
        const int y = rows == 1 ? (AREA_TOP + AREA_BOTTOM) / 2 : AREA_BOTTOM - row * (AREA_BOTTOM - AREA_TOP) / (rows - 1);
        int x = per == 1 ? 0 : static_cast<int>(AREA_LEFT + j * step + 0.5);
        if (row % 2) x = AREA_LEFT + AREA_RIGHT - x;
        out.push_back({x, y + (count > 1 ? (j % 2 ? -WOBBLE : WOBBLE) : 0)});
    }
    return out;
}

// A point of the Catmull-Rom curve through b and c (a before b, d after c) at t of 0-1.
Point curve(const Point& a, const Point& b, const Point& c, const Point& d, double t) {
    auto f = [t](double p0, double p1, double p2, double p3) {
        return 0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t * t * t);
    };
    return {static_cast<int>(std::lround(f(a.x, b.x, c.x, d.x))), static_cast<int>(std::lround(f(a.y, b.y, c.y, d.y)))};
}

// The way through a page's points in order: a smooth curve, a dot every ROUTE_STEP px along it, none within
// ROUTE_GAP of a point.
std::vector<Point> page_route(const std::vector<Point>& p) {
    std::vector<Point> out;
    if (p.size() < 2) return out;
    double run = 0;
    Point last = p[0];
    for (size_t i = 0; i + 1 < p.size(); ++i) {
        const Point& a = p[i ? i - 1 : 0];
        const Point& d = p[i + 2 < p.size() ? i + 2 : i + 1];
        for (int s = 1; s <= 64; ++s) {
            const Point q = curve(a, p[i], p[i + 1], d, s / 64.0);
            run += std::hypot(double(q.x - last.x), double(q.y - last.y));
            last = q;
            if (run < ROUTE_STEP) continue;
            run = 0;
            bool close_by = false;
            for (const Point& k : p) close_by |= std::hypot(double(q.x - k.x), double(q.y - k.y)) < ROUTE_GAP;
            if (!close_by) out.push_back(q);
        }
    }
    return out;
}

Layout layout_of(const Campaign& c) {
    Layout l;
    // as few pages as hold the places PAGE_POINTS a page, the places shared evenly among them (21 places: 11 and
    // 10, not 20 and 1), so every page reads as a map of its own
    const int pages = c.places > 0 ? (c.places + PAGE_POINTS - 1) / PAGE_POINTS : 1;
    l.per = c.places > 0 ? (c.places + pages - 1) / pages : PAGE_POINTS;
    for (int page = 0; page < pages; ++page) {
        const int first = page * l.per, count = (std::max)(0, (std::min)(l.per, c.places - first));
        std::vector<Point> p = page_points(count);
        for (int k = 0; k < count; ++k)
            if (c.given[first + k].first != INT_MIN) p[k] = {c.given[first + k].first, c.given[first + k].second};
        l.points.insert(l.points.end(), p.begin(), p.end());
        l.route.push_back(page_route(p));
    }
    return l;
}

// What the menu shows now (CampaignShown): the mouse tips of the points name its missions.
int g_shown = 0, g_shown_page = 0, g_shown_won = 0;
Layout g_layout;
int g_layout_of = 0;

void scan() {
    g_campaigns.clear();
    g_layout_of = 0;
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

namespace {

const Layout* layout_for(int n) {
    const Campaign* c = campaign_at(n);
    if (!c) return nullptr;
    if (g_layout_of != n) {
        g_layout = layout_of(*c);
        g_layout_of = n;
    }
    return &g_layout;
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
        const int page = i / 1000, k = i % 1000;
        if (page < 0 || page >= static_cast<int>(l->route.size()) || k >= static_cast<int>(l->route[page].size())) return 0;
        return what == 5 ? l->route[page][k].x : l->route[page][k].y;
    }
    default: return 0;
    }
}

}  // namespace

// The mouse tip of the map page's point of direction `dir` (POINT_VID) or of a place not made (RING_VID, dir 1 ...):
// the mission's number, title and author, and whether it is won, not open yet, missing or not made.
bool campaigns_tip(const char* app, const char* key, std::string& out) {
    if (!g_shown || _stricmp(app, "MouseTips") != 0) return false;
    int nvid = 0, dir = 0;
    char tail[8] = "";
    if (std::sscanf(key, "MenuVid%dDir%d%7s", &nvid, &dir, tail) != 2 || (nvid != POINT_VID && nvid != RING_VID)) return false;
    if (nvid == RING_VID && dir == 0) return false;
    const Campaign* c = campaign_at(g_shown);
    const Layout* l = layout_for(g_shown);
    const int m = g_shown_page * (l ? l->per : PAGE_POINTS) + dir + (nvid == POINT_VID ? 1 : 0);
    if (!c || m < 1 || m > c->places) return false;
    const std::string map = c->maps[m - 1];
    char line[400];
    if (map.empty()) {
        std::snprintf(line, sizeof line, ui_format("CampaignTipNotMade", "%d. Not made yet"), m);
        out = line;
        return true;
    }
    const std::string title = custom_map_name_title(map), author = pack_text(c->authors[m - 1]);
    if (author.empty()) std::snprintf(line, sizeof line, ui_format("CampaignTip", "%d. %s"), m, title.c_str());
    else std::snprintf(line, sizeof line, ui_format("CampaignTipBy", "%d. %s, by %s"), m, title.c_str(), author.c_str());
    out = line;
    // the state after a space (an ini value loses the spaces it begins with)
    if (!map_folder_problem("maps\\" + c->folder + "\\" + map, map, false).empty())
        out += std::string(" ") + ui_text("CampaignTipMissing", "- its map is not in the campaign's folder");
    else if (m <= g_shown_won) out += std::string(" ") + ui_text("CampaignTipWon", "- won");
    else if (m > g_shown_won + 1) out += std::string(" ") + ui_text("CampaignTipLocked", "- first win the one before it");
    return true;
}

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
