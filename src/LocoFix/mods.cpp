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
#include "damage_vs.h"
#include "car_guns.h"
#include "car_roles.h"
#include "mod_looks.h"
#include "patch.h"

#include "custom_maps.h"
#include "editor_exchange.h"
#include "editor_text.h"
#include "mod_icons.h"
#include "mods.h"
#include "mod_lists.h"
#include "mods_key.h"
#include "mods_limits.h"
#include "mods_merge.h"
#include "mods_zips.h"
#include "mp_files.h"
#include "mods_window.h"
#include "start_time.h"
#include "vid_shadow.h"
#include "wait_cursor.h"

#include <atomic>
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

struct DetScriptCache { const void* symbols; int count; int index; };   // the same in determinism.cpp
int* det_script_int_at(const char* name, DetScriptCache& cache);   // determinism.cpp
bool mp_on();                                            // mp.cpp
const char* ui_unit_name(int nvid);                      // editor_text.cpp: strings.ini's [Units] name, nullptr if none
const char* object_name(int nvid);                       // editor_panel.cpp: the palette's name, as the editor shows it
bool zoom_view_script_cursor(float& x, float& y);       // zoom_view.cpp: in a zoom view the cursor in the window's pixels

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
    int same_names = 0;   // mods applied before it with things of the same names (a warning each, mods_merge apply_mod)
    int offered = 0, icons = 0, no_icon_place = 0;   // its types the palette offers, those with an icon, those that found the places taken (599)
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
std::map<int, uint32_t> g_sprite_types;   // the palette's types' spriteType (the build mode's kinds: mods_build_kind)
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
std::vector<std::string> g_palette_extra_why;   // why each has a cell of its own (mods_limits::palette_reason)
std::vector<mod_icons::IconPlan> g_icons_over;  // the types that found the icon places all taken (599)
int g_icon_places = 0;                          // the places there were for the mods' icons (74 with the game's atlas)
mods_limits::NumbersUse g_numbers_use;          // numbers.tsv against the pool (599)
bool g_numbering_plain = true;                  // the mods in use numbered as a fresh merge numbers them (606)
std::string g_merged_plain;                     // the merged objects.res without the icons: when an atlas cannot be written
std::vector<std::string> g_order;               // the mods applied, in the order they were
std::set<int> g_in_step;                        // the types a mod gave syncWithParent (not 0): linked_phase.cpp
std::map<int, int> g_prices;                    // the types a mod gave a price of 0 or more: factory_price.cpp
std::map<int, int> g_car_roles;                 // the types a mod gave carRole -> the game's car they work as (45, 85): car_roles.cpp
std::map<int, int> g_bases;                     // each new type -> the game's type it counts as (countsAs, 0 none): car_roles.cpp (578)
std::map<int, std::vector<std::pair<int, int>>> g_damage;   // a type's damageVs: target, per mille (damage_vs.cpp, 587)
std::set<int> g_base_cars;                      // the new types that are cars (B_Engine): mod_lists.h (578)
std::map<int, int> g_max_hp;                    // each type's merged maxHp: the difficulty's list (mod_lists.h hp_left_out, game_hp_lines; 608)
std::string g_bases_lgc;                        // mods\.merged\bases.lgc when a mod in use has new types: maps\script\mod_bases.lgc's place
std::map<int, CarGun> g_car_guns;                // the types a mod gave more guns, a place on a car or ramHoldFire: car_guns.cpp
std::map<int, ModLook> g_mod_looks;              // the types a mod gave nightLight or damagedPicture: mod_looks.cpp
std::map<int, std::string> g_kind_colours;       // the types a mod gave a colour the merge kept (591): editor_vid_colour.cpp
std::map<int, std::string> g_kind_colours_used;  // ... as written to kind_colours.tsv when the game opened objects.res
size_t g_apart_bytes = 0;                        // the pictures loaded apart for those colours (mods.txt's limit line)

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
        g_sprite_types[nvid] = ob && ob->fixed.size() >= 4 ? mods_merge::u32(ob->fixed, 0x00) : 0;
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
// wears its colours) for a type of a class the game colours or linked on one (a car's gun, nextGun's too), none for any other; a
// number - that VID's; "own" - none,
// and a game's picture is then loaded apart from the game's types (its name spelled otherwise), so no script's
// colour of theirs reaches it - the golden gear on a car of any army stays golden.
constexpr int COLOUR_SOURCE = 5;
std::map<int, std::vector<int>> g_followers;   // a VID of the game -> the mods' types that wear its colours

bool coloured_class(int c) { return c == 2 || c == 4 || c == 5 || c == 21 || c == 26; }   // UNIT AVIA CANNON ENGINE BALLOON

bool read_game_file(const std::string& rel, std::string& out);

// Whether a file the mods' making writes lies in mods\.merged\ once Windows has read its path (GetFullPathName: its
// .. parts taken) - checked before a folder or the file is made. The merge refuses a mod's file cell that could leave
// its folder (mods_merge.h file_path_problem, 621); this holds for every writer whatever names it is given.
bool in_merged(const std::string& path) {
    char full[MAX_PATH * 2], merged[MAX_PATH * 2];
    const DWORD n = GetFullPathNameA(path.c_str(), sizeof full, full, nullptr);
    const DWORD m = GetFullPathNameA((g_folder + "mods\\.merged\\").c_str(), sizeof merged, merged, nullptr);
    const bool in = n > 0 && n < sizeof full && m > 0 && m < sizeof merged && n > m && _strnicmp(full, merged, m) == 0;
    if (!in) patch::log("mods: %s is not written - its path leads outside mods\\.merged\\", path.c_str());
    return in;
}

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
    // and the more guns a car has (nextGun, car_guns.cpp)
    std::map<int, const mods_merge::Object*> types;
    for (const mods_merge::Object& ob : res.objects) types[ob.nvid] = &ob;
    for (const auto& [n, ob] : types) {
        int again = 0, whole = 0;
        if (mods_merge::u32(ob->fixed, 4) == 21)   // B_Engine
            for (const int g : mods_merge::gun_chain(types, n, again, whole)) parts.insert(g);
    }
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
                const auto colour = ob->own.find("colour");   // a coloured type: loaded apart by the merge (mods_merge.h colour_lines)
                if (!own_picture && !ob->image.empty() && (colour == ob->own.end() || colour->second.empty())) {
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
                const int price = mods_merge::own_price(*car);
                g_build_notes.push_back(folder + ":" + id + " has no build time of its own - a factory builds it in " +
                                        std::to_string(DEFAULT_BUILD_TIME / 1000) + " s, for " +
                                        std::to_string(price >= 0 ? price : DEFAULT_BUILD_TIME / 1000) +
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
    g_palette_extra_why.clear();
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
    // only what the palette offers (and so the factories, mods_cars) takes a frame; its parts show their owner's (579)
    const auto offered = [](int nvid) {
        for (const ModPaletteObject& o : g_palette)
            if (o.nvid == nvid) return true;
        return false;
    };
    std::vector<mod_icons::IconPlan> shared;
    g_icons_over.clear();
    g_icon_places = mod_icons::MOST_FRAMES - frames;
    g_icons = mod_icons::plan_icons(res, game_weapons, added, frames, g_icon_places, exists, readable, offered, &shared, &g_icons_over);
    for (const mod_icons::IconPlan& s : shared)
        patch::log("mods: %s:%s shows the icon of %s (frame %d)", s.folder.c_str(), s.id.c_str(), s.own.c_str(), s.frame);
    // what each mod's offered types got (599): logs\mods.txt says it under the mod, the launcher's window on its row
    for (Mod& m : g_mods) {
        if (!m.applied) continue;
        m.offered = m.icons = m.no_icon_place = 0;
        for (const auto& [id, nvid] : m.objects) {
            (void)id;
            if (!offered(nvid)) continue;
            ++m.offered;
            for (const mod_icons::IconPlan& p : g_icons) m.icons += p.nvid == nvid ? 1 : 0;
            for (const mod_icons::IconPlan& p : g_icons_over) m.no_icon_place += p.nvid == nvid ? 1 : 0;
        }
    }
    if (!g_icons_over.empty()) {
        std::vector<std::string> names;
        for (const mod_icons::IconPlan& p : g_icons_over) names.push_back(p.folder + ":" + p.id);
        patch::log("mods: %s", mods_limits::icon_places_line(static_cast<int>(g_icons.size()), g_icon_places, names).c_str());
    }
    for (mod_icons::IconPlan& p : g_icons)
        if (!p.own.empty()) p.own = real(p.own);
    // every type the editor's palette offers gets a cell of its own there: one without an icon above - a type linked
    // on another (a tree's flowers, a car's gun not left out with "-"), one past the limit - one of the palette's
    // atlases alone. Without it the palette drew such a type's own picture at its full size over the cell and its
    // neighbours (editor_panel.cpp palette_draw_icon).
    mod_icons::ColourCache::Scope colour_cache;   // 642: a picture and colour's value found once
    for (const auto& [folder, id, nvid] : added) {
        bool in_palette = false, planned = false;
        for (const ModPaletteObject& o : g_palette) in_palette = in_palette || o.nvid == nvid;
        for (const mod_icons::IconPlan& p : g_icons) planned = planned || p.nvid == nvid;
        if (!in_palette || planned) continue;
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
        // why it has a cell of its own (599): it found the icon places taken, or it is linked on another of the mods' types
        bool no_place = false;
        for (const mod_icons::IconPlan& o : g_icons_over) no_place = no_place || o.nvid == nvid;
        std::string linked_on;
        for (const auto& [f, i, n] : added) {
            const mods_merge::Object* host = mod_icons::object_of(res, n);
            if (linked_on.empty() && host && mod_icons::fixed_int(*host, 0x4c) == nvid) linked_on = f + ":" + i;
        }
        g_palette_extra_why.push_back(mods_limits::palette_reason(linked_on, no_place));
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

// The key of the made pictures (mods_key.h): LOCOFIX_TEST_MODS_KEY in test mode - "0" makes them at every start,
// "check" makes them again in memory after a start that kept them and compares, "die" ends the game after the first
// atlas written, "touch" / "older" change a mod's picture half way through (no key may be kept); g_dry while the
// check makes them (nothing written, nothing told).
std::string g_key_switch;
bool g_dry = false, g_dry_failed = false;

// The icons' lines of LocoFix.log, after they are made or kept.
void tell_icons() {
    for (size_t i = 0; i < g_icons.size(); ++i)
        patch::log("mods: icon %d for %s:%s (%s)", g_icons[i].frame, g_icons[i].folder.c_str(), g_icons[i].id.c_str(), g_icon_notes[i].c_str());
    for (size_t i = 0; i < g_palette_extra.size(); ++i)
        patch::log("mods: palette icon %d for %s:%s (%s; %s)", g_palette_first + static_cast<int>(g_icons.size() + i), g_palette_extra[i].folder.c_str(),
                   g_palette_extra[i].id.c_str(), i < g_palette_extra_why.size() ? g_palette_extra_why[i].c_str() : "", g_palette_extra_notes[i].c_str());
}

// The merged atlases in mods\.merged\ (each written only when its bytes change), as the game opens objects.res -
// outside the loader's lock, for the mods' own icon pictures (WIC). False when one cannot be made or written.
bool write_icons() {
    if (g_icons.empty() && g_palette_extra.empty()) return true;
    mod_icons::ColourCache::Scope colour_cache;   // a picture and colour's value found once for every atlas (642)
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
        // a map's mod's icon (maps\\<name>\\mods\\...) placed by hand: WIC opens it past LocoFix's import table
        const std::string path = maps_place_path(g_folder + rel);
        std::string bytes;   // read here, so the key sees the read (mods_key.h)
        if (!mods_merge::read_file(path, bytes)) bytes.clear();
        return mod_icons::load_picture(wic, wide(path, CP_ACP), p, why, &bytes);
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
        start_time::Scope timed(palette ? start_time::PALETTES : start_time::ICONS);
        std::string data;
        int frames = 0, size = 0;
        if (!read_game_file(a.image, data) || !mod_icons::atlas_info(data, frames, size)) {
            ok = false;
            break;
        }
        std::vector<mod_icons::Picture> icons;
        for (size_t i = 0; i < g_icons.size(); ++i) {
            wait_cursor_alive();   // the window answers Windows through the making (wait_cursor.h)
            std::string note;
            icons.push_back(mod_icons::icon_of(g_res, g_icons[i], size, read_game_file, load, note, palette, car(g_icons[i].nvid)));
            if (g_icon_notes[i].empty()) g_icon_notes[i] = note;
            else if (palette && k == g_atlases.size() && note != g_icon_notes[i]) g_icon_notes[i] += "; in the editor's palette " + note;
        }
        for (size_t i = 0; palette && i < g_palette_extra.size(); ++i) {   // the palette's cells of the types without an icon
            wait_cursor_alive();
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
        if (g_dry) {   // the key's check: the kept atlas is not what a fresh build makes
            patch::log("mods: key CHECK FAILED: %s differs from the one made now", a.merged.c_str());
            g_dry_failed = true;
            continue;
        }
        if (!in_merged(path)) {
            ok = false;
            break;
        }
        CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
        FILE* f = std::fopen(mods_key::temporary(path).c_str(), "wb");
        const bool written = f && std::fwrite(merged.data(), 1, merged.size(), f) == merged.size();
        if (f) std::fclose(f);
        if (!written || !MoveFileExA(mods_key::temporary(path).c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            DeleteFileA(mods_key::temporary(path).c_str());
            ok = false;
            break;
        }
        if (g_key_switch == "die") {   // the test's game stopped half way through the making (changes.md 593)
            patch::log("mods: the test switch LOCOFIX_TEST_MODS_KEY=die - the game ends after writing %s", a.merged.c_str());
            TerminateProcess(GetCurrentProcess(), 3);
        }
    }
    if (wic) wic->Release();
    if (com) CoUninitialize();
    if (g_dry) {
        if (!ok) {
            patch::log("mods: key CHECK FAILED: the atlases could not be made now");
            g_dry_failed = true;
        }
        return ok;
    }
    if (!ok) {
        patch::log("mods: the icon atlases could not be written - the mods' types keep their weapons' icons");
        g_merged = g_merged_plain;
        g_icons.clear();
        g_palette_extra.clear();
        g_palette_first = -1;
        return false;
    }
    tell_icons();
    return true;
}

// The extra guns of the mods' cars (nextGun, gunAhead ... ramHoldFire, spreadFire: car_guns.h), by type: only what a
// car's list leads to, a list that comes back to itself, or names a car, cut there.
std::map<int, CarGun> car_guns_of(const mods_merge::Res& res) {
    std::map<int, const mods_merge::Object*> types;
    for (const mods_merge::Object& ob : res.objects) types[ob.nvid] = &ob;
    const auto place = [](float px) { return std::isfinite(px) ? px : 0.0f; };   // "inf" and "nan" are numbers to the reader
    const auto turn = [](float degrees) {   // to the engine's 256 a turn, the nearest
        const float t = std::fabs(degrees) < 1e6f ? degrees * (256.0f / 360.0f) : 0.0f;
        return static_cast<int>(t < 0 ? t - 0.5f : t + 0.5f);
    };
    std::map<int, CarGun> out;
    for (const auto& [n, ob] : types) {
        if (mods_merge::own_u32(*ob, "spreadFire")) out[n].spread = true;
        if (const float h = mods_merge::own_float(*ob, "minTargetHeight"); h > 0 && std::isfinite(h)) out[n].min_height = h < 1000 ? h : 1000;
        if (mods_merge::u32(ob->fixed, 4) != 21) continue;   // B_Engine
        if (mods_merge::own_u32(*ob, "ramHoldFire")) out[n].hold = true;
        int again = 0, whole = 0, before = n;
        for (const int g : mods_merge::gun_chain(types, n, again, whole)) {
            const mods_merge::Object& gun = *types[g];
            CarGun& at = out[g];
            at.ahead = place(mods_merge::own_float(gun, "gunAhead"));
            at.right = place(mods_merge::own_float(gun, "gunRight"));
            at.up = place(mods_merge::own_float(gun, "gunUp"));
            at.facing = turn(mods_merge::own_float(gun, "gunFacing")) & 0xff;
            const int arc = turn(mods_merge::own_float(gun, "gunArc"));
            at.arc = arc <= 0 || arc > 128 ? 128 : arc;
            const int belt = static_cast<int32_t>(mods_merge::own_u32(gun, "shotsPerShell"));
            at.belt = belt < 1 ? 1 : belt > 64 ? 64 : belt;
            at.free = mods_merge::own_u32(gun, "freeShots") != 0;
            out[before].next = g;
            before = g;
        }
    }
    return out;
}

// The types drawn by the dark or by their damage, and their bars (nightLight, damagedPicture, bars: mod_looks.h).
std::map<int, ModLook> mod_looks_of(const mods_merge::Res& res) {
    std::map<int, ModLook> out;
    for (const mods_merge::Object& ob : res.objects) {
        ModLook l;
        const uint32_t night = mods_merge::own_u32(ob, "nightLight");   // another value: an ordinary light (mods.txt says so)
        l.night = night == NIGHT_ONLY || night == DAY_TOO ? static_cast<int>(night) : 0;
        const int32_t damaged = static_cast<int32_t>(mods_merge::own_u32(ob, "damagedPicture"));
        l.damaged = damaged > 0 ? damaged : 0;   // a VID's number or none: the drawing indexes the world's VIDs by it (619)
        l.bars = static_cast<int>(mods_merge::own_u32(ob, "bars"));   // the merge took 0, 1, 2 or 4 alone (unit_info.cpp)
        if (l.night || l.damaged || l.bars) out[ob.nvid] = l;
    }
    return out;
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
    std::vector<int> game_objects;   // the game's own types (606: a fresh merge leaves their numbers out)
    for (const mods_merge::Object& ob : res.objects) game_objects.push_back(ob.nvid);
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
        m.same_names = r.same_names;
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
    // the object numbers (599): numbers.tsv never gives a number back, so the names of mods not in use hold theirs
    {
        std::set<std::string> in_use;
        for (const mods_merge::ModResult& r : results)
            if (r.applied) in_use.insert(r.folder);
        g_numbers_use = mods_limits::numbers_use(g_numbers, in_use, mods_merge::POOL_LAST - mods_merge::POOL_FIRST + 1);
        if (!g_mods.empty()) patch::log("mods: %s", mods_limits::numbers_line(g_numbers_use).c_str());
    }
    // 606: whether the mods in use are numbered as a fresh copy numbers them (the match page's words, mp_files.cpp)
    {
        std::string first_off;
        g_numbering_plain = mods_merge::plain_numbering(results, g_order, game_objects, &first_off);
        if (any) patch::log("mods: the numbering of the mods in use is %s", g_numbering_plain ? "the plain one (as a fresh copy gives it)"
                                                                                   : ("not the plain one - " + first_off).c_str());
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
        const double planning = start_time::now_ms();
        plan_icons(res, game_weapons, results);
        const double planned = start_time::now_ms() - planning;   // the icons' part, out of the merge's
        start_time::add(start_time::ICONS, planned);
        start_time::add(start_time::MERGE, -planned);
        g_merged = mods_merge::write_res(res);
        g_res = res;
        // the parts that take their parent's phase (linked_phase.cpp): the value the merge keeps beside the record
        for (const mods_merge::Object& ob : res.objects) {
            const auto v = ob.own.find("syncWithParent");
            if (v != ob.own.end() && v->second.size() == 4 && mods_merge::u32(v->second, 0)) g_in_step.insert(ob.nvid);
            if (const int as = mods_merge::car_role_of(ob)) g_car_roles[ob.nvid] = as;
            if (ob.nvid >= mods_merge::POOL_FIRST) g_bases[ob.nvid] = mods_merge::counts_as_of(ob);
            const auto damage = ob.own.find("damageVs");
            if (damage != ob.own.end() && damage->second.size() >= 8)
                for (size_t i = 0; i + 8 <= damage->second.size(); i += 8)
                    g_damage[ob.nvid].emplace_back(static_cast<int32_t>(mods_merge::u32(damage->second, i)),
                                                   static_cast<int32_t>(mods_merge::u32(damage->second, i + 4)));
            if (ob.nvid >= mods_merge::POOL_FIRST && mods_merge::u32(ob.fixed, 4) == 21) g_base_cars.insert(ob.nvid);
            if (ob.fixed.size() >= 32)
                g_max_hp[ob.nvid] = static_cast<int32_t>(mods_merge::u32(ob.fixed, 28));
        }
        for (const mods_merge::Object& ob : res.objects)
            if (const int price = mods_merge::own_price(ob); price >= 0) g_prices[ob.nvid] = price;
        if (!g_prices.empty()) patch::log("mods: %zu type(s) have a price of their own in a factory", g_prices.size());
        g_car_guns = car_guns_of(res);
        g_mod_looks = mod_looks_of(res);
        // the colours the merge kept, assigned whole (a second merge in one process - merge_maps_only - starts afresh), and
        // the merge's own sum of the pictures loaded apart for them: the warning's "KB taken" and the limit line
        // are one number
        std::map<int, std::string> colours;
        for (const mods_merge::Object& ob : res.objects) {
            const auto colour = ob.own.find("colour");
            if (colour != ob.own.end() && colour->second.size() == 4) colours[ob.nvid] = colour->second;
        }
        g_kind_colours = colours;
        g_apart_bytes = res.apart;
        if (!g_kind_colours.empty())
            patch::log("mods: %zu type(s) have a colour of their own (colour); %s", g_kind_colours.size(),
                       mods_limits::coloured_pictures_line(g_apart_bytes, mods_merge::APART_MOST, mods_merge::COLOURS_MOST).c_str());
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
    g_sprite_types.clear();
    g_events.clear();
    g_event_notes.clear();
    g_icons.clear();
    g_palette_extra.clear();
    g_palette_extra_notes.clear();
    g_palette_extra_why.clear();
    g_icons_over.clear();
    g_atlases.clear();
    g_palette_atlases.clear();
    g_palette_first = -1;
    g_icon_notes.clear();
    g_build_notes.clear();
    g_order.clear();
    g_in_step.clear();
    g_prices.clear();
    g_car_roles.clear();
    g_bases.clear();
    g_damage.clear();
    g_base_cars.clear();
    g_max_hp.clear();
    g_car_guns.clear();
    g_mod_looks.clear();
    g_kind_colours.clear();
    g_apart_bytes = 0;
    g_res = mods_merge::Res();
    merge(true);
    patch::log("mods: the launcher's box Mods is not ticked - %s",
               g_merged.empty() ? "no map brings a mod" : "only the mods the maps bring along are used");
}

// mods\.merged\prices.tsv: the prices the mods give, which objects.res has no place for. The game does not read it
// (g_prices does); a match compares it with the other files there (mp_files.cpp mp_mods_group), so two games whose mods
// differ in a price alone do not start together. No file when no mod gives one; written only when it changes.
bool write_prices() {
    const std::string path = g_folder + "mods\\.merged\\prices.tsv";
    std::string text, old;
    for (const auto& [nvid, price] : g_prices) text += std::to_string(nvid) + "\t" + std::to_string(price) + "\n";
    if (text.empty()) return DeleteFileA(path.c_str()) || !mods_merge::is_file(path);
    text = "nvid\tprice\n" + text;
    if (mods_merge::read_file(path, old) && old == text) return true;
    FILE* f = std::fopen(path.c_str(), "wb");
    const bool written = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return (f && std::fclose(f) == 0) && written;
}

// mods\.merged\objects.res with the merged bytes (written only when they differ) and the prices beside it; false when it
// fails.
bool write_merged() {
    static int done = 0;   // 1 written or the same, -1 failed
    if (done) return done > 0;
    const std::string path = g_folder + MERGED;
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);
    const std::string dir = g_folder + "mods\\.merged";
    CreateDirectoryA(dir.c_str(), nullptr);
    SetFileAttributesA(dir.c_str(), FILE_ATTRIBUTE_HIDDEN);
    if (!write_prices()) {
        patch::log("mods: mods\\.merged\\prices.tsv could not be written - the game's own objects.res is used");
        done = -1;
        return false;
    }
    std::string old;
    if (mods_merge::read_file(path, old) && old == g_merged) {
        done = 1;
        return true;
    }
    const std::string temp = mods_key::temporary(path);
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

// A file of mods\.merged for what objects.res cannot say of the mods' types - for a network match, which compares the
// files of that folder. No file without any. False when it could not be written.
bool write_beside(const char* file, const char* head, const std::string& lines) {
    const std::string path = g_folder + "mods\\.merged\\" + file;
    if (lines.empty()) {
        DeleteFileA(path.c_str());
        return true;
    }
    const std::string text = head + lines;
    std::string old;
    if (mods_merge::read_file(path, old) && old == text) return true;
    FILE* f = nullptr;
    fopen_s(&f, path.c_str(), "wb");
    const bool written = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) std::fclose(f);
    return written;
}

// kind_colours.tsv: the types with a colour of their own (591) - the levels, or the ready colour by its name. The colour
// is drawing only, but a match compares this file with the others there, as it compares the spelling of the pictures
// loaded apart in objects.res.
bool write_kind_colours(const std::map<int, std::string>& colours) {
    std::string lines;
    for (const auto& [nvid, raw] : colours) lines += std::to_string(nvid) + "\t" + mods_merge::colour_text(raw) + "\n";
    return write_beside("kind_colours.tsv", "nvid\tcolour\n", lines);
}

// roles.tsv: the types with a role (carRole).
bool write_car_roles(const std::map<int, int>& roles) {
    std::string lines;
    for (const auto& [nvid, as] : roles) lines += std::to_string(nvid) + "\t" + std::to_string(as) + "\n";
    return write_beside("roles.tsv", "nvid\tworksAs\n", lines);
}

// bases.tsv: each new type and the game's type it counts as (countsAs; 0 none) - 578.
bool write_bases(const std::map<int, int>& bases) {
    std::string lines;
    for (const auto& [nvid, as] : bases) lines += std::to_string(nvid) + "\t" + std::to_string(as) + "\n";
    return write_beside("bases.tsv", "nvid\tcountsAs\n", lines);
}

// The difficulty's percents of maps\script\constants.lgc (mod_lists.h difficulty_percents, 608); false when the file
// or one of them cannot be read.
bool difficulty_percents(int& most, int& hard) {
    std::string text;
    return mods_merge::read_file(g_folder + "maps\\script\\constants.lgc", text) && mod_lists::difficulty_percents(text, most, hard);
}

// The new types the game's lists have no room for (armies.lgc ModLists stops at their end; mod_lists.h): what
// GetVid(nvid, VID_BASE) gives each - its role, else its countsAs but not a copy of 45 / 85.
std::vector<std::string> bases_left_out() {
    std::map<int, int> base;
    for (const auto& [nvid, as] : g_bases) {
        const auto role = g_car_roles.find(nvid);
        base[nvid] = role != g_car_roles.end() ? role->second : as == VID_AMMO_CAR || as == VID_REPAIR_CAR ? 0 : as;
    }
    // the difficulty's percents the level compiles with (maps\script\constants.lgc's DIFF_*): ModLists takes the same
    // largest ones (608)
    int most = 0, hard = 0;
    const bool read = difficulty_percents(most, hard);
    const std::set<int> no_diff = read ? mod_lists::hp_left_out(base, g_max_hp, most, hard) : std::set<int>();
    std::vector<std::string> lines = mod_lists::left_out(base, g_base_cars, no_diff);
    for (std::string& s : mod_lists::hp_lines(no_diff, g_max_hp, most, hard)) lines.push_back(std::move(s));
    if (read) {
        std::map<int, int> game;   // the game's own types, as the mods left them
        for (const auto& [nvid, m] : g_max_hp)
            if (nvid < mods_merge::POOL_FIRST) game[nvid] = m;
        for (std::string& s : mod_lists::game_hp_lines(game, most, hard)) lines.push_back(std::move(s));
    }
    if (!read)
        lines.push_back("maps\\script\\constants.lgc's DIFF_EASY_ARMY0 ... DIFF_HARD_ARMY1 could not be read: which new "
                        "types keep their own hit points at every difficulty is not said here (error.log's MODS: lines say it)");
    return lines;
}

}  // namespace

// options.cpp's CreateFileA: mods\.merged\bases.lgc in place of maps\script\mod_bases.lgc when a mod in use has new
// types (MOD_BASES: the game's lists take them, 578), else "" - the shipped file, a comment, and the bytecode as before.
std::string mod_bases_file(const char* path) {
    if (!path || g_bases_lgc.empty()) return {};
    static const char file[] = "maps\\script\\mod_bases.lgc";
    const size_t n = std::strlen(path), k = sizeof file - 1;
    if (n < k || _stricmp(path + n - k, file) != 0 || (n > k && path[n - k - 1] != '\\' && path[n - k - 1] != '/')) return {};
    return g_bases_lgc;
}

namespace {

// damage.tsv: each type's damageVs (587) - its targets (a type's number, class:<class>) and multipliers.
bool write_damage(const std::map<int, std::vector<std::pair<int, int>>>& damage) {
    std::string lines;
    for (const auto& [nvid, list] : damage) {
        std::string raw(list.size() * 8, '\0');
        for (size_t i = 0; i < list.size(); ++i) {
            mods_merge::put32(raw, i * 8, static_cast<uint32_t>(list[i].first));
            mods_merge::put32(raw, i * 8 + 4, static_cast<uint32_t>(list[i].second));
        }
        lines += std::to_string(nvid) + "\t" + mods_merge::damage_vs_text(raw) + "\n";
    }
    return write_beside("damage.tsv", "nvid\tdamageVs\n", lines);
}

// guns.tsv: the extra guns and where they sit (nextGun ... ramHoldFire, spreadFire).
bool write_car_guns(const std::map<int, CarGun>& guns) {
    std::string lines;
    char line[200];
    for (const auto& [nvid, g] : guns) {
        std::snprintf(line, sizeof line, "%d\t%d\t%.3f\t%.3f\t%.3f\t%d\t%d\t%d\t%d\t%d\t%d\t%.3f\n", nvid, g.next, g.ahead, g.right, g.up, g.facing,
                      g.arc, g.belt, g.hold ? 1 : 0, g.free ? 1 : 0, g.spread ? 1 : 0, g.min_height);
        lines += line;
    }
    return write_beside("guns.tsv", "nvid\tnext\tahead\tright\tup\tfacing\tarc\tbelt\thold\tfree\tspread\theight\n", lines);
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

bool g_shadows_failed = false;                         // a copy could not be written: no key kept

std::string lower_path(std::string p);   // maps, below

void tell_shadows() {
    for (const std::string& note : g_shadow_notes) patch::log("mods: %s", note.c_str());
}

void make_shadows() {
    g_shadow_copies.clear();
    g_shadow_notes.clear();
    g_shadows_failed = false;
    std::set<std::string> seen;
    for (const Mod& m : g_mods) {
        if (!m.applied) continue;
        const std::string from = lower_path(m.rel + "\\");
        for (const mods_merge::Object& ob : g_res.objects) {
            const std::string image = lower_path(ob.image);
            if (image.compare(0, from.size(), from) != 0 || !seen.insert(image).second) continue;
            wait_cursor_alive();   // the window answers Windows through the making (wait_cursor.h)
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
            if (!in_merged(path)) {
                g_shadow_notes.push_back(who + " has no shadow points - " + copy + " leads outside mods\\.merged\\, so none are made");
                continue;
            }
            std::string old;
            if (g_dry && (!mods_merge::read_file(path, old) || old != made)) {   // the key's check
                patch::log("mods: key CHECK FAILED: %s differs from the one made now", copy.c_str());
                g_dry_failed = true;
            } else if (!g_dry && (!mods_merge::read_file(path, old) || old != made)) {
                for (size_t slash = path.find('\\', g_folder.size()); slash != std::string::npos; slash = path.find('\\', slash + 1))
                    CreateDirectoryA(path.substr(0, slash).c_str(), nullptr);
                FILE* f = std::fopen(mods_key::temporary(path).c_str(), "wb");
                const bool written = f && std::fwrite(made.data(), 1, made.size(), f) == made.size();
                if (f) std::fclose(f);
                if (!written || !MoveFileExA(mods_key::temporary(path).c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                    DeleteFileA(mods_key::temporary(path).c_str());
                    g_shadow_notes.push_back(who + " has no shadow points - they were made but " + copy + " could not be written");
                    g_shadows_failed = true;
                    continue;
                }
            }
            g_shadow_copies[image] = copy;
            g_shadow_notes.push_back(who + " has no shadow points - made from its pixels' heights for " + std::to_string(frames) +
                                     " frames (" + copy + ")");
        }
    }
    if (!g_dry) tell_shadows();
}

// ---- the key of the made pictures (mods_key.h, changes.md 593) ----
//
// The shadows' copies and the icon and palette atlases are made from the merge's result (below: hashed) and from
// files (noted by mods_key while they are made). When the key says nothing of either changed - nor LocoFix.dll, the
// language, the Mods box - and the outputs are as they were left, they are not made again: what the making leaves
// in memory besides its files (each icon's note, the shadows' notes and copies) comes back from the key's lines, and
// LocoFix.log and mods.txt say the same as when they were made.

// What the making takes from the merge, hashed: the merged types (also what objects.res does not hold), the icons'
// plan and the palette's rows, the mods applied and their names. A change in any is a change of the made pictures'
// input as much as a file's.
std::string made_of_hash() {
    uint64_t h = mods_key::hash(g_merged);
    const auto add = [&h](const std::string& s) { h = mods_key::hash(s + '\x1f', h); };
    const auto number = [&add](long long v) { add(std::to_string(v)); };
    for (const mods_merge::Object& o : g_res.objects) {
        number(o.nvid);
        add(o.name);
        add(o.image);
        add(o.fixed);
        for (const auto& [k, v] : o.own) add(k + "=" + v);
    }
    add(g_res.constants);
    for (const std::string& w : g_res.weapons) add(w);
    for (const mods_merge::Sound& s : g_res.sounds) {
        number(s.param);
        for (const std::string& f : s.files) add(f);
    }
    for (const auto* plans : {&g_icons, &g_palette_extra})
        for (const mod_icons::IconPlan& p : *plans) {
            number(p.nvid);
            add(p.folder);
            add(p.id);
            number(p.frame);
            add(p.own);
        }
    for (const auto* atlases : {&g_atlases, &g_palette_atlases})
        for (const Atlas& a : *atlases) add(a.image + ">" + a.merged);
    number(g_palette_first);
    for (const ModPaletteObject& p : g_palette) {
        number(p.nvid);
        add(p.group);
        number(p.army);
        add(p.english);
    }
    for (const Mod& m : g_mods) add(m.folder + "|" + m.rel + "|" + m.map + (m.applied ? "|on" : "|off"));
    for (const auto& [nvid, n] : g_names) add(std::to_string(nvid) + "=" + n.id);
    return mods_key::hex(h);
}

mods_key::Pairs key_values() {
    return {{"LocoFix.dll", mods_key::dll_hash()},
            {"language", language_code()},
            {"the Mods box", g_maps_only ? "not ticked (the maps' mods only)" : g_enabled ? "ticked" : "not ticked"},
            {"the merge's result", made_of_hash()}};
}

// What the making left in memory, as the key keeps it.
mods_key::Pairs kept_lines() {
    mods_key::Pairs out;
    for (const std::string& n : g_icon_notes) out.emplace_back("icon", n);
    for (const std::string& n : g_palette_extra_notes) out.emplace_back("palette icon", n);
    for (const std::string& n : g_shadow_notes) out.emplace_back("shadow", n);
    for (const auto& [image, copy] : g_shadow_copies) out.emplace_back("shadow copy", image + "\n" + copy);
    return out;
}

// Back from the key's lines; false when they do not fit the plan (then the pictures are made).
bool restore(const mods_key::Pairs& kept) {
    std::vector<std::string> icons, palette, shadows;
    std::map<std::string, std::string> copies;
    for (const auto& [tag, text] : kept) {
        if (tag == "icon") icons.push_back(text);
        else if (tag == "palette icon") palette.push_back(text);
        else if (tag == "shadow") shadows.push_back(text);
        else if (tag == "shadow copy" && text.find('\n') != std::string::npos) copies[text.substr(0, text.find('\n'))] = text.substr(text.find('\n') + 1);
    }
    if (icons.size() != g_icons.size() || palette.size() != g_palette_extra.size()) return false;
    g_icon_notes = icons;
    g_palette_extra_notes = palette;
    g_shadow_notes = shadows;
    g_shadow_copies = copies;
    return true;
}

// The key's check (LOCOFIX_TEST_MODS_KEY=check): the pictures made again in memory and compared with the kept ones,
// the notes with the key's.
void check_kept() {
    const auto icons = g_icon_notes, palette = g_palette_extra_notes, shadows = g_shadow_notes;
    const auto copies = g_shadow_copies;
    g_dry = true;
    g_dry_failed = false;
    make_shadows();
    write_icons();
    g_dry = false;
    if (g_icon_notes != icons || g_palette_extra_notes != palette) {
        patch::log("mods: key CHECK FAILED: the icons' notes differ from the key's");
        g_dry_failed = true;
    }
    if (g_shadow_notes != shadows || g_shadow_copies != copies) {
        patch::log("mods: key CHECK FAILED: the shadows' notes or copies differ from the key's");
        g_dry_failed = true;
    }
    if (!g_dry_failed) patch::log("mods: key check: the kept atlases, shadows and notes are what a fresh making gives");
    g_icon_notes = icons;
    g_palette_extra_notes = palette;
    g_shadow_notes = shadows;
    g_shadow_copies = copies;
}

// LOCOFIX_TEST_MODS_KEY=touch: a mod's picture the shadows just read is given the time of now, as its author saving
// it while the pictures are made would; =older: it is replaced by other bytes of its size dated a day back, as a copy
// that keeps its source's time would - in both the key must not be kept (mods_key.cpp write).
void touch_an_input(bool older) {
    for (const Mod& m : g_mods) {
        if (!m.applied) continue;
        const std::string from = lower_path(m.rel + "\\");
        for (const mods_merge::Object& ob : g_res.objects) {
            if (lower_path(ob.image).compare(0, from.size(), from) != 0) continue;
            // opened to write as well: the key takes it for a write, not a read
            const HANDLE h = CreateFileA((g_folder + ob.image).c_str(), FILE_WRITE_ATTRIBUTES | (older ? GENERIC_READ | GENERIC_WRITE : 0),
                                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) continue;
            FILETIME when;
            GetSystemTimeAsFileTime(&when);
            bool set = true;
            if (older) {
                ULARGE_INTEGER t;
                t.LowPart = when.dwLowDateTime;
                t.HighPart = when.dwHighDateTime;
                t.QuadPart -= 24ull * 3600 * 10000000;   // a day back
                when.dwLowDateTime = t.LowPart;
                when.dwHighDateTime = t.HighPart;
                const DWORD size = GetFileSize(h, nullptr);
                std::string bytes(size, '\0');
                DWORD got = 0, put = 0;
                set = size > 0 && ReadFile(h, &bytes[0], size, &got, nullptr) && got == size;
                if (set) {
                    bytes[size * 3 / 4] ^= 1;
                    set = SetFilePointer(h, 0, nullptr, FILE_BEGIN) == 0 && WriteFile(h, bytes.data(), size, &put, nullptr) && put == size;
                }
            }
            set = set && SetFileTime(h, nullptr, nullptr, &when) != 0;
            CloseHandle(h);
            patch::log("mods: the test switch LOCOFIX_TEST_MODS_KEY=%s - %s %s while they are made%s", older ? "older" : "touch", ob.image.c_str(),
                       older ? "replaced by other bytes dated a day back" : "given the time of now", set ? "" : " (could not)");
            return;
        }
    }
}

// As the game opens objects.res with mods in use: the shadows and the atlases, made or kept.
void make_outputs() {
    WaitCursor busy;   // the pictures made again take seconds (wait_cursor.h)
    const mods_key::Pairs values = key_values();
    mods_key::Pairs kept;
    std::string why;
    size_t inputs = 0, outputs = 0;
    double from = start_time::now_ms();
    why = g_key_switch == "0" ? "the test switch LOCOFIX_TEST_MODS_KEY=0" : mods_key::check(values, kept, inputs);
    double took = start_time::now_ms() - from;
    start_time::add(start_time::KEY, took);
    if (why.empty() && restore(kept)) {
        patch::log("mods: the atlases and shadows are as the key says - kept (%zu inputs checked in %.0f ms)", inputs, took);
        tell_shadows();
        tell_icons();
        if (g_key_switch == "check") check_kept();
        return;
    }
    if (why.empty()) why = "the key's notes do not fit the icons' plan";
    patch::log("mods: the atlases and shadows made again - %s", why.c_str());
    mods_key::remove();   // a making stopped half way leaves no key
    mods_key::start();
    {
        start_time::Scope timed(start_time::SHADOWS);
        make_shadows();
    }
    if (g_key_switch == "touch" || g_key_switch == "older") touch_an_input(g_key_switch == "older");
    const bool icons = write_icons();
    mods_key::stop();
    from = start_time::now_ms();
    std::string not_kept;
    if (!icons) not_kept = "the atlases could not be made";
    else if (g_shadows_failed) not_kept = "a shadow's copy could not be written";
    else if (mods_key::write(values, kept_lines(), not_kept, inputs, outputs)) not_kept.clear();
    took = start_time::now_ms() - from;
    start_time::add(start_time::KEY, took);
    if (not_kept.empty())
        patch::log("mods: their key written - %zu inputs, %zu outputs (%.0f ms; mods\\.merged\\cache\\key.txt)", inputs, outputs, took);
    else
        patch::log("mods: no key kept: %s", not_kept.c_str());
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
        if (m.applied && m.offered && (!g_icons.empty() || !g_icons_over.empty()))
            std::fprintf(f, "%s\r\n", mods_limits::mod_icons_line(m.folder, m.icons, m.offered).c_str());
    }
    // the limits all mods share (599): the object numbers at every start with mods, the icon places when any type has one
    if (!g_mods.empty()) std::fprintf(f, "%s\r\n", mods_limits::numbers_line(g_numbers_use).c_str());
    if (!g_kind_colours.empty()) std::fprintf(f, "%s\r\n", mods_limits::coloured_pictures_line(g_apart_bytes, mods_merge::APART_MOST, mods_merge::COLOURS_MOST).c_str());
    if (!g_icons.empty() || !g_icons_over.empty()) {
        std::vector<std::string> names;
        for (const mod_icons::IconPlan& p : g_icons_over) names.push_back(p.folder + ":" + p.id);
        std::fprintf(f, "%s\r\n", mods_limits::icon_places_line(static_cast<int>(g_icons.size()), g_icon_places, names).c_str());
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
        std::fprintf(f, "palette icon %d: %s:%s (%s), %s\r\n", g_palette_first + static_cast<int>(g_icons.size() + i), g_palette_extra[i].folder.c_str(),
                     g_palette_extra[i].id.c_str(), i < g_palette_extra_why.size() ? g_palette_extra_why[i].c_str() : "",
                     i < g_palette_extra_notes.size() ? g_palette_extra_notes[i].c_str() : "");
    for (const std::string& note : g_event_notes) std::fprintf(f, "%s\r\n", note.c_str());
    for (const std::string& note : g_build_notes) std::fprintf(f, "%s\r\n", note.c_str());
    for (const std::string& note : g_shadow_notes) std::fprintf(f, "%s\r\n", note.c_str());
    if (used)
        for (const std::string& note : bases_left_out()) std::fprintf(f, "%s\r\n", note.c_str());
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
    FILE* f = in_merged(copy) ? std::fopen(copy.c_str(), "wb") : nullptr;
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
    const std::map<int, std::string> saved = mods_map_table(map_rel);   // the map's .mods: number -> mod:name when it was saved
    // the map opens renumbered here: a number its .mods does not name may stand for another type than the one meant
    bool renumbered = false;
    for (const auto& [number, id] : saved) renumbered = renumbered || number_now(id) != number;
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
        } else if (here != g_names.end() && renumbered) {
            // 605: not offered as the type meant - after a renumbering the number has likely moved to another type
            whose = "in this game " + here->second.id + ", but the map opens renumbered here, so that may not be the type meant (the "
                    "map's .mods does not name it)";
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
// The copies are written to mods\.merged\.renumbered\ (633, mp_files::SCRIPT_COPIES), where no match compares them:
// a match compares the map's own script (mp.cpp file_hash of <map>.lgc) and the merged objects.res and numbers.tsv,
// and the copy is made from those two alone, so two games that agree on them open the same bytes. A copy an earlier
// numbering needed and this one does not is removed (606).
std::string script_copy(const std::string& rel) {
    std::string data;
    if (!mods_merge::read_file(g_folder + rel, data)) return "";
    std::string flat = lower_path(rel);
    for (char& ch : flat)
        if (ch == '\\' || ch == ':') ch = '_';
    const std::string copy = g_folder + mp_files::SCRIPT_COPIES + flat;
    const auto none = [&]() {
        if (DeleteFileA(copy.c_str())) map_line(rel + ": the renumbered copy an earlier numbering needed is removed (" + mp_files::SCRIPT_COPIES + flat + ")");
        return std::string();
    };
    plain_numbers_lines(rel, data);
    if (data.find("*/") == std::string::npos) return none();
    std::vector<std::string> changed;
    int count = 0;
    const std::string renumbered = renumber_script(data, changed, count);
    if (count == 0) return none();
    std::string said = std::to_string(count) + " mods' numbers";
    for (const std::string& c : changed) said += ", " + c;
    std::string& seen = g_script_seen[lower_path(rel)];
    if (seen != said) {
        seen = said;
        map_line(rel + ": " + (changed.empty() ? std::to_string(count) + " mods' numbers by name, all as they are here"
                                                 : said.substr(0, said.find(',')) + " by name, put right: " + said.substr(said.find(',') + 2)));
    }
    if (changed.empty()) return none();
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);
    CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
    CreateDirectoryA((g_folder + mp_files::SCRIPT_COPIES).c_str(), nullptr);
    std::string before;
    if (!(mods_merge::read_file(copy, before) && before == renumbered)) {
        FILE* f = in_merged(copy) ? std::fopen(copy.c_str(), "wb") : nullptr;
        if (!f || std::fwrite(renumbered.data(), 1, renumbered.size(), f) != renumbered.size()) {
            if (f) std::fclose(f);
            map_line(rel + ": the renumbered copy of the script could not be written - it is opened as it is");
            return "";
        }
        std::fclose(f);
    }
    return copy;
}

// ---- plain numbers written by name (605) ----
//
// The editor asks before a save when the map's own script writes a mod's type as a plain number that the map's .mods
// names, and writes it by name when the map maker agrees (editor.cpp save_map). `map` is the editor's game path:
// relative to the game folder, or whole when the map lies outside it.

std::string whole_path(const std::string& path) {
    return path.size() > 1 && (path[1] == ':' || (path[0] == '\\' && path[1] == '\\')) ? path : g_folder + path;
}

// ---- the cheat keys' build mode ----
//
// The developers' build mode (dokeys.lgc, Shift+B with the cheat keys on, then a letter: a vehicle at the cursor) has
// every letter taken. The mods' things of the kinds the game's list makes (mods_build_things: their vehicles, then
// their mines, then their units and creatures, in the mods' order) get a box of their own beside the game's list
// (game/maps/script/dokeys.lgc.patch), as many as there are, a
// page of BUILD_ROWS at a time: a click on a line makes that thing where the cursor was when Shift+B was pressed,
// the digits 1-9 the page's first nine at the cursor, Page Up / Page Down or a click on the box's last line turn the
// pages, each made as the game's list makes its kind (mods_build_kind: a mine the player's, as 086 Mine). The script
// asks ModVehicle(n) for the number (not the same on every computer) and opens the page as
// maps\shiftb_mods<page>s<side>g<group>.txt, which is written here, in the game list's own box and font, named as the
// player sees them. The game's list (maps\shiftb.txt) stays as it is. The box's side line is the side what the build
// mode makes takes (575: "0 SIDE: AS LISTED", key 0 or a click turns it; the script holds it for the level and passes
// it in the page's name). 576 makes the box the developer tool: a group line above the side line, the game's kinds
// with the mods' in each group, a functions page, and placing - a line chosen, each left click on the map makes one
// (below, "the groups"; dokeys.lgc.patch).

constexpr int BUILD_ROWS = 24;            // dokeys.lgc.patch's MOD_ROWS: one number on every screen (576)
constexpr int BUILD_LETTER = 6;           // font 12's letter, in pixels
constexpr int BUILD_FEWEST = 25;          // the letters between the box's sides at least (27 with them: the game's list)
constexpr int BUILD_MOST = 46;            // and at most: 48 with them, 288 pixels, which still fit on an 800 pixels wide
                                          // screen right of the middle plus dokeys.lgc.patch's MOD_X (96)
constexpr int BUILD_GROUPS = 6;           // dokeys.lgc.patch's MOD_GROUPS: 0 the functions, 1-5 the things' groups
constexpr int BUILD_FUNCTIONS = 8;        // dokeys.lgc.patch's MOD_FUNCS: the functions page's lines (BuildFunction)
constexpr int BUILD_GROUP_STEP = 10000;   // ModVehicle(g * 10000 + k): the k-th thing of group g, + 0 how many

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
// A text of the language pack in the list's letters, upper case as the game's list.
std::string build_list_word(const char* key, const wchar_t* english) {
    std::string s = build_list_text(narrow(launcher_text(key, english), CP_UTF8));
    if (language_codepage() != 1251)
        for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// The box's title, in the list's letters.
std::string build_list_title() { return build_list_word("build_mode_title", L"CREATE: CLICK OR 1-9"); }

// The side line (575) for the script's side: 0 as the list has it, 1 ours (army 0), 2 the enemy (1), 3 the neutrals
// (2), 4 the pirates (3).
constexpr int BUILD_SIDES = 5;
std::string build_list_side_name(int side) {
    static const char* const KEYS[BUILD_SIDES] = {"build_mode_side_listed", "build_mode_side_ours", "build_mode_side_enemy",
                                                  "build_mode_side_neutral", "build_mode_side_pirates"};
    static const wchar_t* const ENGLISH[BUILD_SIDES] = {L"AS LISTED", L"OURS", L"ENEMY", L"NEUTRAL", L"PIRATES"};
    side = (std::max)(0, (std::min)(BUILD_SIDES - 1, side));
    return build_list_word("build_mode_side", L"SIDE:") + " " + build_list_word(KEYS[side], ENGLISH[side]);
}
std::string build_list_side(int side) { return "0 " + build_list_side_name(side); }

// ---- the groups (576) ----
//
// The box shows one group at a time - the group line above the side line turns them (a click on its left half back,
// on its right half on): FUNCTIONS (the cheat keys' actions, as lines), then the kinds the editor's palette has in
// its groups of vehicles (GroupTrain...), units and creatures (GroupUnits, the mods' mines too), flags and crates
// (GroupFlags), effects (GroupEffects) and wrecks (GroupWrecks): the game's own from the game's editor\palette.tsv
// (each type once, the editor's order; not the invisible railway killer 099 or the regions 751 / 752, which only the
// editor's tools use), then the mods' (mods_build_things' order: their vehicles, mines, units; then their flags,
// effects, wrecks), "(MOD)" after a mod's name. The land, city and industry groups stay out (forts, bridges, rails need
// the editor's rules).

struct BuildThing {
    int nvid;
    bool mod;
    std::string english;   // the game palette's English name, for a type strings.ini does not name
};

// The game's palette rows of the groups the box shows, read once (the game's file: what a mod brings is in mods_palette).
const std::vector<std::pair<std::string, BuildThing>>& build_game_palette() {
    static std::vector<std::pair<std::string, BuildThing>> rows;
    static bool read = false;
    if (read) return rows;
    read = true;
    std::FILE* f = nullptr;
    fopen_s(&f, (g_folder + "editor\\palette.tsv").c_str(), "rb");   // f stays null when it cannot be opened
    if (!f) {
        patch::log("mods: editor\\palette.tsv could not be read - the build mode's box has the mods' things only");
        return rows;
    }
    char line[1024];
    bool header = true;
    while (std::fgets(line, sizeof line, f)) {
        std::string s = line;
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (s.empty() || s[0] == '#') continue;
        if (header) { header = false; continue; }   // group nvid army key english frame behave items looks
        std::vector<std::string> f5;
        for (size_t a = 0; f5.size() < 5;) {
            const size_t t = s.find('\t', a);
            f5.push_back(s.substr(a, t == std::string::npos ? std::string::npos : t - a));
            if (t == std::string::npos) break;
            a = t + 1;
        }
        if (f5.size() < 5) continue;
        rows.push_back({f5[0], {std::atoi(f5[1].c_str()), false, f5[4]}});
    }
    std::fclose(f);
    return rows;
}

// Group g's palette groups: 1 vehicles, 2 units and creatures, 3 flags and crates, 4 effects, 5 wrecks.
bool build_group_has(int g, const std::string& group) {
    switch (g) {
    case 1: return group.compare(0, 10, "GroupTrain") == 0;
    case 2: return group == "GroupUnits";
    case 3: return group == "GroupFlags";
    case 4: return group == "GroupEffects";
    case 5: return group == "GroupWrecks";
    default: return false;
    }
}

// Group g's things (1-5; the functions page, 0, has none here): the game's, then the mods'.
const std::vector<BuildThing>& build_group_things(int g) {
    static std::vector<BuildThing> groups[BUILD_GROUPS];
    static bool made[BUILD_GROUPS] = {};
    static const std::vector<BuildThing> none;
    if (g < 1 || g >= BUILD_GROUPS) return none;
    if (made[g]) return groups[g];
    made[g] = true;
    std::vector<BuildThing>& out = groups[g];
    const auto add = [&](const BuildThing& t) {
        for (const BuildThing& o : out)
            if (o.nvid == t.nvid) return;
        out.push_back(t);
    };
    for (const auto& [group, t] : build_game_palette())
        if (build_group_has(g, group) && t.nvid != 99 && t.nvid != 751 && t.nvid != 752) add(t);
    if (g <= 2) {   // the mods' things of the game list's kinds, as 574 lists them: vehicles first, then mines and units
        const std::vector<int> cars = mods_cars();   // a copy each call: one list for begin and end
        for (int nvid : mods_build_things())
            if ((g == 1) == (std::find(cars.begin(), cars.end(), nvid) != cars.end())) add({nvid, true, ""});
    } else {
        for (const ModPaletteObject& m : mods_palette())
            if (build_group_has(g, m.group)) add({m.nvid, true, ""});
    }
    return out;
}

// The things of group g as the script counts them: the functions page has its fixed lines.
int build_group_count(int g) { return g == 0 ? BUILD_FUNCTIONS : static_cast<int>(build_group_things(g).size()); }

// A thing's name as the player sees it, in the list's letters: a mod's as 574 named it, the game's as the editor's
// palette shows it (object_name: strings.ini's [Units] in the language, else the palette row's key through the language
// pack - the effects', the creatures' names), else the palette's English, else its number.
std::string build_thing_name(const BuildThing& t) {
    std::string name;
    if (t.mod) {
        const ObjectName& n = g_names[t.nvid];
        name = !n.chosen.empty() ? build_list_text(n.chosen) : !n.english.empty() ? build_list_text(n.english) : n.own;
        return name + " " + build_list_word("build_mode_of_mod", L"(MOD)");
    }
    if (const char* game = object_name(t.nvid)) name = build_list_text(narrow(wide(game, language_codepage()), CP_UTF8));
    if (name.empty()) name = build_list_text(t.english);
    if (name.empty()) name = "VID " + std::to_string(t.nvid);
    return name;
}

// The functions page's line k (0 the first): what it does and the key that does it too.
std::string build_function_line(int k) {
    static const char* const KEYS[BUILD_FUNCTIONS] = {"build_mode_f_money", "build_mode_f_repair", "build_mode_f_explode",
                                                      "build_mode_f_win", "build_mode_f_kill", "build_mode_f_side",
                                                      "build_mode_f_train", "build_mode_f_aidebug"};
    static const wchar_t* const ENGLISH[BUILD_FUNCTIONS] = {L"MONEY", L"REPAIR THE SELECTED", L"EXPLOSION",
                                                            L"WIN THE LEVEL", L"DAMAGE THE ENEMIES", L"SELECTED TO THE OTHER SIDE",
                                                            L"BIG TRAIN", L"AI DEBUG TEXT"};
    static const char* const KEY[BUILD_FUNCTIONS] = {"SHIFT+M", "H", "X", "SHIFT+W", "SHIFT+K", "SHIFT+A", "SHIFT+3", "SHIFT+D"};
    return std::string(1, static_cast<char>('1' + k)) + " " + build_list_word(KEYS[k], ENGLISH[k]) + "  " + KEY[k];
}

// The k-th line (0 the first) of group g, as the game's lines: the key (on a page's first nine), the type's number in
// the list's digits (\x90 is 0), the name.
std::string build_list_thing(int g, int k) {
    if (g == 0) return build_function_line(k);
    const BuildThing& t = build_group_things(g)[k];
    std::string number;
    for (char c : std::to_string(t.nvid)) number += static_cast<char>(0x90 + (c - '0'));
    const int row = k % BUILD_ROWS;
    return std::string(1, row < 9 ? static_cast<char>('1' + row) : ' ') + " " + number + " " + build_thing_name(t);
}

// The group line: "< UNITS AND CREATURES   3/6 >" - its left half turns back, its right half on.
std::string build_list_group(int g, int width) {
    static const char* const KEYS[BUILD_GROUPS] = {"build_mode_g_functions", "build_mode_g_vehicles", "build_mode_g_units",
                                                   "build_mode_g_flags", "build_mode_g_effects", "build_mode_g_wrecks"};
    static const wchar_t* const ENGLISH[BUILD_GROUPS] = {L"FUNCTIONS", L"VEHICLES", L"UNITS AND CREATURES",
                                                         L"FLAGS AND CRATES", L"EFFECTS", L"WRECKS"};
    const std::string where = std::to_string(g + 1) + "/" + std::to_string(BUILD_GROUPS) + " >";
    std::string line = "< " + build_list_word(KEYS[g], ENGLISH[g]);
    if (width > 0) {
        line.resize((std::max)(static_cast<int>(line.size()) + 1, width - static_cast<int>(where.size())), ' ');
        line.resize((std::min)(static_cast<int>(line.size()), width - static_cast<int>(where.size())));
    } else {
        line += " ";
    }
    return line + where;
}

// The letters between the box's sides: as many as its longest line needs (of every group and page, so the box keeps
// one width as they turn), between BUILD_FEWEST and BUILD_MOST - a longer name loses its end.
int build_list_width() {
    static int width = 0;
    if (width) return width;
    size_t longest = build_list_title().size();
    for (int side = 0; side < BUILD_SIDES; ++side) longest = (std::max)(longest, build_list_side(side).size());
    for (int g = 0; g < BUILD_GROUPS; ++g) {
        longest = (std::max)(longest, build_list_group(g, 0).size());
        for (int k = 0; k < build_group_count(g); ++k) longest = (std::max)(longest, build_list_thing(g, k).size());
    }
    width = static_cast<int>((std::max)(static_cast<size_t>(BUILD_FEWEST), (std::min)(longest, static_cast<size_t>(BUILD_MOST))));
    return width;
}

// The box's line: its sides (\x80, \x81) round `width` letters.
std::string build_list_line(std::string text, int width = 0) {
    if (!width) width = build_list_width();
    text.resize(width, ' ');
    return "\x80" + text + "\x81\r\n";
}

// A page file of mods\.merged (written once: the texts do not change while the game runs); its path, empty when it
// could not be written.
std::string build_mode_write(const std::string& file, const std::string& text) {
    static std::map<std::string, std::string> written;
    if (const auto it = written.find(file); it != written.end()) return it->second;
    const std::string path = g_folder + "mods\\.merged\\" + file;
    CreateDirectoryA((g_folder + "mods").c_str(), nullptr);   // a game folder with no mods\ at all: the box is there too
    CreateDirectoryA((g_folder + "mods\\.merged").c_str(), nullptr);
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        patch::log("mods: %s could not be written - the build mode's box is not shown", path.c_str());
        return {};
    }
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    return written[file] = path;
}

// The page (1 the first) of group `group` of the box with the side line at `side`, as
// mods\.merged\shiftb_mods<page>s<side>g<group>.txt; empty when there is no such page (the first is there with no
// things too).
std::string build_mode_page(int page, int side, int group) {
    if (group < 0 || group >= BUILD_GROUPS || side < 0 || side >= BUILD_SIDES) return {};
    const int count = build_group_count(group), width = build_list_width();
    const int pages = (std::max)(1, (count + BUILD_ROWS - 1) / BUILD_ROWS);
    if (page < 1 || page > pages) return {};
    std::string text = "\x82" + std::string(width, '\x83') + "\x84\r\n" + build_list_line(build_list_title()) +
                       build_list_line(build_list_group(group, width)) + build_list_line(build_list_side(side));
    for (int k = (page - 1) * BUILD_ROWS; k < count && k < page * BUILD_ROWS; ++k) text += build_list_line(build_list_thing(group, k));
    if (pages > 1) {   // the pages' line: its left half turns back, its right half on (dokeys.lgc.patch)
        const std::string where = std::to_string(page) + "/" + std::to_string(pages);
        std::string line = "< PgUp";
        line += std::string((width - 12 - static_cast<int>(where.size())) / 2, ' ') + where;
        line.resize(width - 6, ' ');
        text += build_list_line("") + build_list_line(line + "PgDn >");
    }
    text += "\x85" + std::string(width, '\x86') + "\x87";
    static bool told = false;
    if (!told) {
        told = true;
        std::string counts;
        for (int g = 1; g < BUILD_GROUPS; ++g) counts += (g > 1 ? ", " : "") + std::to_string(build_group_count(g));
        unsigned mods = 0;
        for (int g = 1; g < BUILD_GROUPS; ++g)
            for (const BuildThing& t : build_group_things(g)) mods += t.mod;
        patch::log("mods: the build mode's box: %s things in its groups (%u of mods), %d letters wide", counts.c_str(), mods,
                   width + 2);
    }
    return build_mode_write("shiftb_mods" + std::to_string(page) + "s" + std::to_string(side) + "g" + std::to_string(group) + ".txt",
                            text);
}

// The placing box (576): the thing that each left click on the map now makes, its side, and how it ends - as
// mods\.merged\shiftb_place<k>g<group>s<side>.txt (k: 1 the first of the group).
std::string build_mode_place(int k, int side, int group) {
    if (group < 1 || group >= BUILD_GROUPS || side < 0 || side >= BUILD_SIDES || k < 1 || k > build_group_count(group)) return {};
    const std::string what = build_list_word("build_mode_placing", L"PLACING:") + " " + build_thing_name(build_group_things(group)[k - 1]);
    const std::string side_line = build_list_side_name(side);
    const std::string keys = build_list_word("build_mode_place_keys", L"CLICK - PLACE, RIGHT OR ESC - END");
    const int width = static_cast<int>((std::max)({what.size(), side_line.size(), keys.size(), static_cast<size_t>(BUILD_FEWEST)}));
    const int w = (std::min)(width, BUILD_MOST);
    const std::string text = "\x82" + std::string(w, '\x83') + "\x84\r\n" + build_list_line(what, w) + build_list_line(side_line, w) +
                             build_list_line(keys, w) + "\x85" + std::string(w, '\x86') + "\x87";
    return build_mode_write("shiftb_place" + std::to_string(k) + "g" + std::to_string(group) + "s" + std::to_string(side) + ".txt", text);
}

// The build mode's clicks are the build mode's alone. A frame runs the level script (World_CallScript, where DoKeys reads
// the click and the key) before the players' input (Player_HandleInput, the Player's vtable slot 6, GameWorld_Run), and
// the input took the same click again: a click on a line of the boxes, or on the map while they were up, also selected,
// deselected or gave the selected train an order there, a right click sent it, a digit chose a bar slot (seen on the
// laptop, 2026-12-22). dokeys.lgc sets BuildTook in every frame the build mode had or has (the click that closes it
// too); then, before the input, the left and right click are cleared with the game's own Mouse_ClearLeftButton /
// Mouse_ClearRightButton - as Menu_Update clears a click a menu item took - and the frame's key, and BuildTook goes back
// to 0, so a level that stops calling DoKeys leaves no input held. The game selects by INPUT_FIRST (Mouse.buttons
// 0x4000), which stays set while the button is held, not only in the frame of the press: so the clearing goes on, the
// release (0x08 / 0x10) too, until neither button is held (0x20 / 0x40) - else the click that closes the boxes selected
// what is under the box in the frames after it, the boxes gone. Not in a network match (DoKeys returns there).
using BuildInput_t = int(__fastcall*)(void* player, void* edx, void* mouse);
BuildInput_t g_build_input = nullptr;
bool g_build_held = false;   // a press the build mode took is still held: its frames are kept from the game too
int __fastcall HandleInput_build(void* player, void* edx, void* mouse) {
    constexpr uintptr_t MOUSE_CLEAR_LEFT = 0x418130, MOUSE_CLEAR_RIGHT = 0x418160;   // void __thiscall (Mouse*)
    constexpr size_t MOUSE_KEY = 0x18;
    constexpr uint32_t RELEASED = 0x08 | 0x10, HELD = 0x20 | 0x40;   // Mouse_HandleMessage: WM_LBUTTONUP / WM_RBUTTONUP, held
    if (!mouse || mp_on()) return g_build_input(player, edx, mouse);
    static DetScriptCache cache{};   // BuildTook's symbol found once per loaded script, not in every frame
    int* const took_at = det_script_int_at("BuildTook", cache);
    const bool took = took_at && *took_at;
    if (took || g_build_held) {
        reinterpret_cast<void(__fastcall*)(void*, void*)>(MOUSE_CLEAR_LEFT)(mouse, nullptr);
        reinterpret_cast<void(__fastcall*)(void*, void*)>(MOUSE_CLEAR_RIGHT)(mouse, nullptr);
        uint32_t& buttons = *static_cast<uint32_t*>(mouse);
        buttons &= ~RELEASED;
        g_build_held = (buttons & HELD) != 0;
        if (took) {
            *reinterpret_cast<int*>(static_cast<uint8_t*>(mouse) + MOUSE_KEY) = 0;
            *took_at = 0;
        }
    }
    return g_build_input(player, edx, mouse);
}

// The cursor in the scripts' texts' pixels, as they lay the box out: the engine's screen cursor, or in a zoom view the
// window's (zoom_view.cpp; the engine's is the zoomed view's there). MouseScreenX / MouseScreenY and the box's line.
float script_cursor(const uint8_t* world, bool x_axis) {
    float x = 0, y = 0;
    if (zoom_view_script_cursor(x, y)) return x_axis ? x : y;
    return *reinterpret_cast<const float*>(world + (x_axis ? 0x240 : 0x244));   // World.mouse screen x / y
}

// The line under the pointer in the build mode's box, drawn lighter so the player sees what a click takes (the
// maintainer, 22.12, after a click took a line he had not meant). Only the lines a click acts on: the group line, the
// side line, the page's things and the pages' line - laid out as dokeys.lgc.patch lays them out (BuildModClick: the
// box's corner at ScreenX()/2 + MOD_X, ScreenY()/2 - SCR_Y, MOD_LINE pixels a line). screen_w / screen_h: the scripts'
// ScreenX() and ScreenY() (zoom_view.cpp, which draws it); out: left, top, right, bottom in the same pixels. Read from
// the script's own variables (BuildMode 1: the box up; BuildGroup, BuildModPage), so the bar and a click agree on the
// line. Never in a network match (the box never opens there).
bool build_mode_hover(float screen_w, float screen_h, float out[4]) {
    constexpr int MOD_X = 96, SCR_Y = 167, MOD_LINE = 12, MOD_GROUP = 2, MOD_SIDE = 3, MOD_FIRST = 4;
    constexpr uintptr_t G_WORLD = 0x4a9d38;
    if (mp_on()) return false;
    static DetScriptCache mode_cache{}, group_cache{}, page_cache{};
    const int* mode = det_script_int_at("BuildMode", mode_cache);
    if (!mode || *mode != 1) return false;
    const int* group = det_script_int_at("BuildGroup", group_cache);
    const int* page = det_script_int_at("BuildModPage", page_cache);
    auto* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!group || !page || !world || *group < 0 || *group >= BUILD_GROUPS || *page < 0) return false;
    const int left = static_cast<int>(screen_w) / 2 + MOD_X, top = static_cast<int>(screen_h) / 2 - SCR_Y;
    const int width = (build_list_width() + 2) * BUILD_LETTER;
    const int x = static_cast<int>(script_cursor(world, true)) - left;
    const int y = static_cast<int>(script_cursor(world, false)) - top;
    if (x < 0 || x >= width || y < 0) return false;
    const int line = y / MOD_LINE, count = build_group_count(*group);
    const int rows = (std::min)(BUILD_ROWS, count - *page * BUILD_ROWS);
    const bool takes = line == MOD_GROUP || line == MOD_SIDE || (line >= MOD_FIRST && line - MOD_FIRST < rows) ||
                       (count > BUILD_ROWS && line == MOD_FIRST + rows + 1);
    if (!takes) return false;
    out[0] = static_cast<float>(left + BUILD_LETTER);   // between the box's sides
    out[1] = static_cast<float>(top + line * MOD_LINE);
    out[2] = static_cast<float>(left + width - BUILD_LETTER);
    out[3] = out[1] + MOD_LINE;
    return true;
}

// The page a script opens as maps\shiftb_mods<page>s<side>g<group>.txt (the side and the group may be left out: 0,
// 1), 0 for another file; `side` and `group` its side and group. The placing box, maps\shiftb_place<k>g<group>s<side>.txt,
// gives -k.
int build_mode_page_of(const std::string& rel, int& side, int& group) {
    const std::string lower = lower_path(rel), head = "maps\\shiftb_mods", place = "maps\\shiftb_place";
    const bool placing = lower.compare(0, place.size(), place) == 0;
    const std::string& h = placing ? place : head;
    long long page = 0, s = 0, g = 1;
    if (lower.size() <= h.size() + 4 || lower.compare(0, h.size(), h) != 0 || lower.compare(lower.size() - 4, 4, ".txt") != 0)
        return 0;
    std::string name = lower.substr(h.size(), lower.size() - h.size() - 4);
    const auto take = [&](char mark, long long& v, long long most) {
        const size_t at = name.rfind(mark);
        if (at == std::string::npos) return true;
        if (!mods_merge::parse_int(name.substr(at + 1), v) || v < 0 || v >= most) return false;
        name.resize(at);
        return true;
    };
    if (placing ? !take('s', s, BUILD_SIDES) || !take('g', g, BUILD_GROUPS) : !take('g', g, BUILD_GROUPS) || !take('s', s, BUILD_SIDES))
        return 0;
    if (!mods_merge::parse_int(name, page) || page < 1 || page > 100000) return 0;
    side = static_cast<int>(s);
    group = static_cast<int>(g);
    return placing ? -static_cast<int>(page) : static_cast<int>(page);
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

// Whether process `pid` runs now from this game's exe - a second game of the folder, which may be writing its own.
bool same_game_runs(DWORD pid) {
    if (pid == GetCurrentProcessId()) return true;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return false;
    wchar_t theirs[MAX_PATH * 2], mine[MAX_PATH * 2];
    DWORD n = MAX_PATH * 2;
    DWORD code = 0;
    const bool alive = GetExitCodeProcess(p, &code) && code == STILL_ACTIVE;
    const bool named = QueryFullProcessImageNameW(p, 0, theirs, &n) != 0;
    CloseHandle(p);
    const DWORD m = GetModuleFileNameW(nullptr, mine, MAX_PATH * 2);
    return alive && named && m && m < MAX_PATH * 2 && _wcsicmp(theirs, mine) == 0;
}

// 622: the files of mods\.merged (and its folders) left being written - <file>.<process>.new (mods_key::temporary), or
// <file>.new of a build before 593 - by a game that ended or was stopped between writing one and putting it in its
// place. None is ever read, but a match compared the top folder's (mp_mods_group, mp_files::merged_compared now leaves
// them out) and they piled up. Removed once a start, before the making notes what it reads; a file whose process is a
// game running from this exe now is left - it may be writing it.
void remove_left_temporaries(const std::string& folder, int& removed, int& left) {
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((folder + "*").c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const std::string name = fd.cFileName;
        if (name == "." || name == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            remove_left_temporaries(folder + name + "\\", removed, left);
            continue;
        }
        if (name.size() <= 4 || _stricmp(name.c_str() + name.size() - 4, ".new") != 0) continue;
        const size_t dot = name.rfind('.', name.size() - 5);
        const std::string digits = dot == std::string::npos ? std::string() : name.substr(dot + 1, name.size() - 5 - dot);
        const bool pid = !digits.empty() && digits.size() <= 10 && digits.find_first_not_of("0123456789") == std::string::npos;
        if (pid && same_game_runs(static_cast<DWORD>(std::strtoul(digits.c_str(), nullptr, 10)))) {
            ++left;
            continue;
        }
        if (DeleteFileA((folder + name).c_str())) ++removed;
    } while (FindNextFileA(find, &fd));
    FindClose(find);
}

// 633: the renumbered copies of maps' scripts a build before 633 wrote into mods\.merged\scripts\ (the joined scripts'
// folder, which a match compares whole: a copy of a map opened last week refused today's match on another map) -
// removed once a start, before the handshake can read the folder. Only that folder's own .lgc files other than the
// joined level.lgc and check.lgc (mp_files::old_script_copy); the mods' own folders below it are not looked into.
void remove_old_script_copies() {
    const std::string dir = g_folder + "mods\\.merged\\scripts\\";
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((dir + "*").c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return;
    int removed = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::string path = dir + fd.cFileName;
        if (mp_files::old_script_copy(fd.cFileName) && in_merged(path) && DeleteFileA(path.c_str())) ++removed;
    } while (FindNextFileA(find, &fd));
    FindClose(find);
    if (removed)
        patch::log("mods: %d renumbered copy(ies) of maps' scripts an earlier version left in mods\\.merged\\scripts\\ - removed "
                   "(they are written to %s now)", removed, mp_files::SCRIPT_COPIES);
}

// The game has opened objects.res (its own or the merged one), set once and never cleared: read ONLY by lan.cpp's
// match test thread (603, mods_objects_opened), which must not host or join before the merged files are written.
// Nothing else may come to depend on it.
std::atomic<bool> g_objects_opened{false};

HANDLE WINAPI CreateFileA_mods(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition,
                               DWORD flags, HANDLE template_file) {
    if (disposition == OPEN_EXISTING && is_objects_res(name)) {
        struct Opened {   // set as this call ends: the merged files are written by then
            ~Opened() { g_objects_opened = true; }
        } opened;
        static bool icons_done = false;
        static bool old_copies_done = false;
        if (!old_copies_done) {   // 633: with the mods in use or not - the folder is compared whenever they are
            old_copies_done = true;
            remove_old_script_copies();
        }
        if (!icons_done && !g_enabled && !g_maps_only) merge_maps_only();
        if (!icons_done && in_use()) {
            icons_done = true;
            int removed = 0, left = 0;
            remove_left_temporaries(g_folder + "mods\\.merged\\", removed, left);
            if (removed || left)
                patch::log("mods: %d file(s) of mods\\.merged left being written by a game that ended first - removed%s", removed,
                           left ? (" (" + std::to_string(left) + " of a game running from this folder now left)").c_str() : "");
            make_outputs();
        }
        const double writing = start_time::now_ms();
        const bool used = in_use() && write_merged();
        start_time::add(start_time::MERGE, start_time::now_ms() - writing);
        g_opened_merged = used;
        static bool told = false;
        if (!told) {
            told = true;
            const std::map<int, int> roles = used ? g_car_roles : std::map<int, int>();
            const bool written = write_car_roles(roles);
            if (!written) patch::log("mods: mods\\.merged\\roles.tsv could not be written - no car has a role (carRole)");
            car_roles_use(written ? roles : std::map<int, int>());
            const std::map<int, int> bases = used ? g_bases : std::map<int, int>();
            const bool bases_written = write_bases(bases);
            if (!bases_written) patch::log("mods: mods\\.merged\\bases.tsv could not be written - the new types count as nothing in the scripts' lists (countsAs)");
            car_bases_use(bases_written ? bases : std::map<int, int>());
            // the game's lists take the new types (armies.lgc ModLists), and the enemy's plans the roles, only in a
            // level compiled with MOD_BASES: when a mod in use has a new type or a role
            const bool any = !bases.empty() || !roles.empty();
            const bool lgc = any && write_beside("bases.lgc", "#define MOD_BASES 1\r\n#define VID_BASE 131\r\n",
                                                 "int mod_bases_on=1;   // a file ends with a declaration\r\n");
            g_bases_lgc = lgc ? g_folder + "mods\\.merged\\bases.lgc" : std::string();
            if (!any) write_beside("bases.lgc", "", "");
            const std::map<int, CarGun> guns = used ? g_car_guns : std::map<int, CarGun>();
            const bool guns_written = write_car_guns(guns);
            if (!guns_written) patch::log("mods: mods\\.merged\\guns.tsv could not be written - no car has more guns than its own (nextGun)");
            car_guns_use(guns_written ? guns : std::map<int, CarGun>());
            const std::map<int, std::vector<std::pair<int, int>>> damage = used ? g_damage : std::map<int, std::vector<std::pair<int, int>>>();
            const bool damage_written = write_damage(damage);
            if (!damage_written) patch::log("mods: mods\\.merged\\damage.tsv could not be written - no type does its damage times a number (damageVs)");
            damage_vs_use(damage_written ? damage : std::map<int, std::vector<std::pair<int, int>>>(), bases);
            mod_looks_use(used ? g_mod_looks : std::map<int, ModLook>());   // the drawing's alone: no file for a match
            bool lamps = false;
            if (used)
                for (const auto& [nvid, l] : g_mod_looks) lamps |= l.night != 0;
            if (lamps) car_guns_lamps();   // the engine's glow of the chosen train leaves a lamp as it is (614)
            const std::map<int, std::string> colours = used ? g_kind_colours : std::map<int, std::string>();
            const bool colours_written = write_kind_colours(colours);
            if (!colours_written) patch::log("mods: mods\\.merged\\kind_colours.tsv could not be written - no type has a colour of its own (colour)");
            g_kind_colours_used = colours_written ? colours : std::map<int, std::string>();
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
        int side = 0, group = 1;   // the box: there with no mods in use too (575), the game's kinds in it (576)
        if (const int page = build_mode_page_of(rel, side, group)) {
            const std::string list = page > 0 ? build_mode_page(page, side, group) : build_mode_place(-page, side, group);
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
// maps were not taken in, mods_zips.h: one note, "2 not loaded, zips not taken: 1 - see logs\mods.txt"; how many mods
// have new things of another mod's type names, mods_merge apply_mod, is said after the names, not in it). With `line` given the names
// are as many as the line holds, then "and N more" - or, when not even one fits beside that, how many are in use:
// every name of fifty mods ran past the line's end, cut with three dots, and nothing said how many there were (the
// maintainer's question of 2026-12-03). The note of the mods left out is kept before the names: whole with the
// count, then without its "see logs\mods.txt" (the German one is too long for the line beside "50 in use"). The
// full list is on the menu's MODS page and in logs\mods.txt.
std::wstring status_text(HWND line = nullptr) {
    size_t left_out = 0, same = 0;
    std::vector<std::wstring> names;
    for (const Mod& m : g_mods) {
        if (m.applied) names.push_back(wide(m.name, CP_UTF8));
        else if (m.line.compare(0, 10, "not loaded") == 0) ++left_out;
        if (m.applied) same += static_cast<size_t>(m.same_names);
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
    // Two mods' new things of the same type names (changes.md 583): not a mistake and not a doubled mod - both are in
    // the game, each under its mod's name - so not in the red note; said in the line's own colour after the names, and
    // left out of the line first when it is short (the warnings are in the mods window and logs\mods.txt).
    const std::wstring shared = same ? counted("mods_same_short", L"pairs of mods with a shared type name: %1", same) : std::wstring();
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
    RECT r = {};
    const bool measured = line && GetClientRect(line, &r) && r.right > 0;
    if (!measured)
        return with_note(with_note(joined(names.size()), same ? counted("mods_same", L"pairs of mods with a shared type name: %1 - "
                                                                                       L"see logs\\mods.txt", same) : shared), failed);
    if (!shared.empty()) {   // every name and the shared names, else the shared names go first
        const std::wstring all = with_note(with_note(joined(names.size()), shared), failed);
        if (text_width(line, all, failed) <= r.right) return all;
    }
    const std::wstring whole = with_note(joined(names.size()), failed);
    if (text_width(line, whole, failed) <= r.right) return whole;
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

// A launcher text with %1, %2, %3 replaced by numbers.
std::wstring numbered(const char* key, const wchar_t* fallback, std::initializer_list<long long> values) {
    std::wstring text = launcher_text(key, fallback);
    int k = 1;
    for (const long long v : values) {
        const std::wstring mark = L"%" + std::to_wstring(k++);
        const size_t at = text.find(mark);
        if (at != std::wstring::npos) text.replace(at, mark.size(), std::to_wstring(v));
    }
    return text;
}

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
    // the object numbers nearly all taken (599): said before any row is picked
    if (mods_limits::nearly_full(g_numbers_use))
        mods.pick = numbered("modlist_numbers_full", L"Object numbers: %1 of %2 taken, %3 of them by mods not in use. When none is left, a "
                                                     L"mod that adds a new type is not loaded (logs\\mods.txt: object numbers).",
                             {g_numbers_use.taken, g_numbers_use.pool, g_numbers_use.unused}) + nl + nl + mods.pick;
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
        // its types that found the icon places taken (599), first: the reason it looks different in the game
        if (m.applied && m.no_icon_place) {
            d += nl + numbered("modlist_icons_full", L"%1 of its %2 types the editor's palette offers have no icon of their own: the %3 icon "
                                                     L"places all mods share are taken by the mods applied before it. They show their "
                                                     L"weapon's icon on the state bar and in the factories (logs\\mods.txt: icon places).",
                               {m.no_icon_place, m.offered, g_icon_places});
            if (row.tone == Tone::plain) row.tone = Tone::warning;
        }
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
            if (!files.empty() && key("everymap") == L"1")   // mod.json's "everyMap" (mods_scripts.cpp)
                d += nl + filled("modlist_scripts_every", L"Contains a script (%1). It runs on every map while this mod is on, the "
                                                          L"game's own missions too, read again when it has changed - logs\\mods.txt "
                                                          L"says it for each map.",
                                 utf8(files));
            else if (!files.empty())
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
        INT_PTR result;
        {
            start_time::Scope timed(start_time::LAUNCHER);   // the player's own time at the launcher: not the start's
            result = g_dialog_box(instance, name, parent, proc, param);
        }
        wait_cursor_launcher_closed();   // the start goes on: the hourglass again (wait_cursor.h)
        return result;
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

}  // namespace

// zoom_view.cpp, as a frame's screen effects are drawn: the build mode's box's line under the pointer (build_mode_hover).
bool mods_build_hover(float screen_w, float screen_h, float out[4]) { return build_mode_hover(screen_w, screen_h, out); }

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

// The script functions of dokeys.lgc's build mode: ModVehicle(int n) (extern 220) the number of the n-th thing of the
// mods in use for it (mods_build_things, 1 the first), 0 when there is none, and ModVehicle(-n) how the n-th is made
// (mods_build_kind); ModVehicles() (221) how many there are; MouseScreenX() and
// MouseScreenY() (222, 223) the cursor on the screen, in the scripts' texts' pixels; ModBoxWidth() (227) the mods' box's
// width in pixels (it follows the names). For the main menu's MODS page
// (game/maps/menu.lgc.patch), the mod folders as logs\mods.txt lists them: ModCount() (224) how many, ModName(int n)
// (225) the n-th's name (1 the first; mod.ini's name= in the language pack's code page, a letter it has not as "?", cut
// with "..." to the page's column: MOD_NAME_LETTERS),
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
        push_int(static_cast<int>(mods_build_things().size()));
        return true;
    }
    if (function == EXTERN_MOUSE_X || function == EXTERN_MOUSE_Y) {
        push_int(static_cast<int>(script_cursor(world, function == EXTERN_MOUSE_X)));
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
            // The page's name column (menu.lgc.patch): from the row's text (CUSTOM_X + 16 = -144 from the picture's centre)
            // to the state's (MODS_STATE_X = 70) are 214 px, 26 letters of the menu font (8 px each, custom_maps.cpp
            // MESSAGE_WIDTH) - the same at every window size, the menu being drawn on the logical 1024 x 768 screen. A
            // longer name - a mod a map brings along has "(with the map ...)" after it - ran over IN USE: it is cut to
            // MOD_NAME_LETTERS with "..." at its end, one letter's gap kept. The whole name is in the launcher's mods
            // window (the picked mod's line under the list); logs\mods.txt names the mod by its folder.
            constexpr size_t MOD_NAME_LETTERS = 25;
            const bool utf8_text = language_codepage() == CP_UTF8;
            size_t letters = 0, cut = std::string::npos;
            for (size_t i = 0; i < text.size(); ++i) {
                if (utf8_text && (static_cast<unsigned char>(text[i]) & 0xc0) == 0x80) continue;   // inside a letter
                if (letters == MOD_NAME_LETTERS - 3) cut = i;
                ++letters;
            }
            if (letters > MOD_NAME_LETTERS) {
                text = text.substr(0, cut);
                while (!text.empty() && text.back() == ' ') text.pop_back();
                text += "...";
            }
            char* p = text.empty() ? const_cast<char*>("") : &text[0];
            reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(world + WORLD_SCRIPT, nullptr, &p);
        } else {
            push_int(!mod ? 0 : mod->off || (!g_enabled && mod->map.empty()) ? 2 : mod->applied ? 1 : 0);
        }
        return true;
    }
    if (n >= BUILD_GROUP_STEP || n <= -BUILD_GROUP_STEP) {   // the box's groups (576): ModVehicle(g * 10000 + k)
        // Any map's script may call it with any number: the size without its sign taken unsigned (-n of the smallest int
        // is itself, a negative group and place, which read before the list), and only a group 1-5's place 1.. counts.
        const unsigned int size = n < 0 ? 0u - static_cast<unsigned int>(n) : static_cast<unsigned int>(n);
        const int g = static_cast<int>((std::min)(size / BUILD_GROUP_STEP, static_cast<unsigned int>(BUILD_GROUPS))),
                  k = static_cast<int>(size % BUILD_GROUP_STEP);
        const std::vector<BuildThing>& things = build_group_things(g);
        if (k == 0) push_int(n > 0 && g < BUILD_GROUPS ? build_group_count(g) : 0);   // how many
        else if (k < 1 || k > static_cast<int>(things.size())) push_int(0);
        else if (n > 0) push_int(things[k - 1].nvid);   // its number
        else push_int(things[k - 1].mod ? mods_build_kind(things[k - 1].nvid) : things[k - 1].nvid == 86 ? 1 : 0);   // how it is made
        return true;
    }
    const std::vector<int> cars = mods_build_things();
    if (n < 0) {   // ModVehicle(-n): how the n-th is made (no number was free for a function of its own)
        push_int(-n <= static_cast<int>(cars.size()) ? mods_build_kind(cars[-n - 1]) : 0);
        return true;
    }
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

const std::map<int, std::string>& mods_kind_colours() {
    static const std::map<int, std::string> none;
    return in_use() ? g_kind_colours_used : none;
}

// Whether a number is a mod's object type now (the palette draws its icon itself).
bool mods_opened_merged() { return g_opened_merged; }
// lan.cpp's match test thread only (603): the game has opened objects.res, with mods or without
bool mods_objects_opened() { return g_objects_opened; }
bool mods_object(int nvid) { return in_use() && g_names.count(nvid) != 0; }

int mods_price(int nvid) {
    if (g_prices.empty() || !in_use() || !g_opened_merged) return -1;
    const auto it = g_prices.find(nvid);
    return it != g_prices.end() ? it->second : -1;
}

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

// The cheat keys' build mode's things (dokeys.lgc's mods' box): the kinds the game's own list makes - its letters are
// the editor's groups GroupTrain... (the engines and cars, Big Stone 351) and GroupUnits (the robots, 086 Mine, 040
// Zeppelin, 545 Pumpkin). The mods' vehicles first, as the box had them alone before (their digits stay), then their
// mines - a type that takes 086's script events (events.tsv: the editor's is_mine, water_spared.h), in whatever group,
// as a mine with no palette row is in GroupMods -, then the rest of their GroupUnits; each in the mods' order.
std::vector<int> mods_build_things() {
    std::vector<int> out = mods_cars(), mines, units;
    for (const ModPaletteObject& m : mods_palette()) {
        if (m.group.compare(0, 10, "GroupTrain") == 0) continue;
        if (mods_events_of(m.nvid) == 86) mines.push_back(m.nvid);
        else if (m.group == "GroupUnits") units.push_back(m.nvid);
    }
    out.insert(out.end(), mines.begin(), mines.end());
    out.insert(out.end(), units.begin(), units.end());
    return out;
}

// How the build mode makes it - as the game's list makes its kind (dokeys.lgc.patch BuildModMake): 1 a mine (086 Mine,
// 't': the player's), 2 a flier, U_Avia (040 Zeppelin, 'y': 140 px up), 3 a thing of the ground, U_Terrain (545
// Pumpkin, 'z': on the ground), 0 the rest (10 px up at the cursor, as the vehicles and the robots).
int mods_build_kind(int nvid) {
    constexpr uint32_t U_TERRAIN = 0x1, U_AVIA = 0x8;
    if (mods_events_of(nvid) == 86) return 1;
    const auto it = g_sprite_types.find(nvid);
    const uint32_t type = it != g_sprite_types.end() ? it->second : 0;
    if (type & U_AVIA) return 2;
    if (type & U_TERRAIN) return 3;
    return 0;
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
// The build mode's clicks kept from the players' input (HandleInput_build): Player vtable slot 6, after player_orders.cpp's
// wrapper, before the network mode's and the probe's (they call this one).
void install_build_mode_input() {
    constexpr uintptr_t PLAYER_HANDLE_INPUT = 0x4758c4 + 6 * 4;
    g_build_input = *reinterpret_cast<BuildInput_t*>(PLAYER_HANDLE_INPUT);
    if (!g_build_input) {
        patch::log("mods: the Player's HandleInput is not there - the build mode's clicks reach the game too");
        return;
    }
    void* wrapper = reinterpret_cast<void*>(&HandleInput_build);
    patch::write(PLAYER_HANDLE_INPUT, &wrapper, 4);
}

void install_mods() {
    g_folder = patch::game_folder();
    g_enabled = read_enabled();
    mods_key::install();
    char test[4] = {}, key[16] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST_MODS_KEY", key, sizeof key)) {
        g_key_switch = key;
        patch::log("mods: test switch LOCOFIX_TEST_MODS_KEY=%s (0: the atlases and shadows made at every start; check: kept ones "
                   "compared with a fresh making; die: the game ends after the first atlas written; touch / older: a mod's picture changed while they "
                   "are made)", key);
    }
    // the zips of mods and maps lying in mods\ and maps\ first, so their mods are merged in this start (mods_zips.h)
    const double reading = start_time::now_ms();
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
    if (g_zips.moves_retried)   // 629: a file just written held a moment (a virus scanner, the indexer)
        patch::log("mods: zip: %u move(s) needed more than one try (a file in it was held a moment) - taken all the same",
                   static_cast<unsigned>(g_zips.moves_retried));
    start_time::add(start_time::MODS, start_time::now_ms() - reading);
    {
        start_time::Scope timed(start_time::MERGE);   // its icon plan counted apart (merge)
        merge();
    }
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

bool mods_numbering_plain() { return g_numbering_plain; }

// 605: a map's script's plain numbers written by name ("plain numbers written by name" above)
namespace {
std::map<std::string, std::map<int, std::string>> g_tables_stand_in;   // a copy's path (lower case) -> the .mods it reads by
}

void mods_map_reads_by(const std::string& copy, const std::map<int, std::string>& table) {
    if (table.empty()) g_tables_stand_in.erase(lower_path(copy));
    else g_tables_stand_in[lower_path(copy)] = table;
}

std::map<int, std::string> mods_map_table(const std::string& map) {
    if (const auto it = g_tables_stand_in.find(lower_path(map)); it != g_tables_stand_in.end()) return it->second;
    std::string table;
    if (map.size() < 5 || !mods_merge::read_file(whole_path(table_of_map(map)), table)) return {};
    return mods_merge::map_table(table);
}

PlainCheck mods_plain_check(const std::string& map, const std::map<int, std::string>& table) {
    PlainCheck out;
    std::string data;
    if (map.size() < 5 || !mods_merge::read_file(whole_path(map.substr(0, map.size() - 4) + ".lgc"), data)) return out;
    for (const auto& [number, id] : table) out.renumbered = out.renumbered || number_now(id) != number;
    for (const mods_merge::PlainNumber& p : mods_merge::plain_type_numbers(data)) {
        const auto it = table.find(p.number);
        out.uses.push_back({p.line, p.number, it == table.end() ? "" : it->second, it == table.end() ? -1 : number_now(it->second)});
    }
    return out;
}

int mods_name_plain(const std::string& map, const std::map<int, std::string>& table, int& left) {
    left = 0;
    if (map.size() < 5) return 0;
    const std::string script = whole_path(map.substr(0, map.size() - 4) + ".lgc");
    std::string data;
    if (!mods_merge::read_file(script, data)) return 0;
    std::vector<mods_merge::NamedPlain> named;
    std::vector<mods_merge::PlainNumber> kept;
    const std::string out = mods_merge::name_plain_numbers(data, table, number_now, &named, &kept);
    left = static_cast<int>(kept.size());
    if (named.empty()) return 0;
    // whole or not at all (a full disk or a kill must not leave the author's script cut short)
    unsigned long error = 0;
    if (!mods_merge::replace_file(script, out, error)) {
        patch::log("mods: %s - its plain numbers not written by name: the file could not be replaced (error %lu), it is as it was",
                   script.c_str(), error);
        return -1;
    }
    for (const mods_merge::NamedPlain& n : named)
        patch::log("mods: %s line %d: %d written by name, %d/*%s*/", map.c_str(), n.line, n.number, n.now, n.id.c_str());
    if (left) patch::log("mods: %s - %d plain numbers its .mods does not name are left as they are", map.c_str(), left);
    return static_cast<int>(named.size());
}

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
