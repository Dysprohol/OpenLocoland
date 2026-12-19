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

#include "custom_maps.h"
#include "editor_exchange.h"
#include "editor_text.h"
#include "mod_icons.h"
#include "mods.h"
#include "mods_merge.h"
#include "mods_zips.h"
#include "mods_window.h"
#include "vid_shadow.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

void add_launcher_label(int id, const char* key);                        // language.cpp
std::wstring launcher_text(const char* key, const wchar_t* fallback);    // language.cpp
void add_launcher_relabel(void (*relabel)(HWND dialog));                 // language.cpp
std::string language_code();                                             // language.cpp
std::string language_file(const std::string& path);                      // language.cpp
unsigned language_codepage();                                            // language.cpp
bool campaigns_tip(const char* app, const char* key, std::string& out);   // campaigns.cpp: the campaign map's points

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_GetPrivateProfileStringA = 0x475118;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // RegPath in Locoland.cfg
constexpr char REG_VALUE[] = "Mods";
constexpr int ID_RESOLUTION = 1001;
constexpr int ID_MODS = 1160;          // launcher_layout.cpp puts them in the game's part
constexpr int ID_MODS_STATUS = 1161;
constexpr int ID_MODS_LIST = 1162;     // the "..." at the line's end: the window of the mods and the custom maps
constexpr int ROW_Y = 236;        // dialog units: under the options' graphics row (options.cpp, 222); launcher_layout.cpp moves it
constexpr int ROW_HEIGHT = 14;    // dialog units added to the launcher (update_check.cpp's rows follow at 250)
constexpr char MERGED[] = "mods\\.merged\\objects.res";

struct Mod {
    std::string folder;
    std::string map;    // the map whose folder brought it (maps\<map>\mods\<folder>); empty for one of the mods folder
    std::string rel;    // its folder, relative to the game folder
    bool off = false;   // one of the mods folder while the launcher's box Mods is not ticked
    std::string name;   // mod.ini's name= (UTF-8), else the folder
    std::string line;   // the report's line
    std::vector<std::string> notes;   // the report's lines after it (its types' sizes taken from their pictures)
    bool applied = false;
    std::vector<std::pair<std::string, int>> objects;   // the object types it added: name, number
    std::vector<mods_merge::ThingPalette> palette;      // its JSON things' palette rows (read_palette takes them after palette.tsv's)
    std::vector<mods_merge::ThingName> names;           // its JSON things' names (after its strings.ini's)
};

struct ObjectName {
    std::string chosen, english;   // UTF-8, from the mod's strings.ini of the chosen language and of English
    std::string own;               // CP1251, objects.tsv's name
    std::string folder;
    std::string id;                // mod:name
};

std::string g_folder;   // the game folder, with a trailing backslash
bool g_enabled = true;  // the launcher's box
bool g_maps_only = false;   // the merge holds only the mods the maps bring along (the box not ticked)
std::vector<std::string> g_source_notes;        // which copies of a mod were left (mods_merge::mod_sources)
mods_zips::Result g_zips;                       // the zips of mods\ and maps\ taken in as the game started (mods_zips.h)
std::vector<Mod> g_mods;
std::string g_merged;   // objects.res with the mods; empty when no mod applies
std::string g_problem;  // objects.res could not be read
std::map<int, ObjectName> g_names;              // the mods' object types in use, by number
std::vector<std::pair<std::string, int>> g_numbers;   // numbers.tsv: every mod:name -> number given so far
std::map<int, int> g_classes;                   // the spriteClass of every type, of the merged data (the maps' SPRD)
std::vector<ModPaletteObject> g_palette;
std::map<int, int> g_events;                    // events.tsv: a mod's type -> the game's type whose script events it takes
std::vector<std::string> g_event_notes;         // for logs\mods.txt

// The mods' types' icons (mod_icons.h): which types get a frame of the atlases, and the atlases the merged
// objects.res names instead of the game's (mods\.merged\455icon.vid...), written as the game opens objects.res.
struct Atlas {
    std::string image;    // the game's picture of the atlas type (vid\455icon.vid)
    std::string merged;   // the merged one, relative to the game folder
};
mods_merge::Res g_res;                          // the merged objects.res, for making the icons
std::vector<mod_icons::IconPlan> g_icons;
std::vector<Atlas> g_atlases;
std::vector<Atlas> g_palette_atlases;           // the editor's palette atlas and its copies, merged the same way
int g_palette_first = -1;                       // the first frame of the mods' icons in them, -1 with none
std::vector<std::string> g_icon_notes;          // what each icon was made of, for logs\mods.txt
// The types the editor's palette offers that have no icon of g_icons (a type linked on another of the mods' types,
// whose state bar icon is that one's; a type past the limit): a frame of the palette's atlases alone, after the icons.
std::vector<mod_icons::IconPlan> g_palette_extra;
std::vector<std::string> g_palette_extra_notes;
std::string g_merged_plain;                     // the merged objects.res without the icons: when an atlas cannot be written
std::vector<std::string> g_order;               // the mods applied, in the order they were
std::set<int> g_in_step;                        // the types a mod gave syncWithParent (not 0): linked_phase.cpp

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

// [Units] of a mod's lang\<code>\strings.ini (UTF-8): the mod's name of an object -> its name in that language.
std::map<std::string, std::string> read_units(const std::string& path) {
    std::map<std::string, std::string> out;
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
        if (section == "[units]" && eq != std::string::npos) out[mods_merge::trim(line.substr(0, eq))] = mods_merge::trim(line.substr(eq + 1));
    }
    return out;
}

// A mod's palette.tsv: nvid (the mod's name of the object), group (empty: GroupMods; "-": not in the palette), army.
// A type with no row (nor a JSON "palette") whose flags hold the game's own P_SkipMapEd (0x2000: "not placed in the
// map editor") is not in the palette either (paulevs's suggestion on the project's Discord, 2026-12-06: the flag the
// game's own types use, so a mod needs no palette.tsv row "-" for a light or a dead form). A row wins over the flag: a
// copy of one of the game's types inherits its flags - the street lamp 157, which the example night-lamps offers in
// GroupRailway, has the flag, as 392 of the game's 804 types do (8 of them are in game/editor/palette.tsv anyway).
constexpr uint32_t P_SKIP_MAP_ED = 0x2000;
void read_palette(const Mod& mod, const std::string& path, const mods_merge::Res& res) {
    std::map<std::string, std::pair<std::string, int>> rows;
    mods_merge::Tsv tsv;
    std::string why;
    if (mods_merge::is_file(path + "\\palette.tsv") && mods_merge::read_tsv(path + "\\palette.tsv", "palette.tsv", tsv, why)) {
        const auto at = [&](const char* c) {
            return static_cast<int>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin());
        };
        const int n = at("nvid"), g = at("group"), a = at("army");
        for (const auto& [line, cells] : tsv.rows) {
            long long army = 0;
            if (n >= static_cast<int>(cells.size())) continue;
            const std::string group = g < static_cast<int>(cells.size()) ? mods_merge::trim(cells[g]) : "";
            if (a < static_cast<int>(cells.size()) && !mods_merge::parse_int(cells[a], army)) army = 0;
            rows[mods_merge::trim(cells[n])] = {group, static_cast<int>(army)};
        }
    } else if (!why.empty()) {
        patch::log("mods: %s - %s", mod.folder.c_str(), why.c_str());
    }
    for (const mods_merge::ThingPalette& p : mod.palette)   // a JSON thing's "palette" (a part's "-"), after palette.tsv's
        rows.emplace(p.id, std::make_pair(p.group, p.army));
    for (const auto& [id, nvid] : mod.objects) {
        const auto row = rows.find(id);
        if (row != rows.end() && row->second.first == "-") continue;   // not in the palette: a car's gun, a dead form ...
        const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
        if (row == rows.end() && ob && ob->fixed.size() >= 12 && (mods_merge::u32(ob->fixed, 0x08) & P_SKIP_MAP_ED)) {   // no row: the flag
            patch::log("mods: %s:%s - not in the editor's palette (P_SkipMapEd)", mod.folder.c_str(), id.c_str());
            continue;
        }
        const ObjectName& name = g_names[nvid];
        std::string english = !name.english.empty() ? name.english
                            : !name.own.empty()     ? narrow(wide(name.own, 1251), CP_UTF8)
                                                    : mod.folder + ":" + id;
        g_palette.push_back({nvid, row != rows.end() && !row->second.first.empty() ? row->second.first : "GroupMods",
                             row != rows.end() ? (std::max)(0, (std::min)(3, row->second.second)) : 0, english});
    }
}

// A mod's events.tsv: nvid (the mod's name of a type it adds), events (one of the game's types, by number). The map's
// script binds F<nvid>_<ANI> and F<nvid>_DESTROY by the type's number, and a mod's numbers are not known to any
// script; so a type named here takes the game type's handlers it has none of its own for (mods_level_loaded) - a copy
// of VID 345 keeps its flash and quake (F345_15). A row that names something else is left out and said in mods.txt.
void read_events(const Mod& mod, const std::string& path, size_t game_types) {
    mods_merge::Tsv tsv;
    std::string why;
    if (!mods_merge::is_file(path + "\\events.tsv")) return;
    if (!mods_merge::read_tsv(path + "\\events.tsv", "events.tsv", tsv, why)) {
        g_event_notes.push_back(mod.folder + ": events.tsv left out - " + why);
        return;
    }
    const auto at = [&](const char* c) { return static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin()); };
    const size_t n = at("nvid"), e = at("events");
    for (const auto& [line, cells] : tsv.rows) {
        const std::string where = mod.folder + ": events.tsv line " + std::to_string(line);
        if (n >= cells.size() || e >= cells.size()) {
            g_event_notes.push_back(where + " left out - it needs the columns nvid and events");
            continue;
        }
        const std::string id = mods_merge::trim(cells[n]);
        int nvid = -1;
        for (const auto& [name, number] : mod.objects)
            if (name == id) nvid = number;
        long long from = -1;
        if (nvid < 0) g_event_notes.push_back(where + " left out - " + id + " is not a type this mod adds");
        else if (!mods_merge::parse_int(cells[e], from) || from < 0 || static_cast<size_t>(from) >= game_types)
            g_event_notes.push_back(where + " left out - events must be one of the game's types, by number");
        else {
            g_events[nvid] = static_cast<int>(from);
            g_event_notes.push_back(mod.folder + ":" + id + " takes the script events of VID " + std::to_string(from));
        }
    }
}

// ---- the armies' colours of the mods' types (docs/dev/mods.md "The armies' colours") ----
//
// An army's colour is a shift of a picture's whole palette that the scripts give each VID by its number
// (setarmygamma.lgc, armyside.lgc: SetVid(nvid, VID_GAMMA + army, ...)), and VIDs of one picture file share it
// (army_colours.cpp). A mod's type that uses one of the game's pictures therefore wears what the game's type of that
// picture wears. A picture of the mod's own is named by no script: its type follows a VID of the game - each colour
// the game gives that VID, army_colours.cpp gives it too, the player's side swap and the night's light included.
// colours.tsv (nvid, colours) chooses: empty or "army" - the locomotive's (VID 5: every unit of the scripts' lists
// wears its colours) for a type of a class the game colours or linked on one (a car's gun), none for any other; a
// number - that VID's; "own" - none,
// and a game's picture is then loaded apart from the game's types (its name spelled otherwise), so no script's
// colour of theirs reaches it - the golden gear on a car of any army stays golden.
constexpr int COLOUR_SOURCE = 5;
std::map<int, std::vector<int>> g_followers;   // a VID of the game -> the mods' types that wear its colours

bool coloured_class(int c) { return c == 2 || c == 4 || c == 5 || c == 21 || c == 26; }   // UNIT AVIA CANNON ENGINE BALLOON

bool read_game_file(const std::string& rel, std::string& out);

// Whether a picture file is a sprite with a palette (imageFlags 8): the only kind an army's colour shifts.
bool palette_sprite(const std::string& image) {
    std::string data;
    std::vector<mod_icons::Chunk> chunks;
    if (!read_game_file(image, data) || !mod_icons::read_chunks(data, "VID ", chunks)) return false;
    const mod_icons::Chunk* head = mod_icons::find(chunks, "HEAD");
    if (!head || head->records.empty() || head->records[0].size() < 2) return false;
    const uint16_t flags = mod_icons::s16(head->records[0], 0);
    return (flags & 8) && !(flags & (0x20 | 0x80));
}

void plan_colours(mods_merge::Res& res, const std::vector<mods_merge::ModResult>& results) {
    g_followers.clear();
    // a type the game colours by its class, or one linked on such a type (a car's gun: class OBJECT, as the game's
    // gun 26, which the scripts colour with its car)
    std::set<int> parts;
    for (const mods_merge::Object& ob : res.objects)
        if (coloured_class(static_cast<int>(mods_merge::u32(ob.fixed, 4))) && mods_merge::u32(ob.fixed, 0x4c) > 0)
            parts.insert(static_cast<int>(mods_merge::u32(ob.fixed, 0x4c)));
    const auto coloured = [&](int nvid) {
        const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
        return ob && (coloured_class(static_cast<int>(mods_merge::u32(ob->fixed, 4))) || parts.count(nvid) != 0);
    };
    for (const mods_merge::ModResult& r : results) {
        if (!r.applied) continue;
        // a mod a map brings along has it in the map's folder
        const std::string path = g_folder + (r.map.empty() ? "mods\\" + r.folder : "maps\\" + r.map + "\\mods\\" + r.folder) + "\\colours.tsv";
        std::map<std::string, std::string> rows;
        mods_merge::Tsv tsv;
        std::string why;
        if (mods_merge::is_file(path) && mods_merge::read_tsv(path, "colours.tsv", tsv, why)) {
            const auto col = [&](const char* c) { return static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin()); };
            const size_t n = col("nvid"), v = col("colours");
            for (const auto& [line, cells] : tsv.rows)
                if (n < cells.size()) rows[mods_merge::trim(cells[n])] = v < cells.size() ? mods_merge::trim(cells[v]) : "";
        } else if (!why.empty()) {
            patch::log("mods: %s - %s", r.folder.c_str(), why.c_str());
        }
        for (const auto& [id, nvid] : r.objects) {
            mods_merge::Object* ob = mod_icons::object_of(res, nvid);
            if (!ob) continue;
            const std::string folder = r.map.empty() ? "mods\\" : "maps\\" + r.map + "\\mods\\";   // its own files' folder
            const bool own_picture = _strnicmp(ob->image.c_str(), folder.c_str(), folder.size()) == 0;
            const auto row = rows.find(id);
            const std::string value = row != rows.end() ? row->second : "";
            long long source = 0;
            const auto follow = [&](int vid) {   // only a palette sprite takes an army's colour
                if (palette_sprite(ob->image)) g_followers[vid].push_back(nvid);
                else patch::log("mods: %s:%s - %s is not a sprite with a palette: it keeps its own colours in every army",
                                r.folder.c_str(), id.c_str(), ob->image.c_str());
            };
            if (_stricmp(value.c_str(), "own") == 0) {
                if (!own_picture && !ob->image.empty()) {
                    const size_t slash = ob->image.find_last_of('\\');
                    ob->image.insert(slash == std::string::npos ? 0 : slash + 1, ".\\");   // the same file, not shared
                }
                patch::log("mods: %s:%s keeps its own colours in every army", r.folder.c_str(), id.c_str());
            } else if (value.empty() || _stricmp(value.c_str(), "army") == 0) {
                if (own_picture && coloured(nvid)) follow(COLOUR_SOURCE);
            } else if (mods_merge::parse_int(value, source) && source > 0 && source < 1300) {
                if (own_picture) follow(static_cast<int>(source));
                else patch::log("mods: %s:%s - colours.tsv: its picture is the game's %s, so it wears the colours that "
                                "picture has (%s ignored)", r.folder.c_str(), id.c_str(), ob->image.c_str(), value.c_str());
            } else {
                patch::log("mods: %s:%s - colours.tsv: \"%s\" is not army, own or a VID of the game - it wears the army's",
                           r.folder.c_str(), id.c_str(), value.c_str());
                if (own_picture && coloured(nvid)) follow(COLOUR_SOURCE);
            }
        }
    }
}

bool read_game_file(const std::string& rel, std::string& out) {   // a picture the game would open: the pack's copy first
    const std::string path = language_file(rel);
    return mods_merge::read_file(path.size() > 1 && path[1] == ':' ? path : g_folder + path, out);
}

// A factory's build time and price of a mod's car (docs/dev/mods.md "In a factory"): the engine takes them from a weapon's
// buildTime / 1000 (Vid_GetBuildTimeSec) - the weapon of the car's link when the link has one (a gun), else the car's
// own. A car without a gun that takes the game's weapon 3, as the game's plain platform VID 15 does, has 0 there: the
// engine builds it at once and for nothing (and before F40 the state bar divided by it and the game died). So every car
// a mod adds (class ENGINE, not itself the link of another of the mod's types) whose time comes out 0 gets
// DEFAULT_BUILD_TIME: on a copy of the weapon when it is one of the game's, on the mod's own weapon otherwise.
// logs\mods.txt names each. A mod says its own time in weapons.tsv (buildTime, ms), as the example gear-car does.
constexpr int CLASS_ENGINE = 21;
constexpr int DEFAULT_BUILD_TIME = 30000;   // 30 s, price 30: the game's cars without a gun (VIDs 55, 60, 95: weapons 16-18)
std::vector<std::string> g_build_notes;    // for logs\mods.txt

void default_build_times(mods_merge::Res& res, size_t game_weapons, const std::vector<mods_merge::ModResult>& results) {
    constexpr size_t WEAPON_BUILD_TIME = 0x24;
    std::vector<int> links, added;
    for (const mods_merge::ModResult& r : results)
        if (r.applied)
            for (const auto& [id, nvid] : r.objects) {
                added.push_back(nvid);
                if (const mods_merge::Object* ob = mod_icons::object_of(res, nvid); ob && mod_icons::fixed_int(*ob, 0x4c) > 0)
                    links.push_back(mod_icons::fixed_int(*ob, 0x4c));
            }
    const auto weapon_ok = [&res](int w) { return w >= 0 && w < static_cast<int>(res.weapons.size()); };
    for (const std::string& folder : g_order)
        for (const mods_merge::ModResult& r : results) {
            if (r.folder != folder || !r.applied) continue;
            for (const auto& [id, nvid] : r.objects) {
                mods_merge::Object* car = mod_icons::object_of(res, nvid);
                if (!car || mod_icons::fixed_int(*car, 4) != CLASS_ENGINE ||
                    std::find(links.begin(), links.end(), nvid) != links.end())
                    continue;
                mods_merge::Object* holder = car;   // whose weapon the engine takes the time of
                const int link = mod_icons::fixed_int(*car, 0x4c);
                mods_merge::Object* gun = link > 0 ? mod_icons::object_of(res, link) : nullptr;
                if (gun && mod_icons::fixed_int(*gun, 0x34) != 0) holder = gun;
                int weapon = mod_icons::fixed_int(*holder, 0x34);
                if (!weapon_ok(weapon) || mods_merge::u32(res.weapons[weapon], WEAPON_BUILD_TIME) != 0) continue;
                if (std::find(added.begin(), added.end(), holder->nvid) == added.end()) continue;   // a gun of the game's: not ours to change
                if (static_cast<size_t>(weapon) < game_weapons) {   // the game's weapon: the car gets a copy of its own
                    res.weapons.push_back(res.weapons[weapon]);
                    weapon = static_cast<int>(res.weapons.size()) - 1;
                    mod_icons::set_fixed_int(*holder, 0x34, weapon);
                }
                mods_merge::put32(res.weapons[weapon], WEAPON_BUILD_TIME, DEFAULT_BUILD_TIME);
                g_build_notes.push_back(folder + ":" + id + " has no build time of its own - a factory builds it in " +
                                        std::to_string(DEFAULT_BUILD_TIME / 1000) + " s, for " +
                                        std::to_string(DEFAULT_BUILD_TIME / 1000) +
                                        " (as the game's cars without a gun); its weapon's buildTime in weapons.tsv sets another");
                patch::log("mods: %s", g_build_notes.back().c_str());
            }
        }
}

// The icons' plan: the types of the mods applied that get a frame of the atlases (mod_icons.h plan_icons), the
// atlas types' pictures pointed at the merged atlases and their nDir raised to the frames. Nothing when an atlas
// cannot be read or the three do not have the same frames: the types keep the icons of the weapons they took.
void plan_icons(mods_merge::Res& res, size_t game_weapons, const std::vector<mods_merge::ModResult>& results) {
    g_palette_extra.clear();
    int frames = -1;
    std::vector<Atlas> atlases;
    for (int nvid : mod_icons::ICON_ATLASES) {
        const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
        std::string data;
        int n = 0, size = 0;
        if (!ob) continue;   // an edition without the bigger interface's copies
        if (!read_game_file(ob->image, data) || !mod_icons::atlas_info(data, n, size) || (frames >= 0 && n != frames)) {
            patch::log("mods: the icon atlas %s cannot be read or differs from the others - no icons for the mods' types",
                       ob->image.c_str());
            return;
        }
        frames = n;
        atlases.push_back({ob->image, "mods\\.merged\\" + ob->image.substr(ob->image.find_last_of("\\/") + 1)});
    }
    if (frames < 0 || frames >= mod_icons::MOST_FRAMES) return;
    std::vector<std::tuple<std::string, std::string, int>> added;
    for (const std::string& folder : g_order)
        for (const mods_merge::ModResult& r : results)
            if (r.folder == folder && r.applied)
                for (const auto& [id, nvid] : r.objects) added.emplace_back(folder, id, nvid);
    // a mod a map brings along has its files in maps\<map>\mods\<folder>, where mod_icons looks in mods\<folder>
    std::map<std::string, std::string> kept;
    for (const mods_merge::ModResult& r : results)
        if (!r.map.empty()) kept[r.folder] = "maps\\" + r.map + "\\mods\\" + r.folder;
    const auto real = [&kept](const std::string& rel) {
        for (const auto& [folder, path] : kept) {
            const std::string from = "mods\\" + folder + "\\";
            if (_strnicmp(rel.c_str(), from.c_str(), from.size()) == 0) return path + rel.substr(from.size() - 1);
        }
        return rel;
    };
    const auto exists = [&real](const std::string& rel) { return mods_merge::is_file(g_folder + real(rel)); };
    const auto readable = [&res](int nvid) {
        std::vector<mod_icons::Layer> layers;
        std::string why;
        return mod_icons::icon_layers(res, nvid, read_game_file, layers, why);
    };
    g_icons = mod_icons::plan_icons(res, game_weapons, added, frames, mod_icons::MOST_FRAMES - frames, exists, readable);
    for (mod_icons::IconPlan& p : g_icons)
        if (!p.own.empty()) p.own = real(p.own);
    // every type the editor's palette offers gets a cell of its own there: one without an icon above - a type linked
    // on another (a tree's flowers, a car's gun not left out with "-"), one past the limit - one of the palette's
    // atlases alone. Without it the palette drew such a type's own picture at its full size over the cell and its
    // neighbours (editor_panel.cpp palette_draw_icon).
    for (const auto& [folder, id, nvid] : added) {
        bool offered = false, planned = false;
        for (const ModPaletteObject& o : g_palette) offered = offered || o.nvid == nvid;
        for (const mod_icons::IconPlan& p : g_icons) planned = planned || p.nvid == nvid;
        if (!offered || planned) continue;
        mod_icons::IconPlan p;
        p.nvid = nvid;
        p.folder = folder;
        p.id = id;
        p.frame = -1;
        const std::string own = "mods\\" + folder + "\\icons\\" + id + ".png";
        if (exists(own)) p.own = real(own);
        std::vector<mod_icons::Layer> layers;
        std::string why;
        if (p.own.empty() && !mod_icons::palette_layers(res, nvid, read_game_file, layers, why) && !readable(nvid)) continue;
        g_palette_extra.push_back(p);
    }
    if (g_icons.empty() && g_palette_extra.empty()) return;
    if (!g_icons.empty()) {
        for (mods_merge::Object& ob : res.objects)
            for (const Atlas& a : atlases)
                if (_stricmp(ob.image.c_str(), a.image.c_str()) == 0) {
                    ob.image = a.merged;
                    mod_icons::set_fixed_int(ob, 0x70, frames + static_cast<int>(g_icons.size()));   // nDir: every frame
                }
        g_atlases = atlases;
    }
    // the editor's palette atlas: the same icons after its frames (all three with as many, else none there - the
    // editor then draws the mods' icons from the state bar's atlas)
    int palette_frames = -1;
    std::vector<Atlas> palette;
    for (int nvid : mod_icons::PALETTE_ATLASES) {
        const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
        std::string data;
        int n = 0, size = 0;
        if (!ob) continue;
        if (!read_game_file(ob->image, data) || !mod_icons::atlas_info(data, n, size) || (palette_frames >= 0 && n != palette_frames)) {
            patch::log("mods: the palette's atlas %s cannot be read or differs from the others - the editor draws the mods' icons "
                       "from the state bar's", ob->image.c_str());
            g_palette_extra.clear();
            return;
        }
        palette_frames = n;
        palette.push_back({ob->image, "mods\\.merged\\" + ob->image.substr(ob->image.find_last_of("\\/") + 1)});
    }
    if (palette_frames < 0) {
        g_palette_extra.clear();
        return;
    }
    for (mods_merge::Object& ob : res.objects)
        for (const Atlas& a : palette)
            if (_stricmp(ob.image.c_str(), a.image.c_str()) == 0) ob.image = a.merged;
    g_palette_atlases = palette;
    g_palette_first = palette_frames;
}

// The merged atlases in mods\.merged\ (each written only when its bytes change), as the game opens objects.res -
// outside the loader's lock, for the mods' own icon pictures (WIC). False when one cannot be made or written.
bool write_icons() {
    if (g_icons.empty() && g_palette_extra.empty()) return true;
    IWICImagingFactory* wic = nullptr;
    bool com = false;
    std::vector<mod_icons::IconPlan> every = g_icons;
    every.insert(every.end(), g_palette_extra.begin(), g_palette_extra.end());
    for (const mod_icons::IconPlan& p : every)
        if (!p.own.empty() && !wic) {
            com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) wic = nullptr;
            break;
        }
    const auto load = [wic](const std::string& rel, mod_icons::Picture& p, std::string& why) {
        if (!wic) return why = "Windows' picture reader (WIC) is not available", false;
        const std::string path = g_folder + rel;
        return mod_icons::load_picture(wic, wide(path, CP_ACP), p, why);
    };
    bool ok = true;
    g_icon_notes.assign(g_icons.size(), std::string());
    g_palette_extra_notes.assign(g_palette_extra.size(), std::string());
    std::vector<Atlas> all = g_atlases;
    all.insert(all.end(), g_palette_atlases.begin(), g_palette_atlases.end());
    const auto car = [](int nvid) {   // a car of the Vehicles palette: its palette cell is its state bar icon
        for (const ModPaletteObject& p : g_palette)
            if (p.nvid == nvid) return p.group.rfind("GroupTrain", 0) == 0;
        return false;
    };
    for (size_t k = 0; k < all.size(); ++k) {
        const Atlas& a = all[k];
        const bool palette = k >= g_atlases.size();
        std::string data;
        int frames = 0, size = 0;
        if (!read_game_file(a.image, data) || !mod_icons::atlas_info(data, frames, size)) {
            ok = false;
            break;
        }
        std::vector<mod_icons::Picture> icons;
        for (size_t i = 0; i < g_icons.size(); ++i) {
            std::string note;
            icons.push_back(mod_icons::icon_of(g_res, g_icons[i], size, read_game_file, load, note, palette, car(g_icons[i].nvid)));
            if (g_icon_notes[i].empty()) g_icon_notes[i] = note;
            else if (palette && k == g_atlases.size() && note != g_icon_notes[i]) g_icon_notes[i] += "; in the editor's palette " + note;
        }
        for (size_t i = 0; palette && i < g_palette_extra.size(); ++i) {   // the palette's cells of the types without an icon
            std::string note;
            icons.push_back(mod_icons::icon_of(g_res, g_palette_extra[i], size, read_game_file, load, note, true, car(g_palette_extra[i].nvid)));
            if (g_palette_extra_notes[i].empty()) g_palette_extra_notes[i] = note;
        }
        const std::string merged = mod_icons::atlas_with(data, icons), path = g_folder + a.merged;
        std::string old;
        if (merged.empty()) {
            ok = false;
            break;
        }
        if (mods_merge::read_file(path, old) && old == merged) continue;
        CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
        FILE* f = std::fopen((path + ".new").c_str(), "wb");
        const bool written = f && std::fwrite(merged.data(), 1, merged.size(), f) == merged.size();
        if (f) std::fclose(f);
        if (!written || !MoveFileExA((path + ".new").c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileA((path + ".new").c_str());
            ok = false;
            break;
        }
    }
    if (wic) wic->Release();
    if (com) CoUninitialize();
    if (!ok) {
        patch::log("mods: the icon atlases could not be written - the mods' types keep their weapons' icons");
        g_merged = g_merged_plain;
        g_icons.clear();
        g_palette_extra.clear();
        g_palette_first = -1;
        return false;
    }
    for (size_t i = 0; i < g_icons.size(); ++i)
        patch::log("mods: icon %d for %s:%s (%s)", g_icons[i].frame, g_icons[i].folder.c_str(), g_icons[i].id.c_str(), g_icon_notes[i].c_str());
    for (size_t i = 0; i < g_palette_extra.size(); ++i)
        patch::log("mods: palette icon %d for %s:%s (%s)", g_palette_first + static_cast<int>(g_icons.size() + i), g_palette_extra[i].folder.c_str(),
                   g_palette_extra[i].id.c_str(), g_palette_extra_notes[i].c_str());
    return true;
}

// maps_only: only the mods the maps bring along (the launcher's box Mods not ticked); the others are listed as off.
void merge(bool maps_only = false) {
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
    const std::string numbers_path = g_folder + "mods\\.merged\\numbers.tsv";
    g_numbers = mods_merge::read_numbers(numbers_path);
    const std::string numbers_before = mods_merge::numbers_text(g_numbers);
    const size_t game_weapons = res.weapons.size();
    size_t game_types = 0;   // the game's numbers end below the pool, OpenLocoland's own included
    for (const mods_merge::Object& ob : res.objects) game_types = (std::max)(game_types, static_cast<size_t>(ob.nvid) + 1);
    g_source_notes.clear();
    // maps_only: the maps' copies alone choose among themselves; the mods folder's are listed as off
    const std::vector<mods_merge::ModSource> sources =
        mods_merge::mod_sources(maps_only ? std::string() : g_folder + "mods", g_folder + "maps", g_source_notes);
    std::vector<mods_merge::ModSource> off;
    if (maps_only) {
        std::vector<std::string> ignored;
        off = mods_merge::mod_sources(g_folder + "mods", std::string(), ignored);
    }
    const std::vector<mods_merge::ModResult> results = mods_merge::apply_mods(res, sources, g_numbers, &g_order, g_folder, LOCOFIX_VERSION);
    // the table goes on from merge to merge: a name keeps its number, so a map saved here finds its objects again
    if (mods_merge::numbers_text(g_numbers) != numbers_before) {
        CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
        SetFileAttributesA((g_folder + "mods\\.merged").c_str(), FILE_ATTRIBUTE_HIDDEN);
        const std::string text = mods_merge::numbers_text(g_numbers);
        FILE* f = std::fopen(numbers_path.c_str(), "wb");
        if (f) {
            std::fwrite(text.data(), 1, text.size(), f);
            std::fclose(f);
        } else {
            patch::log("mods: %s could not be written", numbers_path.c_str());
        }
    }
    bool any = false;
    const auto named = [](Mod& m) {
        std::string ignored;
        const auto ini = mods_merge::read_manifest(g_folder + m.rel, ignored).keys;
        const auto name = ini.find("name");
        m.name = name != ini.end() && !name->second.empty() ? name->second : m.folder;
    };
    for (const mods_merge::ModResult& r : results) {
        Mod m;
        m.folder = r.folder;
        m.map = r.map;
        m.rel = r.map.empty() ? "mods\\" + r.folder : "maps\\" + r.map + "\\mods\\" + r.folder;
        m.line = r.line;
        m.notes = r.notes;
        m.applied = r.applied;
        m.objects = r.objects;
        m.palette = r.palette;
        m.names = r.names;
        named(m);
        g_mods.push_back(m);
        any = any || r.applied;
    }
    for (const mods_merge::ModSource& s : off) {
        Mod m;
        m.folder = s.id;
        m.rel = s.rel;
        m.off = true;
        m.line = "off - the launcher's box Mods is not ticked";
        named(m);
        g_mods.push_back(m);
    }
    // the names and the palette's rows first: the icons' plan gives a cell of the palette's atlas to every type the
    // palette offers
    for (const mods_merge::Object& ob : res.objects) g_classes[ob.nvid] = static_cast<int>(mods_merge::u32(ob.fixed, 4));
    for (const Mod& m : g_mods) {
        if (!m.applied) continue;
        const std::string path = g_folder + m.rel;
        const auto chosen = read_units(path + "\\lang\\" + language_code() + "\\strings.ini");
        const auto english = read_units(path + "\\lang\\en\\strings.ini");
        for (const auto& [id, nvid] : m.objects) {
            ObjectName& n = g_names[nvid];
            n.folder = m.folder;
            n.id = m.folder + ":" + id;
            const auto c = chosen.find(id), e = english.find(id);
            if (c != chosen.end()) n.chosen = c->second;
            if (e != english.end()) n.english = e->second;
            for (const mods_merge::ThingName& t : m.names) {   // a JSON thing's "names", after the strings.ini's
                if (t.id != id) continue;
                if (n.chosen.empty() && t.lang == language_code()) n.chosen = t.text;
                if (n.english.empty() && t.lang == "en") n.english = t.text;
            }
            for (const mods_merge::Object& ob : res.objects)
                if (ob.nvid == nvid) n.own = ob.name;
        }
        read_palette(m, path, res);
        read_events(m, path, game_types);
    }
    g_followers.clear();   // a merge with no mod applied leaves no follower of an earlier one
    if (any) {
        plan_colours(res, results);
        default_build_times(res, game_weapons, results);
        g_merged_plain = mods_merge::write_res(res);
        plan_icons(res, game_weapons, results);
        g_merged = mods_merge::write_res(res);
        g_res = res;
        // the parts that take their parent's phase (linked_phase.cpp): the value the merge keeps beside the record
        for (const mods_merge::Object& ob : res.objects) {
            const auto v = ob.own.find("syncWithParent");
            if (v != ob.own.end() && v->second.size() == 4 && mods_merge::u32(v->second, 0)) g_in_step.insert(ob.nvid);
        }
        if (!g_in_step.empty()) patch::log("mods: %zu type(s) start in step with the type they are linked on (syncWithParent)", g_in_step.size());
    }
}

bool in_use() { return (g_enabled || g_maps_only) && !g_merged.empty(); }
// The game's last open of objects.res went to the merged one (CreateFileA_mods): what a match's handshake compares.
bool g_opened_merged = false;

// The launcher's box Mods not ticked, as the game opens objects.res: merged again with only the mods the maps bring
// along (a map needs them to be whole), numbered as before (numbers.tsv); nothing when no map brings one.
void merge_maps_only() {
    g_maps_only = true;
    g_mods.clear();
    g_merged.clear();
    g_merged_plain.clear();
    g_names.clear();
    g_classes.clear();
    g_palette.clear();
    g_events.clear();
    g_event_notes.clear();
    g_icons.clear();
    g_palette_extra.clear();
    g_palette_extra_notes.clear();
    g_atlases.clear();
    g_palette_atlases.clear();
    g_palette_first = -1;
    g_icon_notes.clear();
    g_build_notes.clear();
    g_order.clear();
    g_in_step.clear();
    g_res = mods_merge::Res();
    merge(true);
    patch::log("mods: the launcher's box Mods is not ticked - %s",
               g_merged.empty() ? "no map brings a mod" : "only the mods the maps bring along are used");
}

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

// ---- the shadows of the mods' own pictures (vid_shadow.h; docs/dev/mods.md "Turning, shadow and where the object stands") ----
//
// A picture a mod brings that has no shadow points in any frame but its pixels' heights gets points made by the rule of
// the game's own sprites; the made copy is mods\.merged\shadows\<mod>\<its path in the mod> (written only when its bytes
// change), and when the game opens the mod's file it is given that copy (CreateFileA_mods) - the mod's file stays as it
// is, and the merged objects.res still names it. A picture with points of its own, or none and no heights, is opened as
// it is; logs\mods.txt says which got points and which cannot cast a shadow.
std::map<std::string, std::string> g_shadow_copies;   // lower_path(a mod's picture, relative) -> its copy, relative
std::vector<std::string> g_shadow_notes;               // for logs\mods.txt

std::string lower_path(std::string p);   // maps, below

void make_shadows() {
    g_shadow_copies.clear();
    g_shadow_notes.clear();
    std::set<std::string> seen;
    for (const Mod& m : g_mods) {
        if (!m.applied) continue;
        const std::string from = lower_path(m.rel + "\\");
        for (const mods_merge::Object& ob : g_res.objects) {
            const std::string image = lower_path(ob.image);
            if (image.compare(0, from.size(), from) != 0 || !seen.insert(image).second) continue;
            const std::string rest = ob.image.substr(from.size());
            const auto name = g_names.find(ob.nvid);
            const std::string who = (name != g_names.end() ? name->second.id : m.folder) + ": its picture " + rest;
            std::string data, made, why;
            int frames = 0;
            if (!mods_merge::read_file(g_folder + ob.image, data)) continue;   // the game says so (error.log)
            const vid_shadow::Kind kind = vid_shadow::with_shadow(data, made, frames, why);
            if (kind == vid_shadow::Kind::NoHeights) {
                g_shadow_notes.push_back(who + " has no shadow points and " + why + " - it casts no shadow");
                continue;
            }
            if (kind != vid_shadow::Kind::Made) continue;
            const std::string copy = "mods\\.merged\\shadows\\" + m.folder + "\\" + rest, path = g_folder + copy;
            std::string old;
            if (!mods_merge::read_file(path, old) || old != made) {
                for (size_t slash = path.find('\\', g_folder.size()); slash != std::string::npos; slash = path.find('\\', slash + 1))
                    CreateDirectoryA(path.substr(0, slash).c_str(), nullptr);
                FILE* f = std::fopen((path + ".new").c_str(), "wb");
                const bool written = f && std::fwrite(made.data(), 1, made.size(), f) == made.size();
                if (f) std::fclose(f);
                if (!written || !MoveFileExA((path + ".new").c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileA((path + ".new").c_str());
                    g_shadow_notes.push_back(who + " has no shadow points - they were made but " + copy + " could not be written");
                    continue;
                }
            }
            g_shadow_copies[image] = copy;
            g_shadow_notes.push_back(who + " has no shadow points - made from its pixels' heights for " + std::to_string(frames) +
                                     " frames (" + copy + ")");
        }
    }
    for (const std::string& note : g_shadow_notes) patch::log("mods: %s", note.c_str());
}

// logs\mods.txt: what each mod folder gave, as the game opens objects.res.
void write_report(bool used) {
    FILE* f = std::fopen((patch::log_folder() + "mods.txt").c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "Mods of this game - the folders of mods\\ with a mod.ini or a mod.json, and of maps\\<map>\\mods\\ (the mods a map brings "
                    "along), in the order they are applied.\r\n");
    if (!g_problem.empty()) std::fprintf(f, "None applied: %s.\r\n", g_problem.c_str());
    else if (g_mods.empty()) std::fprintf(f, "No mods.\r\n");
    else std::fprintf(f, "The launcher's box Mods is %s%s; the game %s.\r\n", g_enabled ? "ticked" : "not ticked",
                      g_enabled ? "" : " (the mods the maps bring along are used all the same)",
                      used ? "uses " "mods\\.merged\\objects.res" : "uses its own objects.res");
    for (const Mod& m : g_mods) {
        std::fprintf(f, "%s: %s\r\n", m.folder.c_str(), m.line.c_str());
        for (const std::string& note : m.notes) std::fprintf(f, "%s\r\n", note.c_str());
    }
    for (const std::string& note : g_source_notes) std::fprintf(f, "%s\r\n", note.c_str());
    if (!g_zips.lines.empty()) {   // docs/dev/mods.md "Mods as zips"
        std::fprintf(f, "Zips in mods\\ and maps\\, taken in as the game started (before the mods above were applied):\r\n");
        for (const std::string& line : g_zips.lines) std::fprintf(f, "%s\r\n", line.c_str());
    }
    if (!g_order.empty()) {   // the order the mods were applied in: each after the mods it requires or can work with
        std::string order;
        for (const std::string& folder : g_order) order += (order.empty() ? "" : ", ") + folder;
        std::fprintf(f, "The order they were applied in: %s\r\n", order.c_str());
    }
    for (const auto& [nvid, n] : g_names)
        std::fprintf(f, "%s = %d: %s\r\n", n.id.c_str(), nvid,
                     !n.chosen.empty() ? n.chosen.c_str() : !n.english.empty() ? n.english.c_str() : "(no name in its lang\\)");
    for (size_t i = 0; i < g_icons.size(); ++i)
        std::fprintf(f, "icon %d: %s:%s, %s\r\n", g_icons[i].frame, g_icons[i].folder.c_str(), g_icons[i].id.c_str(),
                     i < g_icon_notes.size() ? g_icon_notes[i].c_str() : "");
    for (size_t i = 0; i < g_palette_extra.size(); ++i)
        std::fprintf(f, "palette icon %d: %s:%s, %s\r\n", g_palette_first + static_cast<int>(g_icons.size() + i), g_palette_extra[i].folder.c_str(),
                     g_palette_extra[i].id.c_str(), i < g_palette_extra_notes.size() ? g_palette_extra_notes[i].c_str() : "");
    for (const std::string& note : g_event_notes) std::fprintf(f, "%s\r\n", note.c_str());
    for (const std::string& note : g_build_notes) std::fprintf(f, "%s\r\n", note.c_str());
    for (const std::string& note : g_shadow_notes) std::fprintf(f, "%s\r\n", note.c_str());
    std::fclose(f);
}


// ---- maps ----
//
// A map stores its objects' numbers (SPR: int id, int nvid, ... 28 bytes each; a unit's build list in SPRD: shorts),
// and a mod's numbers belong to this install. So every map the game saves gets <map>.mods beside it (the editor's
// Save, Run the level's copy; the export and the rename take every file of the map's name along): the numbers of
// mods' objects it holds and whose they are ("1300<tab>mortar-test:mortar"). When the game opens a map that has one
// and a number now stands for something else - another install, or the mod is not in use - it opens a copy in
// mods\.merged\maps\ with the numbers put right, and those of a mod not in use set to -1, which the game's loader
// skips ("this vid not exist") instead of making another object of them; LocoFix.log and logs\mods.txt name the mod.

std::string lower_path(std::string p) {
    for (char& c : p) {
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return p;
}

// The path relative to the game folder ("maps\a\a.map"), or empty for one outside it.
std::string relative_of(const char* name) {
    std::string p = name ? name : "";
    for (char& c : p)
        if (c == '/') c = '\\';
    if (p.size() > 1 && (p[1] == ':' || (p[0] == '\\' && p[1] == '\\'))) {
        if (_strnicmp(p.c_str(), g_folder.c_str(), g_folder.size()) != 0) return {};
        p = p.substr(g_folder.size());
    }
    while (p.compare(0, 2, ".\\") == 0) p.erase(0, 2);
    return p;
}

bool ends_with_map(const std::string& p) { return p.size() > 4 && lower_path(p.substr(p.size() - 4)) == ".map"; }
std::string table_of_map(const std::string& map) { return map.substr(0, map.size() - 4) + ".mods"; }

bool unit_class(int c) { return c == 2 || c == 3 || c == 4 || c == 20 || c == 21 || c == 24 || c == 25 || c == 26; }

// The map file's numbers, each through `change` (which may change it): SPR's objects and the units' build lists of
// SPRD. False when the file is not a map this understands.
template <class Change>
bool map_numbers(std::string& data, Change change) {
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "MAP ") != 0) return false;
    std::map<int32_t, int> kinds;   // SPR id -> nvid (as it is after the change)
    size_t o = 12;
    while (o + 12 <= data.size()) {
        const std::string id = data.substr(o, 4);
        const uint32_t size = mods_merge::u32(data, o + 4), flags = mods_merge::u32(data, o + 8);
        const size_t end = o + 8 + size;
        if (end > data.size()) return false;
        uint32_t count = flags & 0x80000000u ? mods_merge::u32(data, o + 16) : flags;
        size_t r = o + (flags & 0x80000000u ? 20 : 12);
        for (uint32_t i = 0; i < count && r + 4 <= end; ++i) {
            const uint32_t n = mods_merge::u32(data, r);
            const size_t at = r + 4, stop = at + n;
            if (stop > end) return false;
            if (id == "SPR " && i == 0) {
                for (size_t e = at; e + 28 <= stop; e += 28) {
                    const int32_t object = static_cast<int32_t>(mods_merge::u32(data, e));
                    if (object == -1) break;
                    int nvid = static_cast<int32_t>(mods_merge::u32(data, e + 4));
                    change(nvid);
                    mods_merge::put32(data, e + 4, static_cast<uint32_t>(nvid));
                    kinds[object] = nvid;
                }
            } else if (id == "SPRD" && n >= 8) {
                const int32_t object = static_cast<int32_t>(mods_merge::u32(data, at));
                const auto kind = kinds.find(object);
                const auto cls = kind == kinds.end() ? g_classes.end() : g_classes.find(kind->second);
                if (cls != g_classes.end() && unit_class(cls->second)) {
                    size_t q = at + 4;
                    const uint32_t commands = mods_merge::u32(data, q);
                    q += 4 + static_cast<size_t>(commands) * 16 + 4;   // the commands, then behave
                    if (q + 4 <= stop) {
                        const uint32_t items = mods_merge::u32(data, q);
                        q += 4;
                        for (uint32_t k = 0; k < items && q + 2 <= stop; ++k, q += 2) {
                            int item = static_cast<int16_t>(static_cast<uint8_t>(data[q]) | (static_cast<uint8_t>(data[q + 1]) << 8));
                            if (change(item) && item >= 0) {
                                data[q] = static_cast<char>(item & 0xff);
                                data[q + 1] = static_cast<char>((item >> 8) & 0xff);
                            }
                        }
                    }
                }
            }
            r = stop;
        }
        o = end + (size & 1);
    }
    return true;
}

std::vector<std::string> g_map_lines;   // what the maps said, for logs\mods.txt
std::map<std::string, std::string> g_map_copies;   // a map's path (lower case) -> the copy it is opened as ("" none)

void map_line(const std::string& line) {
    patch::log("mods: %s", line.c_str());
    g_map_lines.push_back(line);
    FILE* f = std::fopen((patch::log_folder() + "mods.txt").c_str(), "ab");
    if (!f) return;
    std::fprintf(f, "%s\r\n", line.c_str());
    std::fclose(f);
}

// The map to open for `rel` (relative to the game folder): a renumbered copy, or "" for the map itself.
std::string map_copy(const std::string& rel) {
    const auto known = g_map_copies.find(lower_path(rel));
    if (known != g_map_copies.end()) return known->second;
    std::string& out = g_map_copies[lower_path(rel)];
    std::string table;
    if (!mods_merge::read_file(g_folder + table_of_map(rel), table)) return out;
    std::map<int, int> change;                  // the map's number -> the number now (-1: its mod is not in use)
    std::map<std::string, std::vector<std::string>> missing;   // a mod not in use -> its objects the map has
    size_t a = 0;
    while (a < table.size()) {
        size_t b = table.find('\n', a);
        if (b == std::string::npos) b = table.size();
        std::string line = table.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        long long number = 0;
        if (line.empty() || line[0] == '#' || tab == std::string::npos || !mods_merge::parse_int(line.substr(0, tab), number)) continue;
        const std::string id = mods_merge::trim(line.substr(tab + 1));
        int now = -1;
        if (in_use())
            for (const auto& [nvid, n] : g_names)
                if (n.id == id) now = nvid;
        if (now != number) change[static_cast<int>(number)] = now;
        if (now < 0) missing[id.substr(0, id.find(':'))].push_back(id.substr(id.find(':') + 1));
    }
    if (change.empty()) return out;
    std::string data;
    if (!mods_merge::read_file(g_folder + rel, data)) return out;
    int moved = 0, dropped = 0;
    const bool ok = map_numbers(data, [&](int& nvid) {
        const auto c = change.find(nvid);
        if (c == change.end()) return false;
        (c->second < 0 ? dropped : moved) += 1;
        nvid = c->second;
        return true;
    });
    if (!ok) {
        map_line(rel + ": its mods' objects could not be put right - not a map file this reads");
        return out;
    }
    for (const auto& [mod, names] : missing) {
        std::string list;
        for (const std::string& n : names) list += (list.empty() ? "" : ", ") + n;
        map_line(rel + ": the objects of the mod " + mod + " (" + list + ") are left out - " +
                 (g_enabled ? "the mod is not in the mods folder or not loaded" : "mods are off in the launcher"));
    }
    std::string flat = lower_path(rel);
    for (char& c : flat)
        if (c == '\\' || c == ':') c = '_';
    const std::string dir = g_folder + "mods\\.merged\\maps";
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);
    CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
    CreateDirectoryA(dir.c_str(), nullptr);
    const std::string copy = dir + "\\" + flat;
    FILE* f = std::fopen(copy.c_str(), "wb");
    if (!f || std::fwrite(data.data(), 1, data.size(), f) != data.size()) {
        if (f) std::fclose(f);
        map_line(rel + ": the renumbered copy could not be written - the map is opened as it is");
        return out;
    }
    std::fclose(f);
    map_line(rel + ": opened renumbered (" + std::to_string(moved) + " numbers changed, " + std::to_string(dropped) + " left out)");
    // A number of the script's editor blocks written with its mod's name ("1300/*mod:name*/") is put right as the
    // script opens (script_copy); a plain one - a map saved before the names were written - is not: say so when one of
    // the old numbers stands in them.
    std::string script;
    if (mods_merge::read_file(g_folder + rel.substr(0, rel.size() - 4) + ".lgc", script)) {
        std::set<int> seen;
        bool inside = false;
        size_t at = 0;
        while (at < script.size()) {
            size_t end = script.find('\n', at);
            if (end == std::string::npos) end = script.size();
            const std::string line = script.substr(at, end - at);
            at = end + 1;
            if (line.find("// <editor") != std::string::npos) inside = true;
            else if (line.find("// </editor") != std::string::npos) inside = false;
            else if (inside)
                for (size_t i = 0; i < line.size();) {
                    if (!std::isdigit(static_cast<unsigned char>(line[i]))) { ++i; continue; }
                    size_t j = i;
                    while (j < line.size() && std::isdigit(static_cast<unsigned char>(line[j]))) ++j;
                    const bool word = (i == 0 || !(std::isalnum(static_cast<unsigned char>(line[i - 1])) || line[i - 1] == '_')) &&
                                      (j == line.size() || !(std::isalnum(static_cast<unsigned char>(line[j])) || line[j] == '_'));
                    if (line.compare(j, 2, "/*") == 0) { i = j; continue; }   // by name: put right as the script opens
                    if (word && j - i <= 4 && change.count(std::atoi(line.substr(i, j - i).c_str()))) seen.insert(std::atoi(line.substr(i, j - i).c_str()));
                    i = j;
                }
        }
        if (!seen.empty()) {
            std::string list;
            for (int n : seen) list += (list.empty() ? "" : ", ") + std::to_string(n);
            map_line(rel + ": its script names the old numbers " + list + " (the editor's orders, arrivals, factory plans, " +
                     "unlocks or limits) - they are not renumbered; open the map in the editor and set those again");
        }
    }
    out = copy;
    return out;
}

// ---- a map's script ----
//
// A map's script may name a mod's object type, and its number is not the same on every computer. So the editor writes
// such a number with the type's name in a comment right after it - "1300/*gear-car:platform*/" - and when the game
// opens a script (a map's .lgc, or a file it includes) the number before every such comment is put right: the number
// that name has now, -1 when its mod is not in use. The script then reads as written everywhere. The copy is
// mods\.merged\scripts\<the path, flattened>; a script with no such comment is opened as it is. An author's own code
// may use the same form.

// The number a mod's name ("folder:name") has now, -1 when its mod is not in use.
int number_now(const std::string& id) {
    if (in_use())
        for (const auto& [nvid, n] : g_names)
            if (n.id == id) return nvid;
    return -1;
}

std::map<std::string, std::string> g_script_seen;   // a script's path (lower case) -> what was last said of it

// The script `data` with the numbers of mods' names put right; `changed` the names whose number differed.
std::string renumber_script(const std::string& data, std::vector<std::string>& changed, int& count) {
    std::string out;
    size_t at = 0;
    for (size_t c = data.find("/*"); c != std::string::npos; c = data.find("/*", c + 2)) {
        size_t d = c;
        while (d > at && std::isdigit(static_cast<unsigned char>(data[d - 1]))) --d;
        if (d == c) continue;
        if (d > at && data[d - 1] == '-') --d;
        if (d > 0 && (std::isalnum(static_cast<unsigned char>(data[d - 1])) || data[d - 1] == '_')) continue;
        const size_t e = data.find("*/", c + 2);
        if (e == std::string::npos) break;
        const std::string id = data.substr(c + 2, e - c - 2);
        const size_t colon = id.find(':');
        if (colon == std::string::npos || !mods_merge::good_folder_name(id.substr(0, colon)) || !mods_merge::good_id(id.substr(colon + 1)))
            continue;
        const std::string was = data.substr(d, c - d), now = std::to_string(number_now(id));
        out += data.substr(at, d - at) + now;
        at = c;
        ++count;
        if (was != now && std::find(changed.begin(), changed.end(), id + " " + was + " -> " + now) == changed.end())
            changed.push_back(id + " " + was + " -> " + now);
    }
    if (at == 0) return data;
    return out + data.substr(at);
}

std::map<std::string, std::string> g_plain_seen;   // a map's script (lower case) -> its plain numbers' lines last said
std::map<std::string, std::string> g_plain_first;  // the numbers and their lines' code -> the script they were said for

// A map's own script (a .lgc beside a .map of its name) that writes a mod's type as a plain number (mods_merge.h
// plain_type_numbers): a line each in logs\mods.txt - the number, whose it was when the map was saved (the map's .mods)
// or whose it is in this game, and how to write it so that every game finds it. Only said; the script runs as written.
// Asked after a map maker's ocean, made by its script with the numbers of the game it was made in, became a grid of
// lights elsewhere.
void plain_numbers_lines(const std::string& rel, const std::string& data) {
    const std::string map_rel = rel.substr(0, rel.size() - 4) + ".map";
    if (GetFileAttributesA((g_folder + map_rel).c_str()) == INVALID_FILE_ATTRIBUTES) return;
    const std::vector<mods_merge::PlainNumber> found = mods_merge::plain_type_numbers(data);
    std::map<int, std::string> saved;   // the map's .mods: number -> mod:name when it was saved
    std::string table;
    if (mods_merge::read_file(g_folder + table_of_map(map_rel), table)) {
        size_t a = 0;
        while (a < table.size()) {
            size_t b = table.find('\n', a);
            if (b == std::string::npos) b = table.size();
            std::string line = table.substr(a, b - a);
            a = b + 1;
            while (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t tab = line.find('\t');
            long long number = 0;
            if (line.empty() || line[0] == '#' || tab == std::string::npos || !mods_merge::parse_int(line.substr(0, tab), number)) continue;
            saved[static_cast<int>(number)] = mods_merge::trim(line.substr(tab + 1));
        }
    }
    std::vector<std::string> lines;
    for (const mods_merge::PlainNumber& p : found) {
        const std::string num = std::to_string(p.number);
        std::string whose, id;
        const auto s = saved.find(p.number);
        const auto here = in_use() ? g_names.find(p.number) : g_names.end();
        if (s != saved.end()) {
            id = s->second;
            const int now = number_now(id);
            whose = "the map's .mods: " + id + " when it was saved; in this game " +
                    (now < 0 ? std::string("its mod is not in use") : now == p.number ? "the same number" : std::to_string(now));
        } else if (here != g_names.end()) {
            id = here->second.id;
            whose = "in this game " + id + " (the map's .mods does not name it)";
        } else {
            whose = "no type has it in this game (the map's .mods does not name it)";
        }
        const std::string named = id.empty() ? "mod:name" : id;
        lines.push_back(rel + " line " + std::to_string(p.line) + ": " + num + " is a plain number where a type's number goes (" +
                        p.source + ") - " + whose + "; a mod's type has another number in another game: write it by name, GetModVid(\"" +
                        named + "\") or " + num + "/*" + named + "*/");
    }
    std::string said, same;
    for (const std::string& l : lines) said += l + "\n";
    for (const mods_merge::PlainNumber& p : found) same += std::to_string(p.number) + " " + p.source + "\n";
    std::string& seen = g_plain_seen[lower_path(rel)];
    if (seen == said) return;
    seen = said;
    // Run the level's copy (maps\_run, its .mods written with this game's numbers) or another copy of a script already
    // said: one line, the other one's lines say whose each number was
    std::string& first = g_plain_first[same];
    if (!found.empty() && !first.empty() && lower_path(first) != lower_path(rel)) {
        map_line(rel + ": the same " + std::to_string(found.size()) + " plain numbers of mods' types as " + first + " (above)");
        return;
    }
    if (!found.empty() && first.empty()) first = rel;
    const size_t most = 20;
    for (size_t k = 0; k < lines.size() && k < most; ++k) map_line(lines[k]);
    if (lines.size() > most) map_line(rel + ": " + std::to_string(lines.size() - most) + " more such numbers");
}

// The script to open for `rel` (relative to the game folder): a copy with mods' numbers put right, or "" for itself.
std::string script_copy(const std::string& rel) {
    std::string data;
    if (!mods_merge::read_file(g_folder + rel, data)) return "";
    plain_numbers_lines(rel, data);
    if (data.find("*/") == std::string::npos) return "";
    std::vector<std::string> changed;
    int count = 0;
    const std::string renumbered = renumber_script(data, changed, count);
    if (count == 0) return "";
    std::string said = std::to_string(count) + " mods' numbers";
    for (const std::string& c : changed) said += ", " + c;
    std::string& seen = g_script_seen[lower_path(rel)];
    if (seen != said) {
        seen = said;
        map_line(rel + ": " + (changed.empty() ? std::to_string(count) + " mods' numbers by name, all as they are here"
                                                 : said.substr(0, said.find(',')) + " by name, put right: " + said.substr(said.find(',') + 2)));
    }
    if (changed.empty()) return "";
    std::string flat = lower_path(rel);
    for (char& ch : flat)
        if (ch == '\\' || ch == ':') ch = '_';
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);
    CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
    CreateDirectoryA((g_folder + "mods\\.merged\\scripts").c_str(), nullptr);
    const std::string copy = g_folder + "mods\\.merged\\scripts\\" + flat;
    std::string before;
    if (!(mods_merge::read_file(copy, before) && before == renumbered)) {
        FILE* f = std::fopen(copy.c_str(), "wb");
        if (!f || std::fwrite(renumbered.data(), 1, renumbered.size(), f) != renumbered.size()) {
            if (f) std::fclose(f);
            map_line(rel + ": the renumbered copy of the script could not be written - it is opened as it is");
            return "";
        }
        std::fclose(f);
    }
    return copy;
}

// ---- the cheat keys' build mode ----
//
// The developers' build mode (dokeys.lgc, Shift+B with the cheat keys on, then a letter: a vehicle at the cursor) has
// every letter taken. The mods' vehicles - the types their palette.tsv puts into a vehicles' group, in the mods'
// order - get a box of their own beside the game's list (game/maps/script/dokeys.lgc.patch), as many as there are, a
// page of BUILD_ROWS at a time: a click on a line makes that vehicle where the cursor was when Shift+B was pressed,
// the digits 1-9 the page's first nine at the cursor, Page Up / Page Down or a click on the box's last line turn the
// pages. The script asks ModVehicle(n) for the number (not the same on every computer) and opens the page as
// maps\shiftb_mods<page>.txt, which is written here, in the game list's own box and font, named as the player sees
// them. The game's list (maps\shiftb.txt) stays as it is.

constexpr int BUILD_ROWS = 26;            // dokeys.lgc.patch's MOD_ROWS
constexpr int BUILD_LETTER = 6;           // font 12's letter, in pixels
constexpr int BUILD_FEWEST = 25;          // the letters between the box's sides at least (27 with them: the game's list)
constexpr int BUILD_MOST = 46;            // and at most: 48 with them, 288 pixels, which still fit on an 800 pixels wide
                                          // screen right of the middle plus dokeys.lgc.patch's MOD_X (96)

// A text in the list's font (shiftb.bmp, font 12): the Russian pack's has Cyrillic, the others only the plain letters,
// so their names are written without diacritics, as the game's own list does ("Mozdzierz").
std::string build_list_text(const std::string& utf8) {
    if (language_codepage() == 1251) return narrow(wide(utf8, CP_UTF8), 1251);
    const std::wstring w = wide(utf8, CP_UTF8);
    std::wstring folded(w.size() * 3 + 1, L'\0');
    folded.resize(FoldStringW(MAP_COMPOSITE, w.c_str(), static_cast<int>(w.size()), &folded[0], static_cast<int>(folded.size())));
    std::string out;
    for (wchar_t c : folded) {
        if (c == L'\x0142' || c == L'\x0141') c = c == L'\x0142' ? L'l' : L'L';   // l with stroke: no composite
        if (c < 128) out += static_cast<char>(c);
    }
    return out;
}

// The title of the mods' box, in the list's letters.
std::string build_list_title() {
    return build_list_text(narrow(launcher_text("build_mode_mods", L"MODS: CLICK OR 1-9"), CP_UTF8));
}

// The k-th vehicle's line (0 the first) as the game's lines: the key (on a page's first nine), the type's number in the
// list's digits (\x90 is 0), the name as the player sees it.
std::string build_list_vehicle(const std::vector<int>& cars, int k) {
    const ObjectName& n = g_names[cars[k]];
    const std::string name = !n.chosen.empty() ? build_list_text(n.chosen) : !n.english.empty() ? build_list_text(n.english) : n.own;
    std::string number;
    for (char c : std::to_string(cars[k])) number += static_cast<char>(0x90 + (c - '0'));
    const int row = k % BUILD_ROWS;
    return std::string(1, row < 9 ? static_cast<char>('1' + row) : ' ') + " " + number + " " + name;
}

// The letters between the box's sides: as many as its longest line needs (of every page, so the box keeps one width
// when the pages turn), between BUILD_FEWEST and BUILD_MOST - a longer name loses its end.
int build_list_width() {
    static int width = 0;
    if (width) return width;
    const std::vector<int> cars = mods_cars();
    size_t longest = build_list_title().size();
    for (int k = 0; k < static_cast<int>(cars.size()); ++k) longest = (std::max)(longest, build_list_vehicle(cars, k).size());
    return width = static_cast<int>((std::min)((std::max)(longest, static_cast<size_t>(BUILD_FEWEST)), static_cast<size_t>(BUILD_MOST)));
}

// The box's line: its sides (\x80, \x81) round build_list_width() letters.
std::string build_list_line(std::string text) {
    text.resize(build_list_width(), ' ');
    return "\x80" + text + "\x81\r\n";
}

// The page (1 the first) of the mods' box, written once to mods\.merged\shiftb_mods<page>.txt; empty when there is no
// such page.
std::string build_mode_page(int page) {
    static std::map<int, std::string> written;
    if (written.count(page)) return written[page];
    const std::vector<int> cars = mods_cars();
    const int pages = (static_cast<int>(cars.size()) + BUILD_ROWS - 1) / BUILD_ROWS, width = build_list_width();
    if (page < 1 || page > pages) return {};
    std::string text = "\x82" + std::string(width, '\x83') + "\x84\r\n" + build_list_line(build_list_title()) + build_list_line("");
    for (int k = (page - 1) * BUILD_ROWS; k < static_cast<int>(cars.size()) && k < page * BUILD_ROWS; ++k)
        text += build_list_line(build_list_vehicle(cars, k));
    if (pages > 1) {   // the pages' line: its left half turns back, its right half on (dokeys.lgc.patch)
        const std::string where = std::to_string(page) + "/" + std::to_string(pages);
        std::string line = "< PgUp";
        line += std::string((width - 12 - static_cast<int>(where.size())) / 2, ' ') + where;
        line.resize(width - 6, ' ');
        text += build_list_line("") + build_list_line(line + "PgDn >");
    }
    text += "\x85" + std::string(width, '\x86') + "\x87";
    const std::string path = g_folder + "mods\\.merged\\shiftb_mods" + std::to_string(page) + ".txt";
    CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return {};
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    if (page == 1)
        patch::log("mods: the build mode's box of %u vehicles of mods, %d page(s), %d letters wide", static_cast<unsigned>(cars.size()),
                   pages, width + 2);
    return written[page] = path;
}

// The page a script opens as maps\shiftb_mods<page>.txt, 0 for another file.
int build_mode_page_of(const std::string& rel) {
    const std::string lower = lower_path(rel), head = "maps\\shiftb_mods";
    long long page = 0;
    if (lower.size() <= head.size() + 4 || lower.compare(0, head.size(), head) != 0 || lower.compare(lower.size() - 4, 4, ".txt") != 0 ||
        !mods_merge::parse_int(lower.substr(head.size(), lower.size() - head.size() - 4), page) || page < 1 || page > 1000)
        return 0;
    return static_cast<int>(page);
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
        static bool icons_done = false;
        if (!icons_done && !g_enabled && !g_maps_only) merge_maps_only();
        if (!icons_done && in_use()) {
            icons_done = true;
            make_shadows();
            write_icons();
        }
        const bool used = in_use() && write_merged();
        g_opened_merged = used;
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
    if (disposition == OPEN_EXISTING && name && !g_folder.empty()) {   // a map with mods' objects: numbered as now
        const std::string rel = relative_of(name);
        if (!g_shadow_copies.empty() && in_use()) {   // a mod's picture given shadow points (make_shadows)
            const auto copy = g_shadow_copies.find(lower_path(rel));
            if (copy != g_shadow_copies.end())
                return g_create_file((g_folder + copy->second).c_str(), access, share, security, disposition, flags, template_file);
        }
        if (!rel.empty() && ends_with_map(rel)) {
            const std::string copy = map_copy(rel);
            if (!copy.empty()) return g_create_file(copy.c_str(), access, share, security, disposition, flags, template_file);
        }
        if (rel.size() > 4 && lower_path(rel.substr(rel.size() - 4)) == ".lgc") {   // mods' numbers by name
            const std::string copy = script_copy(rel);
            if (!copy.empty()) return g_create_file(copy.c_str(), access, share, security, disposition, flags, template_file);
        }
        if (const int page = in_use() ? build_mode_page_of(rel) : 0) {
            const std::string list = build_mode_page(page);
            if (!list.empty()) return g_create_file(list.c_str(), access, share, security, disposition, flags, template_file);
        }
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

// The tip over a state bar's icon of a mod's type ([MouseTips] MenuVid455Dir<frame>, the frame its icon has; the
// bigger interface's copies 1102, 1152 the same): the type's name, as [Units] gives it.
int tip_type(LPCSTR app, LPCSTR key) {
    if (_stricmp(app, "MouseTips") != 0 || g_icons.empty()) return -1;
    for (int atlas : mod_icons::ICON_ATLASES) {
        const std::string head = "MenuVid" + std::to_string(atlas) + "Dir";
        long long frame = 0;
        if (_strnicmp(key, head.c_str(), head.size()) == 0 && mods_merge::parse_int(key + head.size(), frame))
            for (const mod_icons::IconPlan& p : g_icons)
                if (p.frame == frame) return p.nvid;
    }
    return -1;
}

DWORD WINAPI GetPrivateProfileStringA_mods(LPCSTR app, LPCSTR key, LPCSTR def, LPSTR out, DWORD size, LPCSTR file) {
    std::string campaign_tip;   // a point of a campaign's map page: its mission (campaigns.cpp)
    if (app && key && out && size > 0 && is_strings_ini(file) && campaigns_tip(app, key, campaign_tip)) {
        const DWORD copied = (std::min)(static_cast<DWORD>(campaign_tip.size()), size - 1);
        std::memcpy(out, campaign_tip.data(), copied);
        out[copied] = '\0';
        return copied;
    }
    const int tip = in_use() && app && key && is_strings_ini(file) ? tip_type(app, key) : -1;
    if (in_use() && app && key && out && size > 0 && (tip >= 0 || _stricmp(app, "Units") == 0) && is_strings_ini(file)) {
        long long nvid = tip;
        const auto it = tip >= 0 || mods_merge::parse_int(key, nvid) ? g_names.find(static_cast<int>(nvid)) : g_names.end();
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

// A launcher text with its %1 replaced by a number.
std::wstring counted(const char* key, const wchar_t* fallback, size_t n) {
    std::wstring text = launcher_text(key, fallback);
    const size_t at = text.find(L"%1");
    if (at != std::wstring::npos) text.replace(at, 2, std::to_wstring(n));
    return text;
}

// The note of the mods left out, as the line shows it now (whole or short; empty with none left out): drawn bold and
// red at the line's end (draw_status), so a mod that was not loaded is not missed among the names (paulevs's suggestion
// on the project's Discord, 2026-12-07: before, the note was in the same black text as the names).
std::wstring g_status_note;
constexpr COLORREF NOTE_RED = RGB(200, 0, 0);

// The line's font made bold (made once, from the font the dialog gave it).
HFONT bold_font(HWND line) {
    static HFONT bold = nullptr;
    if (bold) return bold;
    const HFONT font = reinterpret_cast<HFONT>(SendMessageW(line, WM_GETFONT, 0, 0));
    LOGFONTW lf = {};
    if (!font || !GetObjectW(font, sizeof lf, &lf)) return nullptr;
    lf.lfWeight = FW_BOLD;
    bold = CreateFontIndirectW(&lf);
    return bold;
}

// The width of a text in the font selected into `dc`, in pixels, as DrawTextW draws it: GetTextExtentPoint32W does not
// take the font's fallback for letters it lacks, and Russian was measured too short - the red note was drawn over the
// end of the Russian "4 in use;" in the rig (2026-12-10).
int drawn_width(HDC dc, const std::wstring& text) {
    if (text.empty()) return 0;
    RECT r = {0, 0, 0, 0};
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    return r.right - r.left;
}

// The width of a text in the line's own font, in pixels; a note of the mods left out at its end in the bold font it
// is drawn in.
int text_width(HWND line, const std::wstring& text, const std::wstring& note = std::wstring()) {
    HDC dc = GetDC(line);
    if (!dc) return 0;
    const HFONT font = reinterpret_cast<HFONT>(SendMessageW(line, WM_GETFONT, 0, 0));
    const HGDIOBJ old = font ? SelectObject(dc, font) : nullptr;
    const bool noted = !note.empty() && text.size() >= note.size() && text.compare(text.size() - note.size(), note.size(), note) == 0;
    const std::wstring plain = noted ? text.substr(0, text.size() - note.size()) : text;
    int width = drawn_width(dc, plain);
    if (noted) {
        const HFONT bold = bold_font(line);
        if (bold) SelectObject(dc, bold);
        width += drawn_width(dc, note);
    }
    if (old) SelectObject(dc, old);
    ReleaseDC(line, dc);
    return width;
}

// The line beside the box: the mods in use by their names, and how many were left out (and how many zips of mods or
// maps were not taken in, mods_zips.h: one note, "2 not loaded, zips not taken: 1 - see logs\mods.txt"). With `line` given the names
// are as many as the line holds, then "and N more" - or, when not even one fits beside that, how many are in use:
// every name of fifty mods ran past the line's end, cut with three dots, and nothing said how many there were (the
// maintainer's question of 2026-12-03). The note of the mods left out is kept before the names: whole with the
// count, then without its "see logs\mods.txt" (the German one is too long for the line beside "50 in use"). The
// full list is on the menu's MODS page and in logs\mods.txt.
std::wstring status_text(HWND line = nullptr) {
    size_t left_out = 0;
    std::vector<std::wstring> names;
    for (const Mod& m : g_mods) {
        if (m.applied) names.push_back(wide(m.name, CP_UTF8));
        else if (m.line.compare(0, 10, "not loaded") == 0) ++left_out;
    }
    g_status_note.clear();
    const size_t zips = g_zips.not_taken;
    if (names.empty() && !left_out && !zips) return launcher_text("mods_none", L"none in use");
    const auto note = [&](bool whole) {   // whole: with where to look, at its end
        std::wstring out;
        if (left_out)
            out = whole && !zips ? counted("mods_failed", L"%1 not loaded - see logs\\mods.txt", left_out)
                                 : counted("mods_failed_short", L"%1 not loaded", left_out);
        if (zips)
            out += (out.empty() ? L"" : L", ") + (whole ? counted("mods_zips", L"zips not taken: %1 - see logs\\mods.txt", zips)
                                                        : counted("mods_zips_short", L"zips not taken: %1", zips));
        return out;
    };
    const std::wstring failed = note(true);
    g_status_note = failed;
    const auto with_note = [](const std::wstring& text, const std::wstring& note) {
        return note.empty() ? text : text.empty() ? note : text + L"; " + note;
    };
    const auto joined = [&](size_t count) {
        std::wstring text;
        for (size_t i = 0; i < count; ++i) text += (i ? L", " : L"") + names[i];
        return text;
    };
    const std::wstring whole = with_note(joined(names.size()), failed);
    RECT r = {};
    if (!line || !GetClientRect(line, &r) || r.right <= 0 || text_width(line, whole, failed) <= r.right) return whole;
    if (names.empty()) return g_status_note = note(false);
    for (size_t shown = names.size() - 1; shown >= 1; --shown) {
        const std::wstring text =
            with_note(joined(shown) + L" " + counted("mods_more", L"and %1 more", names.size() - shown), failed);
        if (text_width(line, text, failed) <= r.right) return text;
    }
    const std::wstring count = counted("mods_count", L"%1 in use", names.size());
    if (failed.empty() || text_width(line, with_note(count, failed), failed) <= r.right) return with_note(count, failed);
    g_status_note = note(false);
    const std::wstring shorter = with_note(count, g_status_note);
    if (text_width(line, shorter, g_status_note) <= r.right) return shorter;
    // Not even beside the count (a note of the mods left out and of the zips together, or a long language): the note
    // alone, so its numbers are not cut off with three dots; how many are in use is on the menu's MODS page.
    return g_status_note;
}

// The line drawn (SS_OWNERDRAW): its text as a static draws it, the note of the mods left out bold and red at its end.
void draw_status(const DRAWITEMSTRUCT* d) {
    const int length = GetWindowTextLengthW(d->hwndItem);
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    text.resize(static_cast<size_t>(GetWindowTextW(d->hwndItem, text.data(), length + 1)));
    const std::wstring& note = g_status_note;
    const bool noted = !note.empty() && text.size() >= note.size() && text.compare(text.size() - note.size(), note.size(), note) == 0;
    const std::wstring plain = noted ? text.substr(0, text.size() - note.size()) : text;
    RECT r = d->rcItem;
    FillRect(d->hDC, &r, GetSysColorBrush(COLOR_BTNFACE));
    SetBkMode(d->hDC, TRANSPARENT);
    const HFONT font = reinterpret_cast<HFONT>(SendMessageW(d->hwndItem, WM_GETFONT, 0, 0));
    const HGDIOBJ old = font ? SelectObject(d->hDC, font) : nullptr;
    const UINT how = DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
    SetTextColor(d->hDC, GetSysColor(COLOR_WINDOWTEXT));
    if (!plain.empty()) {
        DrawTextW(d->hDC, plain.c_str(), static_cast<int>(plain.size()), &r, how);
        r.left += drawn_width(d->hDC, plain);
    }
    if (noted && r.left < r.right) {
        if (const HFONT bold = bold_font(d->hwndItem)) SelectObject(d->hDC, bold);
        SetTextColor(d->hDC, NOTE_RED);
        DrawTextW(d->hDC, note.c_str(), static_cast<int>(note.size()), &r, how);
    }
    if (old) SelectObject(d->hDC, old);
}

void relabel(HWND dialog) {
    if (HWND line = GetDlgItem(dialog, ID_MODS_STATUS)) SetWindowTextW(line, status_text(line).c_str());
}

// ---- the window of the mods and the custom maps (mods_window.cpp), from the "..." at the Mods line's end ----

// A launcher text with its %1 replaced by a text.
std::wstring filled(const char* key, const wchar_t* fallback, const std::wstring& value) {
    std::wstring text = launcher_text(key, fallback);
    const size_t at = text.find(L"%1");
    if (at != std::wstring::npos) text.replace(at, 2, value);
    return text;
}

std::wstring utf8(const std::string& s) { return wide(s, CP_UTF8); }

bool same_id(const std::string& a, const std::string& b) { return lstrcmpiA(a.c_str(), b.c_str()) == 0; }

// The mods a custom map needs: the mods of its <map>.mods table (what it held when it was saved), by id, in order.
std::vector<std::string> map_needs(const std::string& folder) {
    std::vector<std::string> needs;
    std::string table;
    if (!mods_merge::read_file(g_folder + table_of_map("maps\\" + folder + "\\" + folder + ".map"), table)) return needs;
    size_t a = 0;
    while (a < table.size()) {
        size_t b = table.find('\n', a);
        if (b == std::string::npos) b = table.size();
        std::string line = table.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        if (line.empty() || line[0] == '#' || tab == std::string::npos) continue;
        const std::string id = mods_merge::trim(line.substr(tab + 1));
        const std::string mod = id.substr(0, id.find(':'));
        bool listed = mod.empty();
        for (const std::string& n : needs) listed = listed || same_id(n, mod);
        if (!listed) needs.push_back(mod);
    }
    return needs;
}

mods_window::Content window_content() {
    using mods_window::Row;
    using mods_window::Tone;
    mods_window::Content content;
    const std::wstring nl = L"\r\n";

    // the mods: every one found, in the order of logs\mods.txt
    mods_window::Page mods;
    mods.columns = {launcher_text("modlist_col_name", L"Name"), launcher_text("modlist_col_version", L"Version"),
                    launcher_text("modlist_col_author", L"Author"), launcher_text("modlist_col_state", L"State"),
                    launcher_text("modlist_col_from", L"Where from")};
    mods.widths = {72, 30, 50, 100, 60};   // the state widest: the longest warnings (Russian) fit
    mods.empty = launcher_text("modlist_no_mods", L"No mods yet. Put a mod's folder, or its zip, into the mods folder: the game takes it in "
                                                  L"at its next start.");
    // where a mod comes in, one sentence, no box (the maintainer's wording of 2026-12-17): standing in the box under the
    // list while no row is picked (the window has no free line: its box is the one place with room in every language and
    // at any DPI), and in the box of a mod taken from a zip at this start, of a zip taken in, of a map whose mods are missing
    const std::wstring trust = launcher_text("modlist_mods_trust", L"Mods can contain scripts. Install only mods from people you trust.");
    mods.empty += nl + nl + trust;
    mods.pick = launcher_text("modlist_pick", L"Pick a row to see all about it here.") + nl + nl + trust;
    for (const Mod& m : g_mods) {
        std::string ignored;
        const auto keys = mods_merge::read_manifest(g_folder + m.rel, ignored).keys;
        const auto key = [&](const char* k) {
            const auto it = keys.find(k);
            return it != keys.end() ? utf8(it->second) : std::wstring();
        };
        size_t warnings = 0;
        for (const std::string& n : m.notes) warnings += n.compare(0, 9, "warning: ") == 0 ? 1 : 0;
        Row row;
        std::wstring state;
        if (m.applied) {
            state = warnings ? counted("modlist_warnings", L"in use, warnings: %1", warnings) : launcher_text("modlist_on", L"in use");
            row.tone = warnings ? Tone::warning : Tone::plain;
        } else if (m.off) {
            state = launcher_text("modlist_off", L"off");   // why in the box under the list (its report line)
            row.tone = Tone::off;
        } else {
            state = launcher_text("modlist_not_loaded", L"not loaded");
            row.tone = Tone::error;
        }
        std::wstring from = launcher_text("modlist_from_folder", L"mods folder");
        bool from_zip = false;
        if (!m.map.empty()) {
            from = filled("modlist_from_map", L"came with the map %1", utf8(m.map));
        } else {
            for (const mods_zips::ZipSummary& z : g_zips.zips)
                for (const std::string& id : z.mods)
                    if (same_id(id, m.folder)) {
                        from = filled("modlist_from_zip", L"from %1, at this start", utf8(z.label.substr(z.label.find('\\') + 1)));
                        from_zip = true;
                    }
        }
        row.cells = {utf8(m.name), key("version"), key("author"), state, from};
        // why first (logs\mods.txt's line and the warnings), then where it is, its description last: a long
        // description hid the reason under the box's end (rig, 2026-12-10)
        std::wstring d = utf8(m.name) + L" - " + state;
        d += nl + L"logs\\mods.txt: " + utf8(m.folder + ": " + m.line);
        size_t shown = 0;
        for (const std::string& n : m.notes)
            if (n.compare(0, 9, "warning: ") == 0 && ++shown <= 20) d += nl + utf8(n);
        if (from_zip || !m.map.empty()) d += nl + trust;
        // its script, whatever the mod's state - so that it is seen before the mod is switched on: the launcher comes
        // before any level, so it says where it runs (mods_scripts.cpp; logs\mods.txt has each map's line once the game
        // has loaded it)
        {
            std::vector<std::string> lgc;
            WIN32_FIND_DATAA fd;
            HANDLE h = FindFirstFileA((g_folder + m.rel + "\\scripts\\*.lgc").c_str(), &fd);
            if (h != INVALID_HANDLE_VALUE) {
                do {
                    const std::string f = fd.cFileName;
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower_path(f.substr(f.size() - 4)) == ".lgc")
                        lgc.push_back(f);
                } while (FindNextFileA(h, &fd));
                FindClose(h);
            }
            std::sort(lgc.begin(), lgc.end());
            std::string files;
            for (const std::string& f : lgc) files += (files.empty() ? "scripts\\" : ", scripts\\") + f;
            if (!files.empty())
                d += nl + filled("modlist_scripts", L"Contains a script (%1). It runs only on the maps that use this mod, read again "
                                                    L"when it has changed - logs\\mods.txt says it for each map.",
                                 utf8(files));
        }
        d += nl + utf8(m.rel) + L" (" + from + L")";
        const std::wstring description = key("description");
        if (!description.empty()) d += nl + description;
        row.details = d;
        mods.rows.push_back(row);
    }
    mods.tab = counted("modlist_tab_mods", L"Mods (%1)", mods.rows.size());

    // the custom maps, as their page lists them, with the mods each one needs
    mods_window::Page maps;
    maps.columns = {launcher_text("modlist_col_map", L"Map"), launcher_text("modlist_col_folder", L"Folder"),
                    launcher_text("modlist_col_needs", L"Mods it needs"), launcher_text("modlist_col_state", L"State")};
    maps.widths = {90, 76, 86, 60};
    maps.empty = launcher_text("modlist_no_maps", L"No custom maps yet. Make one in the editor, or put a map's zip into the mods folder.");
    for (const auto& [folder, title] : custom_maps_found()) {
        Row row;
        const std::vector<std::string> needs = map_needs(folder);
        std::wstring listed, missing;
        std::vector<std::string> missing_ids;
        for (const std::string& id : needs) {
            listed += (listed.empty() ? L"" : L", ") + utf8(id);
            bool there = false;
            for (const Mod& m : g_mods) there = there || (m.applied && same_id(m.folder, id));
            if (!there) {
                missing += (missing.empty() ? L"" : L", ") + utf8(id);
                missing_ids.push_back(id);
            }
        }
        const std::string problem = custom_map_problem(folder, false);
        std::wstring state;
        if (!problem.empty()) {
            state = launcher_text("modlist_map_broken", L"cannot be opened");
            row.tone = Tone::error;
        } else if (!missing.empty()) {
            state = filled("modlist_map_missing", L"missing: %1", missing);
            row.tone = Tone::error;
        } else {
            state = launcher_text("modlist_map_ready", L"ready");
        }
        row.cells = {utf8(title), utf8(folder), listed.empty() ? launcher_text("modlist_none", L"none") : listed, state};
        std::wstring d = utf8(title) + L" - " + state + nl + L"maps\\" + utf8(folder);
        if (!problem.empty()) d += nl + utf8(problem);
        if (!missing.empty())
            d += nl + filled("modlist_map_missing_why",
                             L"Without %1 the map opens without that mod's objects. Put the mod into the mods folder (and tick Mods).", missing) +
                 nl + trust;
        row.details = d;
        maps.rows.push_back(row);
    }
    maps.tab = counted("modlist_tab_maps", L"Custom maps (%1)", maps.rows.size());

    content.pages.push_back(mods);
    content.pages.push_back(maps);

    // the zips the game looked at as it started (mods_zips.h), when there were any
    if (!g_zips.zips.empty()) {
        mods_window::Page zips;
        zips.columns = {launcher_text("modlist_col_zip", L"Zip"), launcher_text("modlist_col_what", L"What happened")};
        zips.widths = {110, 200};
        for (const mods_zips::ZipSummary& z : g_zips.zips) {
            Row row;
            std::wstring what;
            switch (z.fate) {
            case mods_zips::Fate::Taken: what = launcher_text("modlist_zip_taken", L"taken in, the zip put into .zips"); break;
            case mods_zips::Fate::Waits:
                what = launcher_text("modlist_zip_waits", L"waits: not all of it taken in");
                row.tone = Tone::error;
                break;
            case mods_zips::Fate::Refused:
                what = launcher_text("modlist_zip_refused", L"not taken: the zip cannot be used");
                row.tone = Tone::error;
                break;
            case mods_zips::Fate::Neither:
                what = launcher_text("modlist_zip_neither", L"no mod or map in it, left as it is");
                row.tone = Tone::off;
                break;
            }
            row.cells = {utf8(z.label), what};
            std::wstring d = utf8(z.label) + L" - " + what;
            for (const std::string& line : z.lines) d += nl + utf8(line);
            if (!z.mods.empty()) d += nl + trust;
            row.details = d;
            zips.rows.push_back(row);
        }
        zips.tab = counted("modlist_tab_zips", L"Zips (%1)", zips.rows.size());
        content.pages.push_back(zips);
    }
    content.write_log = [] { write_report(in_use()); };   // the game writes it again as it opens objects.res
    return content;
}

void open_window(HWND dialog) {
    patch::log("mods: the window of the mods and the custom maps opened from the launcher");
    mods_window::show(dialog, window_content());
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
    // SS_NOTIFY: a click on the line opens the window of the mods too (with the hand cursor over it)
    HWND line = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_OWNERDRAW | SS_NOPREFIX | SS_NOTIFY,   // draw_status
                                r.left, r.top, r.right - r.left, r.bottom - r.top, dialog,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_MODS_STATUS)), instance, nullptr);
    SendMessageW(line, WM_SETFONT, font, FALSE);
    // the "..." at the line's end: launcher_layout.cpp puts it there and narrows the line by its width
    r = dialog_rect(dialog, 182, ROW_Y, 14, 10);
    HWND more = CreateWindowExW(0, L"BUTTON", L"...", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, r.left, r.top, r.right - r.left,
                                r.bottom - r.top, dialog, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_MODS_LIST)), instance, nullptr);
    SendMessageW(more, WM_SETFONT, font, FALSE);
    SetWindowTextW(line, status_text(line).c_str());   // with its font: the names are measured in it
}

INT_PTR CALLBACK launcher_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DRAWITEM && w == ID_MODS_STATUS) {
        draw_status(reinterpret_cast<const DRAWITEMSTRUCT*>(l));
        return TRUE;
    }
    if (m == WM_COMMAND && (LOWORD(w) == ID_MODS_LIST || (LOWORD(w) == ID_MODS_STATUS && HIWORD(w) == STN_CLICKED))) {
        open_window(dialog);
        return TRUE;
    }
    if (m == WM_SETCURSOR && reinterpret_cast<HWND>(w) == GetDlgItem(dialog, ID_MODS_STATUS)) {
        SetCursor(LoadCursorA(nullptr, IDC_HAND));   // IDC_HAND is the A form here (no UNICODE)
        SetWindowLongPtrW(dialog, DWLP_MSGRESULT, TRUE);
        return TRUE;
    }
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

// launcher_layout.cpp, after it put the Mods line in its place: the line measured again at its width there.
void mods_launcher_relabel(HWND dialog) { relabel(dialog); }

// level_save.cpp, after a map was saved: <map>.mods beside it with the mods' objects it holds, or none.
void mods_map_saved(const std::string& map) {
    const std::string written = relative_of(map.c_str());
    std::string rel = written;   // the editor saves to <map>.map.saving and renames it after: the table is the map's
    if (rel.size() > 7 && lower_path(rel.substr(rel.size() - 7)) == ".saving") rel.resize(rel.size() - 7);
    if (rel.empty() || !ends_with_map(rel)) return;
    const std::string table = g_folder + table_of_map(rel);
    std::string data;
    std::map<int, int> held;   // number -> how many
    if (mods_merge::read_file(g_folder + written, data))
        map_numbers(data, [&](int& nvid) {
            if (g_names.count(nvid)) ++held[nvid];
            return false;
        });
    g_map_copies.erase(lower_path(rel));   // opened again as saved
    if (held.empty()) {
        DeleteFileA(table.c_str());
        return;
    }
    std::string text = "# The mods' objects of this map (docs/dev/mods.md): their numbers when it was saved, and whose they are.\n";
    for (const auto& [nvid, count] : held) text += std::to_string(nvid) + "\t" + g_names[nvid].id + "\n";
    FILE* f = std::fopen(table.c_str(), "wb");
    if (!f) {
        patch::log("mods: %s could not be written", table.c_str());
        return;
    }
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    patch::log("mods: %s - %u objects of mods (%s)", table_of_map(rel).c_str(), static_cast<unsigned>(held.size()), text.c_str() + text.find('\n') + 1);
}

// mods_scripts.cpp, for a map that has no <map>.mods (saved before the table existed, or copied without it): the mods in
// use whose objects its file holds by this game's numbers, in the order of their ids - only to say why their scripts do
// not run there (which mods a level joins comes from the table and the scripts alone, never from these numbers).
std::vector<std::string> mods_of_map_without_table(const std::string& map) {
    std::vector<std::string> out;
    const std::string rel = relative_of(map.c_str());
    if (!in_use() || rel.empty() || !ends_with_map(rel)) return out;
    if (GetFileAttributesA((g_folder + table_of_map(rel)).c_str()) != INVALID_FILE_ATTRIBUTES) return out;
    std::string data;
    if (!mods_merge::read_file(g_folder + rel, data)) return out;
    std::set<std::string> ids;
    map_numbers(data, [&](int& nvid) {
        const auto n = g_names.find(nvid);
        if (n != g_names.end()) ids.insert(n->second.id.substr(0, n->second.id.find(':')));
        return false;
    });
    out.assign(ids.begin(), ids.end());
    return out;
}

// The script functions of dokeys.lgc's build mode: ModVehicle(int n) (extern 220) the number of the n-th vehicle of the
// mods in use (1 the first), 0 when there is none; ModVehicles() (221) how many there are; MouseScreenX() and
// MouseScreenY() (222, 223) the cursor on the screen, in the scripts' texts' pixels; ModBoxWidth() (227) the mods' box's
// width in pixels (it follows the names). For the main menu's MODS page
// (game/maps/menu.lgc.patch), the mod folders as logs\mods.txt lists them: ModCount() (224) how many, ModName(int n)
// (225) the n-th's name (1 the first; mod.ini's name= in the language pack's code page, a letter it has not as "?"),
// ModState(int n) (226) 1 in use, 0 not loaded (a mistake or a conflict: logs\mods.txt says why), 2 the launcher's box
// Mods not ticked. For any map's script (declared in export.lgc, game/maps/script/export.lgc.patch): GetModVid(string
// name) (228) the number a mod's type has in this game now - "mod:name", or a name alone when one mod in use has a type
// of that name -, 0 when no mod in use has it (its mod off, gone or not loaded); a map's script makes a mod's type by it
// (CreateSprite) without a number written in (docs/dev/mods.md "A mod's type in a map's script"). True when it was one
// of them.
bool mods_extern(uint8_t* world, int function) {
    constexpr int EXTERN_MOD_VEHICLE = 220, EXTERN_MOD_VEHICLES = 221, EXTERN_MOUSE_X = 222, EXTERN_MOUSE_Y = 223;
    constexpr int EXTERN_MOD_COUNT = 224, EXTERN_MOD_NAME = 225, EXTERN_MOD_STATE = 226, EXTERN_MOD_BOX_WIDTH = 227;
    constexpr int EXTERN_GET_MOD_VID = 228;
    constexpr size_t MOUSE_SCREEN_X = 0x240, MOUSE_SCREEN_Y = 0x244;   // floats: the cursor on the (logical) screen
    constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
    constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
    constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
    struct Value {
        uint8_t flags;   // 1 text, 2 int
        uint8_t pad[3];
        int32_t value;
        char* text;
    };
    if (function < EXTERN_MOD_VEHICLE || function > EXTERN_GET_MOD_VID) return false;
    using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
    using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);
    const auto push_int = [&](int v) { reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, v); };
    if (function == EXTERN_MOD_VEHICLES) {
        push_int(static_cast<int>(mods_cars().size()));
        return true;
    }
    if (function == EXTERN_MOUSE_X || function == EXTERN_MOUSE_Y) {
        push_int(static_cast<int>(*reinterpret_cast<float*>(world + (function == EXTERN_MOUSE_X ? MOUSE_SCREEN_X : MOUSE_SCREEN_Y))));
        return true;
    }
    if (function == EXTERN_MOD_BOX_WIDTH) {
        push_int((build_list_width() + 2) * BUILD_LETTER);
        return true;
    }
    if (function == EXTERN_MOD_COUNT) {
        push_int(static_cast<int>(g_mods.size()));
        return true;
    }
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<Value**>(world + WORLD_SCRIPT_VALUES);
    if (function == EXTERN_GET_MOD_VID) {
        std::string name;
        if (count > 0) {
            const Value& top = values[--count];
            if ((top.flags & 1) && top.text) name = mods_merge::trim(top.text);
        }
        int nvid = 0;
        if (in_use() && !name.empty()) {
            if (name.find(':') != std::string::npos) {
                nvid = (std::max)(0, number_now(name));
            } else {   // a name alone: the type of the one mod in use that has it
                int found = 0;
                for (const auto& [number, n] : g_names)
                    if (n.id.size() > name.size() && n.id.compare(n.id.size() - name.size(), name.size(), name) == 0 &&
                        n.id[n.id.size() - name.size() - 1] == ':') {
                        nvid = number;
                        ++found;
                    }
                if (found > 1) nvid = 0;
            }
        }
        static std::set<std::string> said;   // LocoFix.log: each name once
        if (said.insert(name).second)
            patch::log("mods: a script's GetModVid(\"%s\") is %d%s", name.c_str(), nvid,
                       nvid ? "" : in_use() ? " - no mod in use has such a type (or several have it: name its mod)" : " - no mod in use");
        push_int(nvid);
        return true;
    }
    int n = 0;
    if (count > 0) {
        const Value& top = values[--count];
        n = (top.flags & 1) && top.text ? std::atoi(top.text) : top.value;
    }
    if (function == EXTERN_MOD_NAME || function == EXTERN_MOD_STATE) {
        const Mod* mod = n >= 1 && n <= static_cast<int>(g_mods.size()) ? &g_mods[n - 1] : nullptr;
        if (function == EXTERN_MOD_NAME) {
            std::string text = mod ? narrow(wide(mod->name, CP_UTF8), language_codepage()) : std::string();
            if (mod && !mod->map.empty()) {   // a mod a map brings along: "Gear platform (with the map gearcar)"
                text += " ";
                char with[160];
                const std::string map = mod->map.substr(mod->map.find_last_of('\\') + 1);   // a campaign's map: its own name
                std::snprintf(with, sizeof with, ui_format("ModWithMap", "(with the map %s)"), map.c_str());
                text += with;
            }
            char* p = text.empty() ? const_cast<char*>("") : &text[0];
            reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(world + WORLD_SCRIPT, nullptr, &p);
        } else {
            push_int(!mod ? 0 : mod->off || (!g_enabled && mod->map.empty()) ? 2 : mod->applied ? 1 : 0);
        }
        return true;
    }
    const std::vector<int> cars = mods_cars();
    push_int(n >= 1 && n <= static_cast<int>(cars.size()) ? cars[n - 1] : 0);
    return true;
}

// The frame of a mod's type's icon in the editor's palette atlas (VID 944), -1 when it has none there.
int mods_palette_frame(int nvid) {
    if (!in_use() || g_palette_first < 0) return -1;
    for (size_t i = 0; i < g_icons.size(); ++i)
        if (g_icons[i].nvid == nvid) return g_palette_first + static_cast<int>(i);
    for (size_t i = 0; i < g_palette_extra.size(); ++i)
        if (g_palette_extra[i].nvid == nvid) return g_palette_first + static_cast<int>(g_icons.size() + i);
    return -1;
}

// The mods' types that wear the army colours of the game's VID `nvid` (plan_colours), none with mods off.
const std::vector<int>& mods_colour_followers(int nvid) {
    static const std::vector<int> none;
    if (!in_use()) return none;
    const auto it = g_followers.find(nvid);
    return it != g_followers.end() ? it->second : none;
}

// Whether a number is a mod's object type now (the palette draws its icon itself).
bool mods_opened_merged() { return g_opened_merged; }
bool mods_object(int nvid) { return in_use() && g_names.count(nvid) != 0; }

bool mods_in_step(int nvid) { return !g_in_step.empty() && in_use() && g_in_step.count(nvid) != 0; }

std::string mods_name_of(int nvid) {
    const auto it = in_use() ? g_names.find(nvid) : g_names.end();
    return it == g_names.end() ? std::string() : it->second.id;
}

int mods_number_of(const std::string& name) {
    if (in_use())
        for (const auto& [nvid, n] : g_names)
            if (n.id == name) return nvid;
    return -1;
}

std::vector<ModPaletteObject> mods_palette() {
    return in_use() ? g_palette : std::vector<ModPaletteObject>();
}

std::vector<int> mods_cars() {
    std::vector<int> out;
    for (const ModPaletteObject& m : mods_palette())
        if (m.group.compare(0, 10, "GroupTrain") == 0) out.push_back(m.nvid);
    return out;
}

// ---- the sound log, for tests ----
//
// With the environment's LOCOFIX_SOUND_LOG=1 (the test rig sets it), LocoFix.log gets a line for each sound an
// object plays (Object_PlaySfx 0x44a7e0: an animation's sound - a shot, a burst - and the engine's own), the
// object's type and the sound's number and file, at most once a second for the same pair: to check in a test
// which sound a mod's object really plays. Off otherwise: nothing is hooked.

using PlaySfx_t = void(__fastcall*)(uint8_t* object, void* edx, int nsfx);
PlaySfx_t g_play_sfx = nullptr;   // the trampoline: the game's Object_PlaySfx

void __fastcall Object_PlaySfx_logged(uint8_t* object, void* edx, int nsfx) {
    constexpr size_t OBJECT_VID = 0x1c, VID_NVID = 0x4;
    static std::map<std::pair<int, int>, DWORD> last;
    const uint8_t* vid = object ? *reinterpret_cast<uint8_t**>(object + OBJECT_VID) : nullptr;
    const int nvid = vid ? *reinterpret_cast<const int*>(vid + VID_NVID) : -1;
    const DWORD now = GetTickCount();
    DWORD& when = last[{nvid, nsfx}];
    if (!when || now - when >= 1000) {
        when = now ? now : 1;
        std::string file;   // the sound's first file as the merged table names it (with mods in use)
        if (in_use() && nsfx >= 0 && nsfx < static_cast<int>(g_res.sounds.size())) file = g_res.sounds[nsfx].files[0];
        patch::log("sound: VID %d plays %d%s%s", nvid, nsfx, file.empty() ? "" : " ", file.c_str());
    }
    g_play_sfx(object, edx, nsfx);
}

void install_sound_log() {
    char value[8] = "";
    if (!GetEnvironmentVariableA("LOCOFIX_SOUND_LOG", value, sizeof value) || value[0] != '1') return;
    static const uint8_t expected[] = {0xd9, 0x41, 0x34, 0xd8, 0x61, 0x38};   // fld [ecx+34h]; fsub [ecx+38h]
    g_play_sfx = reinterpret_cast<PlaySfx_t>(
        patch::hook(0x44a7e0, expected, sizeof expected, reinterpret_cast<void*>(&Object_PlaySfx_logged), "Object_PlaySfx (sound log)"));
    if (g_play_sfx) patch::log("sound: the sound log is on (LOCOFIX_SOUND_LOG)");
}

// After options.cpp: takes its CreateFileA and DialogBoxParamA entries (and language.cpp's
// GetPrivateProfileStringA) and calls them in turn; restart.cpp, update_check.cpp and report.cpp take
// the launcher after it, so their rows and buttons come under this row.
void install_mods() {
    g_folder = patch::game_folder();
    g_enabled = read_enabled();
    // the zips of mods and maps lying in mods\ and maps\ first, so their mods are merged in this start (mods_zips.h)
    g_zips = mods_zips::take(g_folder, [](const mods_zips::Thing& t, std::string& line) {
        std::vector<PackageFile> files;
        for (const zipfile::Entry& e : t.data) files.push_back({e.name, e.data});
        switch (exchange_take_map(files, line)) {
        case ZipMap::Taken: return mods_zips::Outcome::Taken;
        case ZipMap::Same: return mods_zips::Outcome::Same;
        default: return mods_zips::Outcome::Waits;
        }
    });
    for (const std::string& line : g_zips.lines) patch::log("mods: zip %s", line.c_str());
    merge();
    for (const Mod& m : g_mods) {
        patch::log("mods: %s: %s", m.folder.c_str(), m.line.c_str());
        for (const std::string& note : m.notes) patch::log("mods: %s", note.c_str());
    }
    for (const std::string& note : g_source_notes) patch::log("mods: %s", note.c_str());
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
    install_sound_log();
}

// frame_limit.cpp's Level_Load wrapper, after a level loaded (its script bound F<nvid>_<ANI>): each type of events.tsv
// takes the handlers of its game type that it has none of its own for. Vid.animScript (+0x3b8, 17 of them) and
// destroyScript (+0x3fc) hold the script's function, -1 for none.
void mods_level_loaded(void* world) {
    if (!world || !in_use() || g_events.empty()) return;
    uint8_t** vids = reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(world) + 0x294);
    for (const auto& [nvid, from] : g_events) {
        uint8_t* to = vids[nvid];
        const uint8_t* game = vids[from];
        if (!to || !game) continue;
        int* mine = reinterpret_cast<int*>(to + 0x3b8);
        const int* theirs = reinterpret_cast<const int*>(game + 0x3b8);
        for (int i = 0; i < 17; ++i)
            if (mine[i] == -1) mine[i] = theirs[i];
        int* destroy = reinterpret_cast<int*>(to + 0x3fc);
        if (*destroy == -1) *destroy = *reinterpret_cast<const int*>(game + 0x3fc);
    }
}

std::string mods_id(int nvid) {
    const auto n = g_names.find(nvid);
    return in_use() && n != g_names.end() ? n->second.id : std::string();
}

int mods_number(const std::string& id) { return number_now(id); }

int mods_events_of(int nvid) {
    const auto e = g_events.find(nvid);
    return in_use() && e != g_events.end() ? e->second : -1;
}

namespace {

// A mod's name as the editor shows it: mod.ini's name= (UTF-8) in the language pack's code page, and its folder's name
// after it when another of `all` (folder, name=) has the same name - two mods called "Test" are told apart.
std::string shown_mod_name(const std::string& id, const std::string& name, const std::vector<std::pair<std::string, std::string>>& all) {
    bool twin = false;
    for (const auto& [other, other_name] : all)
        twin = twin || (_stricmp(other.c_str(), id.c_str()) != 0 && mods_merge::lower(other_name) == mods_merge::lower(name));
    const std::string shown = narrow(wide(name.empty() ? id : name, CP_UTF8), language_codepage());
    return twin ? shown + " (" + id + ")" : shown;
}

std::string ini_name(const std::string& path) {   // mod.ini's or mod.json's name
    std::string ignored;
    const auto ini = mods_merge::read_manifest(path, ignored).keys;
    const auto name = ini.find("name");
    return name != ini.end() ? name->second : std::string();
}

}  // namespace

MapModsUse mods_map_use(const std::string& map) {
    MapModsUse out;
    const size_t slash = map.find_last_of("\\/"), dot = map.find_last_of('.');
    if (slash == std::string::npos || dot == std::string::npos || dot < slash) return out;
    std::vector<std::string> notes;   // the files as they are now: a mod copied into a folder after the start counts
    const std::vector<mods_merge::ModSource> sources = mods_merge::mod_sources(g_folder + "mods", g_folder + "maps", notes);
    const mods_merge::MapMods m = mods_merge::map_mods(g_folder + map.substr(0, slash), map.substr(slash + 1, dot - slash - 1), sources);
    std::vector<std::pair<std::string, std::string>> all;
    for (const mods_merge::ModSource& s : sources) all.emplace_back(s.id, ini_name(s.path));
    for (const mods_merge::MapMod& u : m.used) {
        std::string name = u.id;
        for (const auto& [id, n] : all)
            if (_stricmp(id.c_str(), u.id.c_str()) == 0 && !n.empty()) name = n;
        out.used.push_back({u.id, shown_mod_name(u.id, name, all), u.found ? u.source.rel : std::string(), u.why});
    }
    out.left = m.left;
    return out;
}

std::string mods_title_of(int nvid) {
    const auto n = in_use() ? g_names.find(nvid) : g_names.end();
    if (n == g_names.end()) return {};
    std::vector<std::pair<std::string, std::string>> all;
    std::string name;
    for (const Mod& m : g_mods) {
        all.emplace_back(m.folder, m.name);
        if (m.folder == n->second.folder && m.applied) name = m.name;
    }
    return shown_mod_name(n->second.folder, name, all);
}

std::vector<ModFolder> mods_in_use() {
    std::vector<ModFolder> out;
    if (!in_use()) return out;
    std::vector<std::pair<std::string, std::string>> all;
    for (const Mod& m : g_mods) all.emplace_back(m.folder, m.name);
    for (const std::string& folder : g_order)
        for (const Mod& m : g_mods)
            if (m.folder == folder && m.applied) out.push_back({m.folder, m.rel, shown_mod_name(m.folder, m.name, all)});
    return out;
}

std::vector<std::string> mods_type_names(const std::string& id) {
    std::vector<std::string> out;
    for (const Mod& m : g_mods)
        if (m.applied && m.folder == id)
            for (const auto& [name, nvid] : m.objects) out.push_back(name);
    return out;
}

void mods_report_add(const std::string& line) {
    FILE* f = std::fopen((patch::log_folder() + "mods.txt").c_str(), "ab");
    if (!f) return;
    std::fprintf(f, "%s\r\n", line.c_str());
    std::fclose(f);
}

bool mods_found_again_differ() {
    if (!g_problem.empty()) return false;
    std::vector<std::string> notes;
    std::set<std::string> now, next;
    for (const Mod& m : g_mods) now.insert(lower_path(m.rel));
    for (const mods_merge::ModSource& s : mods_merge::mod_sources(g_maps_only ? std::string() : g_folder + "mods", g_folder + "maps", notes))
        next.insert(lower_path(s.rel));
    if (g_maps_only)   // the mods folder's, listed as off
        for (const mods_merge::ModSource& s : mods_merge::mod_sources(g_folder + "mods", std::string(), notes)) next.insert(lower_path(s.rel));
    return now != next;
}

bool mods_map_waits(const std::string& folder) {
    if (!g_problem.empty() || folder.empty()) return false;
    std::set<std::string> now;
    for (const Mod& m : g_mods) now.insert(lower_path(m.rel));
    const std::string prefix = lower_path("maps\\" + folder + "\\mods\\");
    std::vector<std::string> notes;
    // the copies the next start would take (one of each id, as the start picks them): a map's copy left for the one of
    // mods\ or of another map is no mod of this map's to wait for
    for (const mods_merge::ModSource& s : mods_merge::mod_sources(g_maps_only ? std::string() : g_folder + "mods", g_folder + "maps", notes)) {
        const std::string rel = lower_path(s.rel);
        if (rel.compare(0, prefix.size(), prefix) == 0 && !now.count(rel)) return true;
    }
    return false;
}
