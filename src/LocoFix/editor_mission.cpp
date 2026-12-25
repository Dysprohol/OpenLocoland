// The mission of the map in the editor: its settings, push lines and texts (DEVELOPERS.md "Editor
// mode", MAP_RULES.md 8 and 11).
//
// The script of a mission (<map>.lgc) holds two blocks the editor writes:
//  - "// <editor>" ... "// </editor>" before #include "maps\script\header.lgc": the settings the
//    scripts in maps\script\ read - LEVEL, CUSTOM_MAP, MONEY, the time of day, rain, lightning
//    (NUKE), the text files (OBJECTIVES_FILE ... HISCORES_FILE, BRIEF_HEADER), the player's
//    reinforcement (PLAYER_REINFORCEMENT, player_reinforcement_train[]), the enemy (the patrol
//    points ATA_PATROLn_*, start_trains*[], level_queue_*[], LIMIT_ATACKERS), FACTIONS 1 (the
//    neutrals and the pirates fight by the editor's rules, factions.cpp) and the other settings
//    of the template (music, weather, gammas, AI timings) as they were,
//  - "// <editor main>" ... "// </editor main>" in main()'s iff(1): the SetPushLine calls and the
//    trains' patrols (PatrolEngine on the train found by its first car - TrainPatrol).
// and, in a map whose arrivals the editor runs (the Arrivals panel, below "arrivals"):
//  - "// <editor arrivals>" ... "// </editor arrivals>" after #include "maps\script\header.lgc":
//    ArrivalsTact(), which brings the trains, and ArrivalsLeft(army), the waves still to come,
//  - "// <editor tact>" ... "// </editor tact>" after main()'s TrainsTact(): ArrivalsTact();
// All of them are written anew when the map is saved; the rest of the file is the mission's own
// code and stays as it is. A new map gets the script of the map it was saved from when that one has
// the blocks, otherwise the template's (maps\template\template.lgc, map_tool.py new --script) -
// the settings and the SetPushLine calls read from the old script go into the new blocks. A
// script without the blocks (the campaign) is not changed: its settings are shown and its push
// lines drawn, read-only. A script with the line "// <editor off>" (Mission settings: "The editor
// writes the map's script" unticked) is the author's own: nothing is written into it - blocks, title,
// texts -, also not under a new name or in Run the level's copy, which get it byte for byte.
//
// The texts are the map's files, in the pack's code page in capitals (the fonts have no small letters), at most 44
// characters a line (the briefing's width), CRLF: objectives.txt, win.txt, loose.txt and the
// briefing pages brief.txt, brief2.txt ... listed in brief.lst (with the high scores page,
// hiscores.txt, last when the list had it - the game writes that one); a text the language pack
// has a copy of (SANDBOX's, lang\<code>\maps\SANDBOX) is written to that copy. A map saved as
// maps\<folder>\<folder>.map is on the custom maps page of the menu by itself (custom_maps.cpp),
// with its name as its title: the "// title:" line and BRIEF_HEADER are written as the name in
// capitals on every save (one name; Mission settings shows them read-only).
//
// File > Mission settings... edits all of it in an in-game window (editor_mission_panel.cpp) through
// mission_values / mission_change, which read and check the settings as the old Windows dialog's boxes did
// (apply_fields - the test file of test step M too); each change is a step of the editor's history.
#include "patch.h"
#include "editor_mission.h"
#include "train_types.h"
#include "editor_text.h"
#include "custom_maps.h"
#include "zip_read.h"
#include "mods.h"
#include "editor_vid_colour.h"
#include "target_mark.h"
#include "trigger_mark.h"
#include "water_layers.h"
#include "army_roles.h"
#include "view_walls.h"
#include "map_columns.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <tuple>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <functional>
#include <map>
#include <set>
#include <sstream>

std::vector<TrainPatrol> edit_train_patrols();   // editor_edit.cpp: the trains' patrols of the held level
void edit_message_text(const char* key, const char* english);   // editor_edit.cpp: a message of the status line
void edit_message_line(const std::string& text);                // editor_edit.cpp: a line of the status line
void edit_message_built(const std::function<std::string()>& build);   // editor_edit.cpp: in the pack's language, the log's in English
std::string match_map_switch_note(const std::string& map);       // lan.cpp: MATCH MAP switched on - HOST GAME and the name
bool editor_unsaved_map(const std::string& map);   // editor.cpp: the editor's new map, not saved yet
std::vector<UnitUnlock> edit_place_unlocks(std::vector<UnitUnlock>& unlocks);   // editor_edit.cpp: the factories' places now, the units to write
std::string language_file(const std::string& path);   // language.cpp: the pack's copy of a file
std::string template_read(const std::string& path);   // template_restore.cpp: a template's file, or the copy compiled in
std::vector<int> edit_place_plans(std::vector<FactoryTrain>& plans);   // editor_edit.cpp: the plans' factories now, their armies
std::vector<std::pair<POINT, POINT>> edit_arrival_ways(const std::vector<Arrival>& list);
bool edit_arrival_home(const Arrival& a, int& x, int& y, int& z);   // an attack from the entry: where it waits, off the entry
bool edit_arrival_no_track(const Arrival& a);   // editor_edit.cpp: no rail point at its entry
int edit_push_lines_no_way(POINT* first = nullptr);   // editor_edit.cpp: push lines the game leaves out (no way between the ends)   // editor_edit.cpp: each entry's points in and out
int unit_price(int nvid);   // depot_rows.cpp: a unit's price in a factory
const char* object_name(int nvid);   // editor_panel.cpp: the palette's (the game's) name of an object

int map_water_z();   // editor_edit.cpp: the level of the map's water for WATER_Z, -1 none
unsigned map_drowning_units();   // editor_edit.cpp: the units below the water over them (the preview F)
int map_water_level(int nvid);   // editor_edit.cpp: the level of the map's sheet of a kind (its tiles' VID), -1 none
int map_flood_region(int nvid);  // editor_edit.cpp: the VID of a kind's splash region (752 or 751)
bool map_flood_refuge(int& x, int& y);   // editor_edit.cpp: where the enemy's trains run from the rising water
int map_mine_chances();   // editor_edit.cpp: the mines whose chance is not ALWAYS
std::vector<std::string> map_mod_mines();   // editor_edit.cpp: the mods' mines among them (mod:name)
int map_objects_of(int nvid);   // editor_edit.cpp: the map's objects of a VID
std::string edit_wholes_line(const std::string& names);   // editor_edit.cpp: the wholes the map's own script works
void wholes_script_kinds(const std::string& script, unsigned& editor, unsigned& authors);   // wholes.cpp
int wholes_kind_count();         // wholes.cpp
int wholes_kind_host(int kind);  // wholes.cpp: the VID of a kind of whole
bool wholes_kind_left_to_authors(int kind);   // wholes.cpp: one the authors' code keeps whole (l06's)

namespace {

constexpr int MUSIC_MAX = 30;           // files in a level's music list
constexpr int LINE_WIDTH = 44;          // characters a line of the briefing (menutact.lgc)
constexpr int PATROLS = 10;             // ATA_PATROL0 ... ATA_PATROL9
constexpr const char* TEMPLATE_SCRIPT = "maps\\template\\template.lgc";

// the settings the editor writes as they were read, with the template's values
const char* const SETTINGS[][2] = {
    {"LEVEL", "0"},
    {"MUXI", "0"},
    {"MUXI_NVID", "268"},
    {"CIVIL", "0"},
    {"SQUALL", "1"},
    {"TORNADO", "0"},
    {"QUAKE_DELAY", "0"},
    {"RAIN_ROUND_POWER", "10"},
    {"ENV_SOUND_DAY", "0"},
    {"ENV_SOUND_NIGHT", "126"},
    {"GAMMA1", "0x00000000"},
    {"GAMMA2", "0x0000253f"},
    {"GAMMA3", "0x00715131"},
    {"GAMMA4", "0x001422f1"},
    {"RAIN_GAMMA1", "0x00221400"},
    {"RAIN_GAMMA2", "0x00453934"},
    {"RAIN_GAMMA3", "0x00796259"},
    {"RAIN_GAMMA4", "0x003c25f7"},
    {"AI_REINFORCEMENT", "1"},
    {"RENEW_TIMEOUT", "45"},
    {"FIRSTCONTACTTIME", "15"},
    {"FIRSTATTACKTIME", "30"},
    {"STG_DESTROY_TIME", "20"},
};
// the ones the editor makes itself
const char* const OWN[] = {"CUSTOM_MAP", "MONEY", "START_DAYNIGHT", "RAIN", "NUKE", "OBJECTIVES_FILE",
                           "WIN_FILE", "LOOSE_FILE", "BRIEF_LIST", "BRIEF_HEADER", "HISCORES_FILE",
                           "PLAYER_REINFORCEMENT", "LIMIT_ATACKERS", "ARRIVALS", "UNLOCKS", "UNIT_LIMITS", "ORDERS",
                           "PLANS", "CLEVER_ATTACK", "PRICES", "FACTIONS", "PASS_RED_LIGHTS", "NEUTRAL_TRAINS", "NEUTRAL_TRAINS_NEVER", "FACTIONS_PEACEFUL",
                           "PUSH_LINES",
                           // the routes' points (493): only with a route - off the list a second save of it (or an older
                           // editor's, which keeps it as the author's) had it twice
                           "WAYS",
                           // a train's plan (494): only with a plan, the same reason
                           "STEPS",
                           // written only when set (the weather, the water's level): not on this list they stayed from the
                           // map's last save as "the author's own" and the editor wrote them again - twice in the script, the
                           // old value first (paulevs, Discord 2026-11-27)
                           "RAIN_TYPE", "WATER_Z", "WATER_Z_LOCAL", "PLAYER_SIDE",
                           // the rising water (Mission settings; l15's names and ours)
                           "FLOOD", "FLOOD_FROM", "FLOOD_TO", "FLOOD_START", "FLOOD_TIME", "FLOOD_REPEAT", "FLOOD_RAIN",
                           "FLOOD_NVID", "FLOOD_REGION_NVID", "FLOOD_REGION_Z", "FLOOD_WARNING", "FLOOD_SAVE_X", "FLOOD_SAVE_Y",
                           "FLOOD_FILE", "FLOOD_Z1", "FLOOD_Z2", "FLOOD_SHUT", "FLOOD_ARMY", "FLOOD_GATES",
                           // a car to bring (Mission settings' TRANSPORT)
                           "DELIVERY", "DELIVERY_NVID", "DELIVERY_X", "DELIVERY_Y", "DELIVERY_R", "DELIVERY_LOSE",
                           "DELIVERY_EXIT", "DELIVERY_OPEN", "DELIVERY_LX", "DELIVERY_LY", "DELIVERY_TX", "DELIVERY_TY", "DELIVERY_TZ", "DELIVERY_UX",
                           "DELIVERY_UY", "DELIVERY_NEAR", "DELIVERY_SHOW", "DELIVERY_DROP", "DELIVERY_CARGO",
                           // how the mission ends (Mission settings' WIN CONDITIONS), each only when not as before
                           "WIN_BEAT_ENEMY", "LOSE_EVERYTHING", "WIN_WHEN_ALL", "LOSE_WHEN_ALL", "GOALS_SHOWN", "GOAL_BEAT",
                           "GOAL_CAR", "GOAL_EVERYTHING", "GOAL_CAR_LOST", "WIN_SURVIVE", "GOAL_SURVIVE", "WIN_DESTROY_ALL", "GOAL_DESTROY_ALL",
                           "WIN_TARGETS", "GOAL_TARGETS", "LOSE_TARGETS", "GOAL_DEFEND", "WIN_CAPTURE", "GOAL_CAPTURE",
                           // the pumpkins' limit (Mission settings; 0: they do not spread)
                           "TYKVA_COUNT",
                            // a match map (Mission settings' MULTIPLAYER; written only when on)
                            "PVP_MAP", "PVP_MONEY",
                            // written only when on (a match map's units, the pumpkins sown, an arrival's fights) - off this
                            // list a reload kept the old line as the author's own, written after the editor's: the old
                            // value won (635)
                            "PVP_UNITS", "PUMPKINS_SOW", "FIGHTS",
                            // where the view starts (Mission settings' START VIEW; written only when chosen)
                            "START_VIEW_X", "START_VIEW_Y",
                            // the day's parts and the light's change (WORLD's EACH LASTS, CHANGE OF LIGHT; written only
                            // when not the game's)
                            "TIME1", "TIME2", "TIME3", "TIME4", "TIME_CHANGE"};
constexpr int POSTS = 10;               // ATA_STAND0 ... ATA_STAND9

// the train types of TrainsTactDeclares.lgc (ATT_<size>_<kind>)
const char* const SIZES[] = {"LIGHT", "MEDIUM", "HARD", "VERY_HARD", "DIFF", "DEFENCE"};
const char* const KINDS[] = {"GUN", "MORTAIR", "ROCKET", "AIR", "FIRE", "DESANT"};

struct Mission {
    std::wstring title, header;
    int money = 0, daytime = 1, reinforcements = 1;
    // the weather (daynight.lgc, environmenttact.lgc): RAIN 0 none, 1 now and then (it comes and goes,
    // about 30 s each), 2 all the time - daynight.lgc's comment has 1 and 2 the other way round, its
    // code does this -, of the kind RAIN_TYPE: 0 rain, 1 snow, 2 clouds, 3 storm clouds, 4 meteorites
    int rain = 0, weather = 0;
    bool nuke = false;   // lightning: in a clear sky (RAIN 0), else only while rain (not snow ...) falls
    // the player's side: 0 the game's green, 1 the enemy's red, 2 the neutrals' yellow, 3 the pirates' black - the
    // colours of army 0 and of that army swapped (PLAYER_SIDE; armyside.lgc's SetPlayerSide, called in main()'s
    // block); the player stays army 0
    int side = 0;
    std::string train = "5";   // the reinforcement's VIDs
    std::vector<EnemyTrain> start;
    FactoryState factories;   // the enemy's queue (level_queue_*), the units that come later, the unit limits
    std::wstring objectives, win, lose;
    std::vector<std::wstring> brief;
    // the files the texts were read from (the script's OBJECTIVES_FILE ... BRIEF_LIST, else the map folder's): a
    // custom map whose script has no editor blocks gets its texts written back there (texts_into_own_files)
    std::string objectives_file, win_file, lose_file;
    std::vector<std::string> brief_files;
    bool scores_page = false;   // brief.lst ends with the high scores page (hiscores.txt)
    std::map<std::string, std::string> settings;   // SETTINGS as read
    // the level's music: the files of music\ (mus08.ogg ...) it plays in turn, from the first; none: silence
    std::vector<std::string> music = {"mus08.ogg", "mus07.ogg"};
    std::vector<std::pair<std::string, std::string>> extra;   // other defines of the block
    std::vector<int> plan_armies;   // writing: the army of each plan entry's factory (mission_save)
    Flood flood;   // the rising water (editor_mission.h)
    Delivery delivery;   // a car to bring (editor_mission.h)
    EndRules end;        // how the mission ends (editor_mission.h)
    // the pumpkins (ai_default_event.lgc's TYKVA_COUNT, editor_mission.h): they sow seeds while fewer than the limit
    // are on the map; not spreading is TYKVA_COUNT 0 (the limit is kept for YES again while the window is open). Off
    // unless the author turns them on (the maintainer's word of 2026-12-03), as the fliers start at none.
    bool pumpkins = false;
    int pumpkin_limit = PUMPKINS_DEFAULT;
    Pvp pvp;   // a match map (editor_mission.h): the settings block and the script's match blocks carry it only when on
    // where the view starts (START VIEW): the map maker's point, the middle of the first view (map pixels, y as the
    // camera's); none - the HEAD's camera, where the view stood at the save, as every map before had it
    bool view = false;
    int view_x = 0, view_y = 0;
    // the day's four parts (daynight.lgc's TIME1-TIME4) and the light's change (TIME_CHANGE): the script's values (ms)
    // as written, "" the game's (5 minutes, 30 s) - editor_mission.h DAY_PART_MS
    std::string day_part[4], day_fade;
    // set in the script's own code, outside the editor's block (an author's #define above it or after header.lgc):
    // the rows show those values and change nothing, the block writes no line of them (it would be a second #define)
    bool day_own = false;
};

Mission g_mission;
Pvp g_pvp_loaded;   // the match settings as loaded (after the defaults were taken): a save of a map without
bool g_pvp_loaded_valid = false;   // editor blocks writes them into the author's script only when they changed
std::vector<int> g_pvp_baked;   // the hit factories' lists of an author's match map (mission_pvp_bake)
bool g_pvp_baked_valid = false;
std::vector<PushLine> g_lines, g_script_lines;
std::vector<WallPoints> g_walls, g_script_walls;   // view walls: the editor block's, the script's own (shown)
std::vector<long> g_script_wall_numbers;           // the script's own walls' numbers: the editor's are written past them
std::vector<TrainPatrol> g_patrols;   // read from main()'s block; written from the held level's trains
bool g_managed = false;
std::string g_map;   // the map the mission was read from or saved with
ArrivalsState g_arrivals;
int g_arrivals_refusal = 0;   // why the script cannot run arrivals: 0 it can, 1 no editor blocks, 2 no TrainsTact();
// The author's own script (Mission settings: "The editor writes the map's script" unticked, kept in the
// script as the line OWN_MARK): a save writes nothing into it - no blocks, no title, no texts -, and a
// save under a new name or Run the level's copy gets it byte for byte (own_script_save).
bool g_own_script = false;
const char OWN_MARK[] = "// <editor off>";
const char OWN_LINE[] = "// <editor off> the map editor does not write this script (Mission settings: "
                        "\"The editor writes the map's script\" unticked; delete this line to let it)";

// ---- text ----

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

std::string upper(std::string s) {   // ASCII only: the script's names (ATT_...) and a folder's name; a pack's text: ui_upper
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

bool starts_with(const std::string& s, const char* prefix) { return s.compare(0, std::strlen(prefix), prefix) == 0; }

// The part of a line before a // comment (not inside quotes).
std::string code_of(const std::string& line) {
    bool quoted = false;
    for (size_t i = 0; i + 1 < line.size(); ++i) {
        if (line[i] == '"') quoted = !quoted;
        if (!quoted && line[i] == '/' && line[i + 1] == '/') return line.substr(0, i);
    }
    return line;
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find('\n', start);
        std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return lines;
}

std::string read_file(const std::string& path) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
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
    if (f == INVALID_HANDLE_VALUE) {
        patch::log("mission: %s could not be written (error %lu)", path.c_str(), GetLastError());
        return false;
    }
    DWORD written = 0;
    const bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                                     written == data.size());
    CloseHandle(f);
    return ok;
}

bool exists(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// A script's size and CRC-32 for LocoFix.log (a test compares the file before and after a save).
std::string file_stamp(const std::string& data) {
    char out[48];
    std::snprintf(out, sizeof out, "%u bytes, CRC-32 %08X", static_cast<unsigned>(data.size()),
                  static_cast<unsigned>(zipfile::crc32(data)));
    return out;
}

// The line OWN_MARK, anywhere in a script, makes it the author's own.
bool own_mark(const std::string& line) { return starts_with(trim(line), OWN_MARK); }
bool has_own_mark(const std::string& text) {
    for (const std::string& line : split_lines(text))
        if (own_mark(line)) return true;
    return false;
}
// The script without its OWN_MARK lines, every other line as it was (its line end too).
std::string without_own_mark(const std::string& text) {
    std::string out;
    for (size_t a = 0; a < text.size();) {
        size_t b = text.find('\n', a);
        b = b == std::string::npos ? text.size() : b + 1;
        if (!own_mark(text.substr(a, b - a))) out += text.substr(a, b - a);
        a = b;
    }
    return out;
}
// The script with OWN_LINE first (a script that has the mark stays as it is).
std::string with_own_mark(const std::string& text) {
    if (has_own_mark(text)) return text;
    return std::string(OWN_LINE) + (text.empty() || text.find("\r\n") != std::string::npos ? "\r\n" : "\n") + text;
}

// A map's texts are in the code page of the language pack they are written with (language.ini:
// 1250 Polish and Hungarian, 1251 Russian, 1252 English and German), the one its fonts draw.
std::wstring from_pack(const std::string& s) { return ui_wide(s); }
std::string to_pack(const std::wstring& w) { return ui_narrow(w); }

std::wstring upper(std::wstring w) {
    if (!w.empty()) CharUpperBuffW(&w[0], static_cast<DWORD>(w.size()));
    return w;
}

// A file of the game in the pack's code page as the text of an edit box (CRLF lines, no trailing line
// end): the pack's copy when it has one, as the game reads it (SANDBOX's texts in lang\<code>\maps).
std::wstring read_text(const std::string& path) {
    std::wstring out;
    for (const std::string& line : split_lines(read_file(language_file(path)))) out += from_pack(line) + L"\r\n";
    while (out.size() >= 2 && out.compare(out.size() - 2, 2, L"\r\n") == 0) out.erase(out.size() - 2);
    return out;
}

// The lines of a text in capitals, each at most LINE_WIDTH characters (broken between words).
std::vector<std::wstring> wrapped(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring t = upper(text);
    size_t start = 0;
    while (start <= t.size()) {
        size_t end = t.find(L'\n', start);
        std::wstring line = t.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        while (static_cast<int>(line.size()) > LINE_WIDTH) {
            size_t cut = line.rfind(L' ', LINE_WIDTH);
            if (cut == std::wstring::npos || cut == 0) cut = LINE_WIDTH;
            out.push_back(line.substr(0, cut));
            line = line.substr(cut == static_cast<size_t>(LINE_WIDTH) && line[cut] != L' ' ? cut : cut + 1);
        }
        out.push_back(line);
        if (end == std::wstring::npos) break;
        start = end + 1;
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

std::string text_file(const std::wstring& text) {
    std::string out;
    for (const std::wstring& line : wrapped(text)) out += to_pack(line) + "\r\n";
    return out;
}

// A title or header for the menu font and the script: capitals, ASCII, no quotes - the same in
// every language pack (the custom maps page lists the maps of every language). Polish, German
// and Hungarian letters lose their marks, Cyrillic is written in Latin letters.
std::string ascii_upper(const std::wstring& text, size_t length) {
    // the letters by their code points, so that no editor or tool can encode them twice again (632: from 4cb9d8da up
    // to v0.2.15-beta.4 this table and the letters below were text passed through cp1250 twice)
    static const wchar_t FROM[] = L"\u0104\u0106\u0118\u0141\u0143\u00D3\u015A\u0179\u017B"   // Polish
                                  L"\u00C4\u00D6\u00DC\u00C1\u00C9\u00CD\u00DA\u0150\u0170"   // German, Hungarian
                                  L"\u010C\u010E\u011A\u0147\u0158\u0160\u0164\u016E\u00DD\u017D";  // Czech
    static const char* const TO[] = {"A", "C", "E", "L", "N", "O", "S", "Z", "Z",
                                     "AE", "OE", "UE", "A", "E", "I", "U", "O", "U",
                                     "C", "D", "E", "N", "R", "S", "T", "U", "Y", "Z"};
    static_assert(sizeof FROM / sizeof FROM[0] - 1 == sizeof TO / sizeof TO[0], "a name for every letter of FROM");
    static const char* const CYRILLIC[] = {"A", "B", "V", "G", "D", "E", "ZH", "Z", "I", "Y", "K", "L", "M", "N", "O", "P",
                                           "R", "S", "T", "U", "F", "KH", "TS", "CH", "SH", "SHCH", "", "Y", "", "E",
                                           "YU", "YA"};   // U+0410 ... U+042F
    std::string out;
    for (wchar_t c : upper(text)) {
        const wchar_t* p = std::wcschr(FROM, c);
        if (c == L'\u00DF') out += "SS";
        else if (c == L'\u0401') out += "YO";
        else if (c >= L'\u0410' && c <= L'\u042F') out += CYRILLIC[c - L'\u0410'];
        else if (p && c) out += TO[p - FROM];
        else if (c >= 32 && c < 127 && c != L'"' && c != L'\\') out += static_cast<char>(c);
        if (out.size() >= length) break;
    }
    if (out.size() > length) out.resize(length);
    return trim(out);
}

std::string unquote(const std::string& v) {
    std::string s = trim(v);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\') ++i;
        out += s[i];
    }
    return out;
}

std::string quoted_path(const std::string& path) {
    std::string out = "\"";
    for (char c : path) out += c == '\\' ? std::string("\\\\") : std::string(1, c);
    return out + "\"";
}

// The music of a level (music0 and music1 of the script: initdefault.lgc plays music0 when the level
// starts, gametact.lgc the other each time one ends, so the two take turns): a file of music\, its
// name in a setting written as the script has it ("music\\mus08.ogg").
std::string music_name(const std::string& setting) {
    const std::string path = unquote(setting);
    const size_t slash = path.find_last_of("\\/");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string music_setting(const std::string& name) { return quoted_path("music\\" + name); }

bool music_name_ok(const std::string& name);

// The music of a script: MUSIC_FILES and MUSIC_FILE0 ... of the editor's block (a list of any length,
// none too), else the authors' music0 and music1 (the template's mus08 and mus07 when it has none) -
// the form every map had before 2026-11-05, read as a list of the two.
std::vector<std::string> music_of(const std::map<std::string, std::string>& defines) {
    std::vector<std::string> out;
    auto name_of = [&](const std::string& key) {
        auto it = defines.find(key);
        if (it == defines.end() || it->second.empty() || it->second[0] != '"') return std::string();
        const std::string name = music_name(it->second);
        return music_name_ok(name) ? name : std::string();
    };
    auto files = defines.find("MUSIC_FILES");
    if (files != defines.end()) {
        const long n = std::strtol(files->second.c_str(), nullptr, 0);
        for (long i = 0; i < n && i < MUSIC_MAX; ++i) {
            const std::string name = name_of("MUSIC_FILE" + std::to_string(i));
            if (!name.empty()) out.push_back(name);
        }
        return out;
    }
    for (const char* key : {"music0", "music1"}) {
        const std::string name = defines.count(key) ? name_of(key) : std::string(key[5] == '0' ? "mus08.ogg" : "mus07.ogg");
        if (!name.empty()) out.push_back(name);
    }
    return out;
}

bool music_name_ok(const std::string& name) {
    if (name.size() < 5 || name.size() > 40 || name.compare(name.size() - 4, 4, ".ogg") != 0) return false;
    for (char c : name)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-' && c != '.') return false;
    return true;
}

// An object type for the script: its number, and for a mod's type its name in a comment after it
// ("1300/*gear-car:platform*/"), which mods.cpp puts right as the game opens the script on another computer.
std::string vid_ref(int nvid) {
    const std::string id = mods_id(nvid);
    return std::to_string(nvid) + (id.empty() ? "" : "/*" + id + "*/");
}

int to_int(const std::string& s, int fallback = 0);

// A day's part or the light's change in whole seconds: the script's ms, the game's for none (or one not a number).
int day_seconds(const std::string& ms, int game_ms) {
    const int v = to_int(ms, -1);
    return (v > 0 ? v : game_ms) / 1000;
}
// ... and written: "" (no line) when it is the game's.
std::string day_ms_of(int seconds, int game_ms) { return seconds * 1000 == game_ms ? std::string() : std::to_string(seconds * 1000); }

int to_int(const std::string& s, int fallback) {
    std::string t = trim(s);
    if (t.empty()) return fallback;
    const size_t c = t.find("/*");   // a mod's type by name (vid_ref): the number it has here
    if (c != std::string::npos && c > 0 && t.size() >= c + 4 && t.compare(t.size() - 2, 2, "*/") == 0 &&
        t.find(':', c) != std::string::npos)
        return mods_number(t.substr(c + 2, t.size() - c - 4));
    char* end = nullptr;
    const long v = std::strtol(t.c_str(), &end, 0);
    return end && *end == '\0' ? static_cast<int>(v) : fallback;
}

// ---- the script ----

struct Parsed {
    std::map<std::string, std::string> defines;
    std::vector<std::string> define_order;
    std::map<std::string, std::vector<std::string>> arrays;
    std::string title;
};
Parsed g_parsed;   // the settings' block of the map's script as it was loaded, with the script's own
                   // train types (int this_trainNN[]) wherever they stand in it

void parse_line(const std::string& raw, Parsed& p) {
    const std::string line = trim(raw);
    if (starts_with(line, "// title:")) {
        p.title = trim(line.substr(9));
        return;
    }
    const std::string code = trim(code_of(line));
    if (starts_with(code, "#define")) {
        const std::string rest = trim(code.substr(7));
        const size_t space = rest.find_first_of(" \t");
        const std::string name = rest.substr(0, space);
        if (name.empty()) return;
        if (!p.defines.count(name)) p.define_order.push_back(name);
        p.defines[name] = space == std::string::npos ? "" : trim(rest.substr(space));
    } else if (starts_with(code, "int ")) {
        const size_t bracket = code.find('['), open = code.find('{'), close = code.find('}');
        if (bracket == std::string::npos || open == std::string::npos || close == std::string::npos || close < open) return;
        const std::string name = trim(code.substr(4, bracket - 4));
        std::vector<std::string> items;
        std::string item;
        for (size_t i = open + 1; i <= close; ++i) {
            if (code[i] == ',' || i == close) {
                if (!trim(item).empty()) items.push_back(trim(item));
                item.clear();
            } else {
                item += code[i];
            }
        }
        p.arrays[name] = items;
    }
}

// The comment after a line's SetPushLine call when its panel says it belongs to no building
// (PushLine::no_building): the engine reads the call alone, the editor reads the comment back.
const char* const NO_BUILDING_MARK = "// no building's line";

bool parse_push_line(const std::string& raw, PushLine& out) {
    const std::string code = code_of(raw);
    const size_t at = code.find("SetPushLine");
    if (at == std::string::npos) return false;
    const size_t open = code.find('(', at);
    if (open == std::string::npos) return false;
    int v[5];
    if (std::sscanf(code.c_str() + open, "( %d , %d , %d , %d , %d )", &v[0], &v[1], &v[2], &v[3], &v[4]) != 5) return false;
    out = {v[0], v[1], v[2], v[3], v[4]};
    out.no_building = raw.find(NO_BUILDING_MARK) != std::string::npos ? 1 : 0;   // the comment push_block writes
    return true;
}

// A line `#define VIEW_WALL<n> "x,y;..."` read as view_walls.cpp reads it as the level loads (the same rules: a
// wall the game leaves out the editor does not show either).
bool parse_view_wall(const std::string& raw, long& index, WallPoints& out) {
    const std::string code = trim(code_of(raw));
    if (!starts_with(code, "#define")) return false;
    const std::string rest = trim(code.substr(7));
    const size_t space = rest.find_first_of(" \t");
    if (space == std::string::npos || !view_walls::wall_define(rest.substr(0, space), index)) return false;
    view_walls::Wall wall;
    std::string why;
    if (!view_walls::read_wall(trim(rest.substr(space)), wall, why)) {
        patch::log("mission: %s not shown - %s", rest.substr(0, space).c_str(), why.c_str());
        return false;
    }
    out.clear();
    for (const view_walls::Point& q : view_walls::wall_points(wall)) out.push_back({q.x, q.y});
    return true;
}

struct Blocks {
    int open = -1, close = -1, main_open = -1, main_close = -1;
    int arrivals_open = -1, arrivals_close = -1, tact_open = -1, tact_close = -1;
    int goals_open = -1, goals_close = -1;   // how the mission ends (goals_block), when not as before
    int triggers_open = -1, triggers_close = -1;   // the triggers (triggers_block), on a map with one
    // the script's own match branch (sandbox's #ifdef PVP: PvpTact(); ... return;), which never reaches the editor's tact:
    // its PvpTact(); line outside the editor's match block, and the triggers' call after it (TRIGGERS_PVP_OPEN)
    int own_pvp_tact = -1, pvp_trig_open = -1, pvp_trig_close = -1;
    int pvp_open = -1, pvp_close = -1, pvp_tact_open = -1, pvp_tact_close = -1;  // a match map (MULTIPLAYER)
    int menu_end = -1;   // the first if( !MenuEnd() ) after the editor main block: the match branch goes before it
    int header = -1, trains_tact = -1;   // #include "maps\script\header.lgc", the first TrainsTact(); after it
    bool found() const { return open >= 0 && close > open && main_open >= 0 && main_close > main_open; }
    bool arrivals() const { return arrivals_open >= 0 && arrivals_close > arrivals_open && tact_open >= 0 && tact_close > tact_open; }
};

Blocks find_blocks(const std::vector<std::string>& lines) {
    Blocks b;
    bool in_pvp = false;   // inside the editor's match block (pvp_runner: a PvpTact(); of its own)
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string t = trim(lines[i]);
        if (starts_with(t, "// <editor pvp triggers>")) b.pvp_trig_open = i;
        else if (starts_with(t, "// </editor pvp triggers>")) b.pvp_trig_close = i;
        else if (starts_with(t, "// <editor pvp>")) in_pvp = true;
        else if (starts_with(t, "// </editor pvp>")) in_pvp = false;
        if (!in_pvp && b.own_pvp_tact < 0 && trim(code_of(t)) == "PvpTact();") b.own_pvp_tact = i;
        if (starts_with(t, "// <editor>")) b.open = i;
        else if (starts_with(t, "// </editor>")) b.close = i;
        else if (starts_with(t, "// <editor main>")) b.main_open = i;
        else if (starts_with(t, "// </editor main>")) b.main_close = i;
        else if (starts_with(t, "// <editor arrivals>")) b.arrivals_open = i;
        else if (starts_with(t, "// </editor arrivals>")) b.arrivals_close = i;
        else if (starts_with(t, "// <editor tact>")) b.tact_open = i;
        else if (starts_with(t, "// </editor tact>")) b.tact_close = i;
        else if (starts_with(t, "// <editor goals>")) b.goals_open = i;
        else if (starts_with(t, "// </editor goals>")) b.goals_close = i;
        else if (starts_with(t, "// <editor triggers>")) b.triggers_open = i;
        else if (starts_with(t, "// </editor triggers>")) b.triggers_close = i;
        else if (starts_with(t, "// <editor pvp tact>")) b.pvp_tact_open = i;
        else if (starts_with(t, "// </editor pvp tact>")) b.pvp_tact_close = i;
        else if (starts_with(t, "// <editor pvp>")) b.pvp_open = i;
        else if (starts_with(t, "// </editor pvp>")) b.pvp_close = i;
        const std::string code = trim(code_of(t));
        if (b.header < 0 && starts_with(code, "#include") && lstrcmpiA(code.c_str(), "#include \"maps\\script\\header.lgc\"") == 0)
            b.header = i;
        else if (b.header >= 0 && b.trains_tact < 0 && code == "TrainsTact();") b.trains_tact = i;
        else if (b.main_close >= 0 && b.menu_end < 0 && code == "if( !MenuEnd() )") b.menu_end = i;
    }
    return b;
}

std::string type_name(const std::string& token) {   // ATT_LIGHT_GUN -> light_gun
    std::string t = starts_with(token, "ATT_") ? token.substr(4) : token;
    for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return t;
}

// A train type of the dialog as the script writes it: a name of TrainsTactDeclares.lgc or a number.
bool type_token(const std::string& text, std::string& token) {
    std::string t = upper(trim(text));
    if (!t.empty() && (std::isdigit(static_cast<unsigned char>(t[0])) != 0)) {
        token = std::to_string(to_int(t, -1));
        return to_int(t, -1) >= 0;
    }
    if (!starts_with(t, "ATT_")) t = "ATT_" + t;
    for (const char* size : SIZES)
        for (const char* kind : KINDS)
            if (t == std::string("ATT_") + size + "_" + kind) {
                token = t;
                return true;
            }
    return false;
}

int patrol_of(const std::string& task) {   // ATA_PATROL3 or 23 -> 3; -1 otherwise
    if (starts_with(task, "ATA_PATROL") && task.size() == 11 && std::isdigit(static_cast<unsigned char>(task[10])))
        return task[10] - '0';
    const int n = to_int(task, -1);
    return n >= 20 && n < 20 + PATROLS ? n - 20 : -1;
}

void read_trains(const Parsed& p, Mission& m) {
    auto define_int = [&](const std::string& name) {
        auto it = p.defines.find(name);
        return it == p.defines.end() ? 0 : to_int(it->second);
    };
    auto array = [&](const char* name) {
        auto it = p.arrays.find(name);
        return it == p.arrays.end() ? std::vector<std::string>() : it->second;
    };
    auto patrol = [&](EnemyTrain& t, const std::string& task) {
        const int k = patrol_of(task);
        if (k < 0) return;
        const std::string n = "ATA_PATROL" + std::to_string(k) + "_";
        t.patrol = true;
        t.x1 = define_int(n + "X1");
        t.y1 = define_int(n + "Y1");
        t.x2 = define_int(n + "X2");
        t.y2 = define_int(n + "Y2");
    };
    const auto types = array("start_trains"), tasks = array("start_trains_task"), xs = array("start_trains_x"),
               ys = array("start_trains_y"), renew = array("start_trains_renew"), raid = array("start_trains_random_task");
    for (size_t i = 0; i < types.size() && to_int(types[i], 0) != -1; ++i) {
        EnemyTrain t;
        t.type = types[i];
        if (i < xs.size()) t.x1 = to_int(xs[i]);
        if (i < ys.size()) t.y1 = to_int(ys[i]);
        if (i < renew.size()) t.renew = to_int(renew[i]) != 0;
        if (i < raid.size()) t.raid = (std::max)(0, to_int(raid[i]));
        if (i < tasks.size()) patrol(t, tasks[i]);
        m.start.push_back(t);
    }
}

// ---- arrivals ----
//
// The Arrivals panel's trains (editor_mission.h), in the settings' block as a column each:
//   before TrainsTactDeclares.lgc  #define ARRIVALS <n>, a train of its own cars as the authors
//                                  redefine a template (int this_trainNN[]={...,0}; NN a type no
//                                  template has: the ones digit 4, 6, 7 or 8 - 5 depends on the
//                                  difficulty, 9 is a defence train -, the tens digit the kind the
//                                  AI treats it as: 1x mortars, 2x rockets, 3x airships, 5x flame,
//                                  6x landing, 7x the super weapons, 0x the rest), the posts and
//                                  patrols of the enemy's ones (ATA_STANDn_X/Y, ATA_PATROLn_X1 ...
//                                  _Y2, numbered after the start trains' and the queue's patrols)
//   after it                       int arrival_army[]  0-3
//                                      arrival_type[]  the train type (arr_gettype)
//                                      arrival_x/y/z[] the entry: a rail point, screen x, y, its z
//                                      arrival_first[], arrival_every[], arrival_times[]  s, s, waves
//                                      arrival_if[], arrival_if_n[]  the condition (ArrivalIf),
//                                      arrival_or[]  1: it brings the wave earlier, 0: only then
//                                      arrival_task[]  the enemy's ATA_..., -1 none, -2 drive to,
//                                                      -3 patrol (drive to, then to and fro), -8 the
//                                                      cargo; the fights (ArrivalFight): -4 a target,
//                                                      -6 attacks from the entry, -7 guards a point, -9
//                                                      attacks from a point - with them, and only then,
//                                                      #define FIGHTS <n> (the slots), arrival_radius[]
//                                                      (a guard's), arrival_tvid[] (a target's VID) and
//                                                      the slots fight_unit/arrival/army/state/target[]:
//                                      arrival_to_x/y/z[]  the point (screen, its height)
//                                      arrival_to2_x/y[]  a patrol's other end (screen)
//                                      arrival_unit[]  the last train on its way to a patrol
//                                      arrival_raid[]  the enemy's raids, s; arrival_msg[]  0/1
//                                      arrival_done[], arrival_last[]  the waves that came, when
//                                      arrival_part[], arrival_car[]  a train under way: its cars made, the last
//                                      arrival_head[]  its first car made; arrival_at_x/y[]  where the
//                                      last one was made; arrival_since[]  when it last got a car
//                                      (while a wave waits at a blocked entry: when it began, + 1)
//                                      arrival_in_x/y[]  a rail point a car's length in from an entry
//                                      past the edge, on the way into the map; arrival_out_x/y[]  a
//                                      point 8 px out along its other link, 0,0 where the track ends
//                                      there (map points, as Create takes them; all 0 for an entry on
//                                      the map); arrival_rev[]  1 while a train is made from its last
//                                      car (no out point: too little track out of the map)
// each with a 0 after the last column (an array is never empty). The runner is the script's block
// "// <editor arrivals>" (ARRIVALS_RUNNER: the same in every map, so a map exported to another game
// runs as it is), called from the block "// <editor tact>" after main()'s TrainsTact().

// A line of the runner only a map whose car to bring leaves its cargo gets (arrivals_runner): every other map keeps
// the runner it had, byte for byte. FIGHT: a line only a map with an arrival of the runner's fights gets (an arrival
// that guards a point, attacks or attacks a target, or the enemy's that drives to a point: arrival_fight_task); NOFIGHT:
// a line only the other maps get - the one a FIGHT line stands in for.
#define FIGHT "\x02"
#define NOFIGHT "\x03"
#define TRIGGER "\x04"   // TRIGGER: a line only a map with triggers gets (triggers_block has TriggerDone)
#define WAY "\x08"       // WAY: a line only a map with a train's route gets (routes_on); NOWAY: the line one stands in for
#define NOWAY "\x0e"
#define PLAN "\x0f"       // PLAN: a line only a map with a train's plan of two steps or more gets (plans_on, 494); NOPLAN:
#define NOPLAN "\x10"     // the line one stands in for
#define LEVEL "\x07"     // LEVEL: a line only a map whose arrival or factory plan asks the game's level gets (570)
#define CARGO ""
#define FIRES "\x05"     // a line only a map with a train firing at a point gets (498)
#define NOFIRES "\x06"   // a line only the other maps get - the one a FIRES line stands in for
#define FIRES_NOPLAN "\x11"   // a line only a map with a fire at a point and no plan gets (637: PlanSay for the fire lines)
const char* const ARRIVALS_RUNNER[] = {
    "// ArrivalsTact() brings the trains of the arrays arrival_*[] (the settings' block above), once a",
    "// second: a wave comes when its time is there (the first after arrival_first s, the next ones",
    "// arrival_every s after the one before, arrival_times of them or without end) and its condition",
    "// holds - or, with arrival_or, also earlier when the condition holds; a train the player pays for",
    "// comes only while the money is there and is paid as it starts to come. It waits while a train",
    "// stands on its entry's track or the AI has its 16 trains. Its cars are made as StartCreateTrain",
    "// makes a train - each by Create on an occupied place, where the engine lays it on the nearest free",
    "// track and couples it -, the first on the entry's rail point, each next one on the place of the",
    "// last one, so the engine lays it behind the last car and the train keeps its order (ArrivalTry);",
    "// the panel's first car comes into the map first, whatever the entry (ArrivalNext).",
    "// The train gets its order once all its cars are in it: the enemy's goes to the AI (TrainsTact) with",
    "// its task, the others' first car gets the order to drive to arrival_to. An arrival without its",
    "// entry (0,0) never comes.",
    "// ArrivalsLeft(army): the waves of an army still to come.",
    "// RemoveCar(unit): LocoFix takes a car away as Destroy does but with the script's events off, so a car",
    "// of a train being made that did not couple goes unseen (restart.cpp).",
    "extern RemoveCar(int unit) 218;",
    "// EntryTrain(x,y,reach): LocoFix walks the rails from the entry's point (x, y: screen) both ways as far as",
    "// reach px of track and gives the first car standing there, 1+VID*4+army, or 0 when the way is free.",
    "extern EntryTrain(int x,int y,int reach) 150;",
    "// PlayerOrder(unit,reset): 1 when a player has given the train of car `unit` an order of their own since the runner",
    "// gave it its own (reset 1: from now on, 0 returned). LocoFix reads it from the players' input and a network match's",
    "// commands alone (player_orders.cpp), so the engine's own moves and the runner's orders never count.",
    "extern PlayerOrder(int unit,int reset) 180;",
    CARGO "// The cargo of the car to bring (the TRANSPORT page's WHEN DESTROYED: IT LIES; the block \"// <editor tact>\"",
    CARGO "// keeps them): cargo_lies while it lies on the track at cargo_x, cargo_y, cargo_z (map point, as Create takes",
    CARGO "// it), cargo_drops the times it was dropped.",
    CARGO "int cargo_lies=0,cargo_x=0,cargo_y=0,cargo_z=0,cargo_drops=0;",
    "// ArmyVidBase (armies.lgc, ARMY_VID_BASE): a mod's locomotive is a train too; a game without it (v0.2.15-beta.4)",
    "// counts the game's types, as its own editor wrote.",
    "ArrivalTrains(int army)",
    "{",
    "#ifdef ARMY_VID_BASE",
    "  return ArmyVidBase(5,army)+ArmyVidBase(10,army)+ArmyVidBase(97,army);",
    "#else",
    "  return ArmyVid(5,army)+ArmyVid(10,army)+ArmyVid(97,army);",
    "#endif",
    "}",
    "// \"The player\" is the first player's army, \"the enemy\" its enemies, \"neutral\" an army nobody controls",
    "// (armies.lgc: the map's roles).",
    "// MissionIf(c,n): the condition c (the editor's list: 1 the player has no train, 2 fewer than n,",
    "// 3 fewer units than n, 4 no factory, 5 a neutral factory stands, 6 the enemy has fewer trains than",
    "// n, 7 fewer of the AI's trains attack than n, 8 the player has n money, 9 1 and 5, 10 no locomotive",
    "// and a factory of the player's, 11 more trains than n), 0 always.",
    "MissionIf(int c,int n)",
    "{",
    "  int k,m;",
    "  if( c==1 )",
    "    return ArrivalTrains(PlayerArmy(0))==0;",
    "  if( c==2 )",
    "    return ArrivalTrains(PlayerArmy(0))<n;",
    "  if( c==3 )",
    "    return PlayerUnits(PlayerArmy(0))<n;",
    "  if( c==4 )",
    "    return PlayerVid(102)==0;",
    "  if( c==5 )",
    "    return NobodysVid(102)>0;",
    "  if( c==6 )",
    "  {",
    "    m=0;",
    "    for( k=0; k<ARMIES; k++ )",
    "      if( ArmyIsFoe(PlayerArmy(0),k) )",
    "        m=m+ArrivalTrains(k);",
    "    return m<n;",
    "  }",
    "  if( c==7 )",
    "  {",
    "    m=0;",
    "    for( k=0; k<ARR_LENGTH; k++ )",
    "      if( ai_trains[k] && ai_trains_task[k]/10==1 )",
    "        m++;",
    "    return m<n;",
    "  }",
    "  if( c==8 )",
    "    return GetMoney(PlayerArmy(0))>=n;   // the first player (armies.lgc); an arrival asks ArrivalPayer",
    "  if( c==9 )",
    "    return ArrivalTrains(PlayerArmy(0))==0 && NobodysVid(102)>0;",
    "#ifdef ARMY_VID_BASE",
    "  if( c==10 )",
    "    return ArmyVidBase(5,PlayerArmy(0))+ArmyVidBase(10,PlayerArmy(0))==0 && PlayerVid(102)>0;",
    "#else",
    "  if( c==10 )",
    "    return PlayerVid(5)+PlayerVid(10)==0 && PlayerVid(102)>0;",
    "#endif",
    "  if( c==11 )",
    "    return ArrivalTrains(PlayerArmy(0))>n;",
    TRIGGER "  if( c==13 )   // trigger n has happened (the triggers' block above)",
    TRIGGER "    return TriggerDone(n);",
    LEVEL "  if( c==14 )   // the game's level is at least n: 2 NORMAL, 3 HARD (GetDifficulty(): NORMAL in a match)",
    LEVEL "    return GetDifficulty()>=n;",
    "  return 1;",
    "}",
    "// ArrivalPayer(i): who pays for arrival i (8, THE PLAYER PAYS): its own army when that is a player's (a match:",
    "// either side's train), else the first player (armies.lgc).",
    "ArrivalPayer(int i)",
    "{",
    "  if( ArmyIsPlayer(arrival_army[i]) )",
    "    return arrival_army[i];",
    "  return PlayerArmy(0);",
    "}",
    "ArrivalIf(int i)",
    "{",
    "  if( arrival_if[i]==8 )",
    "    return GetMoney(ArrivalPayer(i))>=arrival_if_n[i];",
    CARGO "  if( arrival_if[i]==12 )   // the cargo dropped once more than this arrival has come: a wave a drop",
    CARGO "    return cargo_drops>arrival_done[i];",
    "  return MissionIf(arrival_if[i],arrival_if_n[i]);",
    CARGO "}",
    CARGO "// ArrivalCargo(i): arrival i's train sent for the cargo (task -8, arrival_unit its first car): driven to it",
    CARGO "// while it lies, again when it lies somewhere else; with none lying - someone took it - the enemy's goes to",
    CARGO "// its AI to attack and the others' stand.",
    CARGO "ArrivalCargo(int i)",
    CARGO "{",
    CARGO "  int u,k;",
    CARGO "  u=arrival_unit[i];",
    CARGO "  if( arrival_task[i]!=-8 || !u )",
    CARGO "    return 0;",
    CARGO "  if( !GetUnitVid(u) || GetAnimation(u)>=ANI_DEATH )",
    CARGO "  {",
    CARGO "    arrival_unit[i]=0;",
    CARGO "    return 0;",
    CARGO "  }",
    CARGO "  if( cargo_lies )",
    CARGO "  {",
    CARGO "    if( arrival_to_x[i]!=cargo_x || arrival_to_y[i]!=cargo_y )",
    CARGO "    {",
    CARGO "      arrival_to_x[i]=cargo_x;",
    CARGO "      arrival_to_y[i]=cargo_y;",
    CARGO "      Action(u,ACT_MOVE,cargo_x,cargo_y);",
    CARGO "      Log(\"ARRIVAL \"+itoa(i+1)+\": its train sent for the cargo at \"+itoa(cargo_x)+\",\"+itoa(cargo_y-cargo_z));",
    CARGO "    }",
    CARGO "    return 0;",
    CARGO "  }",
    CARGO "  arrival_unit[i]=0;",
    CARGO "  k=-1;",
    CARGO "  if( arrival_army[i]==1 )",
    CARGO "    k=find_num();",
    CARGO "  if( k>=0 )",
    CARGO "  {",
    CARGO "    ai_trains[k]=u;",
    CARGO "    ai_trains_type[k]=arrival_type[i];",
    CARGO "    ai_trains_task[k]=ATA_FIGHT;",
    CARGO "    ai_trains_task2[k]=ATA_NONE;",
    CARGO "    ai_trains_task_backup[k]=ATA_NONE;",
    CARGO "    ai_trains_behave[k]=0;",
    CARGO "    ai_trains_time[k]=GetTime();",
    CARGO "    ai_trains_random_task[k]=arrival_raid[i];",
    CARGO "    Log(\"ARRIVAL \"+itoa(i+1)+\": no cargo to take - its train goes to the AI to attack\");",
    CARGO "  }",
    CARGO "  else",
    CARGO "  {",
    CARGO "    Action(u,ACT_STOP,1,0);",
    CARGO "    Log(\"ARRIVAL \"+itoa(i+1)+\": no cargo to take - its train stands\");",
    CARGO "  }",
    CARGO "  return 0;",
    "}",
    "// MissionCars(u): mission_cars gets the VIDs of the train of u, its first car first.",
    "string mission_cars;",
    "int mission_count=0;",
    "MissionCars(int u)",
    "{",
    "  int c;",
    "  mission_cars=\"\";",
    "  mission_count=0;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "  {",
    "    mission_cars=mission_cars+itoa(GetUnitVid(c))+\",\";",
    "    mission_count++;",
    "  }",
    "}",
    "// MissionTypeCars(type,built): mission_cars gets the VIDs of a train type (arr_gettype, as this",
    "// difficulty makes it); built: in the order a factory builds them (BuildTrain swaps the first two).",
    "MissionTypeCars(int type,int built)",
    "{",
    "  int j;",
    "  arr_gettype(temp_array,type);",
    "  if( built && temp_array[0] && temp_array[1] )",
    "  {",
    "    j=temp_array[0];",
    "    temp_array[0]=temp_array[1];",
    "    temp_array[1]=j;",
    "  }",
    "  mission_cars=\"\";",
    "  for( j=0; j<30 && temp_array[j]; j++ )",
    "    mission_cars=mission_cars+itoa(temp_array[j])+\",\";",
    "}",
    "// MissionCarsFrom(u,h): mission_cars from the end of the train of u where its car h is - the cars in",
    "// the order they were made (the engine's first car is the one ahead as the train drives, so a",
    "// train made backwards from its first car lists them the other way round).",
    "MissionCarsFrom(int u,int h)",
    "{",
    "  int c;",
    "  string r;",
    "  MissionCars(u);",
    "  if( Action(u,ACT_FIRST_ENGINE)==h || Action(u,ACT_LAST_ENGINE)!=h )",
    "    return 0;",
    "  r=\"\";",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "    r=itoa(GetUnitVid(c))+\",\"+r;",
    "  mission_cars=r;",
    "  return 1;",
    "}",
    "// MissionAt(u,x,y): a car of the train of u is within 40 px of x, y - the train stands at the point",
    "// with its front, its back or its middle (ACT_MOVE stops it with either end there).",
    "MissionAt(int u,int x,int y)",
    "{",
    "  int c;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "    if( SizeTo(c,x,y)<40 )",
    "      return 1;",
    "  return 0;",
    "}",
    "// MissionOwner(u,army): the army that has the train of car u now - that of a locomotive of another army",
    "// in it (the player's locomotive coupled to the wagons of a train whose locomotive is gone), else that",
    "// of the car itself (a repair point takes towed wagons over); army while it is still that army's.",
    "// MissionDrop(u): such a train is left to its new army: the AI's slot of its train is freed (as the",
    "// authors' EnemyLinked frees it) and a command the runner or the AI gives (driving to a point, a",
    "// patrol, an attack) that it still has is taken back - the coupling has cleared it already.",
    "MissionOwner(int u,int army)",
    "{",
    "  int c,v,a;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "  {",
    "    v=GetUnitVid(c);",
    "    if( v==5 || v==10 || v==97 )",
    "    {",
    "      a=Action(c,ACT_GET_ARMY);",
    "      if( a!=army )",
    "        return a;",
    "    }",
    "  }",
    "  return Action(u,ACT_GET_ARMY);",
    "}",
    "// MissionFree(u): the AI's slot of the train of u freed, its command left as it is (its player's order).",
    "MissionFree(int u)",
    "{",
    "  int k;",
    "  for( k=0; k<ARR_LENGTH; k++ )",
    "    if( ai_trains[k] && ai_trains_type[k]<ATT_DEPO_CREATED )",
    "      if( UnitInTrain(u,ai_trains[k]) )",
    "      {",
    "        ai_trains[k]=0;",
    "        ai_trains_type[k]=0;",
    "        ai_trains_target[k]=0;",
    "        ai_trains_task[k]=ATA_NONE;",
    "        ai_trains_task2[k]=ATA_NONE;",
    "        ai_trains_behave[k]=ABT_NONE;",
    "        ai_trains_time[k]=0;",
    "        ai_trains_random_task[k]=0;",
    "        ai_trains_task_backup[k]=ATA_NONE;",
    "      }",
    "}",
    "MissionDrop(int u)",
    "{",
    "  int c;",
    "  MissionFree(u);",
    "  c=Action(u,ACT_GET_COMMAND);",
    "  if( c==COM_ENGINE_MOVE || c==COM_ENGINE_PATROL || c==COM_ENGINE_ATTACK || c==COM_ENGINE_ONEATTACK )",
    "    Action(u,ACT_STOP);",
    "  return c;",
    "}",
    "ArrivalsLeft(int army)",
    "{",
    "  int i,n;",
    "  n=0;",
    "  for( i=0; i<ARRIVALS; i++ )",
    "    if( arrival_army[i]==army && (arrival_x[i] || arrival_y[i]) )",
    "      if( !arrival_times[i] || arrival_done[i]<arrival_times[i] )",
    "        if( !arrival_if[i] || arrival_or[i] || ArrivalIf(i) )",
    "          n++;",
    "  return n;",
    "}",
    "// ArrivalRev(i): arrival i's train is being made from its last car.",
    "ArrivalRev(int i)",
    "{",
    "  return arrival_rev[i];",
    "}",
    "// ArrivalCar(i,j,x,y,z): the car j of arrival i's train made at x, y (its height in it), z, in its",
    "// army - counted from the train's last car while ArrivalRev; arrival_car and arrival_at_x/y: that",
    "// car and where the engine laid it.",
    "ArrivalCar(int i,int j,int x,int y,int z)",
    "{",
    "  int u,k,n;",
    "  arr_gettype(temp_array,arrival_type[i]);",
    "  if( ArrivalRev(i) )",
    "  {",
    "    n=0;",
    "    for( k=0; k<30 && temp_array[k]; k++ )",
    "      n++;",
    "    j=n-1-j;",
    "  }",
    "  u=Create(temp_array[j],x,y,z);",
    "  if( !u )",
    "    return 0;",
    "  Action(u,ACT_SET_ARMY,arrival_army[i],0);",
    "  if( arrival_army[i] )",
    "    Action(u,ACT_SET_BEHAVE,Action(u,ACT_GET_BEHAVE)|1);",
    "  arrival_car[i]=u;",
    "  arrival_at_x[i]=GetX(u);",
    "  arrival_at_y[i]=GetY(u);",
    "  return u;",
    "}",
    "// ArrivalNext(i,u): the second car of arrival i's train, made on its first car u, 16-22 px from its",
    "// middle out along the line from arrival_in_x/y to the entry (22-31 px in along it while ArrivalRev;",
    "// 36 px out was laid apart at times and did not couple, 16 px in went out at -159,329): the engine couples",
    "// a car made on a train behind the end of it the car lies nearer (Engine_AttachToTrain), and one made",
    "// on the lone first car's middle at either end, by the link it takes. The line is the entry's, not the",
    "// first car's, which the engine may lay a little way in. On u's middle for an entry with no way in.",
    "ArrivalNext(int i,int u)",
    "{",
    "  int x,y,dx,dy,m,k;",
    "  x=GetX(u);",
    "  y=GetY(u);",
    "  dx=arrival_x[i]-arrival_in_x[i];",
    "  dy=arrival_y[i]+arrival_z[i]-arrival_in_y[i];",
    "  if( ArrivalRev(i) )",
    "  {",
    "    dx=-dx;",
    "    dy=-dy;",
    "  }",
    "  m=dx;",
    "  if( m<0 )",
    "    m=-m;",
    "  if( dy>m )",
    "    m=dy;",
    "  if( -dy>m )",
    "    m=-dy;",
    "  if( (arrival_in_x[i] || arrival_in_y[i]) && m>0 )",
    "  {",
    "    k=16;",
    "    if( ArrivalRev(i) )",
    "      k=22;",
    "    x=x+dx*k/m;",
    "    y=y+dy*k/m;",
    "  }",
    "  return ArrivalCar(i,1,x,y,GetZ(u));",
    "}",
    "// ArrivalInward(i,u,h): car u, the second one made of arrival i's train, lies on the way in from the",
    "// first one, h (nearer arrival_in_x/y, a car's length in from the entry, than h). 0 for an entry with",
    "// no way in (arrival_in_x/y 0,0).",
    "ArrivalInward(int i,int u,int h)",
    "{",
    "  if( !arrival_in_x[i] && !arrival_in_y[i] )",
    "    return 0;",
    "  return SizeTo(u,arrival_in_x[i],arrival_in_y[i])<SizeTo(h,arrival_in_x[i],arrival_in_y[i]);",
    "}",
    FIGHT "// ArrivalFightSlot(i,u): the train of arrival i (u its first car), which guards, attacks or attacks a target, takes a",
    FIGHT "// free slot of the fights (fight_*[], FIGHTS of them; ArrivalFight runs it from the next second on), and PlayerOrder",
    FIGHT "// starts to watch it. With every slot taken it drives to its point - it never stays on its entry - and the log says so.",
    FIGHT "ArrivalFightSlot(int i,int u)",
    FIGHT "{",
    FIGHT "  int k;",
    FIGHT "  for( k=0; k<FIGHTS; k++ )",
    FIGHT "    if( !fight_unit[k] )",
    FIGHT "    {",
    FIGHT "      fight_unit[k]=u;",
    FIGHT "      fight_arrival[k]=i;",
    FIGHT "      fight_army[k]=arrival_army[i];",
    FIGHT "      fight_state[k]=1;",
    FIGHT "      fight_target[k]=0;",
    FIGHT "      PlayerOrder(u,1);",
    FIGHT "      return k;",
    FIGHT "    }",
    FIGHT "  Log(\"ARRIVAL \"+itoa(i+1)+\": all \"+itoa(FIGHTS)+\" fight slots taken - its train drives to its point \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i]));",
    FIGHT "  if( arrival_to_x[i] || arrival_to_y[i] )",
    FIGHT "    Action(u,ACT_MOVE,arrival_to_x[i],arrival_to_y[i]+arrival_to_z[i]);",
    FIGHT "  return -1;",
    FIGHT "}",
    "// ArrivalDone(i,t): the train of arrival i is made (arrival_head is in it): its order, given to its",
    "// first car, its message and the log - the cars planned, then its cars from the one that comes in",
    "// first, and when it is not whole, how many of them came.",
    "ArrivalDone(int i,int t)",
    "{",
    "  int j,k,n,u;",
    "  string s;",
    "  u=Action(arrival_head[i],ACT_FIRST_ENGINE);",
    "  if( !u )",
    "    u=arrival_head[i];",
    "  arrival_part[i]=0;",
    "  arrival_since[i]=0;",
    "  arr_gettype(temp_array,arrival_type[i]);",
    "  s=\"\";",
    "  n=0;",
    "  for( j=0; j<30 && temp_array[j]; j++ )",
    "  {",
    "    s=s+itoa(temp_array[j])+\",\";",
    "    n++;",
    "  }",
    "  k=-1;",
    "  if( arrival_army[i]==1 )",
    "    k=find_num();",
    CARGO "  if( arrival_task[i]==-8 )   // for the cargo: no AI slot while it goes for it",
    CARGO "    k=-1;",
    FIGHT "  if( arrival_task[i]<0 )   // the runner's own orders (the enemy's drive, a target, an attack, a guard): no AI slot",
    FIGHT "    k=-1;",
    "  if( k>=0 )",
    "  {",
    "    ai_trains[k]=u;",
    "    ai_trains_type[k]=arrival_type[i];",
    "    ai_trains_task[k]=arrival_task[i];",
    "    ai_trains_task2[k]=ATA_NONE;",
    "    ai_trains_task_backup[k]=ATA_NONE;",
    "    ai_trains_behave[k]=0;",
    "    ai_trains_time[k]=GetTime();",
    "    ai_trains_random_task[k]=arrival_raid[i];",
    "  }",
    "  else if( arrival_task[i]==-2 || arrival_task[i]==-3 )",
    "    Action(u,ACT_MOVE,arrival_to_x[i],arrival_to_y[i]+arrival_to_z[i]);",
    "  if( arrival_task[i]==-3 )",
    "  {",
    "    if( arrival_unit[i] )",
    "      PatrolEngine(arrival_unit[i],arrival_to2_x[i],arrival_to2_y[i]);",
    "    arrival_unit[i]=u;",
    CARGO "  }",
    CARGO "  if( arrival_task[i]==-8 )   // for the cargo: sent to it at once, or freed when none lies",
    CARGO "  {",
    CARGO "    arrival_unit[i]=u;",
    CARGO "    arrival_to_x[i]=0;",
    CARGO "    arrival_to_y[i]=0;",
    CARGO "    ArrivalCargo(i);",
    "  }",
    FIGHT "  if( arrival_task[i]==-4 || arrival_task[i]==-6 || arrival_task[i]==-7 || arrival_task[i]==-9 )",
    FIGHT "    ArrivalFightSlot(i,u);",
    "  if( arrival_msg[i] )",
    "  {",
    "    PlaySFX(100);",
    "    if( arrival_army[i]==1 )",
    "      Message(\"EnemyReinforcementArrived\",GetX(u),GetY(u));",
    "    else",
    "      Message(\"ReinforcementArrived\",GetX(u),GetY(u));",
    "  }",
    "  arrival_done[i]=arrival_done[i]+1;",
    "  arrival_last[i]=t;",
    "  s=\" cars \"+s;",
    "  s=\"ARRIVAL \"+itoa(i+1)+\" army \"+itoa(arrival_army[i])+\" wave \"+itoa(arrival_done[i])+\" at \"+itoa(t)+\" s task \"+itoa(arrival_task[i])+\" slot \"+itoa(k)+s;",
    "  Log(s);",
    "  if( ArrivalRev(i) )   // made from its last car: the last one made comes in first",
    "    MissionCarsFrom(u,arrival_car[i]);",
    "  else",
    "    MissionCarsFrom(u,arrival_head[i]);",
    "  s=\"ARRIVAL \"+itoa(i+1)+\" made \"+mission_cars;",
    "  if( mission_count<n )",
    "    s=s+\" - not whole: \"+itoa(mission_count)+\" of its \"+itoa(n)+\" cars, sent as it is\";",
    "  Log(s);",
    "  return 1;",
    "}",
    "// ArrivalTry(i,t): a wave of arrival i when it is due, made as StartCreateTrain makes a train (each",
    "// car by Create on an occupied place: the engine lays it on the nearest free track and couples it):",
    "// the first car on the entry's rail point, each next one on the place of the last one, so it is laid",
    "// behind it and the train keeps its order - at once while the train stands, and while the entry's",
    "// push line moves it on only once the last car has left its place (40 px), so a long train does not",
    "// reach back past the end of the track behind the entry. A car that did not couple is taken away and",
    "// made again a second later (RemoveCar: unseen, no script event); after 30 s without a car the train",
    "// goes as it is. The train gets its",
    "// order once it is whole and stands - pushed off the entry's line, 30 s at most. A wave waits while",
    "// a car stands on its entry's track, from the entry along the rails both ways as far as its train's",
    "// length and one car more, 180 px at least (EntryTrain: a train on another line is not in the way;",
    "// the log says so once), or the AI has its 16 trains.",
    "// The editor decides from the rails which way the train grows (arrival_out_x/y): the second car is made",
    "// beside the first one's outer end (ArrivalNext), so the engine couples it there and the first car",
    "// comes in first; where the track out of the map cannot take it the train grows into the map and is made",
    "// from its last car (arrival_rev 1), the second car beside the inner end. Nothing is taken",
    "// away for it; a second car that still lies the other way (ArrivalInward) is only logged.",
    "ArrivalTry(int i,int t)",
    "{",
    "  int h,u,v,x,y,go;",
    "  if( arrival_part[i] )   // a train being made",
    "  {",
    "    h=arrival_head[i];",
    "    u=arrival_car[i];",
    "    if( !GetUnitVid(h) || !GetUnitVid(u) )",
    "    {",
    "      arrival_part[i]=0;",
    "      arrival_since[i]=0;",
    "      arrival_done[i]=arrival_done[i]+1;",
    "      arrival_last[i]=t;",
    "      Log(\"ARRIVAL \"+itoa(i+1)+\" wave \"+itoa(arrival_done[i])+\" lost at \"+itoa(t)+\" s: a car of it destroyed while it was made\");",
    "      return 0;",
    "    }",
    "    arr_gettype(temp_array,arrival_type[i]);",
    "    if( arrival_part[i]<30 && temp_array[arrival_part[i]] )   // its next car",
    "    {",
    "      if( Action(u,ACT_GET_SPEED) && SizeTo(u,arrival_at_x[i],arrival_at_y[i])<40 )",
    "        return 0;",
    "      x=arrival_at_x[i];",
    "      y=arrival_at_y[i];",
    "      if( arrival_part[i]==1 )",
    "        v=ArrivalNext(i,u);",
    "      else",
    "        v=ArrivalCar(i,arrival_part[i],GetX(u),GetY(u),GetZ(u));",
    "      if( v )",
    "        if( Action(h,ACT_IN_TRAIN,v,0) )",
    "        {",
    "          if( arrival_part[i]==1 && ArrivalInward(i,v,h)!=ArrivalRev(i) )",
    "            Log(\"ARRIVAL \"+itoa(i+1)+\" at \"+itoa(t)+\" s: its second car came the other way at its entry - the train comes in from its other end\");",
    "          arrival_part[i]=arrival_part[i]+1;",
    "          arrival_since[i]=t;",
    "          return 0;",
    "        }",
    "      if( v )   // taken away with no script event (RemoveCar: no TRAIN DESTROYED, no UnitDestroy)",
    "      {",
    "        Log(\"ARRIVAL \"+itoa(i+1)+\" at \"+itoa(t)+\" s: its car \"+itoa(arrival_part[i]+1)+\" did not couple - taken away, made again in a second\");",
    "        RemoveCar(v);",
    "      }",
    "      arrival_car[i]=u;",
    "      arrival_at_x[i]=x;",
    "      arrival_at_y[i]=y;",
    "      if( t-arrival_since[i]<30 )",
    "        return 0;",
    "      Log(\"ARRIVAL \"+itoa(i+1)+\" at \"+itoa(t)+\" s: its car \"+itoa(arrival_part[i]+1)+\" did not couple to the train's end for 30 s - a train in the way?\");",
    "    }",
    "    else if( Action(h,ACT_GET_SPEED) && t-arrival_since[i]<30 )   // whole: once it stands",
    "      return 0;",
    "    return ArrivalDone(i,t);",
    "  }",
    "  if( !arrival_x[i] && !arrival_y[i] )",
    "    return 0;",
    "  if( arrival_times[i] && arrival_done[i]>=arrival_times[i] )",
    "    return 0;",
    "  if( arrival_done[i] )",
    "    go=t-arrival_last[i]>=arrival_every[i];",
    "  else",
    "    go=t>=arrival_first[i];",
    "  if( arrival_or[i] )",
    "  {",
    "    if( arrival_if[i] && ArrivalIf(i) )",
    "      go=1;",
    "  }",
    "  else if( !ArrivalIf(i) )",
    "    go=0;",
    "  if( !go )",
    "    return 0;",
    "  if( arrival_if[i]==8 && !ArrivalIf(i) )",
    "    return 0;",
    "  arr_gettype(temp_array,arrival_type[i]);",
    "  x=0;",
    "  for( h=0; h<30 && temp_array[h]; h++ )",
    "    x++;",
    "  y=48*x+48;   // the train's length and a car more, 180 px at least",
    "  if( y<180 )",
    "    y=180;",
    "  v=EntryTrain(arrival_x[i],arrival_y[i],y);",
    "  if( v )",
    "  {",
    "    if( !arrival_since[i] )",
    "    {",
    "      arrival_since[i]=t+1;",
    "      Log(\"ARRIVAL \"+itoa(i+1)+\" wave \"+itoa(arrival_done[i]+1)+\" waits at \"+itoa(t)+\" s: VID \"+itoa((v-1)/4)+\" of army \"+itoa((v-1)%4)+\" stands on its entry's track\");",
    "    }",
    "    return 0;",
    "  }",
    "  if( arrival_since[i] )",
    "  {",
    "    Log(\"ARRIVAL \"+itoa(i+1)+\" wave \"+itoa(arrival_done[i]+1)+\" comes at \"+itoa(t)+\" s: its entry's track is free\");",
    "    arrival_since[i]=0;   // said once: a full AI or a car not made tries again quietly",
    "  }",
    NOFIGHT "  if( arrival_army[i]==1 )",
    FIGHT "  if( arrival_army[i]==1 && (arrival_task[i]>=0 || arrival_task[i]==-8) )   // the runner's own orders wait for no AI slot",
    "    if( find_num()<0 )",
    "      return 0;",
    "  arrival_rev[i]=0;",
    "  if( (arrival_in_x[i] || arrival_in_y[i]) && !arrival_out_x[i] && !arrival_out_y[i] )",
    "    arrival_rev[i]=1;   // too little track out of the map: the train grows into it",
    "  h=ArrivalCar(i,0,arrival_x[i],arrival_y[i]+arrival_z[i],arrival_z[i]);",
    "  if( !h )",
    "    return 0;",
    "  if( arrival_if[i]==8 )   // paid as the train starts to come",
    "    ArmyAddMoney(ArrivalPayer(i),-arrival_if_n[i]);",
    "  arrival_head[i]=h;",
    "  arrival_part[i]=1;",
    "  arrival_since[i]=t;",
    "  return 1;",
    "}",
    "// PlanTact(t): the factories' plans (plan_*[], a factory's panel). A wave is due - the first one by",
    "// plan_when (0: plan_first s from the start, 1: plan_first s after the first train of the entry",
    "// plan_prev was built, 2: while MissionIf(plan_if, plan_if_n) holds, not before plan_first s), the",
    "// next ones plan_every s after the one before was built (and while the condition holds), plan_times",
    "// of them or without end. The enemy's (plan_fx, plan_fy 0) goes into the authors' queue",
    "// (level_queue_*, which DepoFree of ai_events.lgc builds from its first place on, in the AI's first",
    "// free factory, while fewer than LIMIT_ATACKERS of its trains attack) at the first empty place, with",
    "// a time already past, and is followed from there to the AI's slot of the train being built",
    "// (ATT_DEPO_CREATED) to the train made; plan_type's cars are the train's with the first two swapped,",
    "// as BuildTrain swaps them back. The others' factory builds its train as PlanBuild says. The cars",
    "// planned and the cars made are logged (\"ARRIVAL F<n>\").",
    "int plan_queued=0;",
    "// A train that is built again when it is lost (plan_renew): its locomotive (plan_loco) is watched",
    "// (plan_lost -1) - a variable of an object is 0 once the object is gone -, and the train is lost",
    "// when it is destroyed or taken by another army (plan_lost: the second, at least 1). A train of the",
    "// map (plan_when 3, its order plan_order - 1) is the entry's first wave.",
    "PlanLoco(int u)",
    "{",
    "  int c,v;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "  {",
    "    v=GetUnitVid(c);",
    "    if( v==5 || v==10 || v==97 )",
    "      return c;",
    "  }",
    "  return u;",
    "}",
    "// PlanFires(u): 2 when a car of train u fires on its own (behave bit 1: its panel's IT FIRES), else 1;",
    "// PlanFire(u,f): the cars of a train of the map built again get the bit of the one they replace",
    "// (plan_fires of the entry, 0 while it is not known) - a factory gives its army's usual one.",
    "PlanFires(int u)",
    "{",
    "  int c;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "    if( Action(c,ACT_GET_BEHAVE)&1 )",
    "      return 2;",
    "  return 1;",
    "}",
    "PlanFire(int u,int f)",
    "{",
    "  int c;",
    "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    "  {",
    "    if( f==2 )",
    "      Action(c,ACT_SET_BEHAVE,Action(c,ACT_GET_BEHAVE)|1);",
    "    else",
    "      Action(c,ACT_SET_BEHAVE,Action(c,ACT_GET_BEHAVE)&(~1));",
    "  }",
    "}",
    "// PlanReorder(i,u): a train of the map built again (plan_order) gets its order again from the order's",
    "// runner, wherever it is (an area's, hunt's or guard's drives to the lost one's place first, OrderTry);",
    "// the enemy's train of an order that is not the AI's leaves the AI.",
    "PlanReorder(int i,int u)",
    "{",
    "  int o,k;",
    "  o=plan_order[i]-1;",
    "  if( o<0 || o>=ORDERS )",
    "    return 0;",
    NOPLAN "  if( order_task[o]>=0 )   // the AI's own task: the AI has it",
    PLAN "  if( order_task[o]>=0 && order_steps[o]<2 )   // the AI's own task: the AI has it (a plan's: the runner's, from step 1)",
    "    return 0;",
    "  k=plan_slot[i];",
    "  if( !plan_fx[i] && !plan_fy[i] && k>=0 )",
    "    if( ai_trains[k] )",
    "      ai_trains[k]=0;",
    "  order_unit[o]=u;",
    "  PlayerOrder(u,1);",
    "  order_state[o]=1;",
    "  order_army[o]=plan_army[i];",
    "  order_from_x[o]=0;",
    "  order_from_y[o]=0;",
    "  order_wait[o]=0;",
    PLAN "  if( order_steps[o]>1 )   // a plan: from step 1 (OrderTry, StepCopy), out of the AI's slot it was built for",
    PLAN "  {",
    PLAN "    MissionFree(u);",
    PLAN "    order_cur[o]=-1;",
    PLAN "  }",
    "  return 1;",
    "}",
    "PlanMade(int i,int u,int t)",
    "{",
    "  if( u && plan_fires[i] )",
    "    PlanFire(u,plan_fires[i]);",
    "  if( u && plan_order[i] )",
    "    PlanReorder(i,u);",
    "  if( !plan_renew[i] )",
    "    return 0;",
    "  plan_loco[i]=0;",
    "  plan_lost[i]=t+1;",
    "  if( u )",
    "  {",
    "    plan_loco[i]=PlanLoco(u);",
    "    plan_lost[i]=-1;",
    "  }",
    "  return 1;",
    "}",
    "PlanWatch(int i,int t)",
    "{",
    "  if( !plan_renew[i] || plan_lost[i]!=-1 )",
    "    return 0;",
    "  if( plan_loco[i] )",
    "    if( GetUnitVid(plan_loco[i]) )",
    "      if( Action(plan_loco[i],act_getarmy,0,0)==plan_army[i] )",
    "        return 0;",
    "  plan_loco[i]=0;",
    "  plan_lost[i]=t+1;",
    "  Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" lost at \"+itoa(t)+\" s: its locomotive destroyed or taken - again in \"+itoa(plan_every[i])+\" s\");",
    "  return 1;",
    "}",
    "PlanAdopt(int i,int t)",
    "{",
    "  int o;",
    "  o=plan_order[i]-1;",
    "  if( o<0 || o>=ORDERS )",
    "    return 0;",
    "  if( order_state[o]<2 )   // once its order is given (2; a target 3, an area, hunt or guard 4, 5) or",
    "    return 0;              // the train is lost or dropped (6: another army has it - lost)",
    "  plan_done[i]=1;",
    "  plan_last[i]=t;",
    "  plan_since[i]=t;",
    "  if( GetUnitVid(order_unit[o]) )",
    "  {",
    "    plan_loco[i]=PlanLoco(order_unit[o]);",
    "    plan_lost[i]=-1;",
    "    plan_fires[i]=PlanFires(order_unit[o]);",
    "  }",
    "  Log(\"ARRIVAL F\"+itoa(i+1)+\" the map's train of order \"+itoa(o+1)+\" is wave 1, watched: \"+itoa(plan_loco[i]!=0)+\", fires on its own: \"+itoa(plan_fires[i]==2));",
    "  return 0;",
    "}",
    "PlanTaken(int t)",
    "{",
    "  int i,j,k;",
    "  i=plan_fifo[0];",
    "  for( j=0; j<PLANS-1; j++ )",
    "    plan_fifo[j]=plan_fifo[j+1];",
    "  plan_state[i]=2;",
    "  plan_slot[i]=-1;",
    "  for( k=0; k<ARR_LENGTH; k++ )",
    "    if( ai_trains[k] && ai_trains_type[k]>=ATT_DEPO_CREATED )",
    "      plan_slot[i]=k;",
    "  Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i]+1)+\" taken at \"+itoa(t)+\" s slot \"+itoa(plan_slot[i]));",
    "}",
    "PlanFollow(int i,int t)",
    "{",
    "  int k,u;",
    "  k=plan_slot[i];",
    "  if( k>=0 )",
    "    if( ai_trains_type[k]>=ATT_DEPO_CREATED )",
    "      return 0;",
    "  plan_state[i]=0;",
    "  plan_done[i]=plan_done[i]+1;",
    "  plan_last[i]=t;",
    "  if( plan_done[i]==1 )",
    "    plan_since[i]=t;",
    "  u=0;",
    "  if( k>=0 )",
    "    u=ai_trains[k];",
    "  if( u )",
    "    if( GetUnitVid(u)==102 )",
    "      u=0;",
    "  if( u )",
    "  {",
    "    MissionCars(u);",
    "    Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" built at \"+itoa(t)+\" s made \"+mission_cars);",
    "  }",
    "  else",
    "    Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" lost at \"+itoa(t)+\" s: the AI dropped its build\");",
    "  PlanMade(i,u,t);",
    "  return 1;",
    "}",
    "// PlanPrice(v): what a car costs (price_*[], the factory's panel's prices).",
    "PlanPrice(int v)",
    "{",
    "  int j;",
    "  for( j=0; j<PRICES; j++ )",
    "    if( price_vid[j]==v )",
    "      return price_of[j];",
    "  return 0;",
    "}",
    "// A train of ours, the neutrals' or the pirates' factory (plan_fx, plan_fy, while it is plan_army's):",
    "// the runner orders the factory to build it car by car (AddCommand, as the AI's BuildTrain does, in",
    "// the train's order), a car once the factory is free and the army has its price - a car the money",
    "// does not cover would be left out; a wave starts only while no train stands on the factory's exit",
    "// (PlanExit, plan_wait: when its wait began + 1, logged once) -, then gives the train its order (plan_task -1 none, -2 drive",
    "// to plan_to, -3 drive there, then to and fro to plan_to2) once it is whole and stands: pushed off",
    "// the factory's push line, which moves it until its last car is past the line's end (30 s at most).",
    "PlanFactory(int i)",
    "{",
    "  int f;",
    "  f=FindNearestSprite(GETSPRITE_VID+102,plan_fx[i],plan_fy[i],30);",
    "  if( f )",
    "    if( Action(f,act_getarmy,0,0)!=plan_army[i] )",
    "      f=0;",
    "  return f;",
    "}",
    "PlanBuild(int i,int t)",
    "{",
    "  int f,v,u;",
    "  string s;",
    "  f=plan_slot[i];",
    "  if( GetUnitVid(f)!=102 )",
    "    f=0;",
    "  if( f )",
    "    if( Action(f,act_getarmy,0,0)!=plan_army[i] )",
    "      f=0;",
    "  if( !f )",
    "  {",
    "    plan_state[i]=0;",
    "    plan_done[i]=plan_done[i]+1;",
    "    plan_last[i]=t;",
    "    Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" lost at \"+itoa(t)+\" s: its factory is gone or not of army \"+itoa(plan_army[i]));",
    "    PlanMade(i,0,t);",
    "    return 0;",
    "  }",
    "  arr_gettype(temp_array,plan_type[i]);",
    "  if( plan_state[i]==4 )   // all ordered: logged and sent off once it is whole and stands (30 s at most)",
    "  {",
    "    if( t-plan_last[i]<3 )",
    "      return 0;",
    "    u=FindNearestSprite(GETSPRITE_VID+temp_array[plan_next[i]-1],GetX(f),GetY(f),300);",
    "    if( u )",
    "      if( Action(u,act_getarmy,0,0)!=plan_army[i] )",
    "        u=0;",
    "    if( u )",
    "    {",
    "      MissionCars(u);",
    "      if( (mission_count<plan_next[i] || Action(u,ACT_GET_SPEED)) && t-plan_last[i]<30 )",
    "        return 0;",
    "    }",
    "    else if( t-plan_last[i]<30 )",
    "      return 0;",
    "    plan_state[i]=0;",
    "    plan_done[i]=plan_done[i]+1;",
    "    plan_last[i]=t;",
    "    if( plan_done[i]==1 )",
    "      plan_since[i]=t;",
    "    if( !u )",
    "    {",
    "      Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" lost at \"+itoa(t)+\" s: no train at the factory\");",
    "      PlanMade(i,0,t);",
    "      return 0;",
    "    }",
    "    u=Action(u,ACT_FIRST_ENGINE);",
    "    v=Action(u,ACT_LAST_ENGINE);   // its cars from the first one built, the one farthest from the factory",
    "    if( SizeTo(v,GetX(f),GetY(f))<SizeTo(u,GetX(f),GetY(f)) )",
    "      v=u;",
    "    MissionCarsFrom(u,v);",
    "    s=\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i])+\" built at \"+itoa(t)+\" s army \"+itoa(plan_army[i])+\" made \"+mission_cars;",
    "    if( mission_count<plan_next[i] )",
    "      s=s+\" - not whole: \"+itoa(mission_count)+\" of its \"+itoa(plan_next[i])+\" cars, sent as it is\";",
    "    Log(s);",
    "    PlanMade(i,u,t);",
    "    if( plan_task[i]==-2 || plan_task[i]==-3 )",
    "      Action(u,ACT_MOVE,plan_to_x[i],plan_to_y[i]+plan_to_z[i]);",
    "    if( plan_task[i]==-3 )",
    "      plan_unit[i]=u;",
    "    return 1;",
    "  }",
    "  if( Action(f,ACT_GET_COMMAND)==COM_BUILD )",
    "    return 0;",
    "  if( strlen(GetCommands(f))>plan_base[i] )",
    "    return 0;",
    "  v=temp_array[plan_next[i]];",
    "  if( !v )",
    "  {",
    "    plan_state[i]=4;",
    "    plan_last[i]=t;",
    "    return 0;",
    "  }",
    "  if( GetMoney(plan_army[i])<PlanPrice(v) )",
    "    return 0;",
    "  AddCommand(f,ACT_BUILD_UNIT,v);",
    "  plan_next[i]=plan_next[i]+1;",
    "  return 0;",
    "}",
    "// PlanOnPoint(i): a factory's train of a patrol (-3) that reached its point (MissionAt: either end",
    "// there) patrols from there; one another army has on its way is left to it (MissionOwner).",
    "PlanOnPoint(int i)",
    "{",
    "  int a,c;",
    "  if( plan_task[i]!=-3 || !plan_unit[i] )",
    "    return 0;",
    "  if( !GetUnitVid(plan_unit[i]) )",
    "  {",
    "    plan_unit[i]=0;",
    "    return 0;",
    "  }",
    "  a=MissionOwner(plan_unit[i],plan_army[i]);",
    "  if( a!=plan_army[i] )",
    "  {",
    "    c=MissionDrop(plan_unit[i]);",
    "    Log(\"ARRIVAL F\"+itoa(i+1)+\": its train is now army \"+itoa(a)+\"'s - its patrol dropped, its command \"+itoa(c));",
    "    plan_unit[i]=0;",
    "    return 0;",
    "  }",
    "  if( !MissionAt(plan_unit[i],plan_to_x[i],plan_to_y[i]+plan_to_z[i]) )",
    "    return 0;",
    "  PatrolEngine(plan_unit[i],plan_to2_x[i],plan_to2_y[i]);",
    "  plan_unit[i]=0;",
    "  return 1;",
    "}",
    "// OwnLine(b): the own push line of factory or repair point b (its index + 1), 0 for none. The editor",
    "// says which it is when it saves the map (editor-mission.md \"A building's line\"): push_of_x/y[] hold the",
    "// map point of the building each line is the own line of (0, 0 for none) - the line the editor made for",
    "// it, or one drawn by hand or with an end moved that leaves the factory from its dead end or runs through",
    "// the repair point, unless the line's panel says it is no building's. A building is its point within 4 px.",
    "OwnLine(int b)",
    "{",
    "  int i,x,y,found;",
    "  x=GetX(b);",
    "  y=GetY(b);",
    "  found=0;",
    "#ifdef PUSH_LINES",
    "  for( i=0; i<PUSH_LINES; i++ )",
    "    if( !found && push_of_x[i]+push_of_y[i]>0 )",
    "      if( push_of_x[i]>=x-4 && push_of_x[i]<=x+4 && push_of_y[i]>=y-4 && push_of_y[i]<=y+4 )",
    "        found=i+1;",
    "#endif",
    "  return found;",
    "}",
    "// PlanRoot(a): the whole square root of a (a >= 0).",
    "PlanRoot(int a)",
    "{",
    "  int r,k;",
    "  if( a<2 )",
    "    return a;",
    "  r=a;",
    "  k=(r+1)/2;",
    "  while( k<r )",
    "  {",
    "    r=k;",
    "    k=(k+a/k)/2;",
    "  }",
    "  return r;",
    "}",
    "// PlanExit(i,f): a car standing on the exit of factory f that entry i's train would come out of, 0 for",
    "// none. The factory makes each car at its place - Depo_ReleaseUnit deletes what stands there - and its",
    "// push line pushes the cars along it until the last one is past its end, coupling them to a train of",
    "// their army that they touch and pushing another army's along: the exit is the factory's own line",
    "// (OwnLine) from its begin, behind the place, to its end and on past it, along the line's",
    "// direction, as far as the new train reaches (48 px a car), EXIT_WIDE px to either side - a car of any",
    "// army whose screen point is there (a dying one is not). Without a line of its own the cars are made",
    "// on one another at the place: a car within 48 px of it. A train standing anywhere else near the",
    "// factory does not stop it (until 2026-11 a train within 250 px of it did, so a factory with trains",
    "// parked beside it never built).",
    "#define EXIT_WIDE 20",
    "#define EXIT_HIGH 400",
    "PlanExit(int i,int f)",
    "{",
    "  int k,n,u,bx,by,vx,vy,l,reach,ex,ey,x0,y0,x1,y1,dx,dy,a,c,found;",
    "  k=OwnLine(f);",
    "  if( !k )",
    "    return FindNearestSprite(GETSPRITE_CLASS+B_ENGINE,GetX(f),GetY(f),48);",
    "  found=0;",
    "#ifdef PUSH_LINES",
    "  arr_gettype(temp_array,plan_type[i]);",
    "  n=0;",
    "  while( n<ARR_LENGTH && temp_array[n] )",
    "    n++;",
    "  bx=push_bx[k-1];",
    "  by=push_by[k-1];",
    "  vx=push_ex[k-1]-bx;",
    "  vy=push_ey[k-1]-by;",
    "  l=PlanRoot(vx*vx+vy*vy);",
    "  if( l<1 )",
    "    l=1;",
    "  reach=l+48*n;",
    "  ex=bx+vx*reach/l;",
    "  ey=by+vy*reach/l;",
    "  x0=bx;",
    "  x1=ex;",
    "  if( ex<bx )",
    "  {",
    "    x0=ex;",
    "    x1=bx;",
    "  }",
    "  y0=by;",
    "  y1=ey;",
    "  if( ey<by )",
    "  {",
    "    y0=ey;",
    "    y1=by;",
    "  }",
    "  for( u=FirstInBox(x0-EXIT_WIDE,y0-EXIT_WIDE,x1+EXIT_WIDE,y1+EXIT_WIDE+EXIT_HIGH); u; u=NextInBox() )",
    "    if( !found && GetVid(GetUnitVid(u),VID_CLASS)==B_ENGINE )",
    "      if( GetAnimation(u)<ANI_DEATH )",
    "      {",
    "        dx=GetX(u)-bx;",
    "        dy=GetY(u)-GetZ(u)-by;",
    "        a=(dx*vx+dy*vy)/l;",
    "        c=(dx*vy-dy*vx)/l;",
    "        if( a>=-EXIT_WIDE && a<=reach && c>=-EXIT_WIDE && c<=EXIT_WIDE )",
    "          found=u;",
    "      }",
    "#endif",
    "  return found;",
    "}",
    "PlanTry(int i,int t)",
    "{",
    "  int go,n,f,u;",
    "  string s;",
    "  if( plan_times[i] && plan_done[i]>=plan_times[i] )",
    "    return 0;",
    "  if( plan_when[i]==3 && !plan_done[i] )   // a train of the map: it is the first wave",
    "    return PlanAdopt(i,t);",
    "  if( plan_done[i] && plan_renew[i] )   // again once the last one is lost",
    "    go=plan_lost[i]>0 && t+1-plan_lost[i]>=plan_every[i];",
    "  else if( plan_done[i] )",
    "    go=t-plan_last[i]>=plan_every[i];",
    "  else if( plan_when[i]==1 && plan_prev[i]>=0 )",
    "  {",
    "    go=0;",
    "    if( plan_done[plan_prev[i]] )",
    "      go=t-plan_since[plan_prev[i]]>=plan_first[i];",
    "  }",
    "  else",
    "    go=t>=plan_first[i];",
    "  if( plan_when[i]==2 && !MissionIf(plan_if[i],plan_if_n[i]) )",
    "    go=0;",
    "  if( !go )",
    "    return 0;",
    "  if( plan_fx[i] || plan_fy[i] )   // ours, the neutrals' or the pirates': when its factory is free",
    "  {",
    "    f=PlanFactory(i);",
    "    if( !f )",
    "      return 0;",
    "    if( Action(f,ACT_GET_COMMAND)==COM_BUILD )",
    "      return 0;",
    "    for( n=0; n<PLANS; n++ )   // one entry at a time in a factory",
    "      if( plan_state[n]>=3 && plan_slot[n]==f )",
    "        return 0;",
    "    u=PlanExit(i,f);",
    "    if( u )   // a train on its exit: the cars would be deleted or join it (logged once, when the wait begins)",
    "    {",
    "      if( !plan_wait[i] )",
    "      {",
    "        plan_wait[i]=t+1;",
    "        Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i]+1)+\" waits at \"+itoa(t)+\" s: a train on the factory's exit (VID \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,act_getarmy,0,0))+\" at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)-GetZ(u))+\")\");",
    "      }",
    "      return 0;",
    "    }",
    "    plan_slot[i]=f;",
    "    plan_base[i]=strlen(GetCommands(f));",
    "    plan_next[i]=0;",
    "    plan_state[i]=3;",
    "    plan_lost[i]=0;",
    "    MissionTypeCars(plan_type[i],0);",
    "    s=\"\";",
    "    if( plan_wait[i] )",
    "      s=\" - it waited for its exit from \"+itoa(plan_wait[i]-1)+\" s\";",
    "    plan_wait[i]=0;",
    "    Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i]+1)+\" ordered at \"+itoa(t)+\" s army \"+itoa(plan_army[i])+\" task \"+itoa(plan_task[i])+\" cars \"+mission_cars+s);",
    "    return 1;",
    "  }",
    "  n=plan_queued;",
    "  level_queue_times[n]=1;",
    "  level_queue_trains[n]=plan_type[i];",
    "  level_queue_task[n]=plan_task[i];",
    "  plan_fifo[n]=i;",
    "  plan_queued=n+1;",
    "  plan_state[i]=1;",
    "  plan_lost[i]=0;",
    "  MissionTypeCars(plan_type[i],1);",
    "  Log(\"ARRIVAL F\"+itoa(i+1)+\" wave \"+itoa(plan_done[i]+1)+\" queued at \"+itoa(t)+\" s place \"+itoa(n)+\" type \"+itoa(plan_type[i])+\" task \"+itoa(plan_task[i])+\" cars \"+mission_cars);",
    "  return 1;",
    "}",
    "PlanTact(int t)",
    "{",
    "  int i,j,m,n;",
    "  n=0;",
    "  for( j=0; j<PLANS; j++ )",
    "    if( level_queue_times[j] )",
    "      n=j+1;",
    "  for( m=n; m<plan_queued; m++ )",
    "    PlanTaken(t);",
    "  if( plan_queued>n )",
    "    plan_queued=n;",
    "  for( i=0; i<PLANS; i++ )",
    "  {",
    "    PlanWatch(i,t);",
    "    PlanOnPoint(i);",
    "    if( plan_state[i]==2 )",
    "      PlanFollow(i,t);",
    "    else if( plan_state[i]>=3 )",
    "      PlanBuild(i,t);",
    "    else if( !plan_state[i] )",
    "      PlanTry(i,t);",
    "  }",
    "}",
    "// FactoryTact(t): the unit limits at the start (AddUnitLimit takes the limit first and the army",
    "// last), the units the factories get into their lists later (unlock_*[], the factory by its place).",
    "FactoryTact(int t)",
    "{",
    "  int i,u;",
    "  iff(1)",
    "  {",
    "    for( i=0; i<UNIT_LIMITS; i++ )",
    "      AddUnitLimit(limit_max[i],limit_vid[i],limit_army[i]);",
    "  }",
    "  for( i=0; i<UNLOCKS; i++ )",
    "    if( unlock_time[i]>=0 && t>=unlock_time[i] )",
    "    {",
    "      u=FindNearestSprite(GETSPRITE_VID+102,unlock_x[i],unlock_y[i],30);",
    "      if( u )",
    "        Action(u,ACT_ADD_ITEM,unlock_vid[i]);",
    "      Log(\"UNLOCK vid \"+itoa(unlock_vid[i])+\" at \"+itoa(t)+\" s, factory \"+itoa(u!=0));",
    "      unlock_time[i]=-1;",
    "    }",
    "}",
    "// CaptureTact(): a neutral factory or repair point becomes the player's where a campaign mission takes",
    "// its own (LDepoCapture / LMasterCapture of Captures.lgc, with a point beside the building, MAP_RULES.md",
    "// 7): a factory when a train of the player's comes to the outer end of the factory's own line, where a",
    "// train coming in stops at its light (within CAPTURE_FACTORY px of it - a train passing that near takes",
    "// it too, as in the missions), a repair point when one comes to the begin of its own line, where trains",
    "// enter it (CAPTURE_REPAIR px), and either when one comes within 100 px of the building itself. The",
    "// lines are the map's push lines (PUSH_LINES, push_*[]); a building's own line is the one the editor",
    "// gave it (OwnLine), and a building without one keeps the 100 px rule alone. A push line's",
    "// points are the screen's (y less the height, as SetPushLine takes them), so a building and a train are",
    "// compared at their own (y - z), whatever the height of the track there. Only the player's trains",
    "// capture, as in the missions, and a building captured stays the player's; ACT_SET_ARMY fires the",
    "// engine's BuildingCapture event, whose message (DepoCaptured / MasterCaptured) the player sees. Forts",
    "// and mining plants are captured by F162_0 of ai_default_event.lgc.",
    "#define CAPTURE_FACTORY 90",
    "#define CAPTURE_REPAIR 50",
    "#define CAPTURE_HIGH 400",
    "int capture_b[64];",
    "// CaptureTrain(x,y,r): a car of the player's train whose screen point (y less its height) lies within r",
    "// px of the screen point x,y, 0 for none; a car dying (its animation ANI_DEATH or after, as the engine's",
    "// AskPlace leaves them out) is not one. The engine's box is the map's (not the screen's): a car stands",
    "// lower on the screen than on the map by its height, so the box reaches CAPTURE_HIGH px further down.",
    "CaptureTrain(int x,int y,int r)",
    "{",
    "  int u,dx,dy,found;",
    "  found=0;",
    "  for( u=FirstInBox(x-r,y-r,x+r,y+r+CAPTURE_HIGH); u; u=NextInBox() )",
    "    if( !found && GetVid(GetUnitVid(u),VID_CLASS)==B_ENGINE )",
    "      if( ArmyCaptures(Action(u,act_getarmy,0,0)) && GetAnimation(u)<ANI_DEATH )",
    "      {",
    "        dx=GetX(u)-x;",
    "        dy=GetY(u)-GetZ(u)-y;",
    "        if( dx*dx+dy*dy<=r*r )",
    "          found=u;",
    "      }",
    "  return found;",
    "}",
    "// CaptureColour(): the flash of the player's capture in the colour the player's army shows (Mission",
    "// settings: \"Player's side\", PLAYER_SIDE; a map without it is the green side). The",
    "// colour's top byte asks LocoFix for the side's colour (side_flash.cpp: 0x01 red and yellow hold the other",
    "// channels back a little, 0x03 the black side's dark violet); green is the missions' 0x006000. A game",
    "// without armyside.lgc (SIDE_COLOURS) shows the game's colours, so the green.",
    "int capture_flash[]={0x006000,0x01600000,0x01606000,0x03606060};",
    "CaptureColour()",
    "{",
    "  int side;",
    "  side=0;",
    "#ifdef PLAYER_SIDE",
    "  side=PLAYER_SIDE;",
    "#endif",
    "#ifndef SIDE_COLOURS",
    "  side=0;",
    "#endif",
    "  if( side<0 || side>3 )",
    "    side=0;",
    "  return capture_flash[side];",
    "}",
    "// The neutral buildings are listed first and looked at after, so the engine's walk of the units and its",
    "// walk of a box are never under way together.",
    "CaptureTact()",
    "{",
    "  int b,v,u,i,k,n,x,y;",
    "  n=0;",
    "  for( b=FirstUnit(u_monster); b; b=NextUnit() )",
    "  {",
    "    v=GetUnitVid(b);",
    "    if( (v==102 || v==104) && n<64 )",
    "      if( ArmyIsNobodys(Action(b,act_getarmy,0,0)) )",
    "      {",
    "        capture_b[n]=b;",
    "        n++;",
    "      }",
    "  }",
    "  for( k=0; k<n; k++ )",
    "  {",
    "    b=capture_b[k];",
    "    v=GetUnitVid(b);",
    "    x=GetX(b);",
    "    y=GetY(b);",
    "    u=CaptorNearest(GETSPRITE_UNIT+GETSPRITE_CLASS+B_ENGINE,x,y,100);   // a train of an army that takes buildings (armies.lgc)",
    "#ifdef PUSH_LINES",
    "    i=OwnLine(b);",
    "    if( !u && i && v==102 )",
    "      u=CaptureTrain(push_ex[i-1],push_ey[i-1],CAPTURE_FACTORY);",
    "    if( !u && i && v==104 )",
    "      u=CaptureTrain(push_bx[i-1],push_by[i-1],CAPTURE_REPAIR);",
    "#endif",
    "    if( u )",
    "    {",
    "      PlaySFX(25);",
    "      Effect(eff_nuke,CaptureColour());",
    "      Log(\"CAPTURE vid \"+itoa(v)+\" at \"+itoa(x)+\",\"+itoa(y)+\" by a train at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", \"+itoa(SizeTo(u,x,y))+\" px from it\");",
    "      Action(b,act_setarmy,Action(u,act_getarmy,0,0),0);   // its taker's",
    "    }",
    "  }",
    "}",
    "// OrdersFind(), on the level's first frame, and OrdersTact(t), once a second: the orders of the map's",
    "// trains (order_*[]). A train is found by its first car's VID and place before anything moves it - a",
    "// one-way line that pushes (push_flag 1) takes a train standing on it to its end at once, and a train",
    "// looked for a second later was not found -, and gets its order once it has stopped at order_from (the",
    "// end of such a line; 0,0: where it stood) - within its length and 40 px, at most 30 s after the start:",
    "// driven or patrolling (-2, -3), the enemy's given to the AI with its task. Its army then (order_army)",
    "// is the order's: a train another army takes later loses its order (OrderKept).",
    "OrdersFind()",
    "{",
    "  int i;",
    "  for( i=0; i<ORDERS; i++ )",
    "  {",
    "    order_unit[i]=FindNearestSprite(GETSPRITE_VID+order_vid[i],order_x[i],order_y[i],20);",
    "    order_state[i]=1;",
    "    order_army[i]=Action(order_unit[i],ACT_GET_ARMY);",
    "    if( order_unit[i] )   // a player's own order from now on ends the order (OrderPlayer)",
    "      PlayerOrder(order_unit[i],1);",
    "    if( !order_unit[i] )",
    "    {",
    "      order_state[i]=2;",
    "      Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\" train 0: none at \"+itoa(order_x[i])+\",\"+itoa(order_y[i]));",
    "    }",
    "  }",
    "}",
    WAY "// The routes (editor-mission.md \"A train's route and plan - the design\"): a DRIVE TO or a PATROL through way points",
    WAY "// (way_x/y/z[] from order_way[i]-1, order_ways[i] of them). order_leg[i] is the leg it drives: 1 back to where its",
    WAY "// route began (order_home, a patrol's way back), 2.. the way points, order_ways+2 the order's point; 0 not on its",
    WAY "// route. WaysTact, at every call (not once a second: a leg given late finds the train braking), gives the next leg",
    WAY "// once the engine has ended the leg's move with the train within WAY_NEAR px of its point - a new move to a moving",
    WAY "// train keeps its speed (measured in the rig, 2026-12-22). WayCheck, once a second: a train standing short of its",
    WAY "// leg's point gets the move again every WAY_RETRY s and after WAY_GIVE_UP s goes on to the next leg (a drive's own",
    WAY "// point: it stands there, as today's drive).",
    WAY "#define WAY_NEAR 200",
    WAY "#define WAY_RETRY 5",
    WAY "#define WAY_GIVE_UP 30",
    WAY "int way_gx;",
    WAY "int way_gy;",
    PLAN "// PlanSay(i): whether a line of order i's plan is written - a plan's train writes at most PLAN_SAID of them, then one",
    PLAN "// line that says so (637: the script's Log reaches logs\\error<date>.log in every game, and a REPEAT of steps that end",
    PLAN "// at once wrote two lines a second for a whole match). An order of one step is not counted. On a map without a plan",
    PLAN "// but with a fire at a point it is the FIRES_NOPLAN one below, every line written, so the fire lines ask it on any map.",
    FIRES_NOPLAN "PlanSay(int i)   // (637: no plan here - every line is written)",
    FIRES_NOPLAN "{",
    FIRES_NOPLAN "  return 1;",
    FIRES_NOPLAN "}",
    PLAN "#define PLAN_SAID 200",
    PLAN "int plan_said[256];",
    PLAN "PlanSay(int i)",
    PLAN "{",
    PLAN "  if( i<0 || i>=256 )",
    PLAN "    return 1;",
    PLAN "  if( order_steps[i]<2 )",
    PLAN "    return 1;",
    PLAN "  if( plan_said[i]>PLAN_SAID )",
    PLAN "    return 0;",
    PLAN "  plan_said[i]++;",
    PLAN "  if( plan_said[i]<=PLAN_SAID )",
    PLAN "    return 1;",
    PLAN "  Log(\"ORDER \"+itoa(i+1)+\" plan: \"+itoa(PLAN_SAID)+\" lines written - its further lines are left out\");",
    PLAN "  return 0;",
    PLAN "}",
    WAY "// WayGoal(i): way_gx, way_gy the point of order i's leg.",
    WAY "WayGoal(int i)",
    WAY "{",
    WAY "  int k;",
    WAY "  k=order_leg[i];",
    WAY "  if( k<=1 )",
    WAY "  {",
    WAY "    way_gx=order_home_x[i];",
    WAY "    way_gy=order_home_y[i];",
    WAY "    return 0;",
    WAY "  }",
    WAY "  if( k>order_ways[i]+1 )",
    WAY "  {",
    WAY "    way_gx=order_to_x[i];",
    WAY "    way_gy=order_to_y[i]+order_to_z[i];",
    WAY "    return 0;",
    WAY "  }",
    WAY "  k=order_way[i]-3+k;",
    WAY "  way_gx=way_x[k];",
    WAY "  way_gy=way_y[k]+way_z[k];",
    WAY "  return 0;",
    WAY "}",
    WAY "// WayNear(u,x,y): a car of the train of u within WAY_NEAR px of x,y.",
    WAY "WayNear(int u,int x,int y)",
    WAY "{",
    WAY "  MissionCars(u);",
    WAY "  return SizeTo(u,x,y)<=WAY_NEAR+48*mission_count;",
    WAY "}",
    WAY "// WayNext(i,t): order i's train on to its next leg - a drive's after the order's point ends its route (order_leg",
    WAY "// 0, the train stands there as today's), a patrol's turns at either end.",
    WAY "WayNext(int i,int t)",
    WAY "{",
    WAY "  int u,n;",
    WAY "  u=order_unit[i];",
    WAY "  n=order_ways[i];",
    WAY "  if( order_task[i]==-2 )",
    WAY "  {",
    WAY "    if( order_leg[i]>=n+2 )",
    WAY "    {",
    WAY "      order_leg[i]=0;",
    PLAN "      if( PlanSay(i) )   // 637",
    WAY "      Log(\"ORDER \"+itoa(i+1)+\" route: at its point at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    WAY "      return 0;",
    WAY "    }",
    WAY "    order_leg[i]=order_leg[i]+1;",
    WAY "  }",
    WAY "  else",
    WAY "  {",
    WAY "    if( order_leg[i]>=n+2 )",
    WAY "      order_dir[i]=-1;",
    WAY "    if( order_leg[i]<=1 )",
    WAY "      order_dir[i]=1;",
    WAY "    order_leg[i]=order_leg[i]+order_dir[i];",
    WAY "  }",
    WAY "  WayGoal(i);",
    WAY "  Action(u,ACT_MOVE,way_gx,way_gy);",
    WAY "  order_still[i]=t;",
    WAY "  order_best[i]=100000;",
    PLAN "  if( PlanSay(i) )   // 637",
    WAY "  Log(\"ORDER \"+itoa(i+1)+\" route: leg \"+itoa(order_leg[i])+\" to \"+itoa(way_gx)+\",\"+itoa(way_gy)+\" at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", speed \"+itoa(Action(u,ACT_GET_SPEED)));",
    WAY "  return 1;",
    WAY "}",
    WAY "// WayStart(i,t): order i's route begins where the train stands (order_home), to its first way point.",
    WAY "WayStart(int i,int t)",
    WAY "{",
    WAY "  int u;",
    WAY "  u=order_unit[i];",
    WAY "  order_home_x[i]=GetX(u);",
    WAY "  order_home_y[i]=GetY(u);",
    WAY "  order_leg[i]=1;",
    WAY "  order_dir[i]=1;",
    WAY "  order_target[i]=0;",
    WAY "  order_state[i]=2;",
    WAY "  if( order_task[i]==-3 && (order_chase[i]==1 || order_chase[i]==2) )   // it leaves its route for a hostile train (OrderPatrol)",
    WAY "    order_state[i]=7;",
    PLAN "  if( PlanSay(i) )   // 637",
    WAY "  Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\" train 1 route of \"+itoa(order_ways[i])+\" points from \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\" at \"+itoa(t)+\" s\");",
    WAY "  return WayNext(i,t);",
    WAY "}",
    WAY "// WaysTact(): at every call of ArrivalsTact, the trains on their routes whose leg's move has ended near its point",
    WAY "// on to the next (not one its player has given an order: OrderPlayer drops the order within the second).",
    WAY "WaysTact()",
    WAY "{",
    WAY "  int i,u,t;",
    WAY "  t=(GetTime()-time_game_total)/1000;",
    WAY "  for( i=0; i<ORDERS; i++ )",
    WAY "    if( order_leg[i] && (order_state[i]==2 || order_state[i]==7) )",
    WAY "    {",
    WAY "      u=order_unit[i];",
    WAY "      if( GetUnitVid(u) )",
    WAY "        if( Action(u,ACT_GET_COMMAND)!=COM_ENGINE_MOVE && !PlayerOrder(u,0) )",
    WAY "        {",
    WAY "          WayGoal(i);",
    WAY "          if( WayNear(u,way_gx,way_gy) )",
    WAY "            if( order_task[i]==-2 || (order_leg[i]>1 && order_leg[i]<order_ways[i]+2) || !Action(u,ACT_GET_SPEED) )",
    WAY "              WayNext(i,t);   // a patrol turns at either end once it stands there (the move ends as it brakes)",
    WAY "        }",
    WAY "    }",
    WAY "}",
    WAY "// WayCheck(i,t): once a second - a train of a route that gets no nearer to its leg's point: the closest it has been",
    WAY "// (order_best) not bettered by 16 px for WAY_GIVE_UP s gives the leg up for the next (a drive's own point: its route",
    WAY "// ends there, short of it). Waiting - speed 0 with the engine's move still on: a red light, a train ahead - starts the",
    WAY "// count again, so a train held there never skips its point; standing with the move ended, it gets the move again",
    WAY "// every WAY_RETRY s. (Before, 30 s standing: a train shuttling short of a point it cannot reach never gave up.)",
    WAY "WayCheck(int i,int t)",
    WAY "{",
    WAY "  int u,wd,ws,wc;",
    WAY "  u=order_unit[i];",
    WAY "  if( !GetUnitVid(u) )",
    WAY "    return 0;",
    WAY "  WayGoal(i);",
    WAY "  wd=SizeTo(u,way_gx,way_gy);",
    WAY "  ws=Action(u,ACT_GET_SPEED);",
    WAY "  wc=Action(u,ACT_GET_COMMAND);",
    WAY "  if( wd<order_best[i]-16 || (!ws && wc==COM_ENGINE_MOVE) )",
    WAY "  {",
    WAY "    if( wd<order_best[i] )",
    WAY "      order_best[i]=wd;",
    WAY "    order_still[i]=t;",
    WAY "    return 0;",
    WAY "  }",
    WAY "  if( t-order_still[i]>=WAY_GIVE_UP )",
    WAY "  {",
    PLAN "    if( PlanSay(i) )   // 637",
    WAY "    Log(\"ORDER \"+itoa(i+1)+\" route: leg \"+itoa(order_leg[i])+\" to \"+itoa(way_gx)+\",\"+itoa(way_gy)+\" not reached - no nearer than \"+itoa(order_best[i])+\" px for \"+itoa(WAY_GIVE_UP)+\" s, at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\" - on to the next\");",
    WAY "    return WayNext(i,t);",
    WAY "  }",
    WAY "  if( !ws && wc!=COM_ENGINE_MOVE && (t-order_still[i])/WAY_RETRY*WAY_RETRY==t-order_still[i] && t>order_still[i] )",
    WAY "    Action(u,ACT_MOVE,way_gx,way_gy);",
    WAY "  return 0;",
    WAY "}",
    FIRES "// OrderSalvo(u,stay,x,y): one ACT_COOR_ATTACK at the point x,y as the screen shows it (y less the ground's",
    FIRES "// height; the engine aims at the ground drawn there). stay 0: to the train's locomotive (VID 5, 10; else its first",
    FIRES "// car without a gun, else its first car - never a repair car, 85 or a mod's car with that role (VID_ROLE), nor a",
    FIRES "// brander, 97, which would lay a mine or ram there): every gun that reaches the point fires once, and out of range",
    FIRES "// the train drives until one does (a mod's locomotive made from 5 or 10 counts as one, VID_BASE). stay 1:",
    FIRES "// to each car's gun: a gun out of its range does nothing, the train never moves. Returns the orders given.",
    FIRES "OrderSalvo(int u,int stay,int x,int y,int i)   // i: the order, for its log line (PlanSay)",
    FIRES "{",
    FIRES "  int c,g,n,v,r,best,other;",
    FIRES "  n=0;",
    FIRES "  if( !Action(u,ACT_FIRST_ENGINE) )   // no train: a unit standing alone fires itself",
    FIRES "  {",
    FIRES "    Action(u,ACT_COOR_ATTACK,x,y);",
    FIRES "    return 1;",
    FIRES "  }",
    FIRES "  if( stay )",
    FIRES "  {",
    FIRES "    for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    FIRES "    {",
    FIRES "      g=Action(c,ACT_GET_LINK);",
    FIRES "      if( g )",
    FIRES "      {",
    FIRES "        Action(g,ACT_COOR_ATTACK,x,y);",
    FIRES "        n++;",
    FIRES "      }",
    FIRES "    }",
    FIRES "    return n;",
    FIRES "  }",
    FIRES "  best=0;",
    FIRES "  other=0;",
    FIRES "  for( c=Action(u,ACT_FIRST_ENGINE); c; c=Action(c,ACT_NEXT_ENGINE) )",
    FIRES "  {",
    FIRES "    v=GetUnitVid(c);",
    FIRES "#ifdef MOD_BASES",
    FIRES "    r=GetVid(v,VID_BASE);   // 85: a repair car, a mod's too; 5, 10: a mod's locomotive made from one (578)",
    FIRES "    if( r==5 || r==10 )",
    FIRES "      v=r;",
    FIRES "#else",
    FIRES "#ifdef VID_ROLE",
    FIRES "    r=GetVid(v,VID_ROLE);   // 85: a repair car, a mod's too",
    FIRES "#else",
    FIRES "    r=v;",
    FIRES "#endif",
    FIRES "#endif",
    FIRES "    if( r==85 )",
    FIRES "      v=85;",
    FIRES "    if( !best && (v==5 || v==10) )",
    FIRES "      best=c;",
    FIRES "    if( !other && v!=85 && v!=97 && !Action(c,ACT_GET_LINK) )",
    FIRES "      other=c;",
    FIRES "    if( !n && v!=85 && v!=97 )",
    FIRES "      n=c;",
    FIRES "  }",
    FIRES "  if( !best )",
    FIRES "    best=other;",
    FIRES "  if( !best )",
    FIRES "    best=n;",
    FIRES "  if( !best )",
    FIRES "    return 0;",
    FIRES "  Action(best,ACT_COOR_ATTACK,x,y);",
    FIRES "  if( PlanSay(i) )",
    FIRES "  Log(\"ORDER fires: the order to the car of VID \"+itoa(GetUnitVid(best)));",
    FIRES "  return 1;",
    FIRES "}",
    FIRES "// OrderShoot(i,t): a train firing at a point (order_state 10): a salvo when t reaches order_home_x[i], again every",
    FIRES "// order_radius[i] s, order_chase[i] times (0: for as long as the order stands), counted in order_target[i]; after",
    FIRES "// the last one the order is done (order_state 2: the train stands).",
    FIRES "OrderShoot(int i,int t)",
    FIRES "{",
    FIRES "  int u,k;",
    FIRES "  u=order_unit[i];",
    FIRES "  if( !GetUnitVid(u) )",
    FIRES "  {",
    FIRES "    order_state[i]=2;",
    FIRES "    Log(\"ORDER \"+itoa(i+1)+\" fires: the train is lost at \"+itoa(t)+\" s\");",
    FIRES "    return 0;",
    FIRES "  }",
    FIRES "  if( t<order_home_x[i] )",
    FIRES "    return 0;",
    FIRES "  k=OrderSalvo(u,order_task[i]==-11,order_to_x[i],order_to_y[i],i);",
    FIRES "  order_target[i]++;",
    FIRES "  order_home_x[i]=t+order_radius[i];",
    FIRES "  if( order_radius[i]<1 )",
    FIRES "    order_home_x[i]=t+1;",
    FIRES "  if( PlanSay(i) )",
    FIRES "  Log(\"ORDER \"+itoa(i+1)+\" fires at \"+itoa(order_to_x[i])+\",\"+itoa(order_to_y[i])+\": salvo \"+itoa(order_target[i])+\" at \"+itoa(t)+\" s, \"+itoa(k)+\" order(s), ammo \"+itoa(TrainProperty(u,PROP_AMMO_NO))+\", the train at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIRES "  if( order_chase[i]>0 && order_target[i]>=order_chase[i] )",
    FIRES "  {",
    FIRES "    order_state[i]=2;",
    FIRES "    if( PlanSay(i) )",
    FIRES "    Log(\"ORDER \"+itoa(i+1)+\" fires: done after \"+itoa(order_target[i])+\" salvo(s) at \"+itoa(t)+\" s\");",
    FIRES "  }",
    FIRES "  return 1;",
    FIRES "}",
    PLAN "// The plans (494; editor-mission.md \"A train's route and plan - the design\"): an order of two steps or more has them",
    PLAN "// in step_*[] from order_step[i]-1, order_steps[i] of them, the first the order itself. StepCopy(i,k): step k into the",
    PLAN "// order's columns, to be given anew (order_state 1, OrderTry) - its place, target and route's state cleared, no STARTS",
    PLAN "// AFTER (order_wait 0) nor start line (order_from); order_cur[i] the step, order_since[i] -1 until it has begun.",
    PLAN "StepCopy(int i,int k)",
    PLAN "{",
    PLAN "  int s;",
    PLAN "  s=order_step[i]-1+k;",
    PLAN "  order_cur[i]=k;",
    PLAN "  order_task[i]=step_task[s];",
    PLAN "  order_to_x[i]=step_to_x[s];",
    PLAN "  order_to_y[i]=step_to_y[s];",
    PLAN "  order_to_z[i]=step_to_z[s];",
    PLAN "  order_tvid[i]=step_tvid[s];",
    PLAN "  order_radius[i]=step_radius[s];",
    PLAN "  order_chase[i]=step_chase[s];",
    PLAN "  order_type[i]=step_type[s];",
    PLAN "  order_way[i]=step_way[s];",
    PLAN "  order_ways[i]=step_ways[s];",
    PLAN "  order_home_x[i]=0;",
    PLAN "  order_home_y[i]=0;",
    PLAN "  order_target[i]=0;",
    PLAN "  order_leg[i]=0;",
    PLAN "  order_from_x[i]=0;",
    PLAN "  order_from_y[i]=0;",
    PLAN "  order_wait[i]=0;",
    PLAN "  order_since[i]=-1;",
    PLAN "  order_state[i]=1;",
    PLAN "}",
    "OrderTry(int i,int t)",
    "{",
    "  int u,k;",
    "  string s;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "  {",
    "    order_state[i]=2;",
    "    Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\": the train was lost before its order\");",
    "    return 0;",
    "  }",
    PLAN "  if( order_cur[i]<0 )   // built again (PlanReorder): its plan from step 1",
    PLAN "    StepCopy(i,0);",
    "  if( t<order_wait[i] )   // it starts later",
    "    return 0;",
    "  if( (order_from_x[i] || order_from_y[i]) && t<30+order_wait[i] )   // pushed along a line first: stopped past its end",
    "  {",
    "    MissionCars(u);",
    "    if( SizeTo(u,order_from_x[i],order_from_y[i]+order_from_z[i])>=40+48*mission_count || Action(u,ACT_GET_SPEED) )",
    "      return 0;",
    "  }",
    FIRES "  if( order_task[i]==-10 || order_task[i]==-11 )   // fires at a point: drives into range (-10) or stays (-11)",
    FIRES "  {",
    FIRES "    order_state[i]=10;",
    FIRES "    order_target[i]=0;",
    FIRES "    order_home_x[i]=t;",
    FIRES "    if( PlanSay(i) )   // 637",
    FIRES "    Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\" train 1 fires at \"+itoa(order_to_x[i])+\",\"+itoa(order_to_y[i])+\" every \"+itoa(order_radius[i])+\" s, \"+itoa(order_chase[i])+\" time(s) (0 without end) at \"+itoa(t)+\" s\");",
    FIRES "    return OrderShoot(i,t);",
    FIRES "  }",
    PLAN "  if( order_task[i]==-12 )   // a plan's WAIT: it stands for the step's time (StepTact)",
    PLAN "  {",
    PLAN "    Action(u,ACT_STOP);",
    PLAN "    order_state[i]=2;",
    PLAN "    if( PlanSay(i) )   // 637",
    PLAN "    Log(\"ORDER \"+itoa(i+1)+\" plan: waits \"+itoa(step_for[order_step[i]-1+order_cur[i]])+\" s at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    PLAN "    return 1;",
    PLAN "  }",
    "  if( order_task[i]<=-5 && order_task[i]>=-7 )   // watches an area (-5), hunts (-6), guards its point (-7)",
    "  {",
    "    k=0;",
    "    if( order_home_x[i] || order_home_y[i] )   // a train built again (PlanReorder): the lost one's place",
    "      k=1;",
    "    if( !k )",
    "    {",
    "      order_home_x[i]=GetX(u);   // its own place: where it stands now (-5, -6), its point (-7)",
    "      order_home_y[i]=GetY(u);",
    "      if( order_task[i]==-6 )   // hunting: the whole map round where it starts",
    "      {",
    "        order_to_x[i]=GetX(u);",
    "        order_to_y[i]=GetY(u);",
    "        order_to_z[i]=0;",
    "      }",
    "      if( order_task[i]==-7 )   // guarding its point",
    "      {",
    "        order_home_x[i]=order_to_x[i];",
    "        order_home_y[i]=order_to_y[i]+order_to_z[i];",
    "      }",
    "    }",
    "    s=\"\";",
    "    if( k || order_task[i]==-7 )   // it drives there: the guard to its point, one built again home",
    "      Action(u,ACT_MOVE,order_home_x[i],order_home_y[i]);",
    "    if( k )",
    "      s=\" (built again at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", drives there)\";",
    "    order_state[i]=4;",
    "    order_target[i]=0;",
    PLAN "    if( PlanSay(i) )   // 637",
    "    Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\" train 1 watches \"+itoa(order_to_x[i])+\",\"+itoa(order_to_y[i])+\" radius \"+itoa(order_radius[i])+\" chase \"+itoa(order_chase[i])+\" from its place \"+itoa(order_home_x[i])+\",\"+itoa(order_home_y[i])+s+\" at \"+itoa(t)+\" s\");",
    "    return 1;",
    "  }",
    "  if( order_task[i]==-4 )   // attack an object; the enemy's train goes to the AI once it is gone",
    "  {",
    "    order_target[i]=FindNearestSprite(GETSPRITE_VID+order_tvid[i],order_to_x[i],order_to_y[i]+order_to_z[i],30);",
    "    order_state[i]=2;",
    "    if( !order_target[i] )",
    "    {",
    PLAN "      if( PlanSay(i) )   // 637",
    "      Log(\"ORDER \"+itoa(i+1)+\" task -4: no VID \"+itoa(order_tvid[i])+\" at \"+itoa(order_to_x[i])+\",\"+itoa(order_to_y[i]));",
    "      return 0;",
    "    }",
    "    Action(u,ACT_ATTACK,order_target[i]);",
    "    order_state[i]=3;",
    PLAN "    if( PlanSay(i) )   // 637",
    "    Log(\"ORDER \"+itoa(i+1)+\" task -4 train 1 attacks VID \"+itoa(order_tvid[i])+\" at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "    return 1;",
    "  }",
    WAY "  if( order_ways[i] && (order_task[i]==-2 || order_task[i]==-3) )   // through way points (WayStart)",
    WAY "    return WayStart(i,t);",
    PLAN "  if( order_steps[i]>1 && order_task[i]==-2 )   // a plan's drive: its end and give-up are a route's (WayStart, WayCheck)",
    PLAN "    return WayStart(i,t);",
    "  k=-1;",
    "  if( order_task[i]==-2 )",
    "    Action(u,ACT_MOVE,order_to_x[i],order_to_y[i]+order_to_z[i]);",
    "  if( order_task[i]==-3 )",
    "  {",
    "    PatrolEngine(u,order_to_x[i],order_to_y[i]);",
    "    if( order_chase[i]==1 || order_chase[i]==2 )   // it leaves its route for a hostile train (OrderPatrol)",
    "    {",
    "      order_home_x[i]=GetX(u);   // the route's first end: where it starts to patrol",
    "      order_home_y[i]=GetY(u);",
    "      order_state[i]=7;",
    "      order_target[i]=0;",
    PLAN "      if( PlanSay(i) )   // 637",
    "      Log(\"ORDER \"+itoa(i+1)+\" task -3 train 1 patrols \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\" - \"+itoa(order_to_x[i])+\",\"+itoa(order_to_y[i])+\" radius \"+itoa(order_radius[i])+\" chase \"+itoa(order_chase[i])+\" at \"+itoa(t)+\" s\");",
    "      return 1;",
    "    }",
    "  }",
    "  if( order_task[i]>=0 )",
    "  {",
    "    k=find_num();",
    "    if( k>=0 )",
    "    {",
    "      ai_trains[k]=u;",
    "      ai_trains_type[k]=order_type[i];",
    "      ai_trains_task[k]=order_task[i];",
    "      ai_trains_task2[k]=ATA_NONE;",
    "      ai_trains_task_backup[k]=ATA_NONE;",
    "      ai_trains_behave[k]=0;",
    "      ai_trains_time[k]=GetTime();",
    "      ai_trains_random_task[k]=0;",
    "    }",
    "  }",
    PLAN "  if( k<0 && order_task[i]>=0 && order_steps[i]>1 )   // a plan's step of the AI with no slot free: again in a second,",
    PLAN "  {                                                     // logged once (order_target -1 then), NEXT AFTER from this try",
    PLAN "    if( !order_target[i] )",
    PLAN "      if( PlanSay(i) )   // 637",
    PLAN "      Log(\"ORDER \"+itoa(i+1)+\" plan: step \"+itoa(order_cur[i]+1)+\" of \"+itoa(order_steps[i])+\", task \"+itoa(order_task[i])+\": no free AI slot at \"+itoa(t)+\" s - it tries again every second\");",
    PLAN "    order_target[i]=-1;",
    PLAN "    if( order_since[i]<0 )",
    PLAN "      order_since[i]=t;",
    PLAN "    return 0;",
    PLAN "  }",
    PLAN "  if( order_target[i]<0 )",
    PLAN "    order_target[i]=0;",
    "  order_state[i]=2;",
    PLAN "  if( PlanSay(i) )   // 637",
    "  Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\" train 1 slot \"+itoa(k)+\" at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "  return 1;",
    "}",
    "// OrderTarget(i,t): a train attacking its target (order_state 3) - the target's variable is 0 once it",
    "// is gone; then the enemy's train goes to the AI to attack, the others' stays.",
    "OrderTarget(int i,int t)",
    "{",
    "  int u,k;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "  {",
    "    order_state[i]=2;",
    "    return 0;",
    "  }",
    "  if( order_target[i] )",
    "    if( GetUnitVid(order_target[i]) )",
    "      return 0;",
    "  order_state[i]=2;",
    "  k=-1;",
    PLAN "  if( order_steps[i]>1 && (order_cur[i]<order_steps[i]-1 || order_end[i]) )   // a plan: its next step (StepTact),",
    PLAN "  {                                                   // not the AI - the last step kept (KEEP THE LAST) as a single order",
    PLAN "    if( PlanSay(i) )   // 637",
    PLAN "    Log(\"ORDER \"+itoa(i+1)+\" target gone at \"+itoa(t)+\" s\");",
    PLAN "    return 1;",
    PLAN "  }",
    "  if( Action(u,ACT_GET_ARMY)==1 )",
    "  {",
    "    k=find_num();",
    "    if( k>=0 )",
    "    {",
    "      ai_trains[k]=u;",
    "      ai_trains_type[k]=order_type[i];",
    "      ai_trains_task[k]=ATA_FIGHT;",
    "      ai_trains_task2[k]=ATA_NONE;",
    "      ai_trains_task_backup[k]=ATA_NONE;",
    "      ai_trains_behave[k]=0;",
    "      ai_trains_time[k]=GetTime();",
    "      ai_trains_random_task[k]=0;",
    "    }",
    "  }",
    PLAN "  if( PlanSay(i) )   // 637",
    "  Log(\"ORDER \"+itoa(i+1)+\" target gone at \"+itoa(t)+\" s, AI slot \"+itoa(k));",
    "  return 1;",
    "}",
    "// The armies' hostility as the map's roles have it (armies.lgc; on a map without a table of its own the",
    "// FACTIONS rules: ours and the enemy fight each other, an army that answers only whoever attacks it -",
    "// the neutrals by default - attacks nobody first and is attacked first only by an army against all",
    "// sides, the pirates by default, or, the neutrals' trains, by the enemy with NEUTRAL_TRAINS).",
    "// OrderPeaceful: an army that fires at no one on its own.",
    "OrderPeaceful(int a)",
    "{",
    "  return ArmyRole(a,ARMYROLE_FIRES)==0;",
    "}",
    "// By the map's roles (armies.lgc): an army is hostile to one it fights on its own, and with NEUTRAL_TRAINS",
    "// to one whose trains its guns take.",
    "OrderHostile(int army,int a)",
    "{",
    "  if( a==army )",
    "    return 0;",
    "  if( ArmyFires(army,a) )",
    "    return 1;",
    "#ifdef NEUTRAL_TRAINS",
    "  return (ArmyRole(army,ARMYROLE_TRAINS)>>a)&1;",
    "#endif",
    "  return 0;",
    "}",
    "// OrderFoe(army,x,y,r): the train of an army hostile to `army` nearest to x,y within r, 0 none.",
    "OrderFoe(int army,int x,int y,int r)",
    "{",
    "  int a,u,best,d,bd;",
    "  best=0;",
    "  bd=r+1;",
    "  for( a=0; a<4; a++ )",
    "    if( OrderHostile(army,a) )",
    "    {",
    "      u=FindNearestSprite(GETSPRITE_UNIT+GETSPRITE_CLASS+B_ENGINE+GETSPRITE_ARMY(a),x,y,r);",
    "      if( u )",
    "      {",
    "        d=SizeTo(u,x,y);",
    "        if( d<bd )",
    "        {",
    "          bd=d;",
    "          best=u;",
    "        }",
    "      }",
    "    }",
    "  return best;",
    "}",
    "// OrderArea(i,t): a train watching an area (order_state 4 at its own place, order_home, or on its way",
    "// back there; 5 after a target). The area is order_radius round order_to - anywhere, the train does",
    "// not drive there: it takes the nearest hostile train within the radius and 120 px more of the",
    "// area's centre (ACT_ATTACK; one coming near is taken before it is in) and, once the target is gone",
    "// - or, unless it chases (order_chase), 240 px past the area's edge -, the next one in the area,",
    "// else it drives back to its own place (ACT_MOVE). The others: the hunt (-6) has the whole map and",
    "// chases; the guard of a point (-7) has 150 px round its point, its own place, and lets the target",
    "// go at 1.5 radii from it or the train at 2 radii.",
    "OrderArea(int i,int t)",
    "{",
    "  int u,f,px,py,r,k,r_in,r_out;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "  {",
    "    order_state[i]=2;",
    "    Log(\"ORDER \"+itoa(i+1)+\" area: the train is lost at \"+itoa(t)+\" s\");",
    "    return 0;",
    "  }",
    "  px=order_to_x[i];",
    "  py=order_to_y[i]+order_to_z[i];",
    "  r=order_radius[i];",
    "  r_in=r;",
    "  r_out=r*3/2;",
    "  if( order_task[i]==-5 )",
    "  {",
    "    r_in=r+120;",
    "    r_out=r+240;",
    "  }",
    "  if( order_state[i]==5 )",
    "  {",
    "    k=0;",
    "    if( order_target[i] )",
    "      if( GetUnitVid(order_target[i]) )",
    "      {",
    "        k=1;",
    "        if( !order_chase[i] )",
    "        {",
    "          if( SizeTo(order_target[i],px,py)>r_out )",
    "            k=0;",
    "          if( order_task[i]==-7 )",
    "            if( SizeTo(u,px,py)>r*2 )",
    "              k=0;",
    "        }",
    "      }",
    "    if( k )",
    "      return 0;",
    "    f=OrderFoe(Action(u,ACT_GET_ARMY),px,py,r_in);",
    "    if( f && f!=order_target[i] )   // the next one in the area",
    "    {",
    "      order_target[i]=f;",
    "      Action(u,ACT_ATTACK,f);",
    "      Log(\"ORDER \"+itoa(i+1)+\" area: attacks VID \"+itoa(GetUnitVid(f))+\" army \"+itoa(Action(f,ACT_GET_ARMY))+\" at \"+itoa(t)+\" s, \"+itoa(SizeTo(f,px,py))+\" px from the area's centre\");",
    "      return 1;",
    "    }",
    "    order_state[i]=4;",
    "    order_target[i]=0;",
    "    Action(u,ACT_MOVE,order_home_x[i],order_home_y[i]);",
    "    Log(\"ORDER \"+itoa(i+1)+\" area: back to its place \"+itoa(order_home_x[i])+\",\"+itoa(order_home_y[i])+\" at \"+itoa(t)+\" s from \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "    return 1;",
    "  }",
    "  f=OrderFoe(Action(u,ACT_GET_ARMY),px,py,r_in);",
    "  if( !f )",
    "    return 0;",
    "  order_target[i]=f;",
    "  order_state[i]=5;",
    "  Action(u,ACT_ATTACK,f);",
    "  Log(\"ORDER \"+itoa(i+1)+\" area: attacks VID \"+itoa(GetUnitVid(f))+\" army \"+itoa(Action(f,ACT_GET_ARMY))+\" at \"+itoa(t)+\" s, \"+itoa(SizeTo(f,px,py))+\" px from the area's centre, the train at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "  return 1;",
    "}",
    "// OrderPatrol(i,t): a patrolling train that leaves its route for a hostile train - order_chase 2 RETURNS,",
    "// 1 CHASES; 0 and 3 keep to the route, the engine's patrol alone (every map before 2026-12-10). order_state",
    "// 7 on its route, 8 after a target, 9 on its way back. It takes the nearest hostile train within",
    "// order_radius of itself (ACT_ATTACK, OrderFoe) and keeps where it left the route (order_leave): RETURNS",
    "// lets the target go once it is 240 px past the radius from there, CHASES once it is gone. Then the next",
    "// one within the radius of the train, else it drives back to the nearer end of its route (ACT_MOVE) and",
    "// patrols from there to the other end (PatrolEngine from a place between the ends would shorten the route).",
    "int order_leave_x[256];",
    "int order_leave_y[256];",
    "OrderPatrol(int i,int t)",
    "{",
    "  int u,f,r,k,hx,hy,ex,ey;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "  {",
    "    order_state[i]=2;",
    "    Log(\"ORDER \"+itoa(i+1)+\" patrol: the train is lost at \"+itoa(t)+\" s\");",
    "    return 0;",
    "  }",
    "  r=order_radius[i];",
    "  hx=order_home_x[i];",
    "  hy=order_home_y[i];",
    "  ex=order_to_x[i];",
    "  ey=order_to_y[i]+order_to_z[i];",
    "  if( order_state[i]==8 )",
    "  {",
    "    k=0;",
    "    if( order_target[i] )",
    "      if( GetUnitVid(order_target[i]) )",
    "      {",
    "        k=1;",
    "        if( order_chase[i]==2 && i<256 )",
    "          if( SizeTo(order_target[i],order_leave_x[i],order_leave_y[i])>r+240 )",
    "            k=0;",
    "      }",
    "    if( k )",
    "      return 0;",
    "    f=OrderFoe(Action(u,ACT_GET_ARMY),GetX(u),GetY(u),r);",
    "    if( f && order_chase[i]==2 && i<256 )   // RETURNS: not one past where it lets a target go",
    "      if( SizeTo(f,order_leave_x[i],order_leave_y[i])>r+240 )",
    "        f=0;",
    "    if( f && f!=order_target[i] )   // the next one near",
    "    {",
    "      order_target[i]=f;",
    "      Action(u,ACT_ATTACK,f);",
    "      Log(\"ORDER \"+itoa(i+1)+\" patrol: attacks VID \"+itoa(GetUnitVid(f))+\" army \"+itoa(Action(f,ACT_GET_ARMY))+\" at \"+itoa(t)+\" s, \"+itoa(SizeTo(f,GetX(u),GetY(u)))+\" px from the train\");",
    "      return 1;",
    "    }",
    "    order_state[i]=9;",
    "    order_target[i]=0;",
    WAY "    if( order_leg[i] )   // a route: back to the point of the leg it left",
    WAY "    {",
    WAY "      WayGoal(i);",
    WAY "      Action(u,ACT_MOVE,way_gx,way_gy);",
    WAY "    }",
    WAY "    else",
    "    if( SizeTo(u,hx,hy)<=SizeTo(u,ex,ey) )",
    "      Action(u,ACT_MOVE,hx,hy);",
    "    else",
    "      Action(u,ACT_MOVE,ex,ey);",
    "    Log(\"ORDER \"+itoa(i+1)+\" patrol: back to its route at \"+itoa(t)+\" s from \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "    return 1;",
    "  }",
    "  f=OrderFoe(Action(u,ACT_GET_ARMY),GetX(u),GetY(u),r);",
    "  if( f && order_chase[i]==2 && order_state[i]==9 && i<256 )   // on its way back: the same",
    "    if( SizeTo(f,order_leave_x[i],order_leave_y[i])>r+240 )",
    "      f=0;",
    "  if( f )",
    "  {",
    "    if( order_state[i]==7 && i<256 )   // where it leaves the route",
    "    {",
    "      order_leave_x[i]=GetX(u);",
    "      order_leave_y[i]=GetY(u);",
    "    }",
    "    order_target[i]=f;",
    "    order_state[i]=8;",
    "    Action(u,ACT_ATTACK,f);",
    "    Log(\"ORDER \"+itoa(i+1)+\" patrol: attacks VID \"+itoa(GetUnitVid(f))+\" army \"+itoa(Action(f,ACT_GET_ARMY))+\" at \"+itoa(t)+\" s, \"+itoa(SizeTo(f,GetX(u),GetY(u)))+\" px from the train at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "    return 1;",
    "  }",
    "  if( order_state[i]!=9 )",
    "    return 0;",
    WAY "  if( order_leg[i] )   // a route: on it again near the leg's point, its next leg from there (WayNext)",
    WAY "  {",
    WAY "    WayGoal(i);",
    WAY "    if( !WayNear(u,way_gx,way_gy) || Action(u,ACT_GET_COMMAND)==COM_ENGINE_MOVE )",
    WAY "    {",
    WAY "      if( !Action(u,ACT_GET_SPEED) && Action(u,ACT_GET_COMMAND)!=COM_ENGINE_MOVE )   // stopped short of it: on again",
    WAY "        Action(u,ACT_MOVE,way_gx,way_gy);",
    WAY "      return 0;",
    WAY "    }",
    WAY "    order_state[i]=7;",
    WAY "    Log(\"ORDER \"+itoa(i+1)+\" patrol: on its route again at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    WAY "    return WayNext(i,t);",
    WAY "  }",
    "  if( MissionAt(u,hx,hy) )   // at an end: the patrol again, to the other end",
    "    PatrolEngine(u,order_to_x[i],order_to_y[i]);",
    "  else if( MissionAt(u,ex,ey) )",
    "    PatrolEngine(u,hx,hy);",
    "  else",
    "  {",
    "    if( !Action(u,ACT_GET_SPEED) )   // stopped short of it: on again",
    "    {",
    "      if( SizeTo(u,hx,hy)<=SizeTo(u,ex,ey) )",
    "        Action(u,ACT_MOVE,hx,hy);",
    "      else",
    "        Action(u,ACT_MOVE,ex,ey);",
    "    }",
    "    return 0;",
    "  }",
    "  order_state[i]=7;",
    "  Log(\"ORDER \"+itoa(i+1)+\" patrol: on its route again at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    "  return 1;",
    "}",
    "// OrderKept(i,t): the train of order i is still of the army the order was given for (order_army, its",
    "// army when it was found or built again). One another army has (MissionOwner) keeps nothing of the",
    "// order: the runner gives it no more commands (order_state 6, for good - taken back later, it is not",
    "// ordered again), MissionDrop leaves it to its new army, and the log says it once. A lost train is",
    "// left to the paths that log it.",
    "OrderKept(int i,int t)",
    "{",
    "  int u,a,c;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "    return 1;",
    "  a=MissionOwner(u,order_army[i]);",
    "  if( a==order_army[i] )",
    "    return 1;",
    "  c=MissionDrop(u);",
    "  order_state[i]=6;",
    "  order_target[i]=0;",
    "  Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\": the train is now army \"+itoa(a)+\"'s - order dropped at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", its command \"+itoa(c));",
    "  return 0;",
    "}",
    "// OrderPlayer(i,t): its player has given the train of order i an order of their own (PlayerOrder: the input of a",
    "// single game, a match's commands of either side) - the player's order wins, as an arrival's fight's: the editor's",
    "// order is dropped for good (order_state 6, as OrderKept), at any state - before it began too -, the AI's slot freed",
    "// (MissionFree) and the player's command left as it is. 1 when dropped.",
    "OrderPlayer(int i,int t)",
    "{",
    "  int u;",
    "  u=order_unit[i];",
    "  if( !GetUnitVid(u) )",
    "    return 0;",
    "  if( !PlayerOrder(u,0) )",
    "    return 0;",
    "  MissionFree(u);",
    "  order_state[i]=6;",
    "  order_target[i]=0;",
    "  Log(\"ORDER \"+itoa(i+1)+\" task \"+itoa(order_task[i])+\": its player gave the train an order - order dropped at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", its command \"+itoa(Action(u,ACT_GET_COMMAND)));",
    "  return 1;",
    "}",
    PLAN "// StepTact(i,t): once a second, order i's plan - its step ends: WAIT after its time (step_for), a drive when its route",
    PLAN "// has ended at its point or given it up (order_leg 0: WayNext), a target when it is gone, a fire at a point after its",
    PLAN "// salvos, and any after NEXT AFTER (step_for; 0: never for the lasting kinds - patrol, area, hunt, guard, the AI's).",
    PLAN "// Then the train's command is taken back and its AI slot freed (MissionDrop), and the next step is copied (StepCopy)",
    PLAN "// and given at once (OrderTry). After the last: KEEP THE LAST (order_end 0) never ends it, STOP (1) leaves the train",
    PLAN "// standing out of the AI's slot (order_cur past the last), REPEAT (2) from step 1 without STARTS AFTER.",
    PLAN "StepTact(int i,int t)",
    PLAN "{",
    PLAN "  int u,k,f,d;",
    PLAN "  u=order_unit[i];",
    PLAN "  if( (order_state[i]==1 && order_since[i]<0) || order_cur[i]<0 || order_cur[i]>=order_steps[i] )   // still to begin;",
    PLAN "    return 0;                                                  // an AI step waiting for a slot counts its NEXT AFTER",
    PLAN "  if( !GetUnitVid(u) )",
    PLAN "    return 0;",
    PLAN "  k=order_cur[i];",
    PLAN "  if( order_since[i]<0 )",
    PLAN "  {",
    PLAN "    if( !k )   // the plan's start (a step StepTact gives has its time from there, logged there)",
    PLAN "      Log(\"ORDER \"+itoa(i+1)+\" plan: step 1 of \"+itoa(order_steps[i])+\", task \"+itoa(order_task[i])+\" at \"+itoa(t)+\" s\");",
    PLAN "    order_since[i]=t;",
    PLAN "  }",
    PLAN "  if( k==order_steps[i]-1 && !order_end[i] )   // KEEP THE LAST: the last step goes on",
    PLAN "    return 0;",
    PLAN "  f=step_for[order_step[i]-1+k];",
    PLAN "  d=0;",
    PLAN "  if( order_task[i]==-12 )",
    PLAN "  {",
    PLAN "    if( t-order_since[i]>=f )",
    PLAN "      d=1;",
    PLAN "  }",
    PLAN "  else if( order_task[i]==-2 || order_task[i]==-4 || order_task[i]==-10 || order_task[i]==-11 )",
    PLAN "  {",
    PLAN "    if( order_state[i]==2 && !order_leg[i] )",
    PLAN "      d=1;",
    PLAN "  }",
    PLAN "  if( f>0 && t-order_since[i]>=f )   // NEXT AFTER",
    PLAN "    d=1;",
    PLAN "  if( !d )",
    PLAN "    return 0;",
    PLAN "  MissionDrop(u);",
    PLAN "  k++;",
    PLAN "  if( k>=order_steps[i] )",
    PLAN "  {",
    PLAN "    if( order_end[i]!=2 )   // STOP",
    PLAN "    {",
    PLAN "      order_cur[i]=order_steps[i];",
    PLAN "      order_state[i]=2;",
    PLAN "      order_leg[i]=0;",
    PLAN "      Log(\"ORDER \"+itoa(i+1)+\" plan: done - it stops at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    PLAN "      return 1;",
    PLAN "    }",
    PLAN "    k=0;   // REPEAT",
    PLAN "  }",
    PLAN "  if( PlanSay(i) )   // 637",
    PLAN "  Log(\"ORDER \"+itoa(i+1)+\" plan: step \"+itoa(k+1)+\" of \"+itoa(order_steps[i])+\", task \"+itoa(step_task[order_step[i]-1+k])+\" at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    PLAN "  StepCopy(i,k);",
    PLAN "  order_since[i]=t;   // its time from now: WAIT 10 given at T ends at T+10",
    PLAN "  return OrderTry(i,t);",
    PLAN "}",
    "OrdersTact(int t)",
    "{",
    "  int i;",
    "  for( i=0; i<ORDERS; i++ )",
    FIRES "    if( order_state[i]>=1 && order_state[i]<=10 && order_state[i]!=6 )   // 6: dropped",
    NOFIRES "    if( order_state[i]>=1 && order_state[i]<=9 && order_state[i]!=6 )   // 6: dropped",
    "      if( OrderKept(i,t) )",
    "      if( !OrderPlayer(i,t) )",
    "      {",
    "        if( order_state[i]==1 )",
    "          OrderTry(i,t);",
    FIRES "        else if( order_state[i]==10 )",
    FIRES "          OrderShoot(i,t);",
    "        else if( order_state[i]==3 )",
    "          OrderTarget(i,t);",
    "        else if( order_state[i]==4 || order_state[i]==5 )",
    "          OrderArea(i,t);",
    "        else if( order_state[i]>=7 )",
    "          OrderPatrol(i,t);",
    WAY "        if( order_leg[i] && (order_state[i]==2 || order_state[i]==7) )   // on a route (WayCheck)",
    WAY "          WayCheck(i,t);",
    PLAN "        if( order_steps[i]>1 )   // a plan: its next step",
    PLAN "          StepTact(i,t);",
    "      }",
    "}",
    "// ArrivalOnPoint(i): a train of a patrol (-3) that reached its point (MissionAt: either end there)",
    "// patrols to the other end from there; one another army has on its way is left to it (MissionOwner).",
    "ArrivalOnPoint(int i)",
    "{",
    "  int a,c;",
    "  if( arrival_task[i]!=-3 || !arrival_unit[i] )",
    "    return 0;",
    "  if( !GetUnitVid(arrival_unit[i]) )",
    "  {",
    "    arrival_unit[i]=0;",
    "    return 0;",
    "  }",
    "  a=MissionOwner(arrival_unit[i],arrival_army[i]);",
    "  if( a!=arrival_army[i] )   // another army has it: no patrol (OrderKept)",
    "  {",
    "    c=MissionDrop(arrival_unit[i]);",
    "    Log(\"ARRIVAL \"+itoa(i+1)+\": its train is now army \"+itoa(a)+\"'s - its patrol dropped, its command \"+itoa(c));",
    "    arrival_unit[i]=0;",
    "    return 0;",
    "  }",
    "  if( !MissionAt(arrival_unit[i],arrival_to_x[i],arrival_to_y[i]+arrival_to_z[i]) )",
    "    return 0;",
    "  PatrolEngine(arrival_unit[i],arrival_to2_x[i],arrival_to2_y[i]);",
    "  arrival_unit[i]=0;",
    "  return 1;",
    "}",
    FIGHT "// The fights of the arrivals (arrival_task -4 attacks a target, -6 attacks from the entry, -7 guards a point, -9",
    FIGHT "// attacks from a point), once a second: each train in its slot of fight_*[] (ArrivalFightSlot), fight_state 1 just",
    FIGHT "// made, 2 on its way to the point it attacks from, 3 at its target, 4 at its point or on its way there, 5 after a",
    FIGHT "// hostile train. Its point is arrival_to - for -6 the rail point nearest the middle of the map the track from the",
    FIGHT "// entry leads to (the editor's), so a train that attacks never goes back to its entry and holds no later wave there.",
    FIGHT "// The slot is free again (fight_unit 0) once the train is gone (its value reads 0), its player gave it an order of",
    FIGHT "// their own (PlayerOrder: the player's order wins, for good), another army has it (MissionOwner, as OrderKept) or its",
    FIGHT "// target is gone.",
    FIGHT "// ArrivalHostile(army,a,all): the train of `army` takes on army a - the map's rules (OrderHostile); `all`: it attacks",
    FIGHT "// (-6, -9), so the train of an army that answers only its attackers (the neutrals by default) takes on every other army -",
    FIGHT "// that train alone, the army's rule for its other trains stays.",
    FIGHT "ArrivalHostile(int army,int a,int all)",
    FIGHT "{",
    FIGHT "  if( a==army )",
    FIGHT "    return 0;",
    FIGHT "  if( all && OrderPeaceful(army) )",
    FIGHT "    return 1;",
    FIGHT "  return OrderHostile(army,a);",
    FIGHT "}",
    FIGHT "// ArrivalFoe(army,all,x,y,r): the train of an army ArrivalHostile names nearest to x,y within r, 0 none (as OrderFoe).",
    FIGHT "ArrivalFoe(int army,int all,int x,int y,int r)",
    FIGHT "{",
    FIGHT "  int a,u,best,d,bd;",
    FIGHT "  best=0;",
    FIGHT "  bd=r+1;",
    FIGHT "  for( a=0; a<4; a++ )",
    FIGHT "    if( ArrivalHostile(army,a,all) )",
    FIGHT "    {",
    FIGHT "      u=FindNearestSprite(GETSPRITE_UNIT+GETSPRITE_CLASS+B_ENGINE+GETSPRITE_ARMY(a),x,y,r);",
    FIGHT "      if( u )",
    FIGHT "      {",
    FIGHT "        d=SizeTo(u,x,y);",
    FIGHT "        if( d<bd )",
    FIGHT "        {",
    FIGHT "          bd=d;",
    FIGHT "          best=u;",
    FIGHT "        }",
    FIGHT "      }",
    FIGHT "    }",
    FIGHT "  return best;",
    FIGHT "}",
    FIGHT "// ArrivalTargetGone(k,u,i,t): the target of fight slot k is gone - the enemy's train goes to its AI to attack, the",
    FIGHT "// others' stays (as OrderTarget); the slot is free.",
    FIGHT "ArrivalTargetGone(int k,int u,int i,int t)",
    FIGHT "{",
    FIGHT "  int c;",
    FIGHT "  fight_unit[k]=0;",
    FIGHT "  c=-1;",
    FIGHT "  if( fight_army[k]==1 )",
    FIGHT "  {",
    FIGHT "    c=find_num();",
    FIGHT "    if( c>=0 )",
    FIGHT "    {",
    FIGHT "      ai_trains[c]=u;",
    FIGHT "      ai_trains_type[c]=arrival_type[i];",
    FIGHT "      ai_trains_task[c]=ATA_FIGHT;",
    FIGHT "      ai_trains_task2[c]=ATA_NONE;",
    FIGHT "      ai_trains_task_backup[c]=ATA_NONE;",
    FIGHT "      ai_trains_behave[c]=0;",
    FIGHT "      ai_trains_time[c]=GetTime();",
    FIGHT "      ai_trains_random_task[c]=arrival_raid[i];",
    FIGHT "    }",
    FIGHT "  }",
    FIGHT "  Log(\"ARRIVAL \"+itoa(i+1)+\" fight \"+itoa(k+1)+\": its target is gone at \"+itoa(t)+\" s, AI slot \"+itoa(c));",
    FIGHT "  return 1;",
    FIGHT "}",
    FIGHT "// ArrivalFight(k,t): the train of fight slot k. A target: found by its VID and place (30 px, as OrderTry), attacked",
    FIGHT "// until it is gone (none there: the train drives to its place). An attack from a point drives there first. Then the",
    FIGHT "// attack takes the hostile train nearest to itself on the whole map, one after another, and chases each; the guard",
    FIGHT "// the nearest within arrival_radius of its point, and lets it go 1.5 radii from the point or at 2 radii itself (as",
    FIGHT "// OrderArea's guard). With none left it drives to its point.",
    FIGHT "ArrivalFight(int k,int t)",
    FIGHT "{",
    FIGHT "  int i,u,a,c,f,s,x,y,r,all;",
    FIGHT "  string n;",
    FIGHT "  u=fight_unit[k];",
    FIGHT "  if( !u )",
    FIGHT "    return 0;",
    FIGHT "  i=fight_arrival[k];",
    FIGHT "  n=\"ARRIVAL \"+itoa(i+1)+\" fight \"+itoa(k+1);",
    FIGHT "  if( PlayerOrder(u,0) )   // its player's own order wins: the arrival's order is dropped for good",
    FIGHT "  {",
    FIGHT "    fight_unit[k]=0;",
    FIGHT "    Log(n+\": its player gave the train an order - the arrival's order dropped at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIGHT "    return 0;",
    FIGHT "  }",
    FIGHT "  a=MissionOwner(u,fight_army[k]);",
    FIGHT "  if( a!=fight_army[k] )   // another army has it: it keeps nothing of the order (OrderKept)",
    FIGHT "  {",
    FIGHT "    c=MissionDrop(u);",
    FIGHT "    fight_unit[k]=0;",
    FIGHT "    Log(n+\": the train is now army \"+itoa(a)+\"'s - order dropped at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\", its command \"+itoa(c));",
    FIGHT "    return 0;",
    FIGHT "  }",
    FIGHT "  x=arrival_to_x[i];",
    FIGHT "  y=arrival_to_y[i]+arrival_to_z[i];",
    FIGHT "  s=fight_state[k];",
    FIGHT "  if( arrival_task[i]==-4 )",
    FIGHT "  {",
    FIGHT "    if( s==1 )",
    FIGHT "    {",
    FIGHT "      fight_target[k]=FindNearestSprite(GETSPRITE_VID+arrival_tvid[i],x,y,30);",
    FIGHT "      if( !fight_target[k] )",
    FIGHT "      {",
    FIGHT "        fight_unit[k]=0;",
    FIGHT "        Action(u,ACT_MOVE,x,y);",
    FIGHT "        Log(n+\": no VID \"+itoa(arrival_tvid[i])+\" at \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i])+\" - the train drives there, at \"+itoa(t)+\" s\");",
    FIGHT "        return 0;",
    FIGHT "      }",
    FIGHT "      Action(u,ACT_ATTACK,fight_target[k]);",
    FIGHT "      fight_state[k]=3;",
    FIGHT "      Log(n+\": attacks its target VID \"+itoa(arrival_tvid[i])+\" at \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i])+\" at \"+itoa(t)+\" s from \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIGHT "      return 1;",
    FIGHT "    }",
    FIGHT "    if( fight_target[k] )",
    FIGHT "      if( GetUnitVid(fight_target[k]) )",
    FIGHT "        return 0;",
    FIGHT "    return ArrivalTargetGone(k,u,i,t);",
    FIGHT "  }",
    FIGHT "  if( s==1 && arrival_task[i]==-9 )   // to its point first",
    FIGHT "  {",
    FIGHT "    fight_state[k]=2;",
    FIGHT "    Action(u,ACT_MOVE,x,y);",
    FIGHT "    Log(n+\": drives to \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i])+\" at \"+itoa(t)+\" s, to attack from there\");",
    FIGHT "    return 1;",
    FIGHT "  }",
    FIGHT "  if( s==2 )",
    FIGHT "  {",
    FIGHT "    if( !MissionAt(u,x,y) )",
    FIGHT "    {",
    FIGHT "      if( !Action(u,ACT_GET_SPEED) )   // stopped short of it: on again",
    FIGHT "        Action(u,ACT_MOVE,x,y);",
    FIGHT "      return 0;",
    FIGHT "    }",
    FIGHT "    fight_state[k]=4;",
    FIGHT "    s=4;",
    FIGHT "    Log(n+\": at its point at \"+itoa(t)+\" s - it attacks from there\");",
    FIGHT "  }",
    FIGHT "  all=1;   // an attack: as ArrivalHostile says; the guard of a point: its army's rule",
    FIGHT "  r=30000;   // an attack: the whole map",
    FIGHT "  if( arrival_task[i]==-7 )",
    FIGHT "  {",
    FIGHT "    all=0;",
    FIGHT "    r=arrival_radius[i];",
    FIGHT "  }",
    FIGHT "  if( s==1 )   // to its point, off the entry - unless a hostile train is there to take at once",
    FIGHT "  {",
    FIGHT "    fight_state[k]=4;",
    FIGHT "    s=4;",
    FIGHT "    if( arrival_to_x[i] || arrival_to_y[i] )",
    FIGHT "      Action(u,ACT_MOVE,x,y);",
    FIGHT "    Log(n+\": task \"+itoa(arrival_task[i])+\" radius \"+itoa(r)+\", its point \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i])+\", at \"+itoa(t)+\" s at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIGHT "  }",
    FIGHT "  if( s==5 )   // after a hostile train: kept while it lasts (the guard: while it is near the point)",
    FIGHT "  {",
    FIGHT "    c=0;",
    FIGHT "    if( fight_target[k] )",
    FIGHT "      if( GetUnitVid(fight_target[k]) )",
    FIGHT "      {",
    FIGHT "        c=1;",
    FIGHT "        if( arrival_task[i]==-7 )",
    FIGHT "        {",
    FIGHT "          if( SizeTo(fight_target[k],x,y)>r*3/2 )",
    FIGHT "            c=0;",
    FIGHT "          if( SizeTo(u,x,y)>r*2 )",
    FIGHT "            c=0;",
    FIGHT "        }",
    FIGHT "      }",
    FIGHT "    if( c )",
    FIGHT "      return 0;",
    FIGHT "  }",
    FIGHT "  if( arrival_task[i]==-7 )",
    FIGHT "  {",
    FIGHT "    f=0;",
    FIGHT "    if( SizeTo(u,x,y)<=r*2 )   // on its way there it takes none: past 2 radii it would let it go again at once",
    FIGHT "      f=ArrivalFoe(fight_army[k],all,x,y,r);",
    FIGHT "  }",
    FIGHT "  else",
    FIGHT "    f=ArrivalFoe(fight_army[k],all,GetX(u),GetY(u),r);",
    FIGHT "  if( f && s==5 && f==fight_target[k] )   // the one it let go",
    FIGHT "    f=0;",
    FIGHT "  if( f )",
    FIGHT "  {",
    FIGHT "    fight_target[k]=f;",
    FIGHT "    fight_state[k]=5;",
    FIGHT "    Action(u,ACT_ATTACK,f);",
    FIGHT "    Log(n+\": attacks VID \"+itoa(GetUnitVid(f))+\" army \"+itoa(Action(f,ACT_GET_ARMY))+\" at \"+itoa(t)+\" s, \"+itoa(SizeTo(f,GetX(u),GetY(u)))+\" px from the train at \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIGHT "    return 1;",
    FIGHT "  }",
    FIGHT "  if( s!=5 )",
    FIGHT "    return 0;",
    FIGHT "  fight_state[k]=4;   // none left: to its point",
    FIGHT "  fight_target[k]=0;",
    FIGHT "  if( arrival_to_x[i] || arrival_to_y[i] )",
    FIGHT "    Action(u,ACT_MOVE,x,y);",
    FIGHT "  Log(n+\": back to its point \"+itoa(arrival_to_x[i])+\",\"+itoa(arrival_to_y[i])+\" at \"+itoa(t)+\" s from \"+itoa(GetX(u))+\",\"+itoa(GetY(u)));",
    FIGHT "  return 1;",
    FIGHT "}",
    FIGHT "ArrivalFightTact(int t)",
    FIGHT "{",
    FIGHT "  int k;",
    FIGHT "  for( k=0; k<FIGHTS; k++ )",
    FIGHT "    ArrivalFight(k,t);",
    FIGHT "  return 1;",
    FIGHT "}",
    "// PiecesTact(), every frame: the wholes the editor places work as in the missions. A citadel (VID",
    "// 149 with its tower 117) as l04 and l18 (pirates.lgc GratesTact): while its tower stands, the first",
    "// unit of another army than the tower's (the neutrals too, but for a citadel of the player's, which spares them)",
    "// within 100 px of it gets ACT_STOP and",
    "// 300 damage (SFX 45), its grates (146; the missions' two on its southern gates, the editor's four on",
    "// every gate) rise 34 px in 1 s, stay 1 s and sink in 1 s; when the tower is gone the grates stay",
    "// down and its corkscrews (142) break (147). Beside the authors' GratesTact (l04, l18; the common",
    "// runner's CITADEL_BESIDE_AUTHORS) a citadel of their records - army 0 with a tower of another army,",
    "// which the editor never makes - is left to it. Charybdis (254 with its",
    "// eye 256) as l06: a unit of another army within 90 px is pulled in (ACT_MOVE to it) while its",
    "// teeth (255) chew (SFX 38), and one of the player's within 40 px is eaten - the enemy's, for a",
    "// Charybdis of the player's; its guns (258, 260) sleep until one of them or the eye is down to 80 %",
    "// or lost. A fly nest (265) as l06's two (its direction: 0 waves, 64 on",
    "// guard): green flies (263) in waves of 2-4 (2 for every AA gun of the map, less up to as many)",
    "// 25 s after the last of them is gone, or grey flies (262) on guard: 1-2 while a unit of another",
    "// army (not a factory or repair point) is within 400 px and none is left, 3 s after, and 6-9 when",
    "// the nest is destroyed; the flies are of the nest's army. When the pirates' towers (117) of the map",
    "// are all gone, every corkscrew (142) breaks, as ReplaceUnit in l04 and l18. A crusher (two stands",
    "// 144 and two drums 143 across the track; the first stand at +S from its middle, turned 64 * its",
    "// form) as l04 and l18's (pirates.lgc Pirate_Crasher): every 25 s the crushers bite together - the",
    "// drums close half way in 0.3 s (a unit of another army than the crusher's, the neutrals aside,",
    "// within 20 px is stopped), chew 2 s (SFX 33) and open in 0.3 s, 200 damage a frame to those units",
    "// meanwhile -, but not while a unit of a crusher's army is within 60 px of it. Its end is its first",
    "// stand's direction past 64 * its form, / 8: 0 - when the map had towers of its army and none is",
    "// left, its drums die (139) and it stops -, or 1 never. A pair of drums whose stands are gone (l04's",
    "// start removes every stand, Genocide(144)) is a crusher again: its stands are made anew, its end the",
    "// editor's first one for it (0 on a map with a tower of its army). Scylla (252 with its jaws 253) as",
    "// l06's (scillas.lgc): every 15 s the Scyllas bite together - the jaws close in 0.3 s (every ground",
    "// unit within 50 px is stopped), chew 2 s (an earthquake, SFX 57) and open in 0.3 s, 200 damage a",
    "// frame to every ground unit within 50 px meanwhile; a neutral Scylla (army 2, l06's) bites every",
    "// army, one of another army spares its own.",
    "int pc_n=-1,pc_x[8],pc_y[8],pc_z[8],pc_army[8],pc_g1[8],pc_g2[8],pc_g3[8],pc_g4[8],pc_tw[8],pc_mode[8],pc_time[8];",
    "int ch_n=-1,ch_x[4],ch_y[4],ch_army[4],ch_teeth[4],ch_guns[4],ch_peace[4],ch_ate[4],ch_time[4];",
    "int fn_n=-1,fn_x[8],fn_y[8],fn_army[8],fn_guard[8],fn_left[8],fn_vid[8],fn_time[8],fn_dead[8],fn_check=0;",
    "int pc_towers=0;",
    "int cr_n=-1,cr_x[16],cr_y[16],cr_z[16],cr_army[16],cr_d1[16],cr_d2[16],cr_cx[16],cr_cy[16],cr_tower[16],cr_end[16];",
    "int cr_mode=0,cr_time=0,cr_bite=0,cr_check=0,cr_lone[16];",
    "int cr_sx[]={0,-22,-33,-22};",
    "int cr_sy[]={22,15,0,-15};",
    "int cr_dx[]={0,-30,-45,-30};",
    "int cr_dy[]={30,20,0,-20};",
    "int sc_n=-1,sc_x[8],sc_y[8],sc_z[8],sc_army[8],sc_j1[8],sc_j2[8],sc_cx[8],sc_cy[8],sc_mode=0,sc_time=0,sc_bite=0;",
    "PieceFoe(int u,int army)",
    "{",
    "  int a;",
    "  a=Action(u,ACT_GET_ARMY);",
    "  return a!=army && a!=2;",
    "}",
    "// A unit the gate of a citadel whose tower is of army rmy hits: one of another army - the neutrals (2) too,",
    "// but for a citadel of the player's (0), which spares them (the maintainer's rule, 2026-12-03).",
    "CitadelFoe(int u,int army)",
    "{",
    "  int a;",
    "  a=Action(u,ACT_GET_ARMY);",
    "  return a!=army && !(ArmyIsPlayer(army) && ArmyIsNobodys(a));   // a player's citadel spares nobody's units (armies.lgc)",
    "}",
    "// The towers (117) of the map, of every army, counted over the units: GetVid(117,VID_COUNT) and FindNearestSprite",
    "// did not see the tower of a citadel of the player's (army 0) in the rig, which then lost its gate on its first frame;",
    "// a citadel's own tower is kept by its handle (pc_tw), gone when GetUnitVid of it is no longer 117.",
    "PiecesTowers()",
    "{",
    "  int u,n;",
    "  n=0;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    if( GetUnitVid(u)==117 )",
    "      n++;",
    "  return n;",
    "}",
    "PiecesGrate(int g,int z)",
    "{",
    "  if( g )",
    "    Action(g,ACT_CHANGE_COOR,GetX(g),GetY(g),z);",
    "}",
    "PiecesGrates(int i,int z)",
    "{",
    "  PiecesGrate(pc_g1[i],z);",
    "  PiecesGrate(pc_g2[i],z);",
    "  PiecesGrate(pc_g3[i],z);",
    "  PiecesGrate(pc_g4[i],z);",
    "}",
    "CitadelTact()",
    "{",
    "  int i,k,u,c,t,h,g,gh;",
    "  if( pc_n<0 )",
    "  {",
    "    pc_n=0;",
    "    pc_towers=PiecesTowers();",
    "    for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "      if( GetUnitVid(u)==117 && pc_n<8 )",
    "      {",
    "        c=FindNearestSprite(GETSPRITE_VID+149,GetX(u),GetY(u),20);",
    "#ifdef CITADEL_BESIDE_AUTHORS",
    "        if( c && Action(c,ACT_GET_ARMY)==0 && Action(u,ACT_GET_ARMY)!=0 )",   // not a role: the shape of the authors' own citadel in their maps
    "        {",
    "          Log(\"CITADEL at \"+itoa(GetX(c))+\",\"+itoa(GetY(c))+\" is the authors' (their GratesTact works it)\");",
    "          c=0;",
    "        }",
    "#endif",
    "        if( c )",
    "        {",
    "          pc_x[pc_n]=GetX(c);",
    "          pc_y[pc_n]=GetY(c);",
    "          pc_z[pc_n]=GetZ(c);",
    "          pc_army[pc_n]=Action(u,ACT_GET_ARMY);",
    "          pc_tw[pc_n]=u;",
    "          pc_g1[pc_n]=FindNearestSprite(GETSPRITE_VID+146,pc_x[pc_n]-34,pc_y[pc_n]+23,15);",
    "          pc_g2[pc_n]=FindNearestSprite(GETSPRITE_VID+146,pc_x[pc_n]+36,pc_y[pc_n]+25,15);",
    "          pc_g3[pc_n]=FindNearestSprite(GETSPRITE_VID+146,pc_x[pc_n]-34,pc_y[pc_n]-27,15);",
    "          pc_g4[pc_n]=FindNearestSprite(GETSPRITE_VID+146,pc_x[pc_n]+36,pc_y[pc_n]-25,15);",
    "          pc_mode[pc_n]=0;",
    "          pc_time[pc_n]=GetTime();",
    "          Log(\"CITADEL \"+itoa(pc_n+1)+\" at \"+itoa(pc_x[pc_n])+\",\"+itoa(pc_y[pc_n])+\" army \"+itoa(pc_army[pc_n])+\" grates \"+itoa((pc_g1[pc_n]!=0)+(pc_g2[pc_n]!=0)+(pc_g3[pc_n]!=0)+(pc_g4[pc_n]!=0)));",
    "          pc_n++;",
    "        }",
    "      }",
    "  }",
    "  t=GetTime();",
    "  if( pc_towers>0 && !PiecesTowers() )",
    "  {",
    "    ReplaceUnit(142,147);",
    "    pc_towers=0;",
    "    Log(\"CITADEL all towers down: the corkscrews break\");",
    "  }",
    "  for( i=0; i<pc_n; i++ )",
    "  {",
    "    if( pc_mode[i]>=0 && GetUnitVid(pc_tw[i])!=117 )",
    "    {",
    "      PiecesGrates(i,pc_z[i]-33);",
    "      for( k=0; k<4; k++ )",
    "      {",
    "        c=FindNearestSprite(GETSPRITE_VID+142,pc_x[i],pc_y[i],90);",
    "        if( c )",
    "        {",
    "          CreateSprite(147,GetX(c),GetY(c),GetZ(c));",
    "          Destroy(c);",
    "        }",
    "      }",
    "      pc_mode[i]=-1;",
    "      Log(\"CITADEL \"+itoa(i+1)+\" tower down\");",
    "    }",
    "    if( pc_mode[i]==0 && t-pc_time[i]>500 )",
    "    {",
    "      pc_time[i]=t;",
    "      for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "        if( SizeTo(u,pc_x[i],pc_y[i])<100 && CitadelFoe(u,pc_army[i]) )",
    "        {",
    "          h=Action(u,ACT_GET_HP);",
    "          g=Action(u,ACT_GET_LINK);",
    "          gh=0;",
    "          if( g )",
    "            gh=Action(g,ACT_GET_HP);",
    "          Action(u,ACT_STOP,1);",
    "          Action(u,ACT_DAMAGE,300);",
    "          PlaySFX(45);",
    "          pc_mode[i]=1;",
    "          Log(\"CITADEL \"+itoa(i+1)+\" gate hits vid \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,ACT_GET_ARMY))+\" at \"+itoa(GetX(u))+\",\"+itoa(GetY(u))+\" hp \"+itoa(h)+\" gun hp \"+itoa(gh)+\": 300 damage (to the gun when it has one) at \"+itoa(t)+\" ms\");",
    "          break;",
    "        }",
    "    }",
    "    else if( pc_mode[i]==1 )",
    "    {",
    "      if( t-pc_time[i]>1000 )",
    "      {",
    "        pc_mode[i]=2;",
    "        pc_time[i]=t;",
    "      }",
    "      else",
    "        PiecesGrates(i,pc_z[i]-33+34*(t-pc_time[i])/1000);",
    "    }",
    "    else if( pc_mode[i]==2 )",
    "    {",
    "      if( t-pc_time[i]>1000 )",
    "      {",
    "        pc_mode[i]=3;",
    "        pc_time[i]=t;",
    "        PlaySFX(45);",
    "      }",
    "    }",
    "    else if( pc_mode[i]==3 )",
    "    {",
    "      if( t-pc_time[i]>1000 )",
    "      {",
    "        PiecesGrates(i,pc_z[i]-33);",
    "        pc_mode[i]=0;",
    "        pc_time[i]=t;",
    "      }",
    "      else",
    "        PiecesGrates(i,pc_z[i]+1-34*(t-pc_time[i])/1000);",
    "    }",
    "  }",
    "}",
    "CharybdisGuns(int i,int on)",
    "{",
    "  int u,v;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "  {",
    "    v=GetUnitVid(u);",
    "    if( (v==258 || v==260) && SizeTo(u,ch_x[i],ch_y[i])<90 )",
    "    {",
    "      if( on )",
    "        Action(u,ACT_SET_BEHAVE,Action(u,ACT_GET_BEHAVE)|1);",
    "      else",
    "        Action(u,ACT_SET_BEHAVE,Action(u,ACT_GET_BEHAVE)&(~1));",
    "    }",
    "  }",
    "}",
    "CharybdisTact()",
    "{",
    "  int i,u,v,b,n,found,t;",
    "  if( ch_n<0 )",
    "  {",
    "    ch_n=0;",
    "    for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "      if( GetUnitVid(u)==256 && ch_n<4 )",
    "      {",
    "        b=FindNearestSprite(GETSPRITE_VID+254,GetX(u)+34,GetY(u)-22,20);",
    "        if( b )",
    "        {",
    "          ch_x[ch_n]=GetX(b);",
    "          ch_y[ch_n]=GetY(b);",
    "          ch_army[ch_n]=Action(u,ACT_GET_ARMY);",
    "          ch_teeth[ch_n]=FindNearestSprite(GETSPRITE_VID+255,ch_x[ch_n]-40,ch_y[ch_n]+27,15);",
    "          ch_peace[ch_n]=1;",
    "          ch_ate[ch_n]=0;",
    "          ch_time[ch_n]=GetTime();",
    "          ch_n++;",
    "        }",
    "      }",
    "    for( i=0; i<ch_n; i++ )",
    "    {",
    "      n=0;",
    "      for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "        if( (GetUnitVid(u)==258 || GetUnitVid(u)==260) && SizeTo(u,ch_x[i],ch_y[i])<90 )",
    "          n++;",
    "      ch_guns[i]=n;",
    "      CharybdisGuns(i,0);",
    "      Log(\"CHARYBDIS \"+itoa(i+1)+\" at \"+itoa(ch_x[i])+\",\"+itoa(ch_y[i])+\" army \"+itoa(ch_army[i])+\" guns \"+itoa(n)+\" teeth \"+itoa(ch_teeth[i]!=0));",
    "    }",
    "  }",
    "  t=GetTime();",
    "  for( i=0; i<ch_n; i++ )",
    "    if( ch_army[i]>=0 && t-ch_time[i]>500 )",
    "    {",
    "      ch_time[i]=t;",
    "      if( !FindNearestSprite(GETSPRITE_VID+256,ch_x[i]-34,ch_y[i]+22,20) )   // the eye is dead",
    "      {",
    "        CharybdisGuns(i,1);",
    "        ch_army[i]=-1;",
    "        Log(\"CHARYBDIS \"+itoa(i+1)+\" eye down\");",
    "      }",
    "      else",
    "      {",
    "        if( ch_peace[i] )",
    "        {",
    "          n=0;",
    "          for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "          {",
    "            v=GetUnitVid(u);",
    "            if( (v==258 || v==260 || v==256) && SizeTo(u,ch_x[i],ch_y[i])<90 )",
    "            {",
    "              if( v!=256 )",
    "                n++;",
    "              if( Action(u,ACT_GET_PERCENT_HP)<=80 )",
    "                ch_peace[i]=0;",
    "            }",
    "          }",
    "          if( n<ch_guns[i] )",
    "            ch_peace[i]=0;",
    "          if( !ch_peace[i] )",
    "          {",
    "            CharybdisGuns(i,1);",
    "            Log(\"CHARYBDIS \"+itoa(i+1)+\" wakes\");",
    "          }",
    "        }",
    "        found=0;",
    "        for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "          if( SizeTo(u,ch_x[i],ch_y[i])<90 && Action(u,ACT_GET_ARMY)!=ch_army[i] )",
    "          {",
    "            found=1;",
    "            Action(u,ACT_MOVE,ch_x[i],ch_y[i]);",
    "            if( SizeTo(u,ch_x[i],ch_y[i])<40 && ArmyHunts(ch_army[i],Action(u,ACT_GET_ARMY)) )",
    "            {",
    "              Log(\"CHARYBDIS \"+itoa(i+1)+\" eats vid \"+itoa(GetUnitVid(u)));",
    "              Destroy(u);",
    "              ch_ate[i]=1;",
    "            }",
    "          }",
    "        if( found && ch_teeth[i] )",
    "        {",
    "          Action(ch_teeth[i],ACT_CLEAR_STACK,0,0);",
    "          AddCommand(ch_teeth[i],act_open,0,0);",
    "          AddCommand(ch_teeth[i],act_stand_open,0,0);",
    "          AddCommand(ch_teeth[i],act_close,0,0);",
    "          AddCommand(ch_teeth[i],act_stand,0,0);",
    "          AddCommand(ch_teeth[i],ACT_CYCLE_STACK,4,0);",
    "          PlaySFX(38);",
    "        }",
    "        if( !found && ch_ate[i] && ch_teeth[i] )",
    "        {",
    "          Action(ch_teeth[i],ACT_CLEAR_STACK,0,0);",
    "          AddCommand(ch_teeth[i],act_close,0,0);",
    "          AddCommand(ch_teeth[i],act_stand,0,0);",
    "          AddCommand(ch_teeth[i],act_salut,0,0);",
    "          ch_ate[i]=0;",
    "        }",
    "      }",
    "    }",
    "}",
    "NestTact()",
    "{",
    "  int i,u,v,n,x,y,z,f,t;",
    "  if( fn_n<0 )",
    "  {",
    "    fn_n=0;",
    "    for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "      if( GetUnitVid(u)==265 && fn_n<8 )",
    "      {",
    "        fn_x[fn_n]=GetX(u);",
    "        fn_y[fn_n]=GetY(u);",
    "        fn_army[fn_n]=Action(u,ACT_GET_ARMY);",
    "        fn_guard[fn_n]=GetDirection(u)>=64;",
    "        fn_vid[fn_n]=263-fn_guard[fn_n];",
    "        fn_left[fn_n]=0;",
    "        fn_dead[fn_n]=0;",
    "        Log(\"NEST \"+itoa(fn_n+1)+\" at \"+itoa(fn_x[fn_n])+\",\"+itoa(fn_y[fn_n])+\" army \"+itoa(fn_army[fn_n])+\" guard \"+itoa(fn_guard[fn_n]));",
    "        fn_n++;",
    "      }",
    "  }",
    "  if( !OneTimeInSecond() )",
    "    return 0;",
    "  t=GetTime();",
    "  for( i=0; i<fn_n; i++ )",
    "  {",
    "    if( !fn_dead[i] && !FindNearestSprite(GETSPRITE_VID+265,fn_x[i],fn_y[i],10) )   // destroyed",
    "    {",
    "      fn_dead[i]=1;",
    "      fn_left[i]=0;",
    "      if( fn_guard[i] )",
    "      {",
    "        fn_left[i]=6+Random(3);",
    "        fn_time[i]=t-22000;",
    "      }",
    "      Log(\"NEST \"+itoa(i+1)+\" destroyed, last flies \"+itoa(fn_left[i]));",
    "    }",
    "    if( !fn_dead[i] && fn_left[i]==0 && GetVid(fn_vid[i],VID_COUNT)==0 )",
    "    {",
    "      if( !fn_guard[i] )",
    "      {",
    "        n=0;",
    "        for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "          if( GetUnitVid(u)==30 )",
    "            n++;",
    "        fn_left[i]=n*2-Random(n);",
    "        if( fn_left[i]<2 )",
    "          fn_left[i]=2;",
    "        if( fn_left[i]>4 )",
    "          fn_left[i]=4;",
    "        fn_time[i]=t;",
    "      }",
    "      else",
    "      {",
    "        f=0;",
    "        for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "        {",
    "          v=GetUnitVid(u);",
    "          if( v!=102 && v!=104 && SizeTo(u,fn_x[i],fn_y[i])<400 && PieceFoe(u,fn_army[i]) )",
    "            f=1;",
    "        }",
    "        if( f )",
    "        {",
    "          fn_left[i]=1+Random(1);",
    "          fn_time[i]=t-22000;",
    "        }",
    "      }",
    "    }",
    "    if( fn_left[i]>0 && t-fn_time[i]>25000 )",
    "    {",
    "      x=fn_x[i]+5-Random(10);",
    "      y=fn_y[i]+5-Random(10);",
    "      z=120+5-Random(10);",
    "      if( !AskPlace(fn_vid[i],x,y,z) )",
    "      {",
    "        u=Create(fn_vid[i],x,y,z);",
    "        Action(u,act_changeaction,0,Random(255));",
    "        Action(u,act_setarmy,fn_army[i],0);",
    "        fn_left[i]--;",
    "        Log(\"NEST \"+itoa(i+1)+\" fly vid \"+itoa(fn_vid[i])+\", \"+itoa(fn_left[i])+\" to come\");",
    "      }",
    "    }",
    "  }",
    "  return 1;",
    "}",
    "CrusherDrums(int i,int part)",
    "{",
    "  if( cr_d1[i] )",
    "    Action(cr_d1[i],ACT_CHANGE_COOR,cr_x[i]+cr_cx[i]*part/1000,cr_y[i]+cr_cy[i]*part/1000,cr_z[i]);",
    "  if( cr_d2[i] )",
    "    Action(cr_d2[i],ACT_CHANGE_COOR,cr_x[i]-cr_cx[i]*part/1000,cr_y[i]-cr_cy[i]*part/1000,cr_z[i]);",
    "}",
    "CrusherHp(int i,int after)",
    "{",
    "  int u;",
    "  if( !cr_d1[i] || !cr_d2[i] )",
    "    return 0;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    if( SizeTo(u,cr_x[i],cr_y[i])<20 && PieceFoe(u,cr_army[i]) )",
    "    {",
    "      if( after )",
    "        Log(\"CRUSHER \"+itoa(i+1)+\" bit vid \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,ACT_GET_ARMY))+\": hp now \"+itoa(Action(u,ACT_GET_HP)));",
    "      else",
    "        Log(\"CRUSHER \"+itoa(i+1)+\" closes on vid \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,ACT_GET_ARMY))+\": hp \"+itoa(Action(u,ACT_GET_HP)));",
    "    }",
    "  return 1;",
    "}",
    "CrusherMade(int d,int k)",
    "{",
    "  int f,e,j,o,x,y,z,a,s;",
    "  for( j=0; j<cr_n; j++ )",
    "    if( cr_d1[j]==d || cr_d2[j]==d )",
    "      return 0;",
    "  for( f=0; f<4; f++ )",
    "  {",
    "    o=FindNearestSprite(GETSPRITE_VID+143,GetX(d)-2*cr_dx[f],GetY(d)-2*cr_dy[f],4);",
    "    for( j=0; j<cr_n; j++ )",
    "      if( cr_d1[j]==o || cr_d2[j]==o )",
    "        o=0;",
    "    if( o && o!=d )",
    "    {",
    "      x=GetX(d)-cr_dx[f];",
    "      y=GetY(d)-cr_dy[f];",
    "      z=GetZ(d);",
    "      a=Action(d,ACT_GET_ARMY);",
    "      e=1;",
    "      if( FindNearestSprite(GETSPRITE_VID+117+GETSPRITE_ARMY(a),x,y,100000) )",
    "        e=0;",
    "      s=CreateSprite(144,x+cr_sx[f],y+cr_sy[f],z,64*f+8*e);",
    "      Action(s,ACT_SET_ARMY,a);",
    "      s=CreateSprite(144,x-cr_sx[f],y-cr_sy[f],z,64*f+8*e);",
    "      Action(s,ACT_SET_ARMY,a);",
    "      Log(\"CRUSHER at \"+itoa(x)+\",\"+itoa(y)+\" form \"+itoa(f)+\" army \"+itoa(a)+\" made again from its drums (its stands were gone)\");",
    "      return 1;",
    "    }",
    "  }",
    "  return 0;",
    "}",
    "CrusherHits(int i,int damage)",
    "{",
    "  int u;",
    "  if( !cr_d1[i] || !cr_d2[i] )",
    "    return 0;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    if( SizeTo(u,cr_x[i],cr_y[i])<20 && PieceFoe(u,cr_army[i]) )",
    "    {",
    "      if( damage )",
    "        Action(u,ACT_DAMAGE,damage);",
    "      else",
    "        Action(u,ACT_STOP,1);",
    "    }",
    "  return 1;",
    "}",
    "CrusherTact()",
    "{",
    "  int i,k,s,f,u,t,halt;",
    "  if( cr_n<0 )",
    "  {",
    "    cr_n=0;",
    "    k=0;",
    "    for( s=FirstSprite(); s; s=NextSprite() )",
    "      if( GetUnitVid(s)==143 && k<16 )",
    "      {",
    "        cr_lone[k]=s;",
    "        k++;",
    "      }",
    "    f=0;",
    "    for( i=0; i<k; i++ )",
    "      if( !FindNearestSprite(GETSPRITE_VID+144,GetX(cr_lone[i]),GetY(cr_lone[i]),40) )",
    "        f+=CrusherMade(cr_lone[i],i);",
    "    k=0;",
    "    for( s=FirstSprite(); s; s=NextSprite() )",
    "      if( GetUnitVid(s)==144 && k<16 )",
    "      {",
    "        cr_d1[k]=s;",
    "        k++;",
    "      }",
    "    for( i=0; i<k; i++ )",
    "    {",
    "      s=cr_d1[i];",
    "      f=(GetDirection(s)/64)%4;",
    "      cr_x[cr_n]=GetX(s)-cr_sx[f];",
    "      cr_y[cr_n]=GetY(s)-cr_sy[f];",
    "      cr_z[cr_n]=GetZ(s);",
    "      cr_cx[cr_n]=cr_dx[f];",
    "      cr_cy[cr_n]=cr_dy[f];",
    "      cr_army[cr_n]=Action(s,ACT_GET_ARMY);",
    "      cr_end[cr_n]=(GetDirection(s)%64)/8;",
    "      if( FindNearestSprite(GETSPRITE_VID+144,cr_x[cr_n]-cr_sx[f],cr_y[cr_n]-cr_sy[f],8) )",
    "      {",
    "        cr_d2[cr_n]=FindNearestSprite(GETSPRITE_VID+143,cr_x[cr_n]-cr_cx[cr_n],cr_y[cr_n]-cr_cy[cr_n],10);",
    "        cr_d1[cr_n]=FindNearestSprite(GETSPRITE_VID+143,cr_x[cr_n]+cr_cx[cr_n],cr_y[cr_n]+cr_cy[cr_n],10);",
    "        cr_tower[cr_n]=cr_end[cr_n]==0 && FindNearestSprite(GETSPRITE_VID+117+GETSPRITE_ARMY(cr_army[cr_n]),cr_x[cr_n],cr_y[cr_n],100000)!=0;",
    "        Log(\"CRUSHER \"+itoa(cr_n+1)+\" at \"+itoa(cr_x[cr_n])+\",\"+itoa(cr_y[cr_n])+\" form \"+itoa(f)+\" army \"+itoa(cr_army[cr_n])+\" drums \"+itoa((cr_d1[cr_n]!=0)+(cr_d2[cr_n]!=0))+\" end \"+itoa(cr_end[cr_n]));",
    "        cr_n++;",
    "      }",
    "    }",
    "  }",
    "  if( !cr_n )",
    "    return 0;",
    "  t=GetTime();",
    "  if( t-cr_check>1000 )",
    "  {",
    "    cr_check=t;",
    "    for( i=0; i<cr_n; i++ )",
    "      if( cr_tower[i] && !FindNearestSprite(GETSPRITE_VID+117+GETSPRITE_ARMY(cr_army[i]),cr_x[i],cr_y[i],100000) )",
    "      {",
    "        cr_tower[i]=0;",
    "        CrusherDrums(i,1000);",
    "        if( cr_d1[i] )",
    "        {",
    "          CreateSprite(139,GetX(cr_d1[i]),GetY(cr_d1[i]),GetZ(cr_d1[i]));",
    "          Destroy(cr_d1[i]);",
    "        }",
    "        if( cr_d2[i] )",
    "        {",
    "          CreateSprite(139,GetX(cr_d2[i]),GetY(cr_d2[i]),GetZ(cr_d2[i]));",
    "          Destroy(cr_d2[i]);",
    "        }",
    "        cr_d1[i]=0;",
    "        cr_d2[i]=0;",
    "        Log(\"CRUSHER \"+itoa(i+1)+\" stops: no tower of its army left\");",
    "      }",
    "  }",
    "  halt=0;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    for( i=0; i<cr_n; i++ )",
    "      if( cr_d1[i] && Action(u,ACT_GET_ARMY)==cr_army[i] && SizeTo(u,cr_x[i],cr_y[i])<60 )",
    "        halt=1;",
    "  if( cr_mode==0 )",
    "  {",
    "    if( !halt && t-cr_bite>25000 )",
    "    {",
    "      cr_mode=1;",
    "      cr_bite=t;",
    "      cr_time=t;",
    "    }",
    "  }",
    "  else if( cr_mode==1 )",
    "  {",
    "    if( halt )",
    "    {",
    "      cr_mode=3;",
    "      cr_time=t;",
    "    }",
    "    else if( t-cr_time>300 )",
    "    {",
    "      cr_mode=2;",
    "      cr_time=t;",
    "      PlaySFX(33);",
    "      for( i=0; i<cr_n; i++ )",
    "        CrusherHp(i,0);",
    "      for( i=0; i<cr_n; i++ )",
    "        if( cr_d1[i] && cr_d2[i] )",
    "        {",
    "          CrusherDrums(i,500);",
    "          Action(cr_d1[i],ANI_SALUT);",
    "          Action(cr_d2[i],ANI_SALUT);",
    "        }",
    "      Log(\"CRUSHERS bite\");",
    "    }",
    "    else",
    "      for( i=0; i<cr_n; i++ )",
    "        if( CrusherHits(i,0) )",
    "          CrusherDrums(i,1000-500*(t-cr_time)/300);",
    "  }",
    "  else if( cr_mode==2 )",
    "  {",
    "    if( halt || t-cr_time>2000 )",
    "    {",
    "      cr_mode=3;",
    "      cr_time=t;",
    "    }",
    "    else",
    "      for( i=0; i<cr_n; i++ )",
    "        CrusherHits(i,200);",
    "  }",
    "  else",
    "  {",
    "    if( t-cr_time>300 )",
    "    {",
    "      cr_mode=0;",
    "      for( i=0; i<cr_n; i++ )",
    "      {",
    "        CrusherDrums(i,1000);",
    "        CrusherHp(i,1);",
    "      }",
    "    }",
    "    else",
    "      for( i=0; i<cr_n; i++ )",
    "      {",
    "        if( !halt )",
    "          CrusherHits(i,200);",
    "        CrusherDrums(i,500+500*(t-cr_time)/300);",
    "      }",
    "  }",
    "  return 1;",
    "}",
    "ScyllaJaws(int i,int part)",
    "{",
    "  if( sc_j1[i] )",
    "    Action(sc_j1[i],ACT_CHANGE_COOR,sc_x[i]+sc_cx[i]*part/1000,sc_y[i]+sc_cy[i]*part/1000,sc_z[i]);",
    "  if( sc_j2[i] )",
    "    Action(sc_j2[i],ACT_CHANGE_COOR,sc_x[i]-sc_cx[i]*part/1000,sc_y[i]-sc_cy[i]*part/1000,sc_z[i]);",
    "}",
    "ScyllaHp(int i,int after)",
    "{",
    "  int u;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    if( SizeTo(u,sc_x[i],sc_y[i])<50 && (ArmyIsNobodys(sc_army[i]) || Action(u,ACT_GET_ARMY)!=sc_army[i]) )",
    "    {",
    "      if( after )",
    "        Log(\"SCYLLA \"+itoa(i+1)+\" bit vid \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,ACT_GET_ARMY))+\": hp now \"+itoa(Action(u,ACT_GET_HP)));",
    "      else",
    "        Log(\"SCYLLA \"+itoa(i+1)+\" closes on vid \"+itoa(GetUnitVid(u))+\" army \"+itoa(Action(u,ACT_GET_ARMY))+\": hp \"+itoa(Action(u,ACT_GET_HP)));",
    "    }",
    "}",
    "ScyllaHits(int i,int damage)",
    "{",
    "  int u;",
    "  for( u=FirstUnit(u_monster); u; u=NextUnit() )",
    "    if( SizeTo(u,sc_x[i],sc_y[i])<50 && (ArmyIsNobodys(sc_army[i]) || Action(u,ACT_GET_ARMY)!=sc_army[i]) )",
    "    {",
    "      if( damage )",
    "        Action(u,ACT_DAMAGE,damage);",
    "      else",
    "        Action(u,ACT_STOP,1);",
    "    }",
    "}",
    "ScyllaTact()",
    "{",
    "  int i,k,s,t;",
    "  if( sc_n<0 )",
    "  {",
    "    sc_n=0;",
    "    k=0;",
    "    for( s=FirstSprite(); s; s=NextSprite() )",
    "      if( GetUnitVid(s)==252 && k<8 )",
    "      {",
    "        sc_j1[k]=s;",
    "        k++;",
    "      }",
    "    for( i=0; i<k; i++ )",
    "    {",
    "      s=sc_j1[i];",
    "      sc_x[sc_n]=GetX(s);",
    "      sc_y[sc_n]=GetY(s);",
    "      sc_z[sc_n]=GetZ(s)+20;",
    "      sc_army[sc_n]=Action(s,ACT_GET_ARMY);",
    "      sc_cx[sc_n]=-15;",
    "      sc_cy[sc_n]=-10;",
    "      if( GetDirection(s)>=64 && GetDirection(s)<192 )",
    "        sc_cy[sc_n]=10;",
    "      sc_j1[sc_n]=FindNearestSprite(GETSPRITE_VID+253,sc_x[sc_n]+sc_cx[sc_n],sc_y[sc_n]+sc_cy[sc_n],10);",
    "      sc_j2[sc_n]=FindNearestSprite(GETSPRITE_VID+253,sc_x[sc_n]-sc_cx[sc_n],sc_y[sc_n]-sc_cy[sc_n],10);",
    "      if( sc_j1[sc_n] && sc_j2[sc_n] )",
    "      {",
    "        Log(\"SCYLLA \"+itoa(sc_n+1)+\" at \"+itoa(sc_x[sc_n])+\",\"+itoa(sc_y[sc_n])+\" army \"+itoa(sc_army[sc_n]));",
    "        sc_n++;",
    "      }",
    "    }",
    "  }",
    "  if( !sc_n )",
    "    return 0;",
    "  t=GetTime();",
    "  if( sc_mode==0 )",
    "  {",
    "    if( t-sc_bite>15000 )",
    "    {",
    "      sc_mode=1;",
    "      sc_bite=t;",
    "      sc_time=t;",
    "    }",
    "  }",
    "  else if( sc_mode==1 )",
    "  {",
    "    if( t-sc_time>300 )",
    "    {",
    "      sc_mode=2;",
    "      sc_time=t;",
    "      SetEnvironment(ENV_EARTHQUAKE);",
    "      PlaySFX(57);",
    "      Log(\"SCYLLA bites\");",
    "      for( i=0; i<sc_n; i++ )",
    "        ScyllaHp(i,0);",
    "    }",
    "    else",
    "      for( i=0; i<sc_n; i++ )",
    "      {",
    "        ScyllaHits(i,0);",
    "        ScyllaJaws(i,1000-1000*(t-sc_time)/300);",
    "      }",
    "  }",
    "  else if( sc_mode==2 )",
    "  {",
    "    if( t-sc_time>2000 )",
    "    {",
    "      sc_mode=3;",
    "      sc_time=t;",
    "      SetEnvironment(ENV_EARTHQUAKE+ENV_STOP);",
    "      for( i=0; i<sc_n; i++ )",
    "        ScyllaJaws(i,0);",
    "    }",
    "    else",
    "      for( i=0; i<sc_n; i++ )",
    "      {",
    "        ScyllaHits(i,200);",
    "        Action(sc_j1[i],ACT_CHANGE_COOR,sc_x[i]+Random(3),sc_y[i]+Random(2),sc_z[i]);",
    "        Action(sc_j2[i],ACT_CHANGE_COOR,sc_x[i]+Random(3),sc_y[i]+Random(2),sc_z[i]);",
    "      }",
    "  }",
    "  else",
    "  {",
    "    if( t-sc_time>300 )",
    "    {",
    "      sc_mode=0;",
    "      for( i=0; i<sc_n; i++ )",
    "      {",
    "        ScyllaJaws(i,1000);",
    "        ScyllaHp(i,1);",
    "      }",
    "    }",
    "    else",
    "      for( i=0; i<sc_n; i++ )",
    "      {",
    "        ScyllaHits(i,200);",
    "        ScyllaJaws(i,1000*(t-sc_time)/300);",
    "      }",
    "  }",
    "  return 1;",
    "}",
    "PiecesTact()",
    "{",
    "  CitadelTact();",
    "  CharybdisTact();",
    "  NestTact();",
    "  CrusherTact();",
    "  ScyllaTact();",
    "}",
    "ArrivalsTact()",
    "{",
    "  int i,t;",
    "  PiecesTact();",
    "  iff(1)",
    "  {",
    "    OrdersFind();",
    "#ifdef CLEVER_ATTACK",
    "    SetCleverEnemyAttack(CLEVER_ATTACK);",
    "#endif",
    "#ifdef NEUTRAL_TRAINS",
    "    SetEnemyCanAttackNeutralTrains(1);",
    "#endif",
    "  }",
    WAY "  WaysTact();   // the routes' next legs, at every call",
    "  if( !OneTimeInSecond() )",
    "    return 0;",
    "  t=(GetTime()-time_game_total)/1000;",
    "  OrdersTact(t);",
    "  FactoryTact(t);",
    "  PlanTact(t);",
    "  CaptureTact();",
    FIGHT "  ArrivalFightTact(t);",
    "  for( i=0; i<ARRIVALS; i++ )",
    "  {",
    "    ArrivalOnPoint(i);",
    CARGO "    ArrivalCargo(i);",
    "    ArrivalTry(i,t);",
    "  }",
    "  return 1;",
    "}",
};
#undef CARGO
#undef FIGHT
#undef NOFIGHT
#undef TRIGGER
#undef LEVEL
#undef WAY
#undef NOWAY
#undef PLAN
#undef NOPLAN

// Whether a train of the map has a plan of two steps or more (494): only then the plan's columns and the runner's PLAN
// lines are written.
bool plans_on() {
    for (const TrainPatrol& o : edit_train_patrols())
        if (!o.plan.steps.empty()) return true;
    return false;
}

// Whether a train of the map has a route (the ROUTE row's way points of a DRIVE TO or PATROL) or a plan (whose drives
// are the runner's legs, WayStart): only then the order's WAY columns and the runner's WAY lines are written, so every
// other map saves the script it saved before.
bool routes_on() {
    for (const TrainPatrol& o : edit_train_patrols())
        if ((o.task == TASK_DRIVE || o.task == TASK_PATROL) && !o.way.empty()) return true;
    return plans_on();
}

#undef FIRES
#undef NOFIRES
#undef FIRES_NOPLAN

// A train of the map fires at a point (TASK_POINT), in its order or a step of its plan (637): the runner's FIRES lines.
bool orders_fire() {
    for (const TrainPatrol& p : edit_train_patrols()) {
        if (p.task == TASK_POINT) return true;
        for (const PlanStep& s : p.plan.steps)
            if (s.task == TASK_POINT) return true;
    }
    return false;
}

// The runner's lines for a map: the cargo's (marked CARGO) only when the map's car to bring leaves it (Delivery::drop),
// the fights' (FIGHT) only when an arrival has one of them (arrival_fight_task), NOFIGHT's in their place otherwise,
// the triggers' (TRIGGER) only on a map with triggers (triggers_block); a fire at a point's (FIRES, 498) only when a
// train of the map has that order, NOFIRES' in their place otherwise; the level's (LEVEL, 570) only on a map whose
// arrival or plan asks it (IF_LEVEL); the routes' (WAY, 493) only on a map with a
// train's route (routes_on), NOWAY's in their place otherwise; the plans' (PLAN, 494) only on a map with a train's
// plan (plans_on), NOPLAN's in their place otherwise; FIRES_NOPLAN's (637) only on a map with a fire at a point and no plan.
std::vector<std::string> arrivals_runner(bool cargo, bool fight, bool trigger, bool point, bool level, bool way, bool plan) {
    std::vector<std::string> out;
    for (const char* line : ARRIVALS_RUNNER)
        if (line[0] == '\x0f') {
            if (plan) out.push_back(line + 1);
        } else if (line[0] == '\x10') {
            if (!plan) out.push_back(line + 1);
        } else if (line[0] == '\x08') {
            if (way) out.push_back(line + 1);
        } else if (line[0] == '\x0e') {
            if (!way) out.push_back(line + 1);
        } else if (line[0] == '\x01') {
            if (cargo) out.push_back(line + 1);
        } else if (line[0] == '\x02') {
            if (fight) out.push_back(line + 1);
        } else if (line[0] == '\x03') {
            if (!fight) out.push_back(line + 1);
        } else if (line[0] == '\x04') {
            if (trigger) out.push_back(line + 1);
        } else if (line[0] == '\x05') {
            if (point) out.push_back(line + 1);
        } else if (line[0] == '\x06') {
            if (!point) out.push_back(line + 1);
        } else if (line[0] == '\x11') {
            if (point && !plan) out.push_back(line + 1);
        } else if (line[0] == '\x07') {
            if (level) out.push_back(line + 1);
        } else {
            out.push_back(line);
        }
    return out;
}

const char ARRIVALS_OPEN[] = "// <editor arrivals> the trains that arrive (the Arrivals panel) - written by the map editor when the map is saved";
const char ARRIVALS_CLOSE[] = "// </editor arrivals>";
const char TACT_OPEN[] = "// <editor tact> the arrivals - written by the map editor when the map is saved";
const char TACT_CLOSE[] = "// </editor tact>";
const char GOALS_OPEN[] = "// <editor goals> how the mission ends - written by the map editor when the map is saved";
const char GOALS_CLOSE[] = "// </editor goals>";
const char PVP_OPEN[] = "// <editor pvp> the match map's rules (the MULTIPLAYER page) - written by the map editor when the map is saved";
const char PVP_CLOSE[] = "// </editor pvp>";
const char PVP_TACT_OPEN[] = "// <editor pvp tact> the match - written by the map editor when the map is saved";
const char PVP_TACT_CLOSE[] = "// </editor pvp tact>";

// The match map's runner (after header.lgc, with the settings' pvp_vid/pvp_unit/pvp_limit[] and PVP_UNITS):
// one function, PvpApply, called from the single line of main()'s "<editor pvp tact>" block. In a match
// (PVP, LocoFix's network mode) it does, once at the first frame, the match money and hit points (PvpInit
// of pvp_tact.lgc) and exactly the ticked units in every factory of armies 0 and 1 - replacing the network
// mode's step-0 union of the two armies' lists (mp.cpp share_build_lists) - with their limits for either
// army (AddUnitLimit's limit first, its army last); then every frame the match rules and result (PvpTact)
// with the game's tact and no enemy AI, as sandbox.lgc's match branch does. 1 in a match (main() returns
// there), 0 otherwise; outside a match the body is compiled out. ArrivalsTact (the arrivals' block, which comes
// before this one: a function is known to the script only below its body) is called only when the script has the arrivals'
// runner (arrivals.on: every map the editor writes has it, with or without arrivals to bring).
// TriggersTact (the triggers' block, above both) before it on a map with triggers.
std::vector<std::string> pvp_runner(bool arrivals, bool triggers) {
    std::vector<std::string> lines = {
        "int pvp_added[]={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};",
        "// The match map's one match function (Mission settings, MULTIPLAYER), called from the single line of main()'s pvp tact block.",
        "PvpApply()",
        "{",
        "  int i,f,a;",
        "#ifdef PVP",
        "  iff(1)",
        "  {",
        "    PvpInit();",
        "    for( f=FirstUnit(U_UNIT); f; f=NextUnit() )",
        "      if( GetUnitVid(f)==102 )",
        "      {",
        "        a=Action(f,act_getarmy,0,0);",
        "        if( a==0 || a==1 )",
        "        {",
        "          Action(f,ACT_DELETE_ALL_ITEM,0);",
        "          for( i=0; i<PVP_UNITS; i++ )",
        "          if( pvp_unit[i] && !pvp_delay[i] )",
        "              Action(f,ACT_ADD_ITEM,pvp_vid[i]);",
        "        }",
        "      }",
        "    for( i=0; i<PVP_UNITS; i++ )",
        "      if( pvp_unit[i] && pvp_limit[i]>0 )",
        "      {",
        "        AddUnitLimit(pvp_limit[i],pvp_vid[i],0);",
        "        AddUnitLimit(pvp_limit[i],pvp_vid[i],1);",
        "      }",
        "  }",
        "  for( i=0; i<PVP_UNITS; i++ )",
        "    if( pvp_unit[i] && pvp_delay[i]>0 && !pvp_added[i] && (GetTime()-time_game_total)/1000>=pvp_delay[i] )",
        "    {",
        "      pvp_added[i]=1;",
        "      for( f=FirstUnit(U_UNIT); f; f=NextUnit() )",
        "        if( GetUnitVid(f)==102 )",
        "        {",
        "          a=Action(f,act_getarmy,0,0);",
        "          if( a==0 || a==1 )",
        "            Action(f,ACT_ADD_ITEM,pvp_vid[i]);",
        "        }",
        "    }",
        "  PvpTact();",
        "  MenuEnd();",
        "  MenuTact();",
        "  GameTact();",
        "  ArrivalsTact();",
        "  return 1;",
        "#endif",
        "  return 0;",
        "}",
    };
    auto at = std::find(lines.begin(), lines.end(), std::string("  ArrivalsTact();"));
    if (triggers) at = lines.insert(at, "  TriggersTact();") + 1;
    if (!arrivals) lines.erase(at);
    return lines;
}

// A map without editor blocks (an author's own match script): the match settings that changed, written into
// the script in place, with nothing duplicated into it - the units that can be built from the start are its
// factories' lists in the map (mission_pvp_bake); here only: the PVP_MONEY define before header.lgc's include
// (only when the money changed), the unit limits as AddUnitLimit lines in a marked region right after the
// script's own PvpInit(), and the delayed units as data before main() with their loop in a marked region
// right after the script's own PvpTact() (its match branch stays as it is); off: the regions taken out, the
// money back to what the script had when loaded. "" when an anchor is missing.
std::string pvp_into_own_script(const std::string& text, const Pvp& now, const Pvp& loaded) {
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::vector<std::string> lines = split_lines(text);
    auto find = [&](const std::function<bool(const std::string&)>& pred) {
        for (int i = 0; i < static_cast<int>(lines.size()); ++i)
            if (pred(trim(lines[i]))) return i;
        return -1;
    };
    auto indent = [&](int i) { return lines[i].substr(0, lines[i].find_first_not_of(" \t")); };
    const std::string money_mark = "// <editor pvp money>";
    const std::string lim_open = "// <editor pvp limits>", lim_close = "// </editor pvp limits>";
    const std::string dat_open = "// <editor pvp delay data>", dat_close = "// </editor pvp delay data>";
    const std::string dly_open = "// <editor pvp delay>", dly_close = "// </editor pvp delay>";
    auto close_after = [&](int open, const std::string& mark) {
        for (int i = open + 1; i < static_cast<int>(lines.size()); ++i)
            if (starts_with(trim(lines[i]), mark.c_str())) return i;
        return -1;
    };
    std::vector<std::string> limits;
    std::vector<int> delayed_vids, delayed_ats;
    if (now.on)
        for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
            if (now.units[i] && now.limits[i] > 0) {
                limits.push_back("AddUnitLimit(" + std::to_string(now.limits[i]) + "," + std::to_string(PVP_UNIT_VIDS[i]) + ",0);");
                limits.push_back("AddUnitLimit(" + std::to_string(now.limits[i]) + "," + std::to_string(PVP_UNIT_VIDS[i]) + ",1);");
            }
            if (now.units[i] && now.delays[i] > 0) {
                delayed_vids.push_back(PVP_UNIT_VIDS[i]);
                delayed_ats.push_back(now.delays[i]);
            }
        }
    if (now.money != loaded.money) {
        const int at = find([&](const std::string& t) { return starts_with(t, "#define PVP_MONEY"); });
        const int header = find([&](const std::string& t) { return starts_with(t, "#include") && t.find("header.lgc") != std::string::npos; });
        if (at >= 0)
            lines[at] = indent(at) + "#define PVP_MONEY " + std::to_string(now.money) + "   " + money_mark;
        else if (header >= 0)
            lines.insert(lines.begin() + header, "#define PVP_MONEY " + std::to_string(now.money) + "   " + money_mark);
        else
            return "";
    }
    // the limits, right after the script's own PvpInit()
    {
        const int open = find([&](const std::string& t) { return starts_with(t, lim_open.c_str()); });
        if (!limits.empty()) {
            if (open >= 0) {
                const int close = close_after(open, lim_close);
                if (close < 0) return "";
                const std::string ind = indent(open);
                std::vector<std::string> body;
                for (const std::string& s : limits) body.push_back(ind + s);
                lines.erase(lines.begin() + open + 1, lines.begin() + close);
                lines.insert(lines.begin() + open + 1, body.begin(), body.end());
            } else {
                const int init = find([&](const std::string& t) { return t == "PvpInit();"; });
                if (init < 0) return "";
                const std::string ind = indent(init);
                std::vector<std::string> block{ind + lim_open};
                for (const std::string& s : limits) block.push_back(ind + s);
                block.push_back(ind + lim_close);
                lines.insert(lines.begin() + init + 1, block.begin(), block.end());
            }
        } else if (open >= 0) {
            const int close = close_after(open, lim_close);
            if (close >= 0) lines.erase(lines.begin() + open, lines.begin() + close + 1);
        }
    }
    // the delayed units: their data before main(), their loop after the script's own PvpTact()
    {
        const int dat = find([&](const std::string& t) { return starts_with(t, dat_open.c_str()); });
        const int dly = find([&](const std::string& t) { return starts_with(t, dly_open.c_str()); });
        if (!delayed_vids.empty()) {
            auto nums = [](const std::vector<int>& v) {
                std::string out;
                for (size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + std::to_string(v[i]);
                return out;
            };
            const std::vector<int> zeros(delayed_vids.size(), 0);
            std::vector<std::string> data{dat_open, "int pvp_i,pvp_f,pvp_a;",
                                          "int pvp_added[]={" + nums(zeros) + "};",
                                          "int pvp_delay_vid[]={" + nums(delayed_vids) + ",0};",
                                          "int pvp_delay_at[]={" + nums(delayed_ats) + ",0};", dat_close};
            if (dat >= 0) {
                const int close = close_after(dat, dat_close);
                if (close < 0) return "";
                lines.erase(lines.begin() + dat, lines.begin() + close + 1);
                lines.insert(lines.begin() + dat, data.begin(), data.end());
            } else {
                const int main_at = find([&](const std::string& t) { return t == "main()" || starts_with(t, "main("); });
                if (main_at < 0) return "";
                lines.insert(lines.begin() + main_at, data.begin(), data.end());
            }
            const std::vector<std::string> loop{
                dly_open,
                "for( pvp_i=0; pvp_delay_vid[pvp_i]; pvp_i++ )",
                "  if( !pvp_added[pvp_i] && (GetTime()-time_game_total)/1000>=pvp_delay_at[pvp_i] )",
                "  {",
                "    pvp_added[pvp_i]=1;",
                "    for( pvp_f=FirstUnit(U_UNIT); pvp_f; pvp_f=NextUnit() )",
                "      if( GetUnitVid(pvp_f)==102 )",
                "      {",
                "        pvp_a=Action(pvp_f,act_getarmy,0,0);",
                "        if( pvp_a==0 || pvp_a==1 )",
                "          Action(pvp_f,ACT_ADD_ITEM,pvp_delay_vid[pvp_i]);",
                "      }",
                "  }",
                dly_close};
            const int dly_now = find([&](const std::string& t) { return starts_with(t, dly_open.c_str()); });
            if (dly_now >= 0) {
                const int close = close_after(dly_now, dly_close);
                if (close < 0) return "";
                const std::string ind = indent(dly_now);
                std::vector<std::string> body;
                for (const std::string& s : loop) body.push_back(ind + s);
                lines.erase(lines.begin() + dly_now, lines.begin() + close + 1);
                lines.insert(lines.begin() + dly_now, body.begin(), body.end());
            } else {
                const int tact = find([&](const std::string& t) { return t == "PvpTact();"; });
                if (tact < 0) return "";
                const std::string ind = indent(tact);
                std::vector<std::string> block;
                for (const std::string& s : loop) block.push_back(ind + s);
                lines.insert(lines.begin() + tact + 1, block.begin(), block.end());
            }
        } else {
            if (dat >= 0) {
                const int close = close_after(dat, dat_close);
                if (close >= 0) lines.erase(lines.begin() + dat, lines.begin() + close + 1);
            }
            if (dly >= 0) {
                const int close = close_after(dly, dly_close);
                if (close >= 0) lines.erase(lines.begin() + dly, lines.begin() + close + 1);
            }
        }
    }
    if (!now.on) {
        const int at = find([&](const std::string& t) { return starts_with(t, "#define PVP_MONEY") && t.find(money_mark) != std::string::npos; });
        if (at >= 0) lines[at] = indent(at) + "#define PVP_MONEY " + std::to_string(loaded.money) + "   " + money_mark;
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) out += lines[i] + (i + 1 < lines.size() ? eol : "");
    return out;
}


// The authors' templates (TrainsTactDeclares.lgc, the normal difficulty), the defence trains aside
// (they have no locomotive and do not drive in).
const std::vector<TrainTemplate>& templates() {
    static const std::vector<TrainTemplate> list = {
        {0, "TplLightGun", "LIGHT GUN", {5, 20, 20}},
        {1, "TplMediumGun", "MEDIUM GUN", {5, 20, 20, 20}},
        {2, "TplHardGun", "HEAVY GUN", {5, 20, 20, 85, 20}},
        {3, "TplVeryHardGun", "VERY HEAVY GUN", {10, 10, 20, 85, 20, 20, 20, 45, 20}},
        {10, "TplLightMortar", "LIGHT MORTAR", {5, 25, 25}},
        {11, "TplMediumMortar", "MEDIUM MORTAR", {10, 25, 25, 25}},
        {12, "TplHardMortar", "HEAVY MORTAR", {10, 25, 25, 85, 25}},
        {13, "TplVeryHardMortar", "VERY HEAVY MORTAR", {10, 10, 25, 45, 25, 25, 85, 25}},
        {20, "TplLightRocket", "LIGHT ROCKETS", {5, 80, 80}},
        {21, "TplMediumRocket", "MEDIUM ROCKETS", {10, 80, 80, 80}},
        {22, "TplHardRocket", "HEAVY ROCKETS", {10, 80, 80, 85, 80}},
        {23, "TplVeryHardRocket", "VERY HEAVY ROCKETS", {10, 10, 45, 80, 80, 80, 85, 80}},
        {30, "TplLightAir", "LIGHT AIRSHIPS", {5, 35, 35}},
        {31, "TplMediumAir", "MEDIUM AIRSHIPS", {10, 35, 35, 35}},
        {32, "TplHardAir", "HEAVY AIRSHIPS", {10, 35, 35, 85, 35}},
        {33, "TplVeryHardAir", "VERY HEAVY AIRSHIPS", {10, 10, 35, 35, 35, 85, 35}},
        {50, "TplLightFire", "LIGHT FLAME", {5, 90, 90}},
        {51, "TplMediumFire", "MEDIUM FLAME", {10, 90, 90, 90}},
        {52, "TplHardFire", "HEAVY FLAME", {10, 90, 90, 85, 90}},
        {53, "TplVeryHardFire", "VERY HEAVY FLAME", {10, 10, 90, 90, 90, 85, 90}},
        {60, "TplLightDesant", "LIGHT LANDING", {5, 82, 82}},
        {61, "TplMediumDesant", "MEDIUM LANDING", {10, 82, 82, 82}},
        {62, "TplHardDesant", "HEAVY LANDING", {10, 82, 82, 85, 82}},
        {63, "TplVeryHardDesant", "VERY HEAVY LANDING", {10, 10, 82, 82, 82, 85, 82}},
        {46, "TplBrander", "BRANDER", {97}},
        {70, "TplSuperRocket", "BIG ROCKET", {5, 45, 62}},
        {71, "TplSuperMortar", "BIG MORTAR", {5, 75, 45}},
    };
    return list;
}

std::vector<int> declared_cars(int type);   // below

// The authors' BuildTrain (ai_functions.lgc) swaps a train's first two cars before the factory builds
// it - the train a factory makes from a type is its cars so swapped: the type's cars of a train as it
// is to leave the factory, and the train a type's cars make (the same swap both ways).
std::vector<int> declared_order(std::vector<int> cars) {
    if (cars.size() >= 2) std::swap(cars[0], cars[1]);
    return cars;
}

// The cars of a train type the block has no this_trainNN for: a template's (x5: the normal
// difficulty's, a locomotive and two of its car), else a locomotive.
std::vector<int> template_cars(int type, const Parsed& p) {
    auto own = p.arrays.find("this_train" + std::to_string(type));
    std::vector<int> cars;
    if (own != p.arrays.end()) {
        for (const std::string& v : own->second) {
            if (to_int(v) <= 0) break;
            cars.push_back(to_int(v));
        }
        if (!cars.empty() && type % 10 != 5) return cars;
    }
    for (const TrainTemplate& t : templates())
        if (t.type == type) return t.cars;
    if (type % 10 == 5 && !cars.empty()) return {5, cars[0], cars[0]};
    if (!declared_cars(type).empty()) return declared_cars(type);
    return {5};
}

// The ATT_ name of a train type (ATT_<size>_<kind> and the special ones), else its number.
std::string type_token_of(int type) {
    static const char* const ONES[] = {"LIGHT", "MEDIUM", "HARD", "VERY_HARD", nullptr, "DIFF", nullptr, nullptr, nullptr, "DEFENCE"};
    static const char* const TENS[] = {"GUN", "MORTAIR", "ROCKET", "AIR", nullptr, "FIRE", "DESANT", nullptr, nullptr, nullptr};
    if (type == 46) return "ATT_KAMIKAZE_UNIT";
    if (type == 70 || type == 71) return "ATT_HUYACHILO" + std::to_string(type - 70);
    if (type >= 0 && type < 100 && ONES[type % 10] && TENS[type / 10])
        return std::string("ATT_") + ONES[type % 10] + "_" + TENS[type / 10];
    return std::to_string(type);
}

// A type of the script: an ATT_ name or a number; -1 when it is neither.
int type_number_of(const std::string& token) {
    const std::string t = trim(token);
    for (int n = 0; n < 100; ++n)
        if (type_token_of(n) == t) return n;
    return to_int(t, -1);
}

// The cars of TrainsTactDeclares.lgc's types the panel does not offer: the defence trains (no
// locomotive) and the difficulty's (x5: a locomotive and one, two or three of its car - the
// normal difficulty's two here).
std::vector<int> declared_cars(int type) {
    switch (type) {
    case 9: return {20, 20, 85, 20, 45, 20, 20};
    case 19: return {25, 25, 25, 45, 25};
    case 29: return {80, 80, 45, 80};
    case 39: return {35, 35, 35, 85, 35};
    case 59: return {90, 90, 45, 90, 90};
    case 69: return {82, 82, 45, 82, 82};
    case 5: return {5, 20, 20};
    case 15: return {5, 25, 25};
    case 25: return {5, 80, 80};
    case 35: return {5, 35, 35};
    case 55: return {5, 90, 90};
    case 65: return {5, 82, 82};
    default: return {};
    }
}

// The tens of a train's type: the kind the AI treats it as (its cars' weapons, most of them; train_types.h).
int kind_of(const std::vector<int>& cars) { return train_types::kind_of(cars); }

// The task of the script's arrays: ATA_FIGHT, ATA_FIGHT_FORT, ATA_STANDn, ATA_PATROLn or a number.
int task_number(const std::string& token) {
    const std::string t = trim(token);
    if (t == "ATA_FIGHT") return 10;
    if (t == "ATA_FIGHT_FORT") return 11;
    if (t == "ATA_NONE") return -1;
    if (starts_with(t, "ATA_STAND") && t.size() == 10 && std::isdigit(static_cast<unsigned char>(t[9]))) return t[9] - '0';
    if (starts_with(t, "ATA_PATROL") && t.size() == 11 && std::isdigit(static_cast<unsigned char>(t[10]))) return 20 + t[10] - '0';
    return to_int(t, -1);
}

// The enemy's queue (level_queue_*), the units the factories get later and the unit limits.
void read_factories(const Parsed& p, FactoryState& f) {
    // a column by reference, not a copy (634): `column` below was a whole copy of its array for every value it read,
    // some 15 a plan entry - a stranger's map of 50,000 plan entries was minutes of copying before it opened
    static const std::vector<std::string> none;
    auto array = [&](const char* name) -> const std::vector<std::string>& {
        auto it = p.arrays.find(name);
        return it == p.arrays.end() ? none : it->second;
    };
    auto define_int = [&](const std::string& name) {
        auto it = p.defines.find(name);
        return it == p.defines.end() ? 0 : to_int(it->second);
    };
    // the plan of a map that runs it (PLANS, plan_*[]), else the authors' queue: each entry once, at its time
    const bool plans = p.defines.count("PLANS") != 0;
    const int count = define_int("PLANS");
    const auto& times = array(plans ? "plan_first" : "level_queue_times");
    const auto& trains = array(plans ? "plan_type" : "level_queue_trains");
    const auto& tasks = array(plans ? "plan_task" : "level_queue_task");
    auto column = [&](const char* name, size_t i) {
        const auto& v = array(name);
        return i < v.size() ? to_int(v[i]) : 0;
    };
    // a plan's entries held to the places plan_first[] and plan_type[] have (map_columns.h, as 611's readers)
    const int entries = map_columns::count(count, static_cast<int>((std::min)(times.size(), trains.size())));
    for (size_t i = 0; i < times.size() && i < trains.size() && (plans ? static_cast<int>(i) < entries : to_int(times[i]) > 0 && to_int(trains[i], 0) != -1); ++i) {
        FactoryTrain t;
        t.time = to_int(times[i]);
        t.type = type_number_of(trains[i]);
        t.cars = t.type_cars = declared_order(template_cars(t.type, p));   // as the AI's factory builds it
        if (plans && (column("plan_fx", i) || column("plan_fy", i))) {   // a train of ours, the neutrals' or the pirates' factory
            t.fx = column("plan_fx", i);
            t.fy = column("plan_fy", i);
            t.cars = t.type_cars = template_cars(t.type, p);   // ordered car by car, as they are
            const int task = column("plan_task", i);
            t.task = task == -2 ? TASK_DRIVE : task == -3 ? TASK_PATROL : TASK_NONE;
            t.tx = column("plan_to_x", i);
            t.ty = column("plan_to_y", i);
            t.tz = column("plan_to_z", i);
            t.tx2 = column("plan_to2_x", i);
            t.ty2 = column("plan_to2_y", i);
        }
        if (plans && column("plan_when", i) == WHEN_LOST_TRAIN) continue;   // a train of the map built again: read_orders
        if (plans) {
            t.renew = column("plan_renew", i) != 0;
            t.when = (std::max)(0, (std::min)(2, column("plan_when", i)));
            t.every = column("plan_every", i);
            t.times = (std::max)(0, column("plan_times", i));
            if (t.when == WHEN_IF) {
                t.cond = (std::max)(1, (std::min)(IF_COUNT - 1, column("plan_if", i)));
                t.cond_n = column("plan_if_n", i);
            }
        }
        const int task = t.fx || t.fy ? -1 : i < tasks.size() ? task_number(tasks[i]) : 10;   // the AI's
        if (task >= 0 && task < POSTS) {
            t.task = TASK_GUARD;
            t.tx = define_int("ATA_STAND" + std::to_string(task) + "_X");
            t.ty = define_int("ATA_STAND" + std::to_string(task) + "_Y");
        } else if (task >= 20 && task < 20 + PATROLS) {
            t.task = TASK_PATROL;
            const std::string k = "ATA_PATROL" + std::to_string(task - 20) + "_";
            t.tx = define_int(k + "X1");
            t.ty = define_int(k + "Y1");
            t.tx2 = define_int(k + "X2");
            t.ty2 = define_int(k + "Y2");
        }
        f.queue.push_back(t);
    }
    const auto &ux = array("unlock_x"), &uy = array("unlock_y"), &uv = array("unlock_vid"), &ut = array("unlock_time");
    for (int i = 0; i < define_int("UNLOCKS") && i < static_cast<int>((std::min)({ux.size(), uy.size(), uv.size(), ut.size()})); ++i)
        f.unlocks.push_back({to_int(ux[i]), to_int(uy[i]), to_int(uv[i]), to_int(ut[i]), nullptr});
    const auto &la = array("limit_army"), &lv = array("limit_vid"), &lm = array("limit_max");
    for (int i = 0; i < define_int("UNIT_LIMITS") && i < static_cast<int>((std::min)({la.size(), lv.size(), lm.size()})); ++i)
        f.limits.push_back({to_int(la[i]), to_int(lv[i]), to_int(lm[i])});
}

// The trains' orders of the arrays order_*[] (written by settings_block), beside the patrols' lines.
void read_orders(const Parsed& p, std::vector<TrainPatrol>& out) {
    auto define = p.defines.find("ORDERS");
    const int n = define == p.defines.end() ? 0 : to_int(define->second);
    auto column = [&](const char* name, int i) { return map_columns::at(p.arrays, name, i); };   // held: map_columns.h
    auto define_int = [&](const std::string& name) {
        auto it = p.defines.find(name);
        return it == p.defines.end() ? 0 : to_int(it->second);
    };
    const int plans = map_columns::count(define_int("PLANS"), map_columns::size(p.arrays, "plan_when"));
    for (int i = 0; i < n && i < 256; ++i) {
        TrainPatrol t{to_int(column("order_vid", i)), to_int(column("order_x", i)), to_int(column("order_y", i)),
                      to_int(column("order_to_x", i)), to_int(column("order_to_y", i))};
        t.to_z = to_int(column("order_to_z", i));
        for (int k = 0; k < plans; ++k)   // built again when lost: a plan entry of plan_when 3 names the order
            if (to_int(column("plan_when", k)) == WHEN_LOST_TRAIN && to_int(column("plan_order", k)) == i + 1) {
                const int times = to_int(column("plan_times", k));
                t.rebuild = times ? (std::max)(1, times - 1) : -1;
                t.rebuild_wait = to_int(column("plan_every", k));
            }
        const int task = task_number(column("order_task", i));
        t.army = task >= 0 ? 1 : 0;
        t.wait = to_int(column("order_wait", i));
        // the kind of an order (pre "order_") or of a plan's step ("step_"), row j, into t (its to_x, to_y set before)
        auto decode = [&](int task, const std::string& pre, int j, TrainPatrol& t) {
            auto col = [&](const char* name) { return to_int(column((pre + name).c_str(), j)); };
            if (task == -4) {
                t.task = TASK_TARGET;
                t.target = col("tvid");
            } else if (task == -5) {
                t.task = TASK_AREA;
                t.radius = col("radius");
                t.chase = col("chase");
            } else if (task == -10 || task == -11) {   // fires at a point: every n s (radius), k times (chase, 0 without end)
                t.task = TASK_POINT;
                t.stays = task == -11;
                t.radius = col("radius");
                t.chase = col("chase");
            } else if (task == -6) t.task = TASK_ATTACK;
            else if (task == -7) t.task = TASK_GUARD;
            else if (task == -2) t.task = TASK_DRIVE;
            else if (task == -3) {
                t.task = TASK_PATROL;
                t.chase = col("chase");
                if (t.chase) t.radius = col("radius");
            } else if (task == -12) t.task = TASK_WAIT;   // a plan's WAIT (494)
            else if (task == 10 || task == 11) t.task = TASK_ATTACK;
            else if (task >= 0 && task < POSTS) {
                t.task = TASK_GUARD;
                t.to_x = define_int("ATA_STAND" + std::to_string(task) + "_X");
                t.to_y = define_int("ATA_STAND" + std::to_string(task) + "_Y");
            } else if (task >= 20 && task < 20 + PATROLS) {
                t.task = TASK_PATROL;
                t.to_x = define_int("ATA_PATROL" + std::to_string(task - 20) + "_X2");
                t.to_y = define_int("ATA_PATROL" + std::to_string(task - 20) + "_Y2");
            } else {
                return false;
            }
            if (task == -2 || task == -3) {   // the route's way points (WAY columns: way_x/y/z[] from order_way - 1)
                const map_columns::Range r = map_columns::ways(col("way"), col("ways"), map_columns::size(p.arrays, "way_x"),
                                                               static_cast<int>(ROUTE_POINTS));
                for (int k = r.from; k < r.to; ++k)
                    t.way.push_back({to_int(column("way_x", k)), to_int(column("way_y", k)), to_int(column("way_z", k))});
            }
            return true;
        };
        if (!decode(task, "order_", i, t)) continue;
        // its plan (494): step 1 is the order itself. Its rows are held as a route's way points are (map_columns.h): only
        // inside step_task[] (order_step past it or below 1: no plan), at most PLAN_STEPS of them
        const map_columns::Range r = map_columns::ways(to_int(column("order_step", i)), to_int(column("order_steps", i)),
                                                       map_columns::size(p.arrays, "step_task"), static_cast<int>(PLAN_STEPS));
        if (r.to - r.from >= 2) {
            t.plan.next = (std::max)(0, to_int(column("step_for", r.from)));
            const int end = to_int(column("order_end", i));
            t.plan.end = end == PLAN_STOP || end == PLAN_REPEAT ? static_cast<PlanEnd>(end) : PLAN_KEEP;   // another number: KEEP
            for (int j = r.from + 1; j < r.to; ++j) {
                TrainPatrol s{t.nvid, t.x, t.y, to_int(column("step_to_x", j)), to_int(column("step_to_y", j))};
                s.to_z = to_int(column("step_to_z", j));
                if (!decode(task_number(column("step_task", j)), "step_", j, s)) continue;
                t.plan.steps.push_back({s.task, s.to_x, s.to_y, s.to_z, s.target, s.radius, s.chase, s.stays, s.way,
                                        (std::max)(0, to_int(column("step_for", j)))});
            }
        }
        out.push_back(t);
    }
}

void read_arrivals(const Parsed& p, ArrivalsState& s) {
    s.list.clear();
    auto define = p.defines.find("ARRIVALS");
    // held to the arrivals' places written (arrival_x[], in every map with arrivals): ARRIVALS of 2147483647 was
    // that many arrivals made of "0"s
    const int n = map_columns::count(define == p.defines.end() ? 0 : to_int(define->second), map_columns::size(p.arrays, "arrival_x"));
    auto column = [&](const char* name, int i) { return map_columns::at(p.arrays, name, i); };
    auto value = [&](const char* name, int i) { return to_int(column(name, i)); };
    auto define_int = [&](const std::string& name) {
        auto it = p.defines.find(name);
        return it == p.defines.end() ? 0 : to_int(it->second);
    };
    for (int i = 0; i < n; ++i) {
        Arrival a;
        a.army = (std::max)(0, (std::min)(3, value("arrival_army", i)));
        a.cars = template_cars(type_number_of(column("arrival_type", i)), p);
        a.x = value("arrival_x", i);
        a.y = value("arrival_y", i);
        a.z = value("arrival_z", i);
        a.entry = true;
        a.first = value("arrival_first", i);
        a.every = value("arrival_every", i);
        a.times = value("arrival_times", i);
        if (a.times < 0) a.times = -1 - a.times;   // left out when saved: its entry had no track (settings_block)
        a.cond = (std::max)(0, (std::min)(IF_COUNT - 1, value("arrival_if", i)));
        a.cond_n = value("arrival_if_n", i);
        a.earlier = value("arrival_or", i) != 0;
        a.raid = value("arrival_raid", i);
        a.message = value("arrival_msg", i) != 0;
        a.tx = value("arrival_to_x", i);
        a.ty = value("arrival_to_y", i);
        a.tz = value("arrival_to_z", i);
        const int task = task_number(column("arrival_task", i));
        if (task == -8) a.task = TASK_TAKE;   // for the dropped cargo, any army
        else if (task == -2) a.task = TASK_DRIVE;   // the enemy's too: the runner's drive
        else if (task == -4) {   // the runner's fights (ArrivalFight)
            a.task = TASK_TARGET;
            a.target = value("arrival_tvid", i);
        } else if (task == -6) {   // its point is the editor's, worked out again at each save
            a.task = TASK_ATTACK;
            a.tx = a.ty = a.tz = 0;
        } else if (task == -7) {
            a.task = TASK_GUARD;
            a.radius = value("arrival_radius", i);
            if (a.radius < ARRIVAL_RADIUS_MIN || a.radius > ARRIVAL_RADIUS_MAX) a.radius = ARRIVAL_GUARD_RADIUS;
        } else if (task == -9) {
            a.task = TASK_ATTACK;
            a.from_point = true;
        }
        else if (task == -3) {
            a.task = TASK_PATROL;
            a.tx2 = value("arrival_to2_x", i);
            a.ty2 = value("arrival_to2_y", i);
        } else if (!ai_army(a.army) || task == -1) a.task = TASK_NONE;
        else if (task == 10) a.task = TASK_ATTACK;
        else if (task == 11) a.task = TASK_FORTS;
        else if (task >= 0 && task < POSTS) {
            a.task = TASK_GUARD;
            a.tx = define_int("ATA_STAND" + std::to_string(task) + "_X");
            a.ty = define_int("ATA_STAND" + std::to_string(task) + "_Y");
        } else if (task >= 20 && task < 20 + PATROLS) {
            a.task = TASK_PATROL;
            const std::string k = "ATA_PATROL" + std::to_string(task - 20) + "_";
            a.tx = define_int(k + "X1");
            a.ty = define_int(k + "Y1");
            a.tx2 = define_int(k + "X2");
            a.ty2 = define_int(k + "Y2");
        } else {
            a.task = TASK_ATTACK;
        }
        s.list.push_back(a);
    }
}

std::string folder_of(const std::string& path) {
    const size_t slash = path.find_last_of('\\');
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

std::string script_of(const std::string& map) {
    const size_t dot = map.find_last_of('.');
    return (dot == std::string::npos ? map : map.substr(0, dot)) + ".lgc";
}

std::string folder_name(const std::string& map) {   // maps\<name>\<name>.map -> <name>
    const std::string folder = folder_of(map);
    const size_t slash = folder.find_last_of('\\');
    return slash == std::string::npos ? folder : folder.substr(slash + 1);
}

// The name of a custom map, maps\<name>\<name>.map, whose title and briefing header are that name
// (custom_maps.h: one name); empty for POLIGON, the template, the campaign, the editor's scratch.
std::string own_name(const std::string& map) {
    const std::string name = folder_name(map);
    if (!custom_map_named(name) || lstrcmpiA(map.substr(map.find_last_of('\\') + 1).c_str(), (name + ".map").c_str()) != 0)
        return "";
    return name;
}

// The title and the header follow the map's name: a custom map's, or the editor's new map's, which
// gets one when it is saved - Mission settings shows them and does not edit them.
bool titled_by_name() { return !own_name(g_map).empty() || editor_unsaved_map(g_map); }

Mission read_mission(const Parsed& p, bool block, const std::string& map) {
    Mission m;
    auto get = [&](const char* name, const std::string& fallback) {
        auto it = p.defines.find(name);
        return it == p.defines.end() ? fallback : it->second;
    };
    for (const auto& s : SETTINGS) m.settings[s[0]] = get(s[0], s[1]);
    m.music = music_of(p.defines);
    m.money = to_int(get("MONEY", "0"));
    m.daytime = (std::max)(1, (std::min)(4, to_int(get("START_DAYNIGHT", "1"), 1)));
    m.rain = (std::max)(0, (std::min)(2, to_int(get("RAIN", "0"))));
    m.weather = (std::max)(0, (std::min)(4, to_int(get("RAIN_TYPE", "0"))));
    m.nuke = to_int(get("NUKE", "1"), 1) != 0;   // daynight.lgc: lightning unless NUKE is 0
    m.side = (std::max)(0, (std::min)(3, to_int(get("PLAYER_SIDE", "0"))));
    if (p.defines.count("START_VIEW_X") && p.defines.count("START_VIEW_Y")) {   // the view's start, the map maker's
        m.view = true;
        m.view_x = (std::max)(0, to_int(get("START_VIEW_X", "0")));
        m.view_y = (std::max)(0, to_int(get("START_VIEW_Y", "0")));
    }
    {   // the day's parts and the light's change, as the block has them (none: the game's)
        const char* const parts[4] = {"TIME1", "TIME2", "TIME3", "TIME4"};
        for (int i = 0; i < 4; ++i) m.day_part[i] = trim(get(parts[i], ""));
        m.day_fade = trim(get("TIME_CHANGE", ""));
    }
    // the rising water: the editor's defines, or mission 15's (FLOOD_Z1 ... FLOOD_TIME: it waits FLOOD_TIME s,
    // rises over as long and falls again, with rain) - a campaign map saved under a new name keeps its flood
    if (to_int(get("FLOOD", "0")) != 0) {
        Flood& f = m.flood;
        const bool own = p.defines.count("FLOOD_FROM") != 0;
        f.on = true;
        f.nvid = to_int(get("FLOOD_NVID", "204"), 204);
        f.from = to_int(get(own ? "FLOOD_FROM" : "FLOOD_Z1", "0"));
        f.to = to_int(get(own ? "FLOOD_TO" : "FLOOD_Z2", "30"));
        f.time = (std::max)(1, to_int(get("FLOOD_TIME", "80"), 80));
        f.start = (std::max)(0, to_int(get(own ? "FLOOD_START" : "FLOOD_TIME", "80"), 80));
        f.repeat = to_int(get("FLOOD_REPEAT", own ? "0" : "1")) != 0;
        f.rain = to_int(get("FLOOD_RAIN", "1")) != 0;
        if (p.defines.count("FLOOD_FILE")) {   // the file's lines (44 characters each) as one line: the dialog's box
            f.text = read_text(unquote(p.defines.at("FLOOD_FILE")));
            for (wchar_t& c : f.text)
                if (c == L'\r' || c == L'\n') c = L' ';
            f.text.erase(std::unique(f.text.begin(), f.text.end(), [](wchar_t x, wchar_t y) { return x == L' ' && y == L' '; }), f.text.end());
        }
    }
    if (to_int(get("DELIVERY", "0")) != 0) {   // a car to bring
        Delivery& d = m.delivery;
        d.on = true;
        d.nvid = to_int(get("DELIVERY_NVID", "0"));
        d.x = to_int(get("DELIVERY_X", "0"));
        d.y = to_int(get("DELIVERY_Y", "0"));
        d.radius = (std::max)(DELIVERY_MIN_R, (std::min)(DELIVERY_MAX_R, to_int(get("DELIVERY_R", "60"), 60)));
        d.lose = to_int(get("DELIVERY_LOSE", "1"), 1) != 0;
        d.exit = to_int(get("DELIVERY_EXIT", "0")) != 0;   // the goal an exit: its line's end past the edge
        d.lx = to_int(get("DELIVERY_LX", "0"));
        d.ly = to_int(get("DELIVERY_LY", "0"));
        d.show = to_int(get("DELIVERY_SHOW", "0")) != 0;   // drawn for the player (delivery_mark.cpp)
        d.drop = to_int(get("DELIVERY_DROP", "0")) != 0;   // destroyed, it leaves its cargo on the track
    }
    {   // how the mission ends: each define there only when it is not as the game always had it
        EndRules& e = m.end;
        e.beat = to_int(get("WIN_BEAT_ENEMY", "1"), 1) != 0;
        e.everything = to_int(get("LOSE_EVERYTHING", "1"), 1) != 0;
        e.win_all = to_int(get("WIN_WHEN_ALL", "0")) != 0;
        e.lose_all = to_int(get("LOSE_WHEN_ALL", "0")) != 0;
        e.shown = (std::max)(0, (std::min)(2, to_int(get("GOALS_SHOWN", "1"), 1)));
        e.survive = (std::max)(0, (std::min)(SURVIVE_MAX, to_int(get("WIN_SURVIVE", "0"))));
        e.destroy_all = (std::max)(0, to_int(get("WIN_DESTROY_ALL", "0")));   // a mod's kind by its name (vid_ref)
        auto how_many = [](int n) { return n >= TARGETS_ALL ? TARGETS_ALL : (std::max)(0, (std::min)(TARGETS_MAX, n)); };
        e.targets = how_many(to_int(get("WIN_TARGETS", "0")));
        e.defend = how_many(to_int(get("LOSE_TARGETS", "0")));
        const int capture = to_int(get("WIN_CAPTURE", "0"));
        e.capture = capture >= TARGETS_ALL ? TARGETS_ALL : (std::max)(0, (std::min)(CAPTURE_MAX, capture));
        const char* const goals[GOAL_KINDS] = {"GOAL_BEAT", "GOAL_CAR", "GOAL_EVERYTHING", "GOAL_CAR_LOST", "GOAL_SURVIVE",
                                               "GOAL_DESTROY_ALL", "GOAL_TARGETS", "GOAL_DEFEND", "GOAL_CAPTURE"};
        for (int i = 0; i < GOAL_KINDS; ++i)
            if (p.defines.count(goals[i])) e.goal[i] = from_pack(unquote(p.defines.at(goals[i])));
    }
    // the pumpkins: 0 none sown (NO), else the limit. No define: NO in a script the editor writes (its next save writes
    // the 0), YES 20 - what the game plays, ai_default_event.lgc's #ifndef - in one it does not (the campaign's 17
    // missions without the line, a script without the editor's blocks), which the window only shows.
    if (p.defines.count("TYKVA_COUNT")) {
        const int v = to_int(get("TYKVA_COUNT", "20"), PUMPKINS_DEFAULT);
        m.pumpkins = v > 0;
        m.pumpkin_limit = v > 0 ? (std::min)(v, PUMPKINS_MAX) : PUMPKINS_DEFAULT;
    } else {
        m.pumpkins = !block;
    }
    if (to_int(get("PVP_MAP", "0")) != 0) {   // a match map (MULTIPLAYER; editor_mission.h Pvp)
        Pvp& me = m.pvp;
        me.on = true;
        me.chosen = true;
        me.money = (std::max)(0, (std::min)(PVP_MONEY_MAX, to_int(get("PVP_MONEY", "1000"), PVP_MONEY_DEFAULT)));
        const auto ticks = p.arrays.find("pvp_unit");
        const auto limits = p.arrays.find("pvp_limit");
        const auto delays = p.arrays.find("pvp_delay");
        for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
            if (ticks != p.arrays.end() && i < static_cast<int>(ticks->second.size())) me.units[i] = to_int(ticks->second[i]) != 0;
            if (limits != p.arrays.end() && i < static_cast<int>(limits->second.size()))
                me.limits[i] = (std::max)(0, (std::min)(PVP_LIMIT_MAX, to_int(limits->second[i])));
            if (delays != p.arrays.end() && i < static_cast<int>(delays->second.size()))
                me.delays[i] = (std::max)(0, (std::min)(PVP_DELAY_MAX, to_int(delays->second[i])));
        }
    } else if (!block && (p.defines.count("PVP_MONEY") || exists(folder_of(map) + "\\pvp_only.txt"))) {
        // an author's own match map (permafrost, cliffwood: no editor blocks, its own #ifdef PVP main): it
        // is a match map already - the money from its define (the game's default when it has none), the units
        // taken from its factories of army 0 once the level is held (mission_pvp_defaults)
        m.pvp.on = true;
        m.pvp.money = (std::max)(0, (std::min)(PVP_MONEY_MAX, to_int(get("PVP_MONEY", "1000"), PVP_MONEY_DEFAULT)));
    }
    m.reinforcements = to_int(get("PLAYER_REINFORCEMENT", "1"), 1);
    AiKnobs& ai = m.factories.ai;
    ai.limit = to_int(get("LIMIT_ATACKERS", "2"), 2);
    auto train = p.arrays.find("player_reinforcement_train");
    if (train != p.arrays.end()) {
        m.train.clear();
        for (const std::string& v : train->second) {
            if (to_int(v) == 0) break;
            m.train += (m.train.empty() ? "" : ",") + std::to_string(to_int(v));
        }
    }
    read_trains(p, m);
    read_factories(p, m.factories);
    // the AI's knobs: the template's values when the script has none; every start train's own
    // renew and raids unless they are all the same
    ai.renew_wait = to_int(m.settings["RENEW_TIMEOUT"], 45);
    ai.raid_length = to_int(m.settings["FIRSTCONTACTTIME"], 15);
    ai.raids_from = to_int(m.settings["FIRSTATTACKTIME"], 30);
    ai.all_attack = to_int(m.settings["STG_DESTROY_TIME"], 20);
    ai.clever = to_int(get("CLEVER_ATTACK", "1"), 1) != 0;
    ai.red_lights = to_int(get("PASS_RED_LIGHTS", "0"), 0) & 15;
    ai.neutral_trains = to_int(get("NEUTRAL_TRAINS_NEVER", "0"), 0) ? 2 : to_int(get("NEUTRAL_TRAINS", "0"), 0) != 0;
    ai.peaceful = to_int(get("FACTIONS_PEACEFUL", "4"), 4) & 12;
    ai.renew = ai.raid = -1;
    for (size_t i = 0; i < m.start.size(); ++i) {
        if (i == 0 || ai.renew == m.start[i].renew) ai.renew = m.start[i].renew;
        else ai.renew = -2;
        if (i == 0 || ai.raid == m.start[i].raid) ai.raid = m.start[i].raid;
        else ai.raid = -2;
    }
    if (ai.renew < 0) ai.renew = -1;
    if (ai.raid < 0) ai.raid = -1;
    if (block)   // the block's own other defines stay; outside a block only the known settings count
        for (const std::string& name : p.define_order) {
            bool known = std::find(std::begin(OWN), std::end(OWN), name) != std::end(OWN) || starts_with(name, "ATA_PATROL") ||
                         starts_with(name, "ATA_STAND") || starts_with(name, "MUSIC_FILE") || name == "music0" || name == "music1";
            long wall = 0;
            known = known || view_walls::wall_define(name, wall);   // the view walls: g_walls, written from there
            for (const auto& s : SETTINGS) known = known || name == s[0];
            if (!known) m.extra.push_back({name, p.defines.at(name)});
        }
    // the texts: the files the settings name, or those of the map's folder
    const std::string folder = folder_of(map);
    auto file = [&](const char* name, const char* own) {
        auto it = p.defines.find(name);
        return it != p.defines.end() ? unquote(it->second) : folder + "\\" + own;
    };
    m.objectives_file = file("OBJECTIVES_FILE", "objectives.txt");
    m.win_file = file("WIN_FILE", "win.txt");
    m.lose_file = file("LOOSE_FILE", "loose.txt");
    m.objectives = read_text(m.objectives_file);
    m.win = read_text(m.win_file);
    m.lose = read_text(m.lose_file);
    for (const std::string& page : split_lines(read_file(file("BRIEF_LIST", "brief.lst")))) {
        const std::string name = trim(page);
        if (name.empty()) continue;
        if (name.find("hiscores") != std::string::npos) {   // the high scores page: the game writes it
            m.scores_page = true;
            continue;
        }
        m.brief.push_back(read_text(name));
        m.brief_files.push_back(name);
    }
    std::string title = p.title;
    if (title.empty()) title = upper(folder_name(map));
    m.title = from_pack(title);
    auto header = p.defines.find("BRIEF_HEADER");
    m.header = header != p.defines.end() ? from_pack(unquote(header->second)) : m.title;
    if (!own_name(map).empty()) m.title = m.header = from_pack(custom_map_name_title(own_name(map)));   // one name
    return m;
}

// The block of the settings for the map `map` (a game path).
// The map has an arrival of the runner's fights: its script gets their lines, columns and slots.
bool arrivals_fight(const ArrivalsState& s) {
    return s.on && std::any_of(s.list.begin(), s.list.end(), [](const Arrival& a) { return arrival_fight_task(a) != 0; });
}
// The fights' slots (FIGHTS): a train each, from when it is made until it is gone, taken by another army or ordered by its
// player - 16 for an arrival without end or of more waves, 64 at most.
int arrivals_fight_slots(const ArrivalsState& s) {
    int n = 0;
    for (const Arrival& a : s.list)
        if (arrival_fight_task(a)) n += a.times <= 0 || a.times > 16 ? 16 : a.times;
    return (std::max)(1, (std::min)(64, n));
}

// The train types a script declares itself (int this_trainNN[]={...,0}; uncommented, outside the editor's settings block -
// above "// <editor>", kuro74's, kuro81's): their numbers and cars, the first line of a number (580). In a script with no
// editor blocks every line is its own. Not a type the game declares or a template's: the sandbox's own cars of 0, 1, 10, 11
// (TrainsTactDeclares.lgc takes them instead of its own) stay the game's types, read and written as before.
std::map<int, std::vector<int>> author_types(const std::vector<std::string>& lines, const Blocks& b) {
    std::map<int, std::vector<int>> out;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if ((b.found() && i > b.open && i < b.close) || !starts_with(trim(lines[i]), "int this_train")) continue;
        Parsed own;
        parse_line(lines[i], own);
        for (const auto& a : own.arrays) {
            const std::string n = a.first.substr(10);
            if (n.empty() || n.size() > 2 || n.find_first_not_of("0123456789") != std::string::npos) continue;
            const int type = std::stoi(n);
            if (!declared_cars(type).empty() ||
                std::any_of(templates().begin(), templates().end(), [&](const TrainTemplate& tp) { return tp.type == type; }))
                continue;
            std::vector<int> cars;
            for (const std::string& v : a.second) {
                if (to_int(v) <= 0) break;
                cars.push_back(to_int(v));
            }
            out.emplace(type, cars);
        }
    }
    return out;
}

// `authors`: the types the script declares itself (author_types) - a train of the same cars keeps that number and
// none is given again. `full`: the trains no number was left for (all 28 of the editor's taken), named for the save's
// refusal - "ARRIVALS 3, 5", "FACTORY PLAN 7", "VID 25" (a train's order).
std::vector<std::string> settings_block(const Mission& m, const ArrivalsState& arrivals, const std::string& map,
                                        const std::map<int, std::vector<int>>& authors, std::vector<std::string>& full) {
    std::vector<std::string> out;
    const std::string folder = folder_of(map);
    auto define = [&](const std::string& name, const std::string& value) { out.push_back("#define " + name + " " + value); };
    auto array = [&](const std::string& name, const std::vector<std::string>& items) {
        std::string line = "int " + name + "[]={";
        for (size_t i = 0; i < items.size(); ++i) line += (i ? "," : "") + items[i];
        out.push_back(line + "};");
    };
    out.push_back("// title: " + ascii_upper(m.title, 24));
    define("LEVEL", m.settings.count("LEVEL") ? m.settings.at("LEVEL") : "0");
    define("CUSTOM_MAP", quoted_path(map));
    define("MONEY", std::to_string(m.money));
    define("START_DAYNIGHT", std::to_string(m.daytime));
    define("RAIN", std::to_string(m.rain));
    if (m.weather) define("RAIN_TYPE", std::to_string(m.weather));   // rain is daynight.lgc's default
    define("NUKE", m.nuke ? "1" : "0");
    if (m.side) define("PLAYER_SIDE", std::to_string(m.side));   // the game's green is no line
    if (m.view) {   // where the view starts: push_block's SetPosition reads them (none: the HEAD's camera, no line)
        define("START_VIEW_X", std::to_string(m.view_x));
        define("START_VIEW_Y", std::to_string(m.view_y));
    }
    {   // the day's parts and the light's change: only what is not the game's, before header.lgc as daynight.lgc's
        // #ifndef needs (561) - a map that keeps the game's 5 minutes and 30 s has no line, as before
        const char* const parts[4] = {"TIME1", "TIME2", "TIME3", "TIME4"};
        bool any = !m.day_own && !m.day_fade.empty();
        for (int i = 0; i < 4 && !m.day_own; ++i)
            if (!m.day_part[i].empty()) {
                define(parts[i], m.day_part[i]);
                any = true;
            }
        if (!m.day_own && !m.day_fade.empty()) define("TIME_CHANGE", m.day_fade);
        const auto ms = [](const std::string& v) { return v.empty() ? std::string("- (the game's)") : v; };
        if (any)
            patch::log("mission: the day's length written - TIME1 %s, TIME2 %s, TIME3 %s, TIME4 %s, TIME_CHANGE %s ms",
                       ms(m.day_part[0]).c_str(), ms(m.day_part[1]).c_str(), ms(m.day_part[2]).c_str(), ms(m.day_part[3]).c_str(),
                       ms(m.day_fade).c_str());
    }
    if (m.pvp.on) {   // a match map (MULTIPLAYER): the money, and the units and limits of a match
        define("PVP_MAP", "1");
        define("PVP_MONEY", std::to_string(m.pvp.money));
        define("PVP_UNITS", std::to_string(PVP_UNIT_COUNT));
        std::vector<std::string> vids, units, limits, delays;
        for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
            vids.push_back(std::to_string(PVP_UNIT_VIDS[i]));
            units.push_back(m.pvp.units[i] ? "1" : "0");
            limits.push_back(std::to_string(m.pvp.limits[i]));
            delays.push_back(std::to_string(m.pvp.delays[i]));
        }
        vids.push_back("0");
        units.push_back("0");
        limits.push_back("0");
        delays.push_back("0");
        array("pvp_vid", vids);
        array("pvp_unit", units);
        array("pvp_limit", limits);
        array("pvp_delay", delays);
    }
    if (m.flood.on) {
        // The rising water, by mission 15's names: trainstact.lgc's #ifdef FLOOD reads FLOOD_Z1, FLOOD_WARNING,
        // FLOOD_SAVE_X/Y and flood_now_z (the AI's trains run to the refuge from under the water, keep off fights
        // while flood_now_z is 5 or more over FLOOD_Z1, patrols stop past FLOOD_WARNING). FLOOD_Z1 is a variable
        // here, flood_base_z: the start level, and the end level once the water has risen for good - the AI is
        // itself again then, where l15's always falls back. WATER_Z, gametact.lgc's drowning (the same rule as
        // l15's own loop: damage every second below the level), follows the water. The rise itself is the
        // block "// <editor tact>" in main() (flood_tact).
        const Flood& f = m.flood;
        define("FLOOD", "1");
        define("FLOOD_FROM", std::to_string(f.from));
        define("FLOOD_TO", std::to_string(f.to));
        define("FLOOD_START", std::to_string(f.start));
        define("FLOOD_TIME", std::to_string(f.time));
        define("FLOOD_REPEAT", f.repeat ? "1" : "0");
        define("FLOOD_RAIN", f.rain ? "1" : "0");
        define("FLOOD_NVID", std::to_string(f.nvid));
        define("FLOOD_REGION_NVID", std::to_string(map_flood_region(f.nvid)));
        define("FLOOD_REGION_Z", "1");
        define("FLOOD_WARNING", std::to_string((std::max)(5, (f.to - f.from) * 2 / 5)));   // l15's 30 of its 73
        int rx = 0, ry = 0;
        if (!map_flood_refuge(rx, ry)) rx = ry = 0;
        define("FLOOD_SAVE_X", std::to_string(rx));
        define("FLOOD_SAVE_Y", std::to_string(ry));
        if (!trim(to_pack(f.text)).empty()) define("FLOOD_FILE", quoted_path(folder + "\\flood.txt"));
        out.push_back("int flood_now_z=" + std::to_string(f.from) + ",flood_base_z=" + std::to_string(f.from) +
                      ",flood_step=0,flood_clock=0,flood_told=0,flood_file=0,flood_gated=-1,flood_i=0,flood_change=0,flood_shut=0;");
        // the links the water closes to the enemy's trains (FloodGate): SetSemaphore(x, y, FLOOD_ARMY + 4, 0) once the water
        // stands FLOOD_SHUT levels over the higher of its points, (x, y, 0, 0) when it falls under that again
        int missed = 0;
        const std::vector<FloodGate> gates = map_flood_gates(f.to, FLOOD_SHUT, missed);
        define("FLOOD_SHUT", std::to_string(FLOOD_SHUT));
        define("FLOOD_ARMY", "1");
        define("FLOOD_GATES", std::to_string(gates.size()));
        std::vector<std::string> gx, gy, gz, g0;
        for (const FloodGate& g : gates) {
            gx.push_back(std::to_string(g.x));
            gy.push_back(std::to_string(g.y));
            gz.push_back(std::to_string(g.level + FLOOD_SHUT));
            g0.push_back("0");
        }
        for (auto* v : {&gx, &gy, &gz, &g0}) v->push_back("0");
        array("flood_gate_x", gx);
        array("flood_gate_y", gy);
        array("flood_gate_z", gz);
        array("flood_gate_shut", g0);
        patch::log("mission: rising water - %u links of the track closed to the enemy's trains as the water covers them%s",
                   static_cast<unsigned>(gates.size()),
                   missed ? ui_printf(", %d left out (no place where SetSemaphore finds just their two points)", missed).c_str() : "");
        define("FLOOD_Z1", "flood_base_z");
        define("FLOOD_Z2", "FLOOD_TO");
        define("WATER_Z", "flood_now_z");
        patch::log("mission: rising water - VID %d from level %d to %d, %d s after the start, over %d s%s%s; the enemy's refuge %d,%d",
                   f.nvid, f.from, f.to, f.start, f.time, f.repeat ? ", again and again" : "", f.rain ? ", with rain" : "", rx, ry);
    } else if (const int wz = map_water_z(); wz >= 0) {   // the water drowns units, as the missions' does
        // WATER_Z, the map's highest water, turns the rule on (the pumpkins and other scripts read it too); WATER_Z_LOCAL
        // makes gametact.lgc.patch measure a unit's depth from the water over the unit itself (GetUnitWaterZ,
        // water_depth.cpp) - only the editor writes it, so the missions and hand-written scripts keep the whole-map rule
        define("WATER_Z", std::to_string(wz));
        define("WATER_Z_LOCAL", "1");
        patch::log("mission: WATER_Z %d - the map's highest water; a unit below the water over it takes damage every second (gametact.lgc, WATER_Z_LOCAL); %u units stand below it now (F shows them)", wz, map_drowning_units());
    }
    if (delivery_placed(m.delivery)) {
        // a car to bring: delivery_tact in the block "// <editor tact>" reads these and keeps its state in the variables
        const Delivery& d = m.delivery;
        define("DELIVERY", "1");
        define("DELIVERY_NVID", vid_ref(d.nvid));
        define("DELIVERY_X", std::to_string(d.x));
        define("DELIVERY_Y", std::to_string(d.y));
        define("DELIVERY_R", std::to_string(d.radius));
        define("DELIVERY_LOSE", d.lose ? "1" : "0");
        if (d.exit) {   // out through an exit: its line, the way out and where the train is sent (delivery_tact)
            ExitWay way;
            if (!map_exit_way(d.x, d.y, d.lx, d.ly, way))
                patch::log("mission: the car to bring's exit %d,%d - %d,%d has no track near it", d.x, d.y, d.lx, d.ly);
            define("DELIVERY_EXIT", "1");
            const bool open = !map_exit_closed(d.x, d.y, d.lx, d.ly);   // the lights decide (red_lights.cpp lets out only an open one)
            define("DELIVERY_OPEN", open ? "1" : "0");
            if (!open) patch::log("mission: the car to bring's exit %d,%d is closed by a red light - the rule cannot be met", d.x, d.y);
            define("DELIVERY_LX", std::to_string(d.lx));
            define("DELIVERY_LY", std::to_string(d.ly));
            define("DELIVERY_TX", std::to_string(way.tx));
            define("DELIVERY_TY", std::to_string(way.ty));
            define("DELIVERY_TZ", std::to_string(way.tz));
            define("DELIVERY_UX", std::to_string(way.ux));
            define("DELIVERY_UY", std::to_string(way.uy));
            define("DELIVERY_NEAR", std::to_string(DELIVERY_NEAR));
        }
        if (d.show) define("DELIVERY_SHOW", "1");
        if (d.drop) {   // the cargo left on the track (cargo_tact): what lies there - the campaign's golden gear
            define("DELIVERY_DROP", "1");
            define("DELIVERY_CARGO", std::to_string(DELIVERY_CARGO));
        }
        out.push_back(d.exit ? "int delivery_had=0,delivery_left=0,delivery_unit=0,delivery_u=0,delivery_dx=0,delivery_dy=0,"
                               "delivery_along=0,delivery_across=0,delivery_c=0,delivery_near=0,delivery_far=0,delivery_end=0,delivery_sent=0;"
                             : "int delivery_had=0,delivery_left=0,delivery_unit=0,delivery_u=0,delivery_dx=0,delivery_dy=0;");
        if (d.drop) {
            out.push_back("int cargo_car=0,cargo_w=0,cargo_cx=0,cargo_cy=0,cargo_cz=0,cargo_g=0,cargo_by=0,cargo_wait=0,cargo_said=0,cargo_f=0,"
                          "cargo_n=0,cargo_k=0,cargo_v=0,cargo_e=0,cargo_keep=0,cargo_a=0,cargo_t=0;");
            if (!arrivals.on) {   // else the arrivals' runner has them (it sends trains for the cargo)
                out.push_back("int cargo_lies=0,cargo_x=0,cargo_y=0,cargo_z=0,cargo_drops=0;");
                out.push_back("extern RemoveCar(int unit) 218;");
            }
        }
        const char* lost = !d.lose ? "" : d.drop ? ", lost when another army takes its cargo" : ", lost with the last of them";
        if (d.exit)
            patch::log("mission: a car to bring - VID %d out through the exit %d,%d - %d,%d%s%s%s", d.nvid, d.x, d.y, d.lx, d.ly,
                       lost, d.show ? ", shown" : "", d.drop ? ", its cargo dropped when destroyed" : "");
        else
            patch::log("mission: a car to bring - VID %d to %d,%d within %d px%s%s%s", d.nvid, d.x, d.y, d.radius, lost,
                       d.show ? ", shown" : "", d.drop ? ", its cargo dropped when destroyed" : "");
    }
    // The pumpkins, always written (ai_default_event.lgc's #ifndef would give a script without the line 20): NO is
    // TYKVA_COUNT 0 (a burst sows no seeds), YES the limit chosen.
    define("TYKVA_COUNT", std::to_string(m.pumpkins ? m.pumpkin_limit : 0));
    patch::log("mission: pumpkins - %s", m.pumpkins ? ui_printf("they spread up to %d", m.pumpkin_limit).c_str()
                                                     : "they burst once without seeds (TYKVA_COUNT 0)");
    if (m.pumpkins) {   // YES on a map whose author placed none: a fifth of the limit sown at the start (pumpkins_tact)
        define("PUMPKINS_SOW", std::to_string(pumpkins_sown(m.pumpkin_limit)));
        out.push_back("int pumpkin_sow=-1,pumpkin_try=0,pumpkin_x=0,pumpkin_y=0,pumpkin_z=0;");
    }
    const AiKnobs& ai = m.factories.ai;
    const std::map<std::string, int> knobs = {{"RENEW_TIMEOUT", ai.renew_wait}, {"FIRSTCONTACTTIME", ai.raid_length},
                                              {"FIRSTATTACKTIME", ai.raids_from}, {"STG_DESTROY_TIME", ai.all_attack}};
    for (const auto& s : SETTINGS)
        if (knobs.count(s[0])) define(s[0], std::to_string(knobs.at(s[0])));
        else if (std::strcmp(s[0], "LEVEL") != 0) define(s[0], m.settings.count(s[0]) ? m.settings.at(s[0]) : s[1]);
    // The music: the list, and music0 / music1 - which initdefault.lgc plays when the level starts and
    // gametact.lgc by turns each time one ends - both the next file of the list (MissionMusic), so the
    // level plays the files in turn from the first, one file again and again, and none nothing:
    // PlayMusicFile("") fades out what plays and loads nothing (the engine's sound update starts a
    // file only when it has a name). The standard scripts stay as they are.
    define("MUSIC_FILES", std::to_string(m.music.size()));
    for (size_t i = 0; i < m.music.size(); ++i) define("MUSIC_FILE" + std::to_string(i), music_setting(m.music[i]));
    define("music0", "MissionMusic()");
    define("music1", "MissionMusic()");
    out.push_back("int music_turn=-1;");
    out.push_back("MissionMusic()");
    out.push_back("{");
    out.push_back("  music_turn++;");
    out.push_back("  if( music_turn>=MUSIC_FILES )");
    out.push_back("    music_turn=0;");
    for (size_t i = 0; i < m.music.size(); ++i) {
        out.push_back("  if( music_turn==" + std::to_string(i) + " )");
        out.push_back("    return MUSIC_FILE" + std::to_string(i) + ";");
    }
    out.push_back("  return \"\";");
    out.push_back("}");
    {   // how the mission ends (WIN CONDITIONS): only what is not as the game always had it; the runner (goals_block)
        // reads them. GOALS SHOWN NO leaves the objectives' file out: basefunctions.lgc's PrintObjectives (the start, O)
        // then prints nothing.
        const EndRules& e = m.end;
        if (!e.beat) define("WIN_BEAT_ENEMY", "0");
        if (!e.everything) define("LOSE_EVERYTHING", "0");
        if (e.win_all) define("WIN_WHEN_ALL", "1");
        if (e.lose_all) define("LOSE_WHEN_ALL", "1");
        if (e.shown != 1) define("GOALS_SHOWN", std::to_string(e.shown));
        if (e.survive) define("WIN_SURVIVE", std::to_string(e.survive));   // minutes
        if (e.destroy_all) define("WIN_DESTROY_ALL", vid_ref(e.destroy_all));   // the kind
        if (e.targets) define("WIN_TARGETS", std::to_string(e.targets));   // how many: a number, 99 ALL
        if (e.defend) define("LOSE_TARGETS", std::to_string(e.defend));
        if (e.capture) define("WIN_CAPTURE", std::to_string(e.capture));   // how many buildings more: a number, 99 ALL
        const char* const goals[GOAL_KINDS] = {"GOAL_BEAT", "GOAL_CAR", "GOAL_EVERYTHING", "GOAL_CAR_LOST", "GOAL_SURVIVE",
                                               "GOAL_DESTROY_ALL", "GOAL_TARGETS", "GOAL_DEFEND", "GOAL_CAPTURE"};
        for (int i = 0; i < GOAL_KINDS; ++i)
            if (!e.goal[i].empty()) define(goals[i], "\"" + to_pack(e.goal[i]) + "\"");
    }
    if (m.end.shown) define("OBJECTIVES_FILE", quoted_path(folder + "\\objectives.txt"));
    define("WIN_FILE", quoted_path(folder + "\\win.txt"));
    define("LOOSE_FILE", quoted_path(folder + "\\loose.txt"));
    define("BRIEF_LIST", quoted_path(folder + "\\brief.lst"));
    define("BRIEF_HEADER", "\"" + ascii_upper(m.header.empty() ? m.title : m.header, 32) + "\"");
    define("HISCORES_FILE", quoted_path(folder + "\\hiscores"));
    define("PLAYER_REINFORCEMENT", std::to_string(arrivals.on ? arrivals.waves : m.reinforcements));
    std::vector<std::string> train;
    for (size_t a = 0; a <= m.train.size();) {
        const size_t b = m.train.find(',', a);
        const std::string v = trim(m.train.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (to_int(v) > 0) train.push_back(std::to_string(to_int(v)));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    train.push_back("0");
    array("player_reinforcement_train", train);
    define("LIMIT_ATACKERS", std::to_string(ai.limit));
    // the patrols, numbered over the start trains and the queue
    int patrols = 0;
    auto task = [&](const EnemyTrain& t) -> std::string {
        if (!t.patrol || patrols >= PATROLS) return "ATA_FIGHT";
        const std::string n = "ATA_PATROL" + std::to_string(patrols++);
        define(n + "_X1", std::to_string(t.x1));
        define(n + "_Y1", std::to_string(t.y1));
        define(n + "_X2", std::to_string(t.x2));
        define(n + "_Y2", std::to_string(t.y2));
        return n;
    };
    // the trains' types: a template's as it is, else one the script declares itself of the same cars (580: its number,
    // nothing written), else a type of the map's own (int this_trainNN[]) - never a number the script declares already
    std::map<std::vector<int>, int> own;
    std::set<int> used;
    for (const auto& a : authors) used.insert(a.first);
    auto type_of = [&](const std::vector<int>& cars, const std::string& who) -> std::string {
        for (const TrainTemplate& t : templates())
            if (t.cars == cars) return type_token_of(t.type);
        for (const auto& a : authors)
            if (!cars.empty() && a.second == cars) return std::to_string(a.first);
        if (own.count(cars)) return std::to_string(own[cars]);
        // its kind first, then the others' - never 4x (the AI's helpers) nor a number kept for the authors (580,
        // train_types.h)
        int type = train_types::editor_type(kind_of(cars), used);
        if (type < 0) {   // all 28 taken: mission_save writes no script (a second this_train0 would not compile)
            if (std::find(full.begin(), full.end(), who) == full.end()) full.push_back(who);
            return "0";
        }
        used.insert(type);
        own[cars] = type;
        std::vector<std::string> list;
        for (int c : cars) list.push_back(vid_ref(c));
        list.push_back("0");
        array("this_train" + std::to_string(type), list);
        return std::to_string(type);
    };
    // the enemy's posts, numbered over the queue, the arrivals and the trains' orders and their plans' steps (`who`: an
    // order's or a step's). An order's or a step's point already a post is that post again (637: GUARD here, GUARD
    // there, REPEAT took a post a step; the queue and the arrivals number theirs as before). Past the tenth the queue's
    // and an arrival's attack (MsgOrderOver, ArrWarnAi say so); an order's or a step's is the runner's guard of its point
    // (-7, 150 px round it), read back as GUARD with its point, and logged
    int posts = 0;
    std::map<std::pair<int, int>, std::string> post_at;
    auto post = [&](int x, int y, const std::string& who = {}) -> std::string {
        const auto known = post_at.find({x, y});
        if (!who.empty() && known != post_at.end()) return known->second;
        if (posts >= POSTS) {
            if (who.empty()) return "ATA_FIGHT";
            patch::log("mission: %s guards %d,%d - the AI's %d posts are taken, so the runner's guard keeps it (150 px round "
                       "it), not the AI's post", who.c_str(), x, y, POSTS);
            return "-7";
        }
        const std::string n = "ATA_STAND" + std::to_string(posts++);
        define(n + "_X", std::to_string(x));
        define(n + "_Y", std::to_string(y));
        post_at.emplace(std::make_pair(x, y), n);
        return n;
    };
    auto patrol = [&](int x1, int y1, int x2, int y2) {
        EnemyTrain t;
        t.patrol = true;
        t.x1 = x1, t.y1 = y1, t.x2 = x2, t.y2 = y2;
        return task(t);
    };
    std::vector<std::string> types, tasks, xs, ys, renew, random, times, queue_types, queue_tasks;
    for (const EnemyTrain& t : m.start) {
        types.push_back(t.type);
        tasks.push_back(task(t));
        xs.push_back(std::to_string(t.x1));
        ys.push_back(std::to_string(t.y1));
        renew.push_back(std::to_string(ai.renew >= 0 ? ai.renew : t.renew));
        random.push_back(std::to_string(ai.raid >= 0 ? ai.raid : t.raid));
    }
    // the factories' plans (m.plan_armies: each entry's army, the enemy's 1; mission_save leaves out
    // those of a factory that is gone). A type of the cars - a template's or the map's own, never a
    // difficulty's (x5), so the train is the planned one: the enemy's with its first two cars swapped
    // (BuildTrain swaps them back), the others' as they are (the runner orders them car by car).
    // A train of the map that is built again when lost (its panel's REBUILT WHEN LOST) is one more
    // entry, of its factory's (the enemy's: the AI's), appended with the orders below: plan_when 3,
    // plan_order its order's number, the train the entry's first wave.
    std::vector<FactoryTrain> q = m.factories.queue;
    std::vector<int> armies = m.plan_armies;
    std::vector<int> plan_order(q.size(), 0);
    std::vector<std::string> plan_types, plan_tasks, price_vids, prices;
    for (size_t i = 0; i < q.size(); ++i) {
        const FactoryTrain& t = q[i];
        if (!t.factory && !(t.fx || t.fy)) {
            plan_types.push_back(type_of(declared_order(t.cars), "P" + std::to_string(i + 1)));
            plan_tasks.push_back(t.task == TASK_PATROL ? patrol(t.tx, t.ty, t.tx2, t.ty2) : t.task == TASK_GUARD ? post(t.tx, t.ty) : "ATA_FIGHT");
        } else {
            plan_types.push_back(type_of(t.cars, "P" + std::to_string(i + 1)));
            plan_tasks.push_back(t.task == TASK_DRIVE && (t.tx || t.ty)                        ? "-2"
                                 : t.task == TASK_PATROL && (t.tx || t.ty) && (t.tx2 || t.ty2) ? "-3"
                                                                                                : "-1");
        }
    }
    if (arrivals.on) {   // the runner queues the enemy's when they are due: the authors' queue starts empty, a place for each
        for (size_t i = 0; i < q.size(); ++i) {
            times.push_back("0");
            queue_types.push_back("-1");
            queue_tasks.push_back("0");
        }
    } else {   // the authors' queue: the enemy's entries once each, at their times
        for (size_t i = 0; i < q.size(); ++i)
            if (!q[i].factory && !(q[i].fx || q[i].fy)) {
                times.push_back(std::to_string(q[i].time));
                queue_types.push_back(plan_types[i]);
                queue_tasks.push_back(plan_tasks[i]);
            }
    }
    // the arrivals' trains, posts and patrols; the trains' orders
    std::vector<std::string> a_type, a_task;
    struct Ordered {
        TrainPatrol order;
        std::string task, type;
        int next = 0;                 // a plan's step: NEXT AFTER, WAIT's time (step_for)
        std::vector<Ordered> steps;   // a plan of two steps or more (494): each, the order the first
    };
    std::vector<Ordered> orders;
    if (arrivals.on) {
        define("ARRIVALS", std::to_string(arrivals.list.size()));
        if (arrivals_fight(arrivals)) define("FIGHTS", std::to_string(arrivals_fight_slots(arrivals)));   // the fights' slots
        for (const Arrival& a : arrivals.list) {
            a_type.push_back(type_of(a.cars, "A" + std::to_string(&a - arrivals.list.data() + 1)));
            if (a.task == TASK_TAKE && delivery_placed(m.delivery) && m.delivery.drop)   // for the dropped cargo (ArrivalCargo), any army
                a_task.push_back("-8");                                    // (none lying: the enemy attacks, the others stay)
            else if (arrival_fight_task(a))   // the runner's fights: a target, an attack, a guard, the enemy's drive
                a_task.push_back(std::to_string(arrival_fight_task(a)));
            else if (!ai_army(a.army))   // no point: no order
                a_task.push_back(a.task == TASK_DRIVE && (a.tx || a.ty)                       ? "-2"
                                 : a.task == TASK_PATROL && (a.tx || a.ty) && (a.tx2 || a.ty2) ? "-3"
                                                                                               : "-1");
            else if (a.task == TASK_GUARD) a_task.push_back(post(a.tx, a.ty));
            else if (a.task == TASK_PATROL) a_task.push_back(patrol(a.tx, a.ty, a.tx2, a.ty2));
            else a_task.push_back(a.task == TASK_FORTS ? "ATA_FIGHT_FORT" : "ATA_FIGHT");
        }
        // the trains' orders (OrdersTact of the runner)
        // the enemy's attack, post and patrol are its AI's tasks; the others' (and the enemy's drive, area,
        // target) the runner's: -2 drive, -3 patrol, -4 target, -5 area, -6 hunt (attack), -7 guard a point, -12 a
        // plan's WAIT; the enemy's patrol of a plan's later step the runner's too (from where the train stands)
        auto task_of = [&](const TrainPatrol& o, bool first, int step = 1) -> std::string {
            if (ai_army(o.army) && o.task == TASK_ATTACK) return "ATA_FIGHT";
            if (ai_army(o.army) && o.task == TASK_GUARD)
                return post(o.to_x, o.to_y, "the train of VID " + std::to_string(o.nvid) + " at " + std::to_string(o.x) + "," +
                                                std::to_string(o.y) + ", step " + std::to_string(step) + ",");
            if (first && ai_army(o.army) && o.task == TASK_PATROL && !o.chase && o.way.empty())   // RETURNS, a route: the runner's
                return patrol(o.from_x, o.from_y, o.to_x, o.to_y);
            if (o.task == TASK_DRIVE) return "-2";
            if (o.task == TASK_PATROL) return "-3";
            if (o.task == TASK_TARGET && o.target) return "-4";
            if (o.task == TASK_AREA) return "-5";
            if (o.task == TASK_ATTACK) return "-6";
            if (o.task == TASK_GUARD) return "-7";
            if (o.task == TASK_POINT) return o.stays ? "-11" : "-10";   // fires at a point: DRIVES INTO RANGE / STAYS
            if (o.task == TASK_WAIT) return "-12";
            return "";
        };
        for (const TrainPatrol& o : edit_train_patrols()) {
            const std::string task = task_of(o, true);
            if (task.empty()) continue;   // an order of another army (the train's army changed since)
            TrainPatrol kept = o;
            if (task == "-3" && ai_army(o.army) && !o.chase) kept.chase = 2;   // the enemy's with a route: RETURNS, the runner's
            orders.push_back({kept, task, ai_army(o.army) ? type_of(o.cars, "V" + std::to_string(o.nvid)) : "0"});
            if (!o.plan.steps.empty()) {   // a plan: its steps, the order the first (step_*[], StepCopy)
                Ordered& made = orders.back();
                made.steps.push_back({kept, task, made.type, o.plan.next});
                for (const PlanStep& st : o.plan.steps) {
                    TrainPatrol p = o;
                    p.task = st.task, p.to_x = st.x, p.to_y = st.y, p.to_z = st.z, p.target = st.target;
                    p.radius = st.radius, p.chase = st.chase, p.stays = st.stays, p.way = st.way, p.plan = {};
                    const std::string k = task_of(p, false, static_cast<int>(&st - o.plan.steps.data()) + 2);
                    if (k.empty()) continue;   // a target with no object
                    if (k == "-3" && ai_army(o.army) && !p.chase) p.chase = 2;
                    made.steps.push_back({p, k, made.type, st.next});
                }
                if (made.steps.size() < 2) made.steps.clear();
            }
            if (o.rebuild && (ai_army(o.army) || o.fx || o.fy)) {   // built again when lost (any order: PlanReorder gives it again)
                FactoryTrain t;
                t.when = WHEN_LOST_TRAIN;
                t.time = 0;
                t.times = o.rebuild < 0 ? 0 : o.rebuild + 1;
                t.every = o.rebuild_wait;
                t.renew = true;
                t.cars = o.cars;
                t.fx = ai_army(o.army) ? 0 : o.fx;
                t.fy = ai_army(o.army) ? 0 : o.fy;
                if (ai_army(o.army)) {   // through the AI's queue: its own task, else attacking until the order takes it
                    plan_types.push_back(type_of(declared_order(o.cars), "V" + std::to_string(o.nvid)));
                    plan_tasks.push_back(task[0] == '-' ? "ATA_FIGHT" : task);
                    if (arrivals.on) {
                        times.push_back("0");
                        queue_types.push_back("-1");
                        queue_tasks.push_back("0");
                    }
                } else {   // car by car in its army's factory, then its order again (PlanReorder)
                    t.task = TASK_NONE;
                    plan_types.push_back(type_of(t.cars, "V" + std::to_string(o.nvid)));
                    plan_tasks.push_back("-1");
                }
                q.push_back(t);
                armies.push_back(o.army);
                plan_order.push_back(static_cast<int>(orders.size()));
            }
        }
        define("ORDERS", std::to_string(orders.size()));
        // the factories: units that come later, unit limits (FactoryTact of the runner)
        const FactoryState& f = m.factories;
        define("UNLOCKS", std::to_string(f.unlocks.size()));
        define("UNIT_LIMITS", std::to_string(f.limits.size()));
        define("PLANS", std::to_string(q.size()));
        for (const FactoryTrain& t : q)   // the prices of the cars the runner orders (PlanPrice)
            if (t.fx || t.fy)
                for (int c : t.cars)
                    if (std::find(price_vids.begin(), price_vids.end(), vid_ref(c)) == price_vids.end()) {
                        price_vids.push_back(vid_ref(c));
                        prices.push_back(std::to_string(unit_price(c)));
                    }
        define("PRICES", std::to_string(prices.size()));
        define("CLEVER_ATTACK", std::to_string(ai.clever));
        if (ai.neutral_trains == 2) define("NEUTRAL_TRAINS_NEVER", "1");   // NEVER: read by factions.cpp as the level loads
        else if (ai.neutral_trains) define("NEUTRAL_TRAINS", "1");   // FIRES: SetEnemyCanAttackNeutralTrains(1), by the runner
    }
    define("FACTIONS", "1");   // the neutrals' and the pirates' rules, read as the level loads (factions.cpp)
    if (m.factories.ai.peaceful != 4)   // the armies that answer only whoever attacks them, if not the neutrals alone (factions.cpp)
        define("FACTIONS_PEACEFUL", std::to_string(m.factories.ai.peaceful));
    if (m.factories.ai.red_lights)   // the armies whose trains pass the red lights, read as the level loads (red_lights.cpp)
        define("PASS_RED_LIGHTS", std::to_string(m.factories.ai.red_lights));
    for (const auto& e : m.extra) define(e.first, e.second);
    // the view walls (view_walls.cpp reads them as the level loads; an older version leaves them unused)
    // (numbered past the script's own walls: two defines of one number keep one wall in play)
    std::vector<const WallPoints*> written;
    for (const WallPoints& w : g_walls)
        if (w.size() >= 2) written.push_back(&w);
    const std::vector<long> numbers = view_walls::editor_wall_numbers(written.size(), g_script_wall_numbers);
    for (size_t i = 0; i < written.size(); ++i) define("VIEW_WALL" + std::to_string(numbers[i]), view_wall_value(*written[i]));
    out.push_back("#include \"maps\\script\\TrainsTactDeclares.lgc\"");
    types.push_back("-1");
    for (auto* v : {&tasks, &xs, &ys, &renew, &random, &times, &queue_tasks}) v->push_back("0");
    queue_types.push_back("-1");
    array("start_trains", types);
    array("start_trains_task", tasks);
    array("start_trains_x", xs);
    array("start_trains_y", ys);
    array("start_trains_renew", renew);
    array("start_trains_random_task", random);
    array("level_queue_times", times);
    array("level_queue_trains", queue_types);
    array("level_queue_task", queue_tasks);
    if (arrivals.on) {
        auto column = [&](const char* name, const std::function<std::string(size_t)>& of) {
            std::vector<std::string> items;
            for (size_t i = 0; i < arrivals.list.size(); ++i) items.push_back(of(i));
            items.push_back("0");
            array(name, items);
        };
        const std::vector<Arrival>& l = arrivals.list;
        auto number = [&](int Arrival::*field) { return [&, field](size_t i) { return std::to_string(l[i].*field); }; };
        column("arrival_army", number(&Arrival::army));
        column("arrival_type", [&](size_t i) { return a_type[i]; });
        column("arrival_x", number(&Arrival::x));
        column("arrival_y", number(&Arrival::y));
        column("arrival_z", number(&Arrival::z));
        column("arrival_first", number(&Arrival::first));
        column("arrival_every", number(&Arrival::every));
        // an arrival whose entry has no track is left out: its times written as -1 - times (the runner's "arrival_times[i]
        // && arrival_done[i]>=arrival_times[i]" never lets it come; read back as it was). Every other one as before.
        column("arrival_times", [&](size_t i) { return std::to_string(edit_arrival_no_track(l[i]) ? -1 - l[i].times : l[i].times); });
        column("arrival_if", number(&Arrival::cond));
        column("arrival_if_n", number(&Arrival::cond_n));
        column("arrival_or", [&](size_t i) { return std::string(l[i].earlier ? "1" : "0"); });
        column("arrival_task", [&](size_t i) { return a_task[i]; });
        // the point the task drives to (the enemy's posts and patrols are the AI's, above); a fight's: its point, its
        // target's place, and for an attack from the entry the point it goes to while no hostile train is there - the rail
        // point nearest the middle of the map the track from the entry leads to (edit_arrival_home), never the entry
        struct To {
            int x = 0, y = 0, z = 0;
        };
        std::vector<To> to(l.size());
        for (size_t i = 0; i < l.size(); ++i) {
            const int fight = arrival_fight_task(l[i]);
            if (fight == -6) {
                if (!edit_arrival_home(l[i], to[i].x, to[i].y, to[i].z))
                    patch::log("mission: arrival %d attacks from its entry %d,%d, but no track leads from it into the map - it has no point "
                               "to go to", static_cast<int>(i) + 1, l[i].x, l[i].y);
            } else if (fight || (!ai_army(l[i].army) && (l[i].task == TASK_DRIVE || l[i].task == TASK_PATROL))) {
                to[i] = {l[i].tx, l[i].ty, l[i].tz};
            }
        }
        column("arrival_to_x", [&](size_t i) { return std::to_string(to[i].x); });
        column("arrival_to_y", [&](size_t i) { return std::to_string(to[i].y); });
        column("arrival_to_z", [&](size_t i) { return std::to_string(to[i].z); });
        auto patrol_end = [&](size_t i) { return !ai_army(l[i].army) && l[i].task == TASK_PATROL; };
        column("arrival_to2_x", [&](size_t i) { return std::to_string(patrol_end(i) ? l[i].tx2 : 0); });
        column("arrival_to2_y", [&](size_t i) { return std::to_string(patrol_end(i) ? l[i].ty2 : 0); });
        column("arrival_raid", [&](size_t i) { return std::to_string(ai_army(l[i].army) ? l[i].raid : 0); });
        column("arrival_msg", [&](size_t i) { return std::string(l[i].message && l[i].army < 2 ? "1" : "0"); });
        column("arrival_done", [](size_t) { return std::string("0"); });
        column("arrival_last", [](size_t) { return std::string("0"); });
        column("arrival_unit", [](size_t) { return std::string("0"); });
        column("arrival_part", [](size_t) { return std::string("0"); });
        column("arrival_car", [](size_t) { return std::string("0"); });
        column("arrival_head", [](size_t) { return std::string("0"); });
        column("arrival_at_x", [](size_t) { return std::string("0"); });
        column("arrival_at_y", [](size_t) { return std::string("0"); });
        column("arrival_since", [](size_t) { return std::string("0"); });
        // the way into the map from each entry past the edge and the point out of it, so the runner brings the
        // panel's first car in first (ArrivalNext)
        const std::vector<std::pair<POINT, POINT>> ways = edit_arrival_ways(l);
        column("arrival_in_x", [&](size_t i) { return std::to_string(i < ways.size() ? ways[i].first.x : 0); });
        column("arrival_in_y", [&](size_t i) { return std::to_string(i < ways.size() ? ways[i].first.y : 0); });
        column("arrival_out_x", [&](size_t i) { return std::to_string(i < ways.size() ? ways[i].second.x : 0); });
        column("arrival_out_y", [&](size_t i) { return std::to_string(i < ways.size() ? ways[i].second.y : 0); });
        column("arrival_rev", [](size_t) { return std::string("0"); });
        if (arrivals_fight(arrivals)) {   // the fights (ArrivalFight): a guard's radius, a target's VID, the slots of the trains
            column("arrival_radius", [&](size_t i) { return std::to_string(arrival_fight_task(l[i]) == -7 ? l[i].radius : 0); });
            column("arrival_tvid", [&](size_t i) { return arrival_fight_task(l[i]) == -4 ? vid_ref(l[i].target) : std::string("0"); });
            const std::vector<std::string> slots(arrivals_fight_slots(arrivals) + 1, "0");
            for (const char* name : {"fight_unit", "fight_arrival", "fight_army", "fight_state", "fight_target"}) array(name, slots);
        }
        // the push lines of main() once more, as data: the runner's CaptureTact finds each neutral
        // factory's and repair point's own line and captures where the missions do (MAP_RULES.md 7);
        // push_of_x/y[]: the building each line is the own line of (its map point, 0 for none - the
        // editor's answer, editor-mission.md "A building's line"), which the runner's OwnLine reads
        define("PUSH_LINES", std::to_string(g_lines.size()));
        auto lines = [&](const char* name, int PushLine::*field) {
            std::vector<std::string> items;
            for (const PushLine& l : g_lines) items.push_back(std::to_string(l.*field));
            items.push_back("0");
            array(name, items);
        };
        lines("push_bx", &PushLine::bx);
        lines("push_by", &PushLine::by);
        lines("push_ex", &PushLine::ex);
        lines("push_ey", &PushLine::ey);
        const std::vector<POINT> owners = edit_line_buildings();
        for (const bool y : {false, true}) {
            std::vector<std::string> items;
            for (size_t i = 0; i < g_lines.size(); ++i)
                items.push_back(std::to_string(i < owners.size() ? (y ? owners[i].y : owners[i].x) : 0));
            items.push_back("0");
            array(y ? "push_of_y" : "push_of_x", items);
        }
        auto texts = [&](const char* name, const std::function<std::string(const Ordered&)>& of) {
            std::vector<std::string> items;
            for (const Ordered& o : orders) items.push_back(of(o));
            items.push_back("0");
            array(name, items);
        };
        texts("order_vid", [](const Ordered& o) { return vid_ref(o.order.nvid); });
        texts("order_x", [](const Ordered& o) { return std::to_string(o.order.x); });
        texts("order_y", [](const Ordered& o) { return std::to_string(o.order.y); });
        texts("order_task", [](const Ordered& o) { return o.task; });
        texts("order_type", [](const Ordered& o) { return o.type; });
        texts("order_to_x", [](const Ordered& o) { return std::to_string(o.order.to_x); });
        texts("order_to_y", [](const Ordered& o) { return std::to_string(o.order.to_y); });
        texts("order_to_z", [](const Ordered& o) { return std::to_string(o.order.to_z); });
        // the end of the pushing line the train stands on (edit_train_patrols), where its order starts
        texts("order_from_x", [](const Ordered& o) { return std::to_string(o.order.from_line ? o.order.from_x : 0); });
        texts("order_from_y", [](const Ordered& o) { return std::to_string(o.order.from_line ? o.order.from_y : 0); });
        texts("order_from_z", [](const Ordered& o) { return std::to_string(o.order.from_line ? o.order.from_z : 0); });
        texts("order_tvid", [](const Ordered& o) { return o.order.task == TASK_TARGET ? vid_ref(o.order.target) : std::string("0"); });
        // the area's radius and chase: TASK_AREA's own; the others' hunt the whole map and chase, guard 150 px; a patrol's
        // (OrderPatrol): 0 keeps to its route as every patrol before 2026-12-10, 1 chases, 2 returns, 3 keeps to its
        // route though it is the enemy's (whose patrol with 0 is its AI's)
        // fires at a point (-10, -11): the seconds between salvos in order_radius, the times in order_chase (0 without end)
        auto fires = [](const Ordered& o) { return o.task == "-10" || o.task == "-11"; };
        auto radius_of = [fires](const Ordered& o) {
            return std::to_string(o.task == "-5" || (o.task == "-3" && o.order.chase) || fires(o) ? o.order.radius
                                  : o.task == "-6"                                             ? 30000
                                  : o.task == "-7"                                             ? 150
                                                                                               : 0);
        };
        auto chase_of = [fires](const Ordered& o) {
            return o.task == "-3" || fires(o) ? std::to_string(o.order.chase)
                                              : std::string(o.task == "-6" || (o.task == "-5" && o.order.chase) ? "1" : "0");
        };
        auto tvid_of = [](const Ordered& o) { return o.order.task == TASK_TARGET ? vid_ref(o.order.target) : std::string("0"); };
        texts("order_radius", radius_of);
        texts("order_chase", chase_of);
        // the train's own place, which it goes back to (the runner's: where it stands when it gets the order)
        texts("order_home_x", [](const Ordered&) { return std::string("0"); });
        texts("order_home_y", [](const Ordered&) { return std::string("0"); });
        texts("order_wait", [](const Ordered& o) { return std::to_string(o.order.wait); });
        texts("order_target", [](const Ordered&) { return std::string("0"); });
        texts("order_unit", [](const Ordered&) { return std::string("0"); });
        texts("order_state", [](const Ordered&) { return std::string("0"); });
        // the train's army when the runner finds it: a train another army takes later loses its order
        texts("order_army", [](const Ordered&) { return std::string("0"); });
        if (routes_on()) {   // the routes (WAY lines of the runner), only on a map with one: way_x/y/z[] every
            // order's points together, an order's from order_way - 1 (0: none), order_ways of them; the runner's state
            // order_leg[] (the leg it drives, as WayGoal reads it: 1 back to where its route began, 2 .. ways + 1 the
            // points, ways + 2 the order's point; 0 not on its route - a drive's ended there), order_dir[] (a patrol's way: 1 out, -1 back), order_still[] (since when it gets no nearer), order_best[] (the closest it has been)
            std::vector<WayPoint> all;
            std::vector<std::string> first, count;
            for (const Ordered& o : orders) {
                const bool on = o.task == "-2" || o.task == "-3";
                first.push_back(std::to_string(on && !o.order.way.empty() ? all.size() + 1 : 0));
                count.push_back(std::to_string(on ? o.order.way.size() : 0));
                if (on) all.insert(all.end(), o.order.way.begin(), o.order.way.end());
            }
            first.push_back("0");
            count.push_back("0");
            // the plans' later steps' routes after them (494): step_way / step_ways (the first step's are the order's)
            std::vector<std::string> s_way, s_ways;
            for (size_t i = 0; i < orders.size(); ++i)
                for (size_t k = 0; k < orders[i].steps.size(); ++k) {
                    const Ordered& st = orders[i].steps[k];
                    const bool on = st.task == "-2" || st.task == "-3";
                    if (k == 0) {
                        s_way.push_back(first[i]);
                        s_ways.push_back(count[i]);
                        continue;
                    }
                    s_way.push_back(std::to_string(on && !st.order.way.empty() ? all.size() + 1 : 0));
                    s_ways.push_back(std::to_string(on ? st.order.way.size() : 0));
                    if (on) all.insert(all.end(), st.order.way.begin(), st.order.way.end());
                }
            define("WAYS", std::to_string(all.size()));
            for (int k = 0; k < 3; ++k) {
                std::vector<std::string> items;
                for (const WayPoint& w : all) items.push_back(std::to_string(k == 0 ? w.x : k == 1 ? w.y : w.z));
                items.push_back("0");
                array(k == 0 ? "way_x" : k == 1 ? "way_y" : "way_z", items);
            }
            array("order_way", first);
            array("order_ways", count);
            texts("order_leg", [](const Ordered&) { return std::string("0"); });
            texts("order_dir", [](const Ordered&) { return std::string("0"); });
            texts("order_still", [](const Ordered&) { return std::string("0"); });
            texts("order_best", [](const Ordered&) { return std::string("0"); });
            if (plans_on()) {   // the plans (494, PLAN lines): every step of an order of two steps or more, the order the
                // first, its steps together from order_step - 1 (0: none), order_steps of them; order_end AT THE END (0
                // KEEP THE LAST, 1 STOP, 2 REPEAT); the runner's order_cur[] (the step), order_since[] (when it began, -1 not yet)
                std::vector<std::string> o_step, o_steps;
                std::vector<const Ordered*> steps;
                for (const Ordered& o : orders) {
                    o_step.push_back(std::to_string(o.steps.empty() ? 0 : steps.size() + 1));
                    o_steps.push_back(std::to_string(o.steps.size()));
                    for (const Ordered& st : o.steps) steps.push_back(&st);
                }
                o_step.push_back("0");
                o_steps.push_back("0");
                define("STEPS", std::to_string(steps.size()));
                auto step_column = [&](const char* name, const std::function<std::string(size_t)>& of) {
                    std::vector<std::string> items;
                    for (size_t k = 0; k < steps.size(); ++k) items.push_back(of(k));
                    items.push_back("0");
                    array(name, items);
                };
                step_column("step_task", [&](size_t k) { return steps[k]->task; });
                step_column("step_to_x", [&](size_t k) { return std::to_string(steps[k]->order.to_x); });
                step_column("step_to_y", [&](size_t k) { return std::to_string(steps[k]->order.to_y); });
                step_column("step_to_z", [&](size_t k) { return std::to_string(steps[k]->order.to_z); });
                step_column("step_tvid", [&](size_t k) { return tvid_of(*steps[k]); });
                step_column("step_radius", [&](size_t k) { return radius_of(*steps[k]); });
                step_column("step_chase", [&](size_t k) { return chase_of(*steps[k]); });
                step_column("step_type", [&](size_t k) { return steps[k]->type; });
                step_column("step_for", [&](size_t k) { return std::to_string(steps[k]->next); });
                step_column("step_if", [&](size_t) { return std::string("0"); });     // WAIT UNTIL's hook: not offered
                step_column("step_if_n", [&](size_t) { return std::string("0"); });
                step_column("step_way", [&](size_t k) { return s_way[k]; });
                step_column("step_ways", [&](size_t k) { return s_ways[k]; });
                array("order_step", o_step);
                array("order_steps", o_steps);
                texts("order_end", [](const Ordered& o) { return std::to_string(o.steps.empty() ? 0 : o.order.plan.end); });
                texts("order_cur", [](const Ordered&) { return std::string("0"); });
                texts("order_since", [](const Ordered&) { return std::string("-1"); });
            }
        }
        const FactoryState& f = m.factories;
        auto columns = [&](const char* name, size_t n, const std::function<int(size_t)>& of) {
            std::vector<std::string> items;
            for (size_t i = 0; i < n; ++i) items.push_back(std::to_string(of(i)));
            items.push_back("0");
            array(name, items);
        };
        columns("unlock_x", f.unlocks.size(), [&](size_t i) { return f.unlocks[i].x; });
        columns("unlock_y", f.unlocks.size(), [&](size_t i) { return f.unlocks[i].y; });
        auto vid_columns = [&](const char* name, size_t n, const std::function<int(size_t)>& of) {
            std::vector<std::string> items;
            for (size_t i = 0; i < n; ++i) items.push_back(vid_ref(of(i)));
            items.push_back("0");
            array(name, items);
        };
        vid_columns("unlock_vid", f.unlocks.size(), [&](size_t i) { return f.unlocks[i].nvid; });
        columns("unlock_time", f.unlocks.size(), [&](size_t i) { return f.unlocks[i].time; });
        columns("limit_army", f.limits.size(), [&](size_t i) { return f.limits[i].army; });
        vid_columns("limit_vid", f.limits.size(), [&](size_t i) { return f.limits[i].nvid; });
        columns("limit_max", f.limits.size(), [&](size_t i) { return f.limits[i].max; });
        // the factories' plans (PlanTact of the runner); the prices of their cars
        auto plan = [&](const char* name, const std::function<std::string(size_t)>& of) {
            std::vector<std::string> items;
            for (size_t i = 0; i < q.size(); ++i) items.push_back(of(i));
            items.push_back("0");
            array(name, items);
        };
        auto zero = [](size_t) { return std::string("0"); };
        plan("plan_type", [&](size_t i) { return plan_types[i]; });
        plan("plan_task", [&](size_t i) { return plan_tasks[i]; });
        plan("plan_when", [&](size_t i) { return std::to_string(q[i].when); });
        plan("plan_first", [&](size_t i) { return std::to_string(q[i].time); });
        plan("plan_every", [&](size_t i) { return std::to_string(q[i].every); });
        plan("plan_times", [&](size_t i) { return std::to_string(q[i].times); });
        plan("plan_if", [&](size_t i) { return std::to_string(q[i].when == WHEN_IF ? q[i].cond : 0); });
        plan("plan_if_n", [&](size_t i) { return std::to_string(q[i].when == WHEN_IF ? q[i].cond_n : 0); });
        plan("plan_prev", [&](size_t i) {   // the entry before it of the same factory
            for (size_t k = i; k-- > 0;)
                if (q[k].factory == q[i].factory && q[k].fx == q[i].fx && q[k].fy == q[i].fy) return std::to_string(k);
            return std::string("-1");
        });
        plan("plan_fx", [&](size_t i) { return std::to_string(q[i].fx); });
        plan("plan_fy", [&](size_t i) { return std::to_string(q[i].fy); });
        plan("plan_army", [&](size_t i) { return std::to_string(i < armies.size() ? armies[i] : 1); });
        plan("plan_renew", [&](size_t i) { return std::string(q[i].renew ? "1" : "0"); });
        plan("plan_order", [&](size_t i) { return std::to_string(i < plan_order.size() ? plan_order[i] : 0); });
        auto built = [&](size_t i) { return q[i].fx || q[i].fy; };   // by the runner's orders: its point
        plan("plan_to_x", [&](size_t i) { return std::to_string(built(i) ? q[i].tx : 0); });
        plan("plan_to_y", [&](size_t i) { return std::to_string(built(i) ? q[i].ty : 0); });
        plan("plan_to_z", [&](size_t i) { return std::to_string(built(i) ? q[i].tz : 0); });
        plan("plan_to2_x", [&](size_t i) { return std::to_string(built(i) && q[i].task == TASK_PATROL ? q[i].tx2 : 0); });
        plan("plan_to2_y", [&](size_t i) { return std::to_string(built(i) && q[i].task == TASK_PATROL ? q[i].ty2 : 0); });
        for (const char* name : {"plan_state", "plan_done", "plan_last", "plan_since", "plan_slot", "plan_fifo", "plan_next", "plan_base",
                                 "plan_unit", "plan_loco", "plan_lost", "plan_fires", "plan_wait"})
            plan(name, zero);
        price_vids.push_back("0");
        prices.push_back("0");
        array("price_vid", price_vids);
        array("price_of", prices);
    }
    return out;
}

// The mines' chances (a mine's panel, CHANCE: - editor_edit.cpp, "a mine's chance") in main()'s iff(1), the block
// "// <editor main>", written when the map has a mine whose chance is not ALWAYS: on the script's first frame, before
// the briefing closes and before the game's TrainsTact(), each mine of the map rolls once and is taken away when it loses -
// the authors' way for their markers is the other way round (TrainsTact makes a mine where the roll passes), but a
// marker of the missions is not told from one of ours by anything the map keeps (their directions and armies are
// any), so the editor's mine is a mine, its chance its direction: 0 always (not rolled), 128 one time in three as
// TrainsTact's !Random(2), 1-100 the percent's rest (it stays when Random(99) - 0 to 99 - is that much or more).
// Destroy takes a mine away quietly - the repair car's way (F086_0): no explosion, only F086_DESTROY, which opens its
// rail point (SetSemaphore 0). A mine closes no point any more (it does not go off under its own army's trains,
// changes.md 463), so nothing is closed again after the rolls.
// Each roll and the count of each army's mines after them go to the log (error.log: "MINE ...", "MINES ...").
std::vector<std::string> mine_block(const std::string& indent) {
    static const char* const LINES[] = {
        "// the mines' chances (a mine's panel: CHANCE) - each mine rolls once and goes when it loses (its direction:",
        "// 128 one time in three, 1-100 a chance of 100 less it in a hundred)",
        "{",
        "  int ed_mine,ed_mine_d,ed_mine_gone,ed_mine_rolled,ed_mine_left;",
        "  ed_mine_rolled=0;",
        "  ed_mine_left=0;",
        "  for( ed_mine=FirstUnit(U_UNIT); ed_mine; ed_mine=NextUnit() )",
        "    if( ED_IS_MINE )",
        "    {",
        "      ed_mine_d=GetDirection(ed_mine);",
        "      if( ed_mine_d==128 || (ed_mine_d>0 && ed_mine_d<=100) )",
        "      {",
        "        ed_mine_rolled++;",
        "        ed_mine_gone=0;",
        "        if( ed_mine_d==128 )",
        "        {",
        "          if( Random(2) )",
        "            ed_mine_gone=1;",
        "        }",
        "        else if( Random(99)<ed_mine_d )",
        "          ed_mine_gone=1;",
        "        if( ed_mine_gone )",
        "        {",
        "          Log(\"MINE at \"+itoa(GetX(ed_mine))+\",\"+itoa(GetY(ed_mine))+\" army \"+itoa(Action(ed_mine,ACT_GET_ARMY))+\" chance \"+itoa(ed_mine_d)+\" goes\");",
        "          Destroy(ed_mine);",
        "        }",
        "        else",
        "        {",
        "          Log(\"MINE at \"+itoa(GetX(ed_mine))+\",\"+itoa(GetY(ed_mine))+\" army \"+itoa(Action(ed_mine,ACT_GET_ARMY))+\" chance \"+itoa(ed_mine_d)+\" stays\");",
        "          ed_mine_left++;",
        "        }",
        "      }",
        "    }",
        "  Log(\"MINES \"+itoa(ed_mine_left)+\" of \"+itoa(ed_mine_rolled)+\" rolled stay; the armies' mines: \"+itoa(GetVid(86,VID_COUNT0))+\" \"+itoa(GetVid(86,VID_COUNT1))+\" \"+itoa(GetVid(86,VID_COUNT2))+\" \"+itoa(GetVid(86,VID_COUNT3)));",
        "}",
    };
    // a mod's mine (a type that takes 86's script events, editor_edit.cpp is_mine) by the number GetModVid gives it in
    // this game - "mod:name" written as a text, so the map uses its mod
    const std::vector<std::string> mods = map_mod_mines();
    std::string is_mine = "GetUnitVid(ed_mine)==86";
    for (size_t i = 0; i < mods.size(); ++i) is_mine += " || GetUnitVid(ed_mine)==ed_mine_mod" + std::to_string(i);
    std::vector<std::string> out;
    for (const char* l : LINES) {
        std::string line = l;
        if (const size_t at = line.find("ED_IS_MINE"); at != std::string::npos) line.replace(at, 10, is_mine);
        out.push_back(indent + line);
        if (line == "  ed_mine_left=0;")
            for (size_t i = 0; i < mods.size(); ++i)
                out.push_back(indent + "  ed_mine_mod" + std::to_string(i) + "=GetModVid(\"" + mods[i] + "\");");
        if (line.rfind("  int ed_mine,", 0) == 0 && !mods.empty()) {
            std::string decl = "  int ";
            for (size_t i = 0; i < mods.size(); ++i) decl += (i ? ",ed_mine_mod" : "ed_mine_mod") + std::to_string(i);
            out.push_back(indent + decl + ";");
        }
    }
    return out;
}

// ON LEVELS (569, trigger_mark.h): on the script's first frame, after InitDefault, the objects of a higher level than
// the game's go - TriggerFire(-level) (the triggers' block declares it), the level GetDifficulty()'s: the player's, TEST
// AT's in a run inside the editor, NORMAL in a match on both machines (basefunctions.lgc). Written only on a map with
// such an object: every other map's block stays as it was.
const char LEVELS_LINE[] =
    "Log(\"LEVEL \"+itoa(GetDifficulty())+\": \"+itoa(TriggerFire(-GetDifficulty()))+\" objects of a higher level gone (ON LEVELS)\");";

std::vector<std::string> push_block(const std::string& indent, bool levels) {
    std::vector<std::string> out;
    if (levels) {
        out.push_back(indent + "// the objects there only from a level up (their panels' ON LEVELS) go on a lower one - NORMAL in a match");
        out.push_back(indent + LEVELS_LINE);
    }
    // the player's side after InitDefault (its SetArmyGamma gives the game's colours): armyside.lgc, which defines
    // SIDE_COLOURS - a game without it (0.2.13 and older) skips the call and runs the map in the game's colours
    if (g_mission.side) {
        static const char* const NAMES[] = {"", "red", "yellow", "black"};
        out.push_back(indent + "#ifdef SIDE_COLOURS");
        out.push_back(indent + "SetPlayerSide(PLAYER_SIDE);   // the player's side: " + NAMES[g_mission.side & 3] +
                      ", its colours and the player's green swapped");
        out.push_back(indent + "#endif");
    }
    // where the view starts (START VIEW): its middle there on the first frame, before the map's own code after the
    // block - a SetPosition of the map's own (POLIGON's, a mission's) comes later and wins, as it always did; the
    // engine keeps the view inside the map. The camera is this machine's alone (only shown): no part of a match's state.
    if (g_mission.view)
        out.push_back(indent + "SetPosition(START_VIEW_X, START_VIEW_Y);   // where the view starts (Mission settings: START VIEW)");
    for (const PushLine& l : g_lines) {
        char line[96];
        std::snprintf(line, sizeof line, "SetPushLine(%d, %d, %d, %d, %d);", l.bx, l.by, l.ex, l.ey, l.flag);
        out.push_back(indent + line + (l.no_building ? std::string("   ") + NO_BUILDING_MARK : std::string()));
    }
    for (const TrainPatrol& p : edit_train_patrols()) {   // the trains' patrols, as the held level has them
        if (g_arrivals.on || p.task != TASK_PATROL) continue;   // the runner's arrays have them
        char line[160];
        std::snprintf(line, sizeof line, "PatrolEngine(FindNearestSprite(GETSPRITE_VID+%d, %d, %d, 20), %d, %d);", p.nvid, p.x,
                      p.y, p.to_x, p.to_y);
        out.push_back(indent + line);
    }
    const std::vector<std::string> colours = kind_colour_block(indent);   // the colours of kinds (editor_vid_colour.cpp)
    out.insert(out.end(), colours.begin(), colours.end());
    if (map_mine_chances() > 0) {
        const std::vector<std::string> mines = mine_block(indent);
        out.insert(out.end(), mines.begin(), mines.end());
    }
    return out;
}

// The rising water in main(), after TrainsTact() (the block "// <editor tact>", with ArrivalsTact() in a map that
// runs arrivals): mission 15's flood loop (l15.lgc's main) with the settings' defines and the state in the
// settings block's variables. Every 128 ms (Time1In100): the sheet put at FLOOD_FROM when the level starts; FLOOD_START
// s on it rises - flood_now_z from FLOOD_FROM to FLOOD_TO over FLOOD_TIME s, the kind's tiles and its region moved
// with ChangeZUnit as l15 does -, 10 s before that the warning (FLOOD_FILE, as PrintObjectives prints the
// objectives) and, with FLOOD_RAIN, the rain and its sound until the top (l15's StartRain, PlaySFX(18),
// StopRain); at the top it stays (flood_base_z = FLOOD_TO: trainstact.lgc's AI sees no flood under way any more)
// or, with FLOOD_REPEAT, falls back over FLOOD_TIME s and the wait begins again. Only the scripts' own functions:
// a game without the editor's settings code runs it the same (the map's script carries all of it).
std::vector<std::string> flood_tact(const std::string& indent) {
    static const char* const LINES[] = {
        "// the rising water (Mission settings), as mission 15's flood - written by the map editor",
        "if( Time1In100() )",
        "{",
        "  iff(1)",
        "  {",
        "    flood_clock=GetTime();",
        "    ChangeZUnit(FLOOD_NVID,FLOOD_FROM);",
        "    ChangeZUnit(FLOOD_REGION_NVID,FLOOD_FROM+FLOOD_REGION_Z);",
        "  }",
        "  if( flood_step==0 )",
        "  {",
        "    if( !flood_told && GetTime()-flood_clock>(FLOOD_START-10)*1000 )",
        "    {",
        "      flood_told=1;",
        "#ifdef FLOOD_FILE",
        "      flood_file=FOpen(FLOOD_FILE);",
        "      while( !FEof(flood_file) )",
        "        MessageText(FRead(flood_file),-999999,-999999);",
        "      FClose(flood_file);",
        "#endif",
        "      if( FLOOD_RAIN )",
        "        StartRain();",
        "    }",
        "    if( FLOOD_RAIN && flood_told )",
        "      PlaySFX(18);",
        "    if( GetTime()-flood_clock>FLOOD_START*1000 )",
        "    {",
        "      flood_step=1;",
        "      flood_clock=GetTime();",
        "    }",
        "  }",
        "  else if( flood_step==1 )",
        "  {",
        "    if( GetTime()-flood_clock>=FLOOD_TIME*1000 )",
        "    {",
        "      flood_step=2;",
        "      flood_now_z=FLOOD_TO;",
        "    }",
        "    else",
        "      flood_now_z=FLOOD_FROM+(FLOOD_TO-FLOOD_FROM)*(GetTime()-flood_clock)/(FLOOD_TIME*1000);",
        "    ChangeZUnit(FLOOD_NVID,flood_now_z);",
        "    ChangeZUnit(FLOOD_REGION_NVID,flood_now_z+FLOOD_REGION_Z);",
        "    if( FLOOD_RAIN )",
        "      PlaySFX(18);",
        "  }",
        "  else if( flood_step==2 )",
        "  {",
        "    if( FLOOD_RAIN )",
        "      StopRain();",
        "    flood_clock=GetTime();",
        "    if( FLOOD_REPEAT )",
        "      flood_step=3;",
        "    else",
        "    {",
        "      flood_step=4;",
        "      flood_base_z=FLOOD_TO;",
        "    }",
        "  }",
        "  else if( flood_step==3 )",
        "  {",
        "    if( GetTime()-flood_clock>=FLOOD_TIME*1000 )",
        "    {",
        "      flood_step=0;",
        "      flood_told=0;",
        "      flood_clock=GetTime();",
        "      flood_now_z=FLOOD_FROM;",
        "    }",
        "    else",
        "      flood_now_z=FLOOD_TO-(FLOOD_TO-FLOOD_FROM)*(GetTime()-flood_clock)/(FLOOD_TIME*1000);",
        "    ChangeZUnit(FLOOD_NVID,flood_now_z);",
        "    ChangeZUnit(FLOOD_REGION_NVID,flood_now_z+FLOOD_REGION_Z);",
        "  }",
        "  // the track under the water closed to the enemy's trains (the engine's semaphore 4 + army: no route over it,",
        "  // a train stops before it), open again when the water falls; the ones still closed set again after a change,",
        "  // as a link opened may share a point with one still closed",
        "  if( flood_now_z!=flood_gated )",
        "  {",
        "    flood_gated=flood_now_z;",
        "    flood_change=0;",
        "    for( flood_i=0; flood_i<FLOOD_GATES; flood_i++ )",
        "    {",
        "      if( flood_now_z>=flood_gate_z[flood_i] )",
        "      {",
        "        if( !flood_gate_shut[flood_i] )",
        "        {",
        "          flood_gate_shut[flood_i]=1;",
        "          flood_shut++;",
        "          flood_change=1;",
        "        }",
        "      }",
        "      else if( flood_gate_shut[flood_i] )",
        "      {",
        "        flood_gate_shut[flood_i]=0;",
        "        flood_shut--;",
        "        SetSemaphore(flood_gate_x[flood_i],flood_gate_y[flood_i],0,0);",
        "        flood_change=1;",
        "      }",
        "    }",
        "    if( flood_change )",
        "      for( flood_i=0; flood_i<FLOOD_GATES; flood_i++ )",
        "        if( flood_gate_shut[flood_i] )",
        "          SetSemaphore(flood_gate_x[flood_i],flood_gate_y[flood_i],FLOOD_ARMY+4,0);",
        "  }",
        "}",
    };
    std::vector<std::string> out;
    for (const char* line : LINES) out.push_back(line[0] == '#' ? std::string(line) : indent + line);
    return out;
}

// A car to bring (Delivery, editor_mission.h) in main(), after TrainsTact() (the block "// <editor tact>"): twice a
// second, the player's cars of DELIVERY_NVID are counted (GetVid's VID_COUNT0, as the template's reinforcement
// counts its locomotives) and the engine's box round the place walked as CaptureTrain walks it - map coordinates,
// reaching 400 px further down, since a car stands that much lower on the screen than on the map by its height -
// for such a car of army 0, not dying (its animation below ANI_DEATH), whose GetX, GetY - GetZ lies within
// DELIVERY_R of DELIVERY_X, DELIVERY_Y: then the game's own Win() (menuend.lgc: its fanfare and flash, the win
// text). With DELIVERY_LOSE the game's Loose() once the player had such a car and has none left. Only the
// scripts' own functions, as flood_tact. A mod's car is named by its mod (vid_ref): on a computer without that mod
// DELIVERY_NVID opens as -1 and the rule rests.
std::vector<std::string> delivery_point_tact(const std::string& indent) {
    static const char* const LINES[] = {
        "// a car to bring (Mission settings' TRANSPORT) - written by the map editor",
        "if( DELIVERY_NVID>0 && OneTimeInHalfSecond() )",
        "{",
        "  delivery_left=PlayerVid(DELIVERY_NVID);",
        "  if( delivery_left )",
        "    delivery_had=1;",
        "  delivery_unit=0;",
        "  for( delivery_u=FirstInBox(DELIVERY_X-DELIVERY_R,DELIVERY_Y-DELIVERY_R,DELIVERY_X+DELIVERY_R,DELIVERY_Y+DELIVERY_R+400);"
        " delivery_u; delivery_u=NextInBox() )",
        "    if( !delivery_unit && GetUnitVid(delivery_u)==DELIVERY_NVID )",
        "      if( Action(delivery_u,act_getarmy,0,0)==PlayerArmy(0) && GetAnimation(delivery_u)<ANI_DEATH )",
        "      {",
        "        delivery_dx=GetX(delivery_u)-DELIVERY_X;",
        "        delivery_dy=GetY(delivery_u)-GetZ(delivery_u)-DELIVERY_Y;",
        "        if( delivery_dx*delivery_dx+delivery_dy*delivery_dy<=DELIVERY_R*DELIVERY_R )",
        "          delivery_unit=delivery_u;",
        "      }",
        "  if( delivery_unit )",
        "  {",
        "    Log(\"DELIVERY: VID \"+itoa(DELIVERY_NVID)+\" brought to \"+itoa(DELIVERY_X)+\",\"+itoa(DELIVERY_Y)+\" - won\");",
        "    Win();",
        "  }",
        "  else if( DELIVERY_LOSE && delivery_had && !delivery_left )",
        "  {",
        "    Log(\"DELIVERY: no VID \"+itoa(DELIVERY_NVID)+\" of the player's left - lost\");",
        "    Loose();",
        "  }",
        "}",
    };
    std::vector<std::string> out;
    for (const char* line : LINES) out.push_back(indent + line);
    return out;
}

// The goal AN EXIT (Delivery::exit): twice a second, the car watched - one of DELIVERY_NVID of army 0, not dying, found
// in the box round the exit's lights (DELIVERY_X, DELIVERY_Y) within DELIVERY_NEAR px and on the map's side of them
// (FirstInBox sees only the map, so a car is taken while it is still on it and followed by its variable, which the
// engine clears when it is deleted) - is measured along the exit line (DELIVERY_UX, DELIVERY_UY: the way out, times
// 256): its middle 24 px or more past the lights and within 48 px of the line is Win(). Otherwise its train, standing
// (ACT_GET_SPEED 0) with a car within 60 px of the lights, is sent out to the end of the track past the edge
// (DELIVERY_TX, DELIVERY_TY + DELIVERY_TZ) - the player cannot click a point past the map's edge, and the engine lets
// the player's trains along that one line (red_lights.cpp) - only when the exit is open (DELIVERY_OPEN 1: no red light
// at its end faces the trains going out, map_exit_closed). A closed one is not forced: the train stops at the red light
// as anywhere, and the rule cannot be met (the editor says so: the TRANSPORT rows, the pick, Check the track). The
// train is sent once while it stands (delivery_sent, cleared when it moves), not every half second. A train longer than
// the track past the edge holds the car short of the lights: when any of its cars stands within 48 px of that track's
// end, the train is as far out as it can go, and that is a win too. Both - the send and the end - only for a car seen
// more than 120 px from the lights since it was taken (delivery_far): a train of the player's arriving through that
// entry with such a car, standing in at the lights before its arrival's order, is neither sent back out nor counted
// as gone. A car that leaves the box's reach (not past the lights) is let go, so another one can be watched.
// DELIVERY_LOSE as the point's rule; a car gone out is a win before it counts.
std::vector<std::string> delivery_exit_tact(const std::string& indent) {
    static const char* const LINES[] = {
        "// a car to bring out through an exit (Mission settings' TRANSPORT) - written by the map editor",
        "if( DELIVERY_NVID>0 && OneTimeInHalfSecond() )",
        "{",
        "  delivery_left=PlayerVid(DELIVERY_NVID);",
        "  if( delivery_left )",
        "    delivery_had=1;",
        "  if( delivery_unit )",
        "    if( Action(delivery_unit,act_getarmy,0,0)!=PlayerArmy(0) || GetAnimation(delivery_unit)>=ANI_DEATH )",
        "      delivery_unit=0;",
        "  if( !delivery_unit )",
        "    for( delivery_u=FirstInBox(DELIVERY_X-DELIVERY_NEAR,DELIVERY_Y-DELIVERY_NEAR,DELIVERY_X+DELIVERY_NEAR,DELIVERY_Y+DELIVERY_NEAR+400);"
        " delivery_u; delivery_u=NextInBox() )",
        "      if( !delivery_unit && GetUnitVid(delivery_u)==DELIVERY_NVID )",
        "        if( Action(delivery_u,act_getarmy,0,0)==PlayerArmy(0) && GetAnimation(delivery_u)<ANI_DEATH )",
        "        {",
        "          delivery_dx=GetX(delivery_u)-DELIVERY_X;",
        "          delivery_dy=GetY(delivery_u)-GetZ(delivery_u)-DELIVERY_Y;",
        "          if( delivery_dx*delivery_dx+delivery_dy*delivery_dy<=DELIVERY_NEAR*DELIVERY_NEAR && delivery_dx*DELIVERY_UX+delivery_dy*DELIVERY_UY<0 )",
        "          {",
        "            delivery_unit=delivery_u;",
        "            delivery_far=0;",
        "            delivery_sent=0;",
        "          }",
        "        }",
        "  if( delivery_unit )",
        "  {",
        "    delivery_dx=GetX(delivery_unit)-DELIVERY_X;",
        "    delivery_dy=GetY(delivery_unit)-GetZ(delivery_unit)-DELIVERY_Y;",
        "    delivery_along=(delivery_dx*DELIVERY_UX+delivery_dy*DELIVERY_UY)/256;",
        "    delivery_across=(delivery_dx*DELIVERY_UY-delivery_dy*DELIVERY_UX)/256;",
        "    if( delivery_along>=24 && delivery_across<=48 && delivery_across>=-48 )",
        "    {",
        "      Log(\"DELIVERY: VID \"+itoa(DELIVERY_NVID)+\" out through the exit \"+itoa(DELIVERY_X)+\",\"+itoa(DELIVERY_Y)+\" at \"+itoa(GetX(delivery_unit))+\",\"+itoa(GetY(delivery_unit)-GetZ(delivery_unit))+\", \"+itoa(GetTime())+\" ms - won\");",
        "      Win();",
        "    }",
        "    else if( delivery_dx*delivery_dx+delivery_dy*delivery_dy>DELIVERY_NEAR*DELIVERY_NEAR )",
        "      delivery_unit=0;",
        "    else",
        "    {",
        "      if( delivery_dx*delivery_dx+delivery_dy*delivery_dy>14400 )",
        "        delivery_far=1;   // it came from the map: not an arrival standing in at the entry",
        "      delivery_near=0;",
        "      delivery_end=0;",
        "      for( delivery_c=Action(delivery_unit,ACT_FIRST_ENGINE); delivery_c; delivery_c=Action(delivery_c,ACT_NEXT_ENGINE) )",
        "      {",
        "        delivery_dx=GetX(delivery_c)-DELIVERY_X;",
        "        delivery_dy=GetY(delivery_c)-GetZ(delivery_c)-DELIVERY_Y;",
        "        if( delivery_dx*delivery_dx+delivery_dy*delivery_dy<=3600 )",
        "          delivery_near=1;",
        "        delivery_dx=GetX(delivery_c)-DELIVERY_TX;",
        "        delivery_dy=GetY(delivery_c)-GetZ(delivery_c)-DELIVERY_TY;",
        "        if( delivery_dx*delivery_dx+delivery_dy*delivery_dy<=2304 )",
        "          delivery_end=1;",
        "      }",
        "      delivery_c=Action(delivery_unit,ACT_FIRST_ENGINE);",
        "      if( delivery_c && Action(delivery_c,ACT_GET_SPEED) )",
        "        delivery_sent=0;",
        "      if( DELIVERY_OPEN && delivery_far && delivery_c && !Action(delivery_c,ACT_GET_SPEED) )",
        "      {",
        "        if( delivery_end )",
        "        {",
        "          Log(\"DELIVERY: the train of VID \"+itoa(DELIVERY_NVID)+\" stands at the end of the track past the exit \"+itoa(DELIVERY_X)+\",\"+itoa(DELIVERY_Y)+\", \"+itoa(GetTime())+\" ms - won\");",
        "          Win();",
        "        }",
        "        else if( delivery_near && !delivery_sent )",
        "        {",
        "          delivery_sent=1;",
        "          Log(\"DELIVERY: the train of VID \"+itoa(DELIVERY_NVID)+\" stands at the exit \"+itoa(DELIVERY_X)+\",\"+itoa(DELIVERY_Y)+\" - out to \"+itoa(DELIVERY_TX)+\",\"+itoa(DELIVERY_TY)+\" at \"+itoa(GetTime())+\" ms\");",
        "          Action(delivery_c,ACT_MOVE,DELIVERY_TX,DELIVERY_TY+DELIVERY_TZ);",
        "        }",
        "      }",
        "    }",
        "  }",
        "  if( DELIVERY_LOSE && delivery_had && !delivery_left )",
        "  {",
        "    Log(\"DELIVERY: no VID \"+itoa(DELIVERY_NVID)+\" of the player's left - lost\");",
        "    Loose();",
        "  }",
        "}",
    };
    std::vector<std::string> out;
    for (const char* line : LINES) out.push_back(indent + line);
    return out;
}

// The cargo (Delivery::drop, the TRANSPORT page's WHEN DESTROYED: IT LIES), inside delivery_tact's half-second block.
// The car carrying it is watched (cargo_car, and cargo_w 1: the engine clears a variable holding a unit the moment the
// unit is deleted, so the handle alone cannot tell it went): the player's first car of DELIVERY_NVID found on the map,
// then the car made for whoever takes it, of any army; its place kept. Destroyed, the cargo lies there - DELIVERY_CARGO
// made on that point (the golden gear 835 and its halo, a map object no train stops at) - and cargo_drops counts it,
// which the arrivals' WHEN THE CARGO IS DROPPED reads (a wave a drop). While it lies, a standing train with a car
// within 40 px of it and a repair car (85, or a mod's car with that role) with a mine in it takes it as the repair car lays a mine (Engine_Action
// 0x406cb0, its action 0x56): the welding smoke 588 at the repair car every step while it stands (the block after
// the half-second one; a train that moves starts again), after the mine's laying time - Options.mineLayTime, CNST 17,
// 2000 ms - the laying's effect 595 on the cargo, and the mine is spent (ACT_ADD_AMMO -1), a new car of DELIVERY_NVID
// is made on the train's end car nearer the cargo - the engine couples it there - in the train's army, the cargo lying taken away, and that car is watched. One train
// counts at a time: the one counting keeps its turn while it stands there; the next is the first the engine's box walk
// meets (the same on every machine of a match). A repair car with no mine is told so once (its side's player). With
// DELIVERY_LOSE the mission is lost once the car carrying the cargo is in a train of another army than the player's -
// taken from the track, or coupled by the engine - instead of when the last such car is gone.
std::vector<std::string> cargo_tact() {
    static const char* const LINES[] = {
        "  if( cargo_w )",
        "    if( !cargo_car || !GetUnitVid(cargo_car) || GetAnimation(cargo_car)>=ANI_DEATH )",
        "    {",
        "      cargo_w=0;",
        "      cargo_car=0;",
        "      cargo_g=Create(DELIVERY_CARGO,cargo_cx,cargo_cy,cargo_cz);",
        "      cargo_lies=1;",
        "      cargo_x=cargo_cx;",
        "      cargo_y=cargo_cy;",
        "      cargo_z=cargo_cz;",
        "      cargo_drops=cargo_drops+1;",
        "      cargo_by=0;",
        "      cargo_said=0;",
        "      Log(\"CARGO: the car of VID \"+itoa(DELIVERY_NVID)+\" destroyed at \"+itoa(cargo_x)+\",\"+itoa(cargo_y-cargo_z)+\", \"+itoa(GetTime())+\" ms - its cargo lies there, drop \"+itoa(cargo_drops));",
        "      Message(\"CargoDropped\",cargo_x,cargo_y);",
        "    }",
        "  if( !cargo_w && !cargo_lies && delivery_left )",
        "    for( delivery_u=FirstInBox(-4096,-4096,32767,32767); delivery_u; delivery_u=NextInBox() )",
        "      if( !cargo_w && GetUnitVid(delivery_u)==DELIVERY_NVID )",
        "        if( Action(delivery_u,act_getarmy,0,0)==PlayerArmy(0) && GetAnimation(delivery_u)<ANI_DEATH )",
        "        {",
        "          cargo_car=delivery_u;",
        "          cargo_w=1;",
        "          Log(\"CARGO: watching the car \"+itoa(cargo_car)+\" of VID \"+itoa(DELIVERY_NVID)+\" at \"+itoa(GetX(cargo_car))+\",\"+itoa(GetY(cargo_car)-GetZ(cargo_car)));",
        "        }",
        "  if( cargo_car )",
        "  {",
        "    cargo_cx=GetX(cargo_car);",
        "    cargo_cy=GetY(cargo_car);",
        "    cargo_cz=GetZ(cargo_car);",
        "  }",
        "  if( cargo_lies )",
        "  {",
        "    cargo_v=0;",
        "    cargo_e=0;",
        "    cargo_keep=0;",
        "    for( delivery_u=FirstInBox(cargo_x-40,cargo_y-cargo_z-40,cargo_x+40,cargo_y-cargo_z+440); delivery_u; delivery_u=NextInBox() )",
        "      if( GetAnimation(delivery_u)<ANI_DEATH && GetUnitVid(delivery_u)!=DELIVERY_CARGO )",
        "      {",
        "        delivery_dx=GetX(delivery_u)-cargo_x;",
        "        delivery_dy=GetY(delivery_u)-GetZ(delivery_u)-cargo_y+cargo_z;",
        "        cargo_f=0;",
        "        if( delivery_dx*delivery_dx+delivery_dy*delivery_dy<=1600 )",
        "          cargo_f=Action(delivery_u,ACT_FIRST_ENGINE);",
        "        if( cargo_f )",
        "          if( !Action(cargo_f,ACT_GET_SPEED) )",
        "            for( cargo_n=cargo_f; cargo_n; cargo_n=Action(cargo_n,ACT_NEXT_ENGINE) )",
        "#ifdef VID_ROLE",   // a mod's car that works as the repair car takes it too (car_roles.cpp)
        "              if( GetVid(GetUnitVid(cargo_n),VID_ROLE)==85 && GetAnimation(cargo_n)<ANI_DEATH )",
        "#else",
        "              if( GetUnitVid(cargo_n)==85 && GetAnimation(cargo_n)<ANI_DEATH )",
        "#endif",
        "              {",
        "                if( cargo_n==cargo_by )",
        "                  cargo_keep=1;",
        "                if( Action(cargo_n,ACT_GET_AMMO,0,0)>0 )",
        "                {",
        "                  if( !cargo_v )",
        "                    cargo_v=cargo_n;",
        "                }",
        "                else if( !cargo_e )",
        "                  cargo_e=cargo_n;",
        "              }",
        "      }",
        "    if( !cargo_keep )",
        "    {",
        "      cargo_by=cargo_v;",
        "      cargo_wait=0;",
        "      cargo_t=0;",
        "    }",
        "    if( !cargo_by && cargo_e && cargo_e!=cargo_said )",
        "    {",
        "      cargo_said=cargo_e;",
        "      cargo_a=Action(cargo_e,ACT_GET_ARMY);",
        "      Log(\"CARGO: the repair car \"+itoa(cargo_e)+\" of army \"+itoa(cargo_a)+\" at the cargo has no mine - it cannot take it\");",
        "#ifdef PVP",
        "      if( PvpSide(cargo_a)==0 )",
        "#else",
        "      if( cargo_a==0 )",
        "#endif",
        "        Message(\"CargoNoMine\",cargo_x,cargo_y);",
        "    }",
        "    if( cargo_by )",
        "    {",
        "      cargo_wait=cargo_wait+1;",
        "      if( cargo_wait==1 )",
        "      {",
        "        cargo_t=GetTime();",
        "        Log(\"CARGO: the train of the repair car \"+itoa(cargo_by)+\" of army \"+itoa(Action(cargo_by,ACT_GET_ARMY))+\" stands at the cargo, \"+itoa(cargo_t)+\" ms - it lays it as a mine\");",
        "      }",
        "      if( cargo_t && GetTime()-cargo_t>2000 && Action(cargo_by,ACT_GET_AMMO,0,0)>0 )   // a mine's laying time (CNST 17)",
        "      {",
        "        cargo_a=Action(cargo_by,ACT_GET_ARMY);",
        "        cargo_f=Action(cargo_by,ACT_FIRST_ENGINE);",
        "        for( cargo_k=cargo_f; cargo_k; cargo_k=Action(cargo_k,ACT_NEXT_ENGINE) )",
        "          cargo_n=cargo_k;",
        "        cargo_k=(GetX(cargo_f)-cargo_x)*(GetX(cargo_f)-cargo_x)+(GetY(cargo_f)-GetZ(cargo_f)-cargo_y+cargo_z)*(GetY(cargo_f)-GetZ(cargo_f)-cargo_y+cargo_z);",
        "        delivery_dx=GetX(cargo_n)-cargo_x;",
        "        delivery_dy=GetY(cargo_n)-GetZ(cargo_n)-cargo_y+cargo_z;",
        "        if( cargo_k<delivery_dx*delivery_dx+delivery_dy*delivery_dy )   // the train's end nearer the cargo",
        "          cargo_n=cargo_f;",
        "        cargo_v=Create(DELIVERY_NVID,GetX(cargo_n),GetY(cargo_n),GetZ(cargo_n));",
        "        if( cargo_v && Action(cargo_f,ACT_IN_TRAIN,cargo_v,0) )",
        "        {",
        "          Action(cargo_v,ACT_SET_ARMY,cargo_a,0);",
        "          Action(cargo_by,ACT_ADD_AMMO,-1,0);",
        "          Create(595,cargo_x,cargo_y,cargo_z);   // the mine laying's effect, at the cargo",
        "          Destroy(cargo_g);",
        "          cargo_g=0;",
        "          cargo_lies=0;",
        "          cargo_car=cargo_v;",
        "          cargo_w=1;",
        "          Log(\"CARGO: taken by the train of army \"+itoa(cargo_a)+\" (repair car \"+itoa(cargo_by)+\", a mine spent) at \"+itoa(GetTime())+\" ms: its new car \"+itoa(cargo_v)+\" at \"+itoa(GetX(cargo_v))+\",\"+itoa(GetY(cargo_v)-GetZ(cargo_v)));",
        "          cargo_by=0;",
        "          cargo_t=0;",
        "#ifdef PVP",
        "          Message(\"CargoTaken\"+itoa(PvpSide(cargo_a)),cargo_x,cargo_y);",
        "#else",
        "          if( cargo_a )",
        "            Message(\"CargoTaken1\",cargo_x,cargo_y);",
        "          else",
        "            Message(\"CargoTaken0\",cargo_x,cargo_y);",
        "#endif",
        "        }",
        "        else",
        "        {",
        "          if( cargo_v )",
        "            RemoveCar(cargo_v);",
        "          Log(\"CARGO: the new car did not couple behind the train of the repair car \"+itoa(cargo_by)+\" - again in a second\");",
        "          cargo_t=GetTime()-1000;",
        "        }",
        "      }",
        "    }",
        "  }",
        "  if( DELIVERY_LOSE && cargo_car )",
        "    if( Action(cargo_car,act_getarmy,0,0)!=PlayerArmy(0) )",
        "    {",
        "      Log(\"CARGO: the car carrying it is in a train of army \"+itoa(Action(cargo_car,act_getarmy,0,0))+\" - lost\");",
        "      Loose();",
        "    }",
    };
    return std::vector<std::string>(std::begin(LINES), std::end(LINES));
}

std::vector<std::string> delivery_tact(const std::string& indent, bool exit, bool drop) {
    std::vector<std::string> lines = exit ? delivery_exit_tact(indent) : delivery_point_tact(indent);
    if (!drop) return lines;
    // the count's loss gives way to the cargo's; the cargo's lines go in before the block's end
    const std::string loss = "if( DELIVERY_LOSE && delivery_had && !delivery_left )";   // an exit's own if, a point's else if
    auto at = std::find_if(lines.begin(), lines.end(), [&](const std::string& l) {
        return l == indent + "  " + loss || l == indent + "  else " + loss;
    });
    if (at == lines.end() || std::distance(at, lines.end()) < 6) {
        patch::log("mission: the car to bring's tact has no loss line - its cargo is not written");
        return lines;
    }
    at = lines.erase(at, at + 5);   // the if, {, Log, Loose, }
    std::vector<std::string> cargo;
    for (const std::string& l : cargo_tact()) cargo.push_back(l[0] == '#' ? l : indent + l);
    // an exit: the car the player's train made by taking the cargo is the exit's car at once, one from the map (not an
    // arrival standing at the entry), so its train wins standing at the track's end even when it took the cargo near it
    const auto made = std::find(cargo.begin(), cargo.end(), indent + "          cargo_car=cargo_v;");
    if (exit && made != cargo.end())
        cargo.insert(made, {indent + "          if( !cargo_a )", indent + "          {",
                            indent + "            delivery_unit=cargo_v;", indent + "            delivery_far=1;",
                            indent + "            delivery_sent=0;", indent + "          }"});
    lines.insert(at, cargo.begin(), cargo.end());
    // every step while a repair car takes it: the welding smoke the engine makes at a repair car laying a mine (VID
    // 588); a train that moves stops it, and the time starts again when it stands
    for (const char* l : {"// the repair car taking the cargo lays it as a mine: its smoke every step - written by the map editor",
                          "if( DELIVERY_NVID>0 && cargo_t )", "#ifdef VID_ROLE", "  if( GetVid(GetUnitVid(cargo_by),VID_ROLE)==85 )", "#else",
                          "  if( GetUnitVid(cargo_by)==85 )", "#endif", "  {",
                          "    if( GetAnimation(cargo_by)<ANI_DEATH && !Action(Action(cargo_by,ACT_FIRST_ENGINE),ACT_GET_SPEED) )",
                          "      Create(588,GetX(cargo_by),GetY(cargo_by),GetZ(cargo_by));", "    else", "    {",
                          "      Log(\"CARGO: the train of the repair car \"+itoa(cargo_by)+\" moved - the laying starts again\");",
                          "      cargo_t=0;", "      cargo_wait=0;", "    }", "  }", "  else", "    cargo_t=0;"})
        lines.push_back(l[0] == '#' ? l : indent + l);
    return lines;
}

// How the mission ends (EndRules, editor_mission.h; Mission settings' WIN CONDITIONS), when it is not as the game always
// had it (end_rules_written): the block "// <editor goals>" after the arrivals' (or header.lgc's line) holds the
// runner. Each condition has a slot of the goals' block (goals_block.cpp: 0-3 the wins, 4-7 the losses, in the page's
// order) and a state - 1 open, 2 met (a win's), 3 happened (a loss's) - kept once reached. GoalsTact() runs first in
// "// <editor tact>": on its first call it opens the conditions (and, GOALS SHOWN ALWAYS, gives the block its lines:
// SetGoalsShown 95, SetGoal 129 - LocoFix's, a game without them logs the call and plays on); then a loss ends the
// mission (LOSE WHEN ANY: the first, ALL: every one), else a win - a tie is the loss, as in the missions, where the
// template's Loose() came after its Win(). The car to bring calls GoalHit with its slots (end_rules_calls), and the
// template's own Win() and Loose() in main() - the enemy beaten, everything lost - become GoalsWin() and GoalsLoose()
// by the two #defines at the block's end (the script's lexer puts a define's text in place of the name from there
// on; the runner above them, the scripts of header.lgc and the cheat key W keep the game's own). The car lost is not
// counted once the car was brought (an exit's car leaves the map).
//
// A map with a table of the armies (army_roles.h - `roles`) always has the block. The template's test in main()
// asks about "the enemy" and "the player" as armies 1 and 0 - NoArmyUnits(1), ArrivalsLeft(1), NoArmyUnits(0),
// ArrivalsLeft(0) - and that text stands in every map saved so far, outside what the editor writes. On such a map
// two more defines at the block's end give those two questions to the roles (GoalsUnits, GoalsToCome): the enemy is
// every enemy of the first player's army (the roles' foes) and what stands of it - every train car and building,
// armies.lgc FoesStand -, the player is that player's army. So BEAT and EVERYTHING are reached as on any map, by the
// script's own Win() and Loose(), and an author's own Win() counts as it always did. A map without a table is
// written as before, byte for byte.
struct GoalSlots {
    int beat = -1, car = -1, survive = -1, destroy_all = -1, targets = -1, capture = -1, everything = -1, car_lost = -1, defend = -1;
};
GoalSlots goal_slots(const Mission& m) {
    GoalSlots g;
    int win = 0, lose = 4;
    if (m.end.beat) g.beat = win++;
    if (delivery_placed(m.delivery)) g.car = win++;
    if (m.end.survive) g.survive = win++;
    if (m.end.destroy_all && win < 4) g.destroy_all = win++;   // the goals' block has four slots for the wins
    if (m.end.targets && win < 4) g.targets = win++;
    if (m.end.capture && win < 4) g.capture = win++;
    if (m.end.everything) g.everything = lose++;
    if (delivery_placed(m.delivery) && m.delivery.lose) g.car_lost = lose++;
    if (m.end.defend && lose < 8) g.defend = lose++;
    return g;
}

// A condition's sentence in the goals' block: the author's, else the kind's own of the pack (the car's by its goal and
// cargo), in capitals of the pack's code page, without what would end the script's string.
std::string goal_sentence(const Mission& m, int kind) {
    std::string t = to_pack(m.end.goal[kind]);
    if (t.empty()) {
        const Delivery& d = m.delivery;
        switch (kind) {
        case GOAL_BEAT: t = ui_text("GoalBeat", "DESTROY THE ENEMY"); break;
        case GOAL_CAR: t = d.exit ? ui_text("GoalCarExit", "TAKE THE CAR OUT OF THE MAP") : ui_text("GoalCar", "BRING THE CAR TO ITS PLACE"); break;
        case GOAL_EVERYTHING: t = ui_text("GoalEverything", "KEEP YOUR ARMY GOING"); break;
        case GOAL_SURVIVE: t = ui_printf(ui_format("GoalSurvive", "HOLD OUT FOR %d MIN."), m.end.survive); break;
        case GOAL_DESTROY_ALL: {
            const char* name = object_name(m.end.destroy_all);
            t = ui_printf(ui_format("GoalDestroyAll", "DESTROY ALL (%s)"), name ? name : std::to_string(m.end.destroy_all).c_str());
            break;
        }
        case GOAL_TARGETS: t = ui_text("GoalTargets", "DESTROY THE TARGETS"); break;
        case GOAL_DEFEND: t = ui_text("GoalDefend", "DEFEND THE TARGETS"); break;
        case GOAL_CAPTURE: t = ui_text("GoalCapture", "CAPTURE BUILDINGS"); break;
        default: t = d.drop ? ui_text("GoalCargo", "KEEP THE CARGO") : ui_text("GoalCarLost", "KEEP THE CAR"); break;
        }
    }
    for (char& c : t)
        if (c == '"' || c == '\\' || c == '\r' || c == '\n') c = ' ';
    return ui_upper(t);
}

// The triggers (trigger_mark.h; editor-mission.md "Triggers"): the block "// <editor triggers>" after header.lgc's line,
// above the arrivals' block (the runner's MissionIf asks TriggerDone), only on a map with a region or crate that is a
// trigger. Each tact TriggersTact() looks at every trigger not yet happened: a region's - a car of its army whose foot
// (x, y - z) is inside the rectangle; a crate's - found by its VID within 24 px of its place by the first tact, then gone
// with the last goal it had (its taker, F169_8) of its army; a crate never seen with a goal (taken within a step of
// getting it) by the nearest engine within trigger_mark::CRATE_NEAR px of where it lay, the old test. Then the trigger
// has happened, for good, and TriggerFire(t) makes its objects appear or go (LocoFix, trigger_mark.cpp).
// Two sources of one number (a pasted one keeps its number) are two places of the same trigger: either sets it off.
// A region's objects change after the walk over its box (FirstInBox / NextInBox), not in the middle of it.
const char TRIGGERS_OPEN[] = "// <editor triggers> what appears or goes when a train comes (the IN PLAY of objects) - written by the map editor when the map is saved";
const char TRIGGERS_CLOSE[] = "// </editor triggers>";
constexpr int TRIG_ANYONE = -1;   // trig_army[]'s ANYONE: whoever's train (trigger_mark::Mark::anyone)
// the extern's line as 480 wrote it (a map with triggers saved again keeps its block); TriggerFire(-n) is ON LEVELS' too
const char TRIGGER_FIRE_EXTERN[] = "extern TriggerFire(int t) 181;   // LocoFix: the objects of trigger t appear or go (trigger_mark.cpp)";

std::vector<std::string> triggers_block(const std::vector<trigger_mark::Source>& list) {
    std::string num, kind, army, xs, ys, ws, hs;
    for (const trigger_mark::Source& s : list) {
        const bool region = s.mark.kind == trigger_mark::AREA;
        auto add = [](std::string& to, int v) { to += (to.empty() ? "" : ",") + std::to_string(v); };
        add(num, s.mark.trigger);
        add(kind, region ? 1 : 2);
        add(army, s.mark.anyone ? TRIG_ANYONE : s.mark.army);
        add(xs, static_cast<int>(std::lround(s.x)));
        add(ys, static_cast<int>(std::lround(region ? s.y - s.z : s.y)));
        add(ws, region ? static_cast<int>(std::lround(s.w / 2)) : s.nvid);
        add(hs, region ? static_cast<int>(std::lround(s.h / 2)) : 0);
    }
    const std::string n = std::to_string(list.size()), reach = std::to_string(trigger_mark::CRATE_NEAR);
    return {
        TRIGGER_FIRE_EXTERN,
        "#define TRIGGERS " + n,
        "// a trigger: its number, 1 a region a train enters / 2 a crate a train takes, whose train (army; -1 anyone's); a region's middle",
        "// on the screen (x, y - z) and half its width and height, a crate's place and its VID (in trig_w)",
        "int trig_num[]={" + num + ",0};",
        "int trig_kind[]={" + kind + ",0};",
        "int trig_army[]={" + army + ",0};",
        "int trig_x[]={" + xs + ",0};",
        "int trig_y[]={" + ys + ",0};",
        "int trig_w[]={" + ws + ",0};",
        "int trig_h[]={" + hs + ",0};",
        "// one each a trigger, as many as TRIGGERS (a pasted region or crate keeps its number: two of one number are",
        "// two places of the same trigger, either sets it off)",
        "int trig_u[" + n + "];",
        "int trig_f[" + n + "];",
        "int trig_s[" + n + "];   // a crate's: 1 once it had a goal (the train its weapon picked: the one that takes it, F169_8)",
        "int trig_t[" + n + "];   // ... and that goal's army, the last seen while the crate lay there",
        "int trig_done[" + n + "];",
        "int trig_on=0;",
        "// TriggerDone(t): 1 once trigger number t has happened (MissionIf 13)",
        "TriggerDone(int t)",
        "{",
        "  int i;",
        "  for( i=0; i<TRIGGERS; i++ )",
        "    if( trig_num[i]==t )",
        "      return trig_done[i];",
        "  return 0;",
        "}",
        "TrigHit(int i)",
        "{",
        "  int k;",
        "  for( k=0; k<TRIGGERS; k++ )   // every place of this number: it has happened",
        "    if( trig_num[k]==trig_num[i] )",
        "      trig_done[k]=1;",
        "  k=TriggerFire(trig_num[i]);",
        "  Log(\"TRIGGER \"+itoa(trig_num[i])+\" happened at \"+itoa(GetTime()/1000)+\" s - \"+itoa(k)+\" objects changed\");",
        "}",
        "TriggersTact()",
        "{",
        "  int i,u,x,y,h;",
        "  if( !trig_on )",
        "  {",
        "    trig_on=1;",
        "    for( i=0; i<TRIGGERS; i++ )",
        "      if( trig_kind[i]==2 )",
        "      {",
        "        for( u=FirstInBox(trig_x[i]-24,trig_y[i]-24,trig_x[i]+24,trig_y[i]+24); u; u=NextInBox() )",
        "          if( GetUnitVid(u)==trig_w[i] )",
        "            if( !trig_u[i] )",
        "              trig_u[i]=u;",
        "        if( trig_u[i] )",
        "          trig_f[i]=1;",
        "        else",
        "          Log(\"TRIGGER \"+itoa(trig_num[i])+\": no crate at \"+itoa(trig_x[i])+\",\"+itoa(trig_y[i])+\" - it never happens\");",
        "      }",
        "  }",
        "  for( i=0; i<TRIGGERS; i++ )",
        "    if( !trig_done[i] )",
        "    {",
        "      if( trig_kind[i]==1 )   // h: a car is inside; the objects change after the walk over the box, not in it",
        "      {",
        "        h=0;",
        "        for( u=FirstInBox(trig_x[i]-trig_w[i],trig_y[i]-trig_h[i],trig_x[i]+trig_w[i],trig_y[i]+trig_h[i]+400); u; u=NextInBox() )",
        "          if( !h )",
        "            if( GetVid(GetUnitVid(u),VID_CLASS)==B_ENGINE )",
        "              if( (trig_army[i]<0 || Action(u,ACT_GET_ARMY)==trig_army[i]) && GetAnimation(u)<ANI_DEATH )   // <0: ANYONE's",
        "              {",
        "                x=GetX(u);",
        "                y=GetY(u)-GetZ(u);",
        "                if( x>=trig_x[i]-trig_w[i] && x<=trig_x[i]+trig_w[i] && y>=trig_y[i]-trig_h[i] && y<=trig_y[i]+trig_h[i] )",
        "                  h=1;",
        "              }",
        "        if( h )",
        "          TrigHit(i);",
        "      }",
        "      else if( trig_f[i] )",
        "      {",
        "        u=trig_u[i];",
        "        if( u )",
        "          if( GetUnitVid(u)!=trig_w[i] )",
        "            u=0;",
        "        if( u )   // still there: whose train its weapon has picked (the taker is the crate's goal, F169_8)",
        "        {",
        "          x=Action(u,ACT_GET_GOAL);",
        "          if( x )",
        "          {",
        "            trig_s[i]=1;",
        "            trig_t[i]=Action(x,ACT_GET_ARMY);",
        "          }",
        "        }",
        "        else   // the crate is gone: taken by the train its weapon last picked, or never seen with one - it never happens",
        "        {",
        "          trig_f[i]=0;",
        "          if( trig_s[i] )",
        "          {",
        "            Log(\"TRIGGER \"+itoa(trig_num[i])+\": its crate gone - taken by a train of army \"+itoa(trig_t[i])+\" (its goal)\");",
        "            if( trig_army[i]<0 || trig_t[i]==trig_army[i] )   // <0: ANYONE's",
        "              TrigHit(i);",
        "            else",
        "              Log(\"TRIGGER \"+itoa(trig_num[i])+\": not by army \"+itoa(trig_army[i])+\" - it never happens\");",
        "          }",
        "          else   // never seen with a goal (taken within a step of getting it?): the nearest engine where it lay",
        "          {",
        "            u=FindNearestSprite(GETSPRITE_CLASS+B_ENGINE,trig_x[i],trig_y[i]," + reach + ");",
        "            x=-1;",
        "            if( u )",
        "              x=Action(u,ACT_GET_ARMY);",
        "            Log(\"TRIGGER \"+itoa(trig_num[i])+\": its crate gone, never seen with a goal - the nearest car within " + reach + " px is of army \"+itoa(x));",
        "            if( u )",
        "              if( trig_army[i]<0 || x==trig_army[i] )   // <0: ANYONE's",
        "                TrigHit(i);",
        "          }",
        "        }",
        "      }",
        "    }",
        "}",
    };
}

std::vector<std::string> goals_block(const Mission& m, bool roles, bool arrivals_left) {
    const GoalSlots g = goal_slots(m);
    const bool always = m.end.shown == 2;
    std::vector<std::pair<int, int>> used;   // slot, kind
    if (g.beat >= 0) used.push_back({g.beat, GOAL_BEAT});
    if (g.car >= 0) used.push_back({g.car, GOAL_CAR});
    if (g.survive >= 0) used.push_back({g.survive, GOAL_SURVIVE});
    if (g.destroy_all >= 0) used.push_back({g.destroy_all, GOAL_DESTROY_ALL});
    if (g.targets >= 0) used.push_back({g.targets, GOAL_TARGETS});
    if (g.capture >= 0) used.push_back({g.capture, GOAL_CAPTURE});
    if (g.everything >= 0) used.push_back({g.everything, GOAL_EVERYTHING});
    if (g.car_lost >= 0) used.push_back({g.car_lost, GOAL_CAR_LOST});
    if (g.defend >= 0) used.push_back({g.defend, GOAL_DEFEND});
    std::vector<std::string> out = {
        "// the ways to win and to lose (Mission settings' WIN CONDITIONS) - written by the map editor",
        "extern SetGoalsShown(int mode) 95;   // LocoFix's goals' block (goals_block.cpp)",
        "extern SetGoal(int slot,int state,string text) 129;",
        "int goal_state[]={0,0,0,0,0,0,0,0};",
        "int goals_on=0,goals_end=0,goals_i=0,goals_k=0,goals_m=0;",
    };

    // DESTROY THE TARGETS / THE TARGETS LOST: the marked objects as the map was saved (target_mark.h: by type and place),
    // found by the first tact and followed; their count lost, and the line with it
    struct Side {
        const char* p;   // the variables' prefix
        int slot, need, kind, captor;   // captor: the army whose taking it counts as lost (the player's, the enemy's)
    };
    std::vector<Side> sides;
    if (g.targets >= 0) sides.push_back({"tgt_d", g.targets, m.end.targets, target_mark::DESTROY, 0});
    if (g.defend >= 0) sides.push_back({"tgt_f", g.defend, m.end.defend, target_mark::DEFEND, 1});
    for (const Side& sd : sides) {
        std::vector<target_mark::Target> list = target_mark::list(sd.kind);
        if (list.size() > static_cast<size_t>(target_mark::MAX)) list.resize(target_mark::MAX);
        std::string vids, xs, ys;
        for (const target_mark::Target& t : list) {
            vids += (vids.empty() ? "" : ",") + vid_ref(t.nvid);
            xs += (xs.empty() ? "" : ",") + std::to_string(static_cast<int>(std::lround(t.x)));
            ys += (ys.empty() ? "" : ",") + std::to_string(static_cast<int>(std::lround(t.y)));
        }
        const std::string p = sd.p, n = std::to_string(list.size());
        if (list.empty()) vids = xs = ys = "0";
        out.insert(out.end(), {"int " + p + "_vid[]={" + vids + "};", "int " + p + "_x[]={" + xs + "};", "int " + p + "_y[]={" + ys + "};",
                               "int " + p + "_u[16];", "int " + p + "_a[16];", "int " + p + "_gone[16];",
                               "int " + p + "_m=" + n + "," + p + "_n=0," + p + "_k=0," + p + "_need=0;"});
    }
    if (g.capture >= 0)   // CAPTURE BUILDINGS: the four kinds of buildings, the player's at the start, how many to count
        out.insert(out.end(), {"int cap_v[]={102,104,162,165};", "int cap_start=0,cap_k=0,cap_need=0;"});
    out.insert(out.end(), {"GoalText(int slot)", "{"});
    for (const auto& [slot, kind] : used) {
        out.push_back("  if( slot==" + std::to_string(slot) + " )");
        const char* p = kind == GOAL_TARGETS ? "tgt_d" : kind == GOAL_DEFEND ? "tgt_f" : kind == GOAL_CAPTURE ? "cap" : nullptr;
        if (p)   // with its count: k / N
            out.push_back("    return \"" + goal_sentence(m, kind) + " \"+itoa(" + p + "_k)+\" / \"+itoa(" + p + "_need);");
        else
            out.push_back("    return \"" + goal_sentence(m, kind) + "\";");
    }
    out.insert(out.end(), {"  return \"\";", "}",
                           "// a condition met (a win's) or happened (a loss's): kept so",
                           "GoalHit(int slot)", "{", "  if( goal_state[slot]!=1 )", "    return;"});
    if (g.car_lost >= 0 && g.car >= 0) {   // the car brought (an exit's has left the map): no more lost
        out.push_back("  if( slot==" + std::to_string(g.car_lost) + " && goal_state[" + std::to_string(g.car) + "]==2 )");
        out.push_back("    return;");
    }
    out.insert(out.end(), {"  if( slot<4 )", "    goal_state[slot]=2;", "  else", "    goal_state[slot]=3;",
                           "  Log(\"GOALS: \"+itoa(slot)+\" \"+GoalText(slot)+\" - \"+itoa(goal_state[slot]));"});
    if (always) out.push_back("  SetGoal(slot,goal_state[slot],GoalText(slot));");
    out.insert(out.end(), {"}", "// the template's own Win() in main(): the enemy beaten", "GoalsWin()", "{"});
    if (g.beat >= 0) out.push_back("  GoalHit(" + std::to_string(g.beat) + ");");
    out.insert(out.end(), {"}", "// the template's own Loose() in main(): everything lost", "GoalsLoose()", "{"});
    if (g.everything >= 0) out.push_back("  GoalHit(" + std::to_string(g.everything) + ");");
    out.push_back("}");
    if (roles) {   // the template's two questions, "the enemy" (1) and "the player" (0), answered by the roles
        out.insert(out.end(), {
            "// the script's own questions about \"the enemy\" and \"the player\" - the template asks them as armies 1 and 0 -",
            "// answered by the armies' roles (armies.lgc): every enemy the first player's army must beat, and that army",
            "GoalsUnits(int army)", "{", "  if( army==1 )", "  {", "    FoesSay(PlayerArmy(0));   // every 30 s in logs\\error.log: what keeps the win off", "    return FoesStand(PlayerArmy(0));", "  }", "  if( army==0 )",
            "    return PlayerUnits(PlayerArmy(0));", "  return NoArmyUnits(army);", "}"});
        if (arrivals_left)
            out.insert(out.end(), {"GoalsToCome(int army)", "{", "  int a,n;", "  if( army==0 )", "    return ArrivalsLeft(PlayerArmy(0));",
                                   "  if( army!=1 )", "    return ArrivalsLeft(army);", "  n=0;", "  for( a=0; a<ARMIES; a++ )",
                                   "    if( ArmyIsEnemy(PlayerArmy(0),a) )", "      n=n+ArrivalsLeft(a);", "  return n;", "}"});
    }
    for (const Side& sd : sides) {   // the targets: found by type and place (24 px round it: a train may have moved), followed
        const std::string p = sd.p, s = std::to_string(sd.slot), captor = std::to_string(sd.captor);
        const std::string need = std::to_string(sd.need), what = sd.kind == target_mark::DESTROY ? "to destroy" : "to defend";
        out.insert(out.end(), {
            p + "_find()", "{", "  int k,j,u,best,bd,dx,dy;", "  for( k=0; k<" + p + "_m; k++ )", "  {", "    best=0;", "    bd=577;",
            "    for( u=FirstInBox(" + p + "_x[k]-24," + p + "_y[k]-24," + p + "_x[k]+24," + p + "_y[k]+24); u; u=NextInBox() )",
            "      if( GetUnitVid(u)==" + p + "_vid[k] && GetAnimation(u)<ANI_DEATH )", "      {", "        dx=GetX(u)-" + p + "_x[k];",
            "        dy=GetY(u)-" + p + "_y[k];", "        for( j=0; j<k; j++ )", "          if( " + p + "_u[j]==u )", "            dx=1000;",
            "        if( dx*dx+dy*dy<bd )", "        {", "          bd=dx*dx+dy*dy;", "          best=u;", "        }", "      }",
            "    " + p + "_u[k]=best;", "    if( best )", "    {", "      " + p + "_n++;", "      " + p + "_a[k]=Action(best,ACT_GET_ARMY);",
            "    }", "    else",
            "      Log(\"GOALS: target \"+itoa(k+1)+\" (VID \"+itoa(" + p + "_vid[k])+\" at \"+itoa(" + p + "_x[k])+\",\"+itoa(" + p +
                "_y[k])+\") not found - left out\");",
            "  }", "  if( " + need + "<" + p + "_n )", "    " + p + "_need=" + need + ";", "  else", "    " + p + "_need=" + p + "_n;",
            "  Log(\"GOALS: targets " + what + " - \"+itoa(" + p + "_n)+\" of \"+itoa(" + p + "_m)+\" found, \"+itoa(" + p +
                "_need)+\" to count\");",
            "}",
            p + "_tact()", "{", "  int k,u,lost;", "  for( k=0; k<" + p + "_m; k++ )", "  {", "    u=" + p + "_u[k];",
            "    if( u && !" + p + "_gone[k] )", "    {", "      lost=0;", "      if( !GetUnitVid(u) || GetAnimation(u)>=ANI_DEATH )",
            "        lost=1;", "      else if( " + p + "_a[k]!=" + captor + " && Action(u,ACT_GET_ARMY)==" + captor + " )", "        lost=2;",
            "      if( lost )", "      {", "        " + p + "_gone[k]=1;", "        " + p + "_k++;", "        if( lost==1 )",
            "          Log(\"GOALS: target " + std::string(what) + " \"+itoa(k+1)+\" (VID \"+itoa(" + p + "_vid[k])+\") destroyed - \"+itoa(" +
                p + "_k)+\" / \"+itoa(" + p + "_need));",
            "        else",
            "          Log(\"GOALS: target " + std::string(what) + " \"+itoa(k+1)+\" (VID \"+itoa(" + p + "_vid[k])+\") taken by army " +
                captor + " - \"+itoa(" + p + "_k)+\" / \"+itoa(" + p + "_need));",
            "        if( goal_state[" + s + "]==1 && " + p + "_need && " + p + "_k>=" + p + "_need )", "          GoalHit(" + s + ");"});
        if (always) out.insert(out.end(), {"        else if( goal_state[" + s + "]==1 )", "          SetGoal(" + s + ",1,GoalText(" + s + "));"});
        out.insert(out.end(), {"      }", "    }", "  }", "}"});
    }
    if (g.capture >= 0) {   // CAPTURE BUILDINGS: the player's buildings over those of the start; ALL: nobody else has one
        const std::string s = std::to_string(g.capture), n = std::to_string(m.end.capture);
        const bool all = m.end.capture >= TARGETS_ALL;
        out.insert(out.end(), {
            "// the buildings of the four kinds: 0 the player's, 1 everybody else's", "cap_count(int others)", "{", "  int i,n;", "  n=0;",
            "  for( i=0; i<4; i++ )", "    if( !others )", "      n=n+PlayerVid(cap_v[i]);", "    else",
            "      n=n+GetVid(cap_v[i],VID_COUNT)-PlayerVid(cap_v[i]);", "  return n;", "}",
            "cap_find()", "{", "  int o;", "  cap_start=cap_count(0);", "  o=cap_count(1);", "  if( " + n + "<o )", "    cap_need=" + n + ";",
            "  else", "    cap_need=o;",
            "  Log(\"GOALS: buildings to capture - the player has \"+itoa(cap_start)+\", the others \"+itoa(o)+\", \"+itoa(cap_need)+\" to count\");",
            "}",
            "cap_tact()", "{", "  int k,o;", "  k=cap_count(0)-cap_start;", "  if( k<0 )", "    k=0;", "  o=cap_count(1);",
            "  if( k!=cap_k )", "  {", "    cap_k=k;",
            "    Log(\"GOALS: buildings captured \"+itoa(cap_k)+\" / \"+itoa(cap_need)+\" - the others have \"+itoa(o));"});
        if (always) out.insert(out.end(), {"    if( goal_state[" + s + "]==1 )", "      SetGoal(" + s + ",1,GoalText(" + s + "));"});
        out.insert(out.end(), {"  }", "  if( goal_state[" + s + "]==1 && cap_need && " +
                                          (all ? std::string("k>0 && !o") : std::string("k>=cap_need")) + " )",
                               "    GoalHit(" + s + ");", "}"});
    }
    out.insert(out.end(), {"GoalsTact()", "{", "  if( goals_end )", "    return;", "  if( !goals_on )", "  {", "    goals_on=1;"});
    for (const auto& [slot, kind] : used) out.push_back("    goal_state[" + std::to_string(slot) + "]=1;");
    for (const Side& sd : sides) out.push_back("    " + std::string(sd.p) + "_find();");
    if (g.capture >= 0) out.push_back("    cap_find();");
    if (always) {
        out.push_back("    SetGoalsShown(2);");
        for (const auto& [slot, kind] : used)
            out.push_back("    SetGoal(" + std::to_string(slot) + ",1,GoalText(" + std::to_string(slot) + "));");
    }
    const auto count = [&](int from, int state, bool all, const char* end, const char* what) {
        out.insert(out.end(), {"  goals_k=0;", "  goals_m=0;",
                               "  for( goals_i=" + std::to_string(from) + "; goals_i<" + std::to_string(from + 4) + "; goals_i++ )",
                               "    if( goal_state[goals_i] )", "    {", "      goals_k++;",
                               "      if( goal_state[goals_i]==" + std::to_string(state) + " )", "        goals_m++;", "    }",
                               std::string("  if( goals_m") + (all ? " && goals_m==goals_k" : "") + " )", "  {", "    goals_end=1;",
                               std::string("    Log(\"GOALS: ") + what + " - \"+itoa(goals_m)+\" of \"+itoa(goals_k));",
                               std::string("    ") + end + "();", "    return;", "  }"});
    };
    if (g.destroy_all >= 0)
        out.push_back("    if( WIN_DESTROY_ALL>0 ) Log(\"GOALS: destroy all of VID \"+itoa(WIN_DESTROY_ALL)+\" - the enemy has \"+itoa(FoesVid(WIN_DESTROY_ALL)));");
    out.insert(out.end(), {"  }"});

    if (g.survive >= 0)   // SURVIVE: met when the mission's own time (GetTime, the simulation's) reaches the minutes
        out.insert(out.end(), {"  if( goal_state[" + std::to_string(g.survive) + "]==1 && GetTime()>=" +
                                   std::to_string(m.end.survive) + "*60000 )",
                               "    GoalHit(" + std::to_string(g.survive) + ");"});
    if (g.destroy_all >= 0) {   // DESTROY ALL: met when the enemy has none of the kind (WIN_DESTROY_ALL: -1 without its mod)
        const std::string s = std::to_string(g.destroy_all);
        out.insert(out.end(), {"  if( goal_state[" + s + "]==1 && WIN_DESTROY_ALL>0 )",
                               "    if( !FoesVid(WIN_DESTROY_ALL) )", "      GoalHit(" + s + ");"});
    }
    for (const Side& sd : sides) out.push_back("  " + std::string(sd.p) + "_tact();");
    if (g.capture >= 0) out.push_back("  cap_tact();");
    count(4, 3, m.end.lose_all, "Loose", m.end.lose_all ? "every way to lose happened - lost" : "lost");
    count(0, 2, m.end.win_all, "Win", m.end.win_all ? "every condition met - won" : "won");
    out.insert(out.end(), {"}", "#define Win GoalsWin", "#define Loose GoalsLoose"});
    if (roles) {
        out.push_back("#define NoArmyUnits GoalsUnits");
        if (arrivals_left) out.push_back("#define ArrivalsLeft GoalsToCome");
    }
    return out;
}

// The car to bring's own Win() and Loose() in its lines, when the goals' runner is written: its conditions' slots.
void end_rules_calls(std::vector<std::string>& lines, const Mission& m) {
    const GoalSlots g = goal_slots(m);
    for (std::string& l : lines) {
        const size_t at = l.find_first_not_of(' ');
        if (at == std::string::npos) continue;
        if (l.compare(at, std::string::npos, "Win();") == 0) l = l.substr(0, at) + "GoalHit(" + std::to_string(g.car) + ");";
        else if (l.compare(at, std::string::npos, "Loose();") == 0)
            l = l.substr(0, at) + "GoalHit(" + std::to_string(g.car_lost >= 0 ? g.car_lost : 7) + ");";
    }
}

// The pumpkins sown (Mission settings' PUMPKINS YES, editor_mission.h) in main(), after TrainsTact() (the block
// "// <editor tact>"): at the first call, a map that holds pumpkins of its author's (or their seeds) starts with those
// and nothing is sown; else PUMPKINS_SOW are sown - mission 4's start, 4 for its 20 - by the game's own seeds: twice a
// second one seed (VID 548) is let fall from 80 over a random point of the map, 60 px or more from its edges and, on a
// map with water, where the ground and the ground 100 px round it lie over the water's level (a seed drifts a little
// as it falls); ai_default_event.lgc's F548_15 grows a pumpkin where it lands on the ground and bursts it where it
// lands on something, as with a pumpkin's own seeds. The place a pumpkin grows back at (F545_x, F545_y, F545_z, else
// 0, 0 before any was born) is set to the point first. It stops once PUMPKINS_SOW have grown, or after ten seeds a
// pumpkin. Lines "PUMPKINS: ..." in error.log say what it did.
std::vector<std::string> pumpkins_tact(const std::string& indent, bool water) {
    std::vector<std::string> lines = {
        "// the pumpkins sown (Mission settings' PUMPKINS YES, none placed) - written by the map editor",
        "if( pumpkin_sow<0 )",
        "{",
        "  pumpkin_sow=0;",
        "  if( !(GetVid(545,VID_COUNT)+GetVid(546,VID_COUNT)+GetVid(548,VID_COUNT)) )",
        "    pumpkin_sow=PUMPKINS_SOW;",
        "  Log(\"PUMPKINS: \"+itoa(GetVid(545,VID_COUNT))+\" placed, \"+itoa(pumpkin_sow)+\" to sow, limit \"+itoa(TYKVA_COUNT));",
        "}",
        "if( pumpkin_sow>0 && OneTimeInHalfSecond() )",
        "{",
        "  if( GetVid(545,VID_COUNT)>=pumpkin_sow || pumpkin_try>=pumpkin_sow*10 )",
        "  {",
        "    Log(\"PUMPKINS: \"+itoa(GetVid(545,VID_COUNT))+\" grown from \"+itoa(pumpkin_try)+\" seeds\");",
        "    pumpkin_sow=0;",
        "  }",
        "  else if( GetVid(545,VID_COUNT)+GetVid(548,VID_COUNT)<pumpkin_sow )",
        "  {",
        "    pumpkin_x=60+Random(MapSizeX()-120);",
        "    pumpkin_y=60+Random(MapSizeY()-120);",
        "    pumpkin_z=GetGroundZ(pumpkin_x,pumpkin_y);",
    };
    if (water)
        lines.push_back("    if( pumpkin_z>WATER_Z && GetGroundZ(pumpkin_x-100,pumpkin_y)>WATER_Z && GetGroundZ(pumpkin_x+100,pumpkin_y)>WATER_Z"
                        " && GetGroundZ(pumpkin_x,pumpkin_y-100)>WATER_Z && GetGroundZ(pumpkin_x,pumpkin_y+100)>WATER_Z )");
    else
        lines.push_back("    if( 1 )");
    const char* const rest[] = {
        "    {",
        "      pumpkin_try++;",
        "      F545_x=pumpkin_x;",
        "      F545_y=pumpkin_y+pumpkin_z;",
        "      F545_z=pumpkin_z;",
        "      CreateSprite(548,pumpkin_x,pumpkin_y+pumpkin_z+80,pumpkin_z+80,Random(255));",
        "    }",
        "  }",
        "}",
    };
    lines.insert(lines.end(), std::begin(rest), std::end(rest));
    for (std::string& l : lines) l = indent + l;
    return lines;
}

bool parse_patrol(const std::string& raw, TrainPatrol& out) {
    const std::string code = code_of(raw);
    const size_t at = code.find("PatrolEngine(FindNearestSprite(GETSPRITE_VID+");
    if (at == std::string::npos) return false;
    int r = 0;
    return std::sscanf(code.c_str() + at, "PatrolEngine(FindNearestSprite(GETSPRITE_VID+%d , %d , %d , %d ) , %d , %d )", &out.nvid,
                       &out.x, &out.y, &r, &out.to_x, &out.to_y) == 6;
}

// ---- the settings (the in-game window, editor_mission_panel.cpp; the test file) ----

// The settings' ids (editor_mission.h MissionSetting): the old dialog's boxes', which the test file's keys and
// apply_fields still use.
enum : int {
    IDC_TITLE = MS_TITLE, IDC_HEADER = MS_HEADER, IDC_MONEY = MS_MONEY, IDC_TIME = MS_TIME, IDC_RAIN = MS_RAIN, IDC_NUKE = MS_NUKE,
    IDC_LIMIT = MS_LIMIT, IDC_WAVES = MS_WAVES, IDC_TRAIN = MS_TRAIN, IDC_START = MS_START, IDC_QUEUE = MS_QUEUE,
    IDC_OBJECTIVES = MS_OBJECTIVES, IDC_WIN = MS_WIN, IDC_LOSE = MS_LOSE, IDC_BRIEF = MS_BRIEF, IDC_WEATHER = MS_WEATHER,
    IDC_MUSIC = MS_MUSIC, IDC_FLIES = MS_FLIES, IDC_FLY_COUNT = MS_FLY_COUNT, IDC_SIDE = MS_SIDE, IDC_FLOOD = MS_FLOOD,
    IDC_FLOOD_KIND = MS_FLOOD_KIND, IDC_FLOOD_FROM = MS_FLOOD_FROM, IDC_FLOOD_TO = MS_FLOOD_TO, IDC_FLOOD_START = MS_FLOOD_START,
    IDC_FLOOD_TIME = MS_FLOOD_TIME, IDC_FLOOD_REPEAT = MS_FLOOD_REPEAT, IDC_FLOOD_RAIN = MS_FLOOD_RAIN, IDC_FLOOD_TEXT = MS_FLOOD_TEXT,
    IDC_DELIVERY = MS_DELIVERY, IDC_DELIVERY_VID = MS_DELIVERY_VID, IDC_DELIVERY_X = MS_DELIVERY_X, IDC_DELIVERY_Y = MS_DELIVERY_Y,
    IDC_DELIVERY_RADIUS = MS_DELIVERY_RADIUS, IDC_DELIVERY_LOSE = MS_DELIVERY_LOSE, IDC_PUMPKINS = MS_PUMPKINS,
    IDC_PUMPKIN_LIMIT = MS_PUMPKIN_LIMIT, IDC_DELIVERY_EXIT = MS_DELIVERY_EXIT, IDC_DELIVERY_LX = MS_DELIVERY_LX,
    IDC_DELIVERY_LY = MS_DELIVERY_LY, IDC_DELIVERY_SHOW = MS_DELIVERY_SHOW, IDC_DELIVERY_DROP = MS_DELIVERY_DROP,
    IDC_END_BEAT = MS_END_BEAT, IDC_END_EVERYTHING = MS_END_EVERYTHING, IDC_END_WIN_ALL = MS_END_WIN_ALL,
    IDC_END_LOSE_ALL = MS_END_LOSE_ALL, IDC_GOALS_SHOWN = MS_GOALS_SHOWN, IDC_GOAL_BEAT = MS_GOAL_BEAT, IDC_GOAL_CAR = MS_GOAL_CAR,
    IDC_GOAL_EVERYTHING = MS_GOAL_EVERYTHING, IDC_GOAL_CAR_LOST = MS_GOAL_CAR_LOST, IDC_END_SURVIVE = MS_END_SURVIVE,
    IDC_GOAL_SURVIVE = MS_GOAL_SURVIVE, IDC_END_DESTROY_ALL = MS_END_DESTROY_ALL, IDC_GOAL_DESTROY_ALL = MS_GOAL_DESTROY_ALL,
    IDC_END_TARGETS = MS_END_TARGETS, IDC_GOAL_TARGETS = MS_GOAL_TARGETS, IDC_END_DEFEND = MS_END_DEFEND, IDC_GOAL_DEFEND = MS_GOAL_DEFEND,
    IDC_END_CAPTURE = MS_END_CAPTURE, IDC_GOAL_CAPTURE = MS_GOAL_CAPTURE,
    IDC_PVP = MS_PVP, IDC_PVP_MONEY = MS_PVP_MONEY, IDC_PVP_UNIT = MS_PVP_UNIT, IDC_PVP_LIMIT = MS_PVP_LIMIT,
    IDC_PVP_DELAY = MS_PVP_DELAY, IDC_VIEW = MS_VIEW, IDC_VIEW_X = MS_VIEW_X, IDC_VIEW_Y = MS_VIEW_Y,
    IDC_DAY_PART = MS_DAY_PART, IDC_DAY_FADE = MS_DAY_FADE
};
// The rising water's kinds of liquid: the sheets the editor lays, water_layers.h KINDS.
using FloodKind = water::Kind;
const FloodKind (&FLOOD_KINDS)[water::KIND_COUNT] = water::KINDS;
constexpr int FLOOD_MAX_Z = 400;   // the highest level of a flood (the editor's MAX_Z of the ground and objects)
// The authors' fliers over the map (environmenttact.lgc calls Muxi(MUXI_NVID, MUXI) of civil.lgc: while
// fewer than MUXI of the kind are there, one more comes in from beyond a map edge, army 2): none, the
// dragon-fly of missions 2, 3, 4, 8 and 9, the bird of 12, 13, 14 and 20, the winter hornet of 16-19.
// The field IDC_FLIES holds the VID (0 none), IDC_FLY_COUNT their number; written as MUXI and MUXI_NVID.
const int FLY_KINDS[] = {0, 268, 416, 422};
constexpr int FLY_MAX = 50;   // the missions have 2-20
// The line under the texts: what a save does with the script (`own`: the box "The editor writes the
// map's script" unticked).
std::wstring script_note(bool own) {
    if (own)
        return ui_wtext("MissionOwnScript", "The editor does not write this script: a save leaves the .lgc and the texts as they "
                                            "are, also under a new name. The settings here are only shown.");
    return g_managed ? ui_wtext("MissionManaged", "The texts are written in capitals, 44 characters a line, when the map is saved.")
                     : ui_wtext("MissionUnmanaged", "This script has no editor blocks: the settings are written when the map is "
                                                    "saved under a new name.");
}


std::wstring widen(const std::string& s) { return from_pack(s); }

std::wstring train_lines(const std::vector<EnemyTrain>& trains) {
    std::wstring out;
    for (const EnemyTrain& t : trains) {
        char line[128];
        const std::string type = type_name(t.type);
        if (t.patrol) std::snprintf(line, sizeof line, "%s %d %d %d %d", type.c_str(), t.x1, t.y1, t.x2, t.y2);
        else std::snprintf(line, sizeof line, "%s %d %d", type.c_str(), t.x1, t.y1);
        out += (out.empty() ? L"" : L"\r\n") + widen(line);
    }
    return out;
}

std::vector<std::string> words_of(const std::string& line) {
    std::vector<std::string> words;
    for (size_t a = 0; a < line.size();) {
        const size_t b = line.find_first_of(" \t,", a);
        const std::string w = line.substr(a, b == std::string::npos ? std::string::npos : b - a);
        if (!w.empty()) words.push_back(w);
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return words;
}

// The trains at the start of an edit box (type x y, or type x1 y1 x2 y2); false with the line in
// `error` when one cannot be read.
bool parse_trains(const std::wstring& text, std::vector<EnemyTrain>& out, std::string& error) {
    out.clear();
    int number = 0;
    for (const std::string& raw : split_lines(to_pack(text))) {
        ++number;
        const std::vector<std::string> words = words_of(trim(raw));
        if (words.empty()) continue;
        EnemyTrain t;
        if (!type_token(words[0], t.type)) {
            error = ui_printf(ui_format("ErrLineType", "line %d: an unknown train type"), number);
            return false;
        }
        std::vector<int> v;
        for (size_t i = 1; i < words.size(); ++i) {
            const int n = to_int(words[i], INT_MIN);
            if (n == INT_MIN) {
                error = ui_printf(ui_format("ErrLineNumber", "line %d: \"%s\" is not a number"), number, words[i].c_str());
                return false;
            }
            v.push_back(n);
        }
        if (v.size() == 4) {
            t.patrol = true;
            t.x1 = v[0];
            t.y1 = v[1];
            t.x2 = v[2];
            t.y2 = v[3];
        } else if (v.size() == 2) {
            t.x1 = v[0];
            t.y1 = v[1];
        } else {
            error = ui_printf(ui_format("ErrLineStart", "line %d: type x y, or type x1 y1 x2 y2"), number);
            return false;
        }
        out.push_back(t);
    }
    return true;
}

// The enemy's queue in the dialog: a line a train, "seconds train" with the train a type's name
// (light_gun ...) or its cars (5+20+20), then "x1 y1 x2 y2" for a patrol or "guard x y" for a post.
std::string cars_text(const std::vector<int>& cars) {
    std::string out;
    for (int c : cars) out += (out.empty() ? "" : "+") + std::to_string(c);
    return out;
}

std::string queue_train_name(const FactoryTrain& t) {   // as the dialog's line names it: a type or its cars
    std::string train = cars_text(t.cars);
    const std::string token = t.type >= 0 && t.cars == t.type_cars ? type_token_of(t.type) : "";
    if (starts_with(token, "ATT_")) train = type_name(token);
    for (const TrainTemplate& m : templates())
        if (token.empty() && m.cars == t.cars) train = type_name(type_token_of(m.type));
    return train;
}

bool parse_queue(const std::wstring& text, const std::vector<FactoryTrain>& was, std::vector<FactoryTrain>& out, std::string& error) {
    out.clear();
    int number = 0;
    for (const std::string& raw : split_lines(to_pack(text))) {
        ++number;
        const std::vector<std::string> words = words_of(trim(raw));
        if (words.empty()) continue;
        FactoryTrain t;
        t.time = to_int(words[0], -1);
        if (t.time <= 0) {
            error = ui_printf(ui_format("ErrLineSeconds", "line %d: the time in seconds first"), number);
            return false;
        }
        std::string token;
        if (words.size() > 1 && words[1].find('+') != std::string::npos) {   // its cars
            t.cars.clear();
            for (size_t a = 0; a <= words[1].size();) {
                const size_t b = words[1].find('+', a);
                const int v = to_int(words[1].substr(a, b == std::string::npos ? std::string::npos : b - a), -1);
                if (v <= 0) {
                    error = ui_printf(ui_format("ErrLineType", "line %d: an unknown train type"), number);
                    return false;
                }
                t.cars.push_back(v);
                if (b == std::string::npos) break;
                a = b + 1;
            }
        } else if (words.size() > 1 && type_token(words[1], token)) {
            t.type = type_number_of(token);
            Parsed none;
            t.cars = t.type_cars = template_cars(t.type, none);
            for (const FactoryTrain& w : was)   // a type of the map's own keeps its cars
                if (w.type == t.type && !w.type_cars.empty()) t.cars = t.type_cars = w.type_cars;
        } else {
            error = ui_printf(ui_format("ErrLineType", "line %d: an unknown train type"), number);
            return false;
        }
        size_t i = 2;
        if (i < words.size() && lstrcmpiA(words[i].c_str(), "guard") == 0) {
            t.task = TASK_GUARD;
            ++i;
        }
        std::vector<int> v;
        for (; i < words.size(); ++i) {
            const int n = to_int(words[i], INT_MIN);
            if (n == INT_MIN) {
                error = ui_printf(ui_format("ErrLineNumber", "line %d: \"%s\" is not a number"), number, words[i].c_str());
                return false;
            }
            v.push_back(n);
        }
        if (t.task == TASK_GUARD && v.size() == 2) {
            t.tx = v[0];
            t.ty = v[1];
        } else if (t.task != TASK_GUARD && v.size() == 4) {
            t.task = TASK_PATROL;
            t.tx = v[0];
            t.ty = v[1];
            t.tx2 = v[2];
            t.ty2 = v[3];
        } else if (!(t.task != TASK_GUARD && v.empty())) {
            error = ui_printf(ui_format("ErrLineQueue2", "line %d: seconds train, seconds train x1 y1 x2 y2 or seconds train guard x y"),
                              number);
            return false;
        }
        out.push_back(t);
    }
    return true;
}

std::wstring brief_text(const std::vector<std::wstring>& pages) {
    std::wstring out;
    for (size_t i = 0; i < pages.size(); ++i) out += (i ? L"\r\n---\r\n" : L"") + pages[i];
    return out;
}

std::vector<std::wstring> brief_pages(const std::wstring& text) {
    std::vector<std::wstring> pages(1);
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find(L'\n', start);
        std::wstring line = text.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line == L"---") pages.emplace_back();
        else pages.back() += (pages.back().empty() ? L"" : L"\r\n") + line;
        if (end == std::wstring::npos) break;
        start = end + 1;
    }
    pages.erase(std::remove_if(pages.begin(), pages.end(), [](const std::wstring& p) { return p.empty(); }), pages.end());
    return pages;
}

// The fliers as the script has them: the kind's VID (0 none: MUXI 0) and their number.
int mission_fly_count(const Mission& m) {
    auto it = m.settings.find("MUXI");
    return it == m.settings.end() ? 0 : (std::max)(0, to_int(it->second, 0));
}
int mission_fly_kind(const Mission& m) {
    auto it = m.settings.find("MUXI_NVID");
    return mission_fly_count(m) > 0 && it != m.settings.end() ? to_int(it->second, 0) : 0;
}

// What the dialog's boxes hold (by their ids), and the mission they make; an error message when
// a box cannot be read.
using Fields = std::map<int, std::wstring>;

std::string apply_fields(const Fields& f, Mission& n) {
    auto get = [&](int id) {
        auto it = f.find(id);
        return it == f.end() ? std::wstring() : it->second;
    };
    auto number = [&](int id, int& out) {
        const std::string v = trim(to_pack(get(id)));
        out = to_int(v, INT_MIN);
        return out != INT_MIN;
    };
    std::string error, trains;
    if (!titled_by_name()) {   // else the map's name, as they were
        n.title = get(IDC_TITLE);
        n.header = get(IDC_HEADER);
    }
    if (!number(IDC_MONEY, n.money)) error = ui_text("ErrMoney", "Money: a number");
    int time = 1;
    if (number(IDC_TIME, time)) n.daytime = (std::max)(1, (std::min)(4, time));
    int rain = 0, weather = 0;
    if (number(IDC_RAIN, rain)) n.rain = (std::max)(0, (std::min)(2, rain));
    if (f.count(IDC_WEATHER) && number(IDC_WEATHER, weather)) n.weather = (std::max)(0, (std::min)(4, weather));
    n.nuke = get(IDC_NUKE) == L"1";
    int side = 0;
    if (f.count(IDC_SIDE) && number(IDC_SIDE, side)) n.side = (std::max)(0, (std::min)(3, side));
    if (f.count(IDC_FLIES)) {   // none (MUXI 0, the kind as it was), or a kind and how many
        int kind = 0, count = 0;
        number(IDC_FLIES, kind);
        if (kind > 0 && (!number(IDC_FLY_COUNT, count) || count < 0 || count > FLY_MAX) && error.empty())
            error = ui_printf(ui_format("ErrFlies", "Fliers: a number from 0 to %d"), FLY_MAX);
        n.settings["MUXI"] = std::to_string(kind > 0 ? (std::max)(0, (std::min)(FLY_MAX, count)) : 0);
        if (kind > 0) n.settings["MUXI_NVID"] = std::to_string(kind);
    }
    if (f.count(IDC_MUSIC)) {   // the files, separated by commas; empty: no music
        std::vector<std::string> music;
        const std::string list = to_pack(get(IDC_MUSIC));
        for (size_t a = 0; a <= list.size();) {
            const size_t b = list.find(',', a);
            const std::string name = trim(list.substr(a, b == std::string::npos ? std::string::npos : b - a));
            if (!name.empty()) {
                if (music_name_ok(name)) music.push_back(name);
                else if (error.empty()) error = ui_text("ErrMusic", "Music: a file of the music folder (.ogg)");
            }
            if (b == std::string::npos) break;
            a = b + 1;
        }
        if (music.size() > static_cast<size_t>(MUSIC_MAX) && error.empty())
            error = ui_printf(ui_format("ErrMusicMany", "Music: at most %d files"), MUSIC_MAX);
        n.music = music;
    }
    if (f.count(IDC_FLOOD)) {   // the rising water: its numbers are read only when it is on
        Flood w = n.flood;
        w.on = get(IDC_FLOOD) == L"1";
        int kind = w.nvid;
        if (number(IDC_FLOOD_KIND, kind) &&
            std::any_of(std::begin(FLOOD_KINDS), std::end(FLOOD_KINDS), [&](const FloodKind& k) { return k.nvid == kind; }))
            w.nvid = kind;
        w.repeat = get(IDC_FLOOD_REPEAT) == L"1";
        w.rain = get(IDC_FLOOD_RAIN) == L"1";
        w.text = get(IDC_FLOOD_TEXT);
        if (w.on) {
            int from = 0, to = 0, start = 0, rise = 0;
            if ((!number(IDC_FLOOD_FROM, from) || !number(IDC_FLOOD_TO, to) || from < 0 || to > FLOOD_MAX_Z || to <= from) &&
                error.empty())
                error = ui_printf(ui_format("ErrFlood", "Rising water: the end level above the start level (levels 0-%d)"), FLOOD_MAX_Z);
            if ((!number(IDC_FLOOD_START, start) || !number(IDC_FLOOD_TIME, rise) || start < 0 || rise < 1) && error.empty())
                error = ui_text("ErrFloodTime", "Rising water: the times in seconds, it rises for 1 s at least");
            w.from = from;
            w.to = to;
            w.start = start;
            w.time = rise;
        }
        n.flood = w;
    }
    if (f.count(IDC_DELIVERY)) {   // a car to bring: on without a place is kept (the save writes it once it has one)
        Delivery d = n.delivery;
        d.on = get(IDC_DELIVERY) == L"1";
        d.lose = get(IDC_DELIVERY_LOSE) != L"0";
        if (f.count(IDC_DELIVERY_EXIT)) d.exit = get(IDC_DELIVERY_EXIT) == L"1";
        if (f.count(IDC_DELIVERY_SHOW)) d.show = get(IDC_DELIVERY_SHOW) == L"1";
        if (f.count(IDC_DELIVERY_DROP)) d.drop = get(IDC_DELIVERY_DROP) == L"1";
        int vid = d.nvid, x = d.x, y = d.y, r = d.radius, lx = d.lx, ly = d.ly;
        if (f.count(IDC_DELIVERY_LX) && f.count(IDC_DELIVERY_LY) && (!number(IDC_DELIVERY_LX, lx) || !number(IDC_DELIVERY_LY, ly)) &&
            error.empty())
            error = ui_text("ErrDeliveryExit", "A car to bring: its exit, a line out of the map");
        if (d.on && (!number(IDC_DELIVERY_VID, vid) || vid <= 0 || vid > 2047) && error.empty())
            error = ui_text("ErrDeliveryVid", "A car to bring: pick the kind of car");
        if ((!number(IDC_DELIVERY_X, x) || !number(IDC_DELIVERY_Y, y) || x < 0 || y < 0) && error.empty())
            error = ui_text("ErrDeliveryPlace", "A car to bring: its place, a point of the map");
        if ((!number(IDC_DELIVERY_RADIUS, r) || r < DELIVERY_MIN_R || r > DELIVERY_MAX_R) && error.empty())
            error = ui_printf(ui_format("ErrDeliveryRadius", "A car to bring: within %d-%d px of its place"), DELIVERY_MIN_R, DELIVERY_MAX_R);
        d.nvid = vid;
        d.x = x;
        d.y = y;
        d.radius = r;
        d.lx = lx;
        d.ly = ly;
        n.delivery = d;
    }
    if (f.count(IDC_END_BEAT) || f.count(IDC_END_SURVIVE) || f.count(IDC_END_DESTROY_ALL) || f.count(IDC_END_TARGETS) ||
        f.count(IDC_END_DEFEND) || f.count(IDC_END_CAPTURE)) {   // how the mission ends: switches, ANY / ALL, the goals shown
        EndRules e = n.end;                                        // and their sentences
        if (f.count(IDC_END_BEAT)) e.beat = get(IDC_END_BEAT) != L"0";
        int survive = e.survive;
        if (f.count(IDC_END_SURVIVE) && number(IDC_END_SURVIVE, survive)) e.survive = (std::max)(0, (std::min)(SURVIVE_MAX, survive));
        int kind = e.destroy_all;
        if (f.count(IDC_END_DESTROY_ALL) && number(IDC_END_DESTROY_ALL, kind)) e.destroy_all = (std::max)(0, kind);
        auto how_many = [](int n) { return n >= TARGETS_ALL ? TARGETS_ALL : (std::max)(0, (std::min)(TARGETS_MAX, n)); };
        int targets = e.targets, defend = e.defend;
        if (f.count(IDC_END_TARGETS) && number(IDC_END_TARGETS, targets)) e.targets = how_many(targets);
        if (f.count(IDC_END_DEFEND) && number(IDC_END_DEFEND, defend)) e.defend = how_many(defend);
        int capture = e.capture;
        if (f.count(IDC_END_CAPTURE) && number(IDC_END_CAPTURE, capture))
            e.capture = capture >= TARGETS_ALL ? TARGETS_ALL : (std::max)(0, (std::min)(CAPTURE_MAX, capture));
        if (f.count(IDC_END_EVERYTHING)) e.everything = get(IDC_END_EVERYTHING) != L"0";
        if (f.count(IDC_END_WIN_ALL)) e.win_all = get(IDC_END_WIN_ALL) == L"1";
        if (f.count(IDC_END_LOSE_ALL)) e.lose_all = get(IDC_END_LOSE_ALL) == L"1";
        int shown = e.shown;
        if (f.count(IDC_GOALS_SHOWN) && number(IDC_GOALS_SHOWN, shown)) e.shown = (std::max)(0, (std::min)(2, shown));
        const int goals[GOAL_KINDS] = {IDC_GOAL_BEAT, IDC_GOAL_CAR, IDC_GOAL_EVERYTHING, IDC_GOAL_CAR_LOST, IDC_GOAL_SURVIVE,
                                       IDC_GOAL_DESTROY_ALL, IDC_GOAL_TARGETS, IDC_GOAL_DEFEND, IDC_GOAL_CAPTURE};
        for (int i = 0; i < GOAL_KINDS; ++i)
            if (f.count(goals[i])) {   // one line, no quotes nor backslashes (it is a string of the script)
                std::wstring t = get(goals[i]);
                for (wchar_t& c : t)
                    if (c == L'"' || c == L'\\' || c == L'\r' || c == L'\n') c = L' ';
                e.goal[i] = from_pack(trim(to_pack(t)));
            }
        n.end = e;
    }
    if (f.count(IDC_PUMPKINS)) {   // the pumpkins: YES / NO, the limit kept within 1..PUMPKINS_MAX (no refusal)
        n.pumpkins = get(IDC_PUMPKINS) != L"0";
        int limit = n.pumpkin_limit;
        if (number(IDC_PUMPKIN_LIMIT, limit)) n.pumpkin_limit = (std::max)(1, (std::min)(PUMPKINS_MAX, limit));
    }
    if (f.count(IDC_PVP)) {   // a match map (MULTIPLAYER): the money, the ticked units and their limits
        const bool was = n.pvp.on;
        n.pvp.on = get(IDC_PVP) != L"0";
        int money = n.pvp.money;
        if (f.count(IDC_PVP_MONEY) && number(IDC_PVP_MONEY, money))
            n.pvp.money = (std::max)(0, (std::min)(PVP_MONEY_MAX, money));
        else if (n.pvp.on && f.count(IDC_PVP_MONEY) && error.empty())
            error = ui_text("ErrPvpMoney", "Start money: a number");
        for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
            if (f.count(IDC_PVP_UNIT + i)) n.pvp.units[i] = get(IDC_PVP_UNIT + i) != L"0";
            int limit = n.pvp.limits[i];
            if (f.count(IDC_PVP_LIMIT + i) && number(IDC_PVP_LIMIT + i, limit))
                n.pvp.limits[i] = (std::max)(0, (std::min)(PVP_LIMIT_MAX, limit));
            int delay = n.pvp.delays[i];
            if (f.count(IDC_PVP_DELAY + i) && number(IDC_PVP_DELAY + i, delay))
                n.pvp.delays[i] = (std::max)(0, (std::min)(PVP_DELAY_MAX, delay));
        }
        if (n.pvp.on && !was && !n.pvp.chosen) {   // the first YES: the player's factories' units (held level)
            const std::vector<int> units = edit_player_factory_units();
            for (int i = 0; i < PVP_UNIT_COUNT; ++i)
                n.pvp.units[i] = units.empty() || std::find(units.begin(), units.end(), PVP_UNIT_VIDS[i]) != units.end();
            n.pvp.chosen = true;
        }
    }
    if (f.count(IDC_VIEW)) {   // where the view starts: none, or the map maker's point (a point of the map)
        n.view = get(IDC_VIEW) == L"1";
        int x = n.view_x, y = n.view_y;
        if (n.view && (!number(IDC_VIEW_X, x) || !number(IDC_VIEW_Y, y) || x < 0 || y < 0) && error.empty())
            error = ui_text("ErrView", "Start view: a point of the map");
        n.view_x = x;
        n.view_y = y;
    }
    {   // EACH LASTS sets the four parts (unchanged, a script's own four stay as they are) and CHANGE OF LIGHT the light's
        // change, each within its range (no refusal); once either changed, the light's change is at most half a part
        bool changed = false;
        int part = 0, fade = 0;
        const bool asked = (f.count(IDC_DAY_PART) && number(IDC_DAY_PART, part) && part != day_seconds(n.day_part[0], DAY_PART_MS)) ||
                           (f.count(IDC_DAY_FADE) && number(IDC_DAY_FADE, fade) && fade != day_seconds(n.day_fade, DAY_FADE_MS));
        if (n.day_own && asked && error.empty())
            error = ui_text("ErrDayOwn", "The day's length is set in the map's own script code: change it there");
        if (!n.day_own && f.count(IDC_DAY_PART) && number(IDC_DAY_PART, part) && part != day_seconds(n.day_part[0], DAY_PART_MS)) {
            part = (std::max)(DAY_PART_MIN, (std::min)(DAY_PART_MAX, part));
            for (std::string& d : n.day_part) d = day_ms_of(part, DAY_PART_MS);
            changed = true;
        }
        if (!n.day_own && f.count(IDC_DAY_FADE) && number(IDC_DAY_FADE, fade) && fade != day_seconds(n.day_fade, DAY_FADE_MS)) {
            n.day_fade = day_ms_of((std::max)(DAY_FADE_MIN, (std::min)(DAY_FADE_MAX, fade)), DAY_FADE_MS);
            changed = true;
        }
        if (changed) {
            int shortest = DAY_PART_MAX;
            for (const std::string& d : n.day_part) shortest = (std::min)(shortest, day_seconds(d, DAY_PART_MS));
            if (day_seconds(n.day_fade, DAY_FADE_MS) * 2 > shortest) n.day_fade = day_ms_of(shortest / 2, DAY_FADE_MS);
        }
    }
    if (!number(IDC_LIMIT, n.factories.ai.limit) && error.empty()) error = ui_text("ErrAttackers", "Enemy attackers at once: a number");
    if (f.count(IDC_WAVES)) {   // a map whose arrivals the editor runs has the Arrivals panel instead
        if (!number(IDC_WAVES, n.reinforcements) && error.empty()) error = ui_text("ErrWaves", "Reinforcement waves: a number");
        n.train = to_pack(get(IDC_TRAIN));
    }
    if (error.empty() && !parse_trains(get(IDC_START), n.start, trains))
        error = ui_printf(ui_format("ErrStartTrains", "Enemy trains at the start, %s"), trains.c_str());
    // the plan is the factories' panels' (the dialog shows it); a test file's "queue:" lines are the
    // enemy's entries, each once at its time (the other factories' entries stay)
    const std::vector<FactoryTrain> was = n.factories.queue;
    std::vector<FactoryTrain> enemy;
    if (error.empty() && f.count(IDC_QUEUE)) {
        if (!parse_queue(get(IDC_QUEUE), was, enemy, trains))
            error = ui_printf(ui_format("ErrQueue", "Enemy trains from its factory, %s"), trains.c_str());
        for (const FactoryTrain& t : was)
            if (t.factory || t.fx || t.fy) enemy.push_back(t);
        n.factories.queue = enemy;
    }
    int patrols = 0;
    for (const EnemyTrain& t : n.start) patrols += t.patrol;
    for (const FactoryTrain& t : n.factories.queue) patrols += t.task == TASK_PATROL;
    if (error.empty() && patrols > PATROLS) error = ui_text("ErrPatrols", "At most ten patrolling trains (ATA_PATROL0 ... 9)");
    n.objectives = get(IDC_OBJECTIVES);
    n.win = get(IDC_WIN);
    n.lose = get(IDC_LOSE);
    n.brief = brief_pages(get(IDC_BRIEF));
    if (ascii_upper(n.title, 24).empty() && error.empty()) error = ui_text("ErrTitle", "The title of the map");
    return error;
}

// The music list: "a.ogg, b.ogg" (the test files' and the fields' form).
std::string music_list(const std::vector<std::string>& music) {
    std::string out;
    for (const std::string& name : music) out += (out.empty() ? "" : ", ") + name;
    return out;
}

// The rising water as the window and a test file start with it: the mission's, or - not set yet - over the map's
// own sheet (the first kind it has, at its level), 30 levels up.
Flood flood_shown(const Mission& m) {
    Flood f = m.flood;
    if (f.on) return f;
    for (const FloodKind& k : FLOOD_KINDS)
        if (map_water_level(k.nvid) >= 0) {
            f.nvid = k.nvid;
            f.from = map_water_level(k.nvid);
            f.to = (std::min)(FLOOD_MAX_Z, f.from + 30);
            break;
        }
    return f;
}

// The settings as the window shows them and a test file starts from (the old dialog's boxes).
Fields current_fields() {
    const Mission& s = g_mission;
    Fields f = {{IDC_TITLE, s.title},
            {IDC_HEADER, s.header},
            {IDC_MONEY, std::to_wstring(s.money)},
            {IDC_TIME, std::to_wstring(s.daytime)},
            {IDC_RAIN, std::to_wstring(s.rain)},
            {IDC_WEATHER, std::to_wstring(s.weather)},
            {IDC_NUKE, s.nuke ? L"1" : L"0"},
            {IDC_SIDE, std::to_wstring(s.side)},
            {IDC_FLIES, std::to_wstring(mission_fly_kind(s))},
            {IDC_FLY_COUNT, std::to_wstring(mission_fly_count(s))},
            {IDC_MUSIC, widen(music_list(s.music))},
            {IDC_LIMIT, std::to_wstring(s.factories.ai.limit)},
            {IDC_WAVES, std::to_wstring(s.reinforcements)},
            {IDC_TRAIN, widen(s.train)},
            {IDC_START, train_lines(s.start)},
            {IDC_OBJECTIVES, s.objectives},
            {IDC_WIN, s.win},
            {IDC_LOSE, s.lose},
            {IDC_BRIEF, brief_text(s.brief)}};
    if (g_arrivals.on) {   // the Arrivals panel has them
        f.erase(IDC_WAVES);
        f.erase(IDC_TRAIN);
    }
    const Flood w = flood_shown(s);   // the rising water
    f[IDC_FLOOD] = w.on ? L"1" : L"0";
    f[IDC_FLOOD_KIND] = std::to_wstring(w.nvid);
    f[IDC_FLOOD_FROM] = std::to_wstring(w.from);
    f[IDC_FLOOD_TO] = std::to_wstring(w.to);
    f[IDC_FLOOD_START] = std::to_wstring(w.start);
    f[IDC_FLOOD_TIME] = std::to_wstring(w.time);
    f[IDC_FLOOD_REPEAT] = w.repeat ? L"1" : L"0";
    f[IDC_FLOOD_RAIN] = w.rain ? L"1" : L"0";
    f[IDC_FLOOD_TEXT] = w.text;
    const Delivery& d = s.delivery;   // a car to bring
    f[IDC_DELIVERY] = d.on ? L"1" : L"0";
    f[IDC_DELIVERY_VID] = std::to_wstring(d.nvid);
    f[IDC_DELIVERY_X] = std::to_wstring(d.x);
    f[IDC_DELIVERY_Y] = std::to_wstring(d.y);
    f[IDC_DELIVERY_RADIUS] = std::to_wstring(d.radius);
    f[IDC_DELIVERY_LOSE] = d.lose ? L"1" : L"0";
    f[IDC_DELIVERY_EXIT] = d.exit ? L"1" : L"0";
    f[IDC_DELIVERY_LX] = std::to_wstring(d.lx);
    f[IDC_DELIVERY_LY] = std::to_wstring(d.ly);
    f[IDC_DELIVERY_SHOW] = d.show ? L"1" : L"0";
    f[IDC_DELIVERY_DROP] = d.drop ? L"1" : L"0";
    const EndRules& e = s.end;   // how the mission ends
    f[IDC_END_BEAT] = e.beat ? L"1" : L"0";
    f[IDC_END_EVERYTHING] = e.everything ? L"1" : L"0";
    f[IDC_END_WIN_ALL] = e.win_all ? L"1" : L"0";
    f[IDC_END_LOSE_ALL] = e.lose_all ? L"1" : L"0";
    f[IDC_GOALS_SHOWN] = std::to_wstring(e.shown);
    f[IDC_GOAL_BEAT] = e.goal[GOAL_BEAT];
    f[IDC_GOAL_CAR] = e.goal[GOAL_CAR];
    f[IDC_GOAL_EVERYTHING] = e.goal[GOAL_EVERYTHING];
    f[IDC_GOAL_CAR_LOST] = e.goal[GOAL_CAR_LOST];
    f[IDC_END_SURVIVE] = std::to_wstring(e.survive);
    f[IDC_GOAL_SURVIVE] = e.goal[GOAL_SURVIVE];
    f[IDC_END_DESTROY_ALL] = std::to_wstring(e.destroy_all);
    f[IDC_GOAL_DESTROY_ALL] = e.goal[GOAL_DESTROY_ALL];
    f[IDC_END_TARGETS] = std::to_wstring(e.targets);
    f[IDC_GOAL_TARGETS] = e.goal[GOAL_TARGETS];
    f[IDC_END_DEFEND] = std::to_wstring(e.defend);
    f[IDC_GOAL_DEFEND] = e.goal[GOAL_DEFEND];
    f[IDC_END_CAPTURE] = std::to_wstring(e.capture);
    f[IDC_GOAL_CAPTURE] = e.goal[GOAL_CAPTURE];
    f[IDC_PUMPKINS] = s.pumpkins ? L"1" : L"0";   // the pumpkins
    f[IDC_PUMPKIN_LIMIT] = std::to_wstring(s.pumpkin_limit);
    f[IDC_PVP] = s.pvp.on ? L"1" : L"0";   // a match map (MULTIPLAYER)
    f[IDC_PVP_MONEY] = std::to_wstring(s.pvp.money);
    for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
        f[IDC_PVP_UNIT + i] = s.pvp.units[i] ? L"1" : L"0";
        f[IDC_PVP_LIMIT + i] = std::to_wstring(s.pvp.limits[i]);
        f[IDC_PVP_DELAY + i] = std::to_wstring(s.pvp.delays[i]);
    }
    f[IDC_VIEW] = s.view ? L"1" : L"0";   // where the view starts
    f[IDC_VIEW_X] = std::to_wstring(s.view_x);
    f[IDC_VIEW_Y] = std::to_wstring(s.view_y);
    f[IDC_DAY_PART] = std::to_wstring(day_seconds(s.day_part[0], DAY_PART_MS));   // the day's parts (the first's)
    f[IDC_DAY_FADE] = std::to_wstring(day_seconds(s.day_fade, DAY_FADE_MS));
    return f;
}

}  // namespace

bool mission_start_view(int& x, int& y) {
    x = g_mission.view_x;
    y = g_mission.view_y;
    return g_mission.view;
}

// ---- Mission settings: the in-game window (editor_mission_panel.cpp) ----

MissionValues mission_values() { return current_fields(); }

std::string mission_day_parts_shown() {
    const auto shown = [](const std::string& ms) {
        if (!ms.empty() && to_int(ms, -1) <= 0) return std::string("?");
        const int s = day_seconds(ms, DAY_PART_MS);
        return ui_printf("%d:%02d", s / 60, s % 60);
    };
    const std::string* d = g_mission.day_part;
    if (d[1] == d[0] && d[2] == d[0] && d[3] == d[0]) return shown(d[0]);
    return shown(d[0]) + "/" + shown(d[1]) + "/" + shown(d[2]) + "/" + shown(d[3]);
}

// The loaded level held (editor_level_loaded, after hold_level): an author's own match map's units are its
// factories' of army 0 (taken once, as the first YES takes them); the settings as loaded are kept for the
// save (only a change is written into an author's own script, mission_save).
void mission_pvp_defaults() {
    if (g_mission.pvp.on && !g_mission.pvp.chosen) {
        const std::vector<int> units = edit_player_factory_units();
        for (int i = 0; i < PVP_UNIT_COUNT; ++i)
            g_mission.pvp.units[i] = units.empty() || std::find(units.begin(), units.end(), PVP_UNIT_VIDS[i]) != units.end();
        g_mission.pvp.chosen = true;
    }
    g_pvp_loaded = g_mission.pvp;
    g_pvp_loaded_valid = true;
}

// Before the map is written (editor.cpp save_map): an author's own match map (no editor blocks) carries its
// match units as the build lists of its factories of armies 0 and 1 in the map itself, so the page's ticks
// are the factories' lists and nothing is duplicated into its script for them (its own match branch stays).
void mission_pvp_bake() {
    if (g_managed || g_own_script || !g_pvp_loaded_valid || g_map.empty()) return;
    const Pvp& eff = g_mission.pvp.on ? g_mission.pvp : g_pvp_loaded;   // turned off: back to the loaded units
    if (!eff.on) return;
    if (read_file(script_of(g_map)).find("PvpInit();") == std::string::npos) return;   // no match branch to give them to
    std::vector<int> vids;
    for (int i = 0; i < PVP_UNIT_COUNT; ++i)
        if (eff.units[i] && !eff.delays[i]) vids.push_back(PVP_UNIT_VIDS[i]);   // the delayed ones come in the match (below)
    if (g_pvp_baked_valid && vids == g_pvp_baked) return;
    edit_match_factory_units(vids);
    g_pvp_baked = vids;
    g_pvp_baked_valid = true;
    patch::log("mission: the factories' unit lists set to the match units for this save (armies 0 and 1)");
}

std::wstring mission_value(int setting) {
    const Fields f = current_fields();
    const auto it = f.find(setting);
    return it == f.end() ? std::wstring() : it->second;
}

// The values given over the ones now, read as the old dialog's OK read its boxes (apply_fields: the same
// numbers, choices, lists and messages); taken only when nothing is wrong.
std::string mission_change(const MissionValues& values, std::string* english) {
    Fields f = current_fields();
    for (const auto& v : values) f[v.first] = v.second;
    Mission n = g_mission;
    const std::string error = apply_fields(f, n);
    if (english) {
        const bool was = ui_english(true);
        Mission e = g_mission;
        *english = apply_fields(f, e);
        ui_english(was);
    }
    if (!error.empty()) return error;
    // MATCH MAP switched on: where the map will stand with HOST GAME (lan.cpp - in its list once saved, or why not)
    if (n.pvp.on && !g_mission.pvp.on) {
        const std::string note = match_map_switch_note(g_map);
        if (!note.empty()) edit_message_line(note);
    }
    g_mission = n;
    return "";
}

bool mission_titled_by_name() { return titled_by_name(); }

void mission_set_own_script(bool own) {
    if (own != g_own_script) patch::log("mission: the editor %s the script from the next save", own ? "no longer writes" : "writes");
    g_own_script = own;
}

std::wstring mission_script_note(bool own) { return script_note(own); }
std::string mission_type_name(const std::string& token) { return type_name(token); }
std::string mission_type_token(int type) { return type_token_of(type); }
int mission_type_number(const std::string& token) { return type_number_of(token); }
std::wstring mission_start_text(const std::vector<EnemyTrain>& trains) { return train_lines(trains); }
Flood mission_flood_shown() { return flood_shown(g_mission); }

// A step of the editor's history keeps the settings before and after it: the whole Mission (its factories' AI
// knobs too) and whether the editor writes the script.
namespace {
struct SettingsState {
    Mission mission;
    bool own_script;
};
}  // namespace

std::shared_ptr<const void> mission_settings_state() { return std::make_shared<SettingsState>(SettingsState{g_mission, g_own_script}); }

void mission_settings_restore(const std::shared_ptr<const void>& state) {
    if (!state) return;
    const SettingsState& s = *static_cast<const SettingsState*>(state.get());
    g_mission = s.mission;
    g_own_script = s.own_script;
}

// The script's start trains (editor_edit.cpp's CONVERT makes trains of the map of them; the history
// keeps them), and the cars of a train type as this map's script has them (its own this_trainNN,
// else the authors').
std::vector<EnemyTrain>& mission_start() { return g_mission.start; }
std::vector<int> mission_type_cars(const std::string& type) { return template_cars(type_number_of(type), g_parsed); }
std::vector<PushLine>& mission_push_lines() { return g_lines; }
const std::vector<TrainPatrol>& mission_patrols() { return g_patrols; }
const std::vector<PushLine>& mission_script_push_lines() { return g_script_lines; }
std::vector<WallPoints>& mission_view_walls() { return g_walls; }
const std::vector<WallPoints>& mission_script_view_walls() { return g_script_walls; }
std::string view_wall_value(const WallPoints& wall) {
    std::string s = "\"";
    for (size_t i = 0; i < wall.size(); ++i)
        s += (i ? ";" : "") + std::to_string(wall[i].x) + "," + std::to_string(wall[i].y);
    return s + "\"";
}
// The settings and push lines are written on a save: the script has the blocks and is not the author's own.
bool mission_managed() { return g_managed && !g_own_script; }
bool mission_own_script() { return g_own_script; }
int mission_player_side() { return g_mission.side; }
int mission_daytime() { return g_mission.daytime; }
std::vector<EnemyTrainMark> mission_enemy_trains() {
    std::vector<EnemyTrainMark> out;
    for (const EnemyTrain& t : g_mission.start) out.push_back({type_name(t.type), t.time, t.patrol, t.x1, t.y1, t.x2, t.y2});
    for (const FactoryTrain& t : g_mission.factories.queue)   // the enemy's plan; a guard is marked at its factory, like an attack
        if (!t.factory && !(t.fx || t.fy)) out.push_back({queue_train_name(t), t.time, t.task == TASK_PATROL, t.tx, t.ty, t.tx2, t.ty2});
    return out;
}

// The first line of the map's own scripts (every .lgc of its folder) whose code names the number 750 - a script that finds
// or changes a 750 region by its VID -, "file:line", empty none (changes.md 546: TO TILES's question says it, a 750 made
// tiles is no 750 for such a script). The game's shared scripts are not the map's: daynight.lgc's rain treats a 750 and a
// 752 the same.
std::string mission_script_names_750() {
    if (g_map.empty()) return {};
    const std::string dir = folder_of(g_map);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir.empty() ? std::string("*.lgc") : dir + "\\*.lgc").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return {};
    auto word = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; };
    std::string found;
    do {
        const std::vector<std::string> lines = split_lines(read_file(dir.empty() ? fd.cFileName : dir + "\\" + fd.cFileName));
        for (size_t i = 0; i < lines.size() && found.empty(); ++i) {
            const std::string code = lines[i].substr(0, lines[i].find("//"));
            for (size_t p = code.find("750"); p != std::string::npos && found.empty(); p = code.find("750", p + 1))
                if (!(p > 0 && word(code[p - 1])) && !(p + 3 < code.size() && word(code[p + 3])))
                    found = std::string(fd.cFileName) + ":" + std::to_string(i + 1);
        }
    } while (found.empty() && FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

void mission_load(const std::string& map) {
    g_mission = Mission();
    g_lines.clear();
    g_script_lines.clear();
    g_walls.clear();
    g_script_walls.clear();
    g_script_wall_numbers.clear();
    g_patrols.clear();
    g_map = map;
    const std::string text = read_file(script_of(map));
    const std::vector<std::string> lines = split_lines(text);
    const Blocks b = find_blocks(lines);
    g_managed = b.found();
    g_own_script = std::any_of(lines.begin(), lines.end(), own_mark);
    Parsed p, outside;   // outside: the defines out of the editor's block (the day's length set by hand there)
    std::map<long, WallPoints> walls, script_walls;   // by the define's number, as view_walls.cpp orders them
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const bool in_block = i > b.open && i < b.close, in_main = i > b.main_open && i < b.main_close;
        if (!g_managed || in_block) parse_line(lines[i], p);
        else parse_line(lines[i], outside);
        long wall_index = 0;
        WallPoints wall;
        if (parse_view_wall(lines[i], wall_index, wall)) (g_managed && in_block ? walls : script_walls)[wall_index] = wall;
        PushLine l;
        if (trim(lines[i]).rfind("//", 0) != 0 && parse_push_line(lines[i], l))
            (g_managed && in_main ? g_lines : g_script_lines).push_back(l);
        TrainPatrol t;
        if (g_managed && in_main && trim(lines[i]).rfind("//", 0) != 0 && parse_patrol(lines[i], t)) g_patrols.push_back(t);
    }
    for (auto& w : walls) g_walls.push_back(std::move(w.second));
    for (auto& w : script_walls) {
        g_script_wall_numbers.push_back(w.first);
        g_script_walls.push_back(std::move(w.second));
    }
    if (!g_walls.empty() || !g_script_walls.empty())
        patch::log("mission: %u view walls of the editor, %u of the script", static_cast<unsigned>(g_walls.size()),
                   static_cast<unsigned>(g_script_walls.size()));
    kind_colour_load(lines, g_managed ? b.main_open : -1, g_managed ? b.main_close : -1, map);
    // a type of the script's own outside the block (an author's above "// <editor>", author_types): there before the
    // mission is read, so a plan or an arrival of that type has its cars - read after it, the plan had a lone
    // locomotive and the next save gave it a number of the editor's (580, kuro81)
    const std::map<int, std::vector<int>> authors = author_types(lines, b);
    for (const std::string& line : lines)
        if (starts_with(trim(line), "int this_train")) {
            Parsed own;
            parse_line(line, own);
            for (const auto& a : own.arrays)
                if (!p.arrays.count(a.first) && authors.count(to_int(a.first.substr(10)))) p.arrays[a.first] = a.second;
        }
    g_mission = read_mission(p, g_managed, map);
    {   // the day's length set in the script's own code, out of the editor's block: shown, never written again
        const char* const names[5] = {"TIME1", "TIME2", "TIME3", "TIME4", "TIME_CHANGE"};
        std::string own;
        for (const char* name : names)
            if (g_managed && outside.defines.count(name)) {
                const std::string v = trim(outside.defines.at(name));
                if (name[4] == '_') g_mission.day_fade = v;
                else g_mission.day_part[name[4] - '1'] = v;
                own += std::string(own.empty() ? "" : ", ") + name + " " + v;
            }
        g_mission.day_own = !own.empty();
        if (g_mission.day_own)
            patch::log("mission: the day's length is the script's own (%s) - EACH LASTS and CHANGE OF LIGHT show it and write nothing",
                       own.c_str());
    }
    g_pvp_loaded_valid = false;   // taken by mission_pvp_defaults once the level is held
    g_pvp_baked_valid = false;
    if (g_own_script && !p.defines.count("TYKVA_COUNT")) g_mission.pumpkins = true;   // the author's own script: the game's 20
    g_parsed = p;
    for (const std::string& line : lines) {   // a type the script defines outside the block (POLIGON's)
        const std::string t = trim(line);
        if (starts_with(t, "int this_train")) {
            Parsed own;
            parse_line(line, own);
            for (const auto& a : own.arrays)
                if (!g_parsed.arrays.count(a.first)) g_parsed.arrays[a.first] = a.second;
        }
    }
    read_orders(p, g_patrols);
    g_arrivals = ArrivalsState();
    g_arrivals.on = g_managed && b.arrivals();
    g_arrivals.waves = g_mission.reinforcements;
    if (g_arrivals.on) read_arrivals(p, g_arrivals);
    g_arrivals_refusal = !g_managed ? 1 : !g_arrivals.on && (b.trains_tact < 0 || b.header < 0) ? 2 : 0;
    if (g_mission.flood.on) {
        const Flood& f = g_mission.flood;
        patch::log("mission: rising water read - VID %d from level %d to %d, %d s after the start, over %d s%s%s%s", f.nvid, f.from, f.to,
                   f.start, f.time, f.repeat ? ", again and again" : "", f.rain ? ", with rain" : "", f.text.empty() ? "" : ", a warning");
    }
    if (g_mission.delivery.on && g_mission.delivery.exit)
        patch::log("mission: a car to bring read - VID %d out through the exit %d,%d - %d,%d%s%s", g_mission.delivery.nvid,
                   g_mission.delivery.x, g_mission.delivery.y, g_mission.delivery.lx, g_mission.delivery.ly,
                   g_mission.delivery.lose ? ", lost with the last of them" : "", g_mission.delivery.show ? ", shown" : "");
    else if (g_mission.delivery.on)
        patch::log("mission: a car to bring read - VID %d to %d,%d within %d px%s%s", g_mission.delivery.nvid, g_mission.delivery.x,
                   g_mission.delivery.y, g_mission.delivery.radius, g_mission.delivery.lose ? ", lost with the last of them" : "",
                   g_mission.delivery.show ? ", shown" : "");
    if (g_mission.view) patch::log("mission: the view starts at %d,%d (its middle)", g_mission.view_x, g_mission.view_y);
    patch::log("mission: %s (%s) - %s%s, %u push lines of the editor, %u of the script, %u start trains, %u in the queue, %s",
               script_of(map).c_str(), file_stamp(text).c_str(), g_managed ? "an editor mission" : "no editor blocks",
               g_own_script ? " - the author's own script, the editor writes nothing into it" : "",
               static_cast<unsigned>(g_lines.size()), static_cast<unsigned>(g_script_lines.size()),
               static_cast<unsigned>(g_mission.start.size()), static_cast<unsigned>(g_mission.factories.queue.size()),
               g_arrivals.on ? ui_printf("%u arrivals", static_cast<unsigned>(g_arrivals.list.size())).c_str()
                             : "the authors' reinforcement");
}

// Check the track (editor_edit.cpp, 580): a train type the map's script declares twice - its own line and the editor's
// block, as an editor before 580 saved kuro74 (the game does not start such a script) - and a list of the script's own
// with a number the editor gives (this editor leaves it alone, an older one's save declares it again). The first said in
// the status line, all in LocoFix.log; how many.
int mission_check_types() {
    if (g_map.empty()) return 0;
    const std::vector<std::string> lines = split_lines(read_file(script_of(g_map)));
    const Blocks b = find_blocks(lines);
    if (!b.found()) return 0;
    Parsed block;
    for (int i = b.open + 1; i < b.close; ++i) parse_line(lines[i], block);
    int twice = -1, editors = -1, n = 0;
    for (const auto& a : author_types(lines, b)) {
        if (block.arrays.count("this_train" + std::to_string(a.first))) {
            patch::log("edit: check the track: the script declares this_train%d twice - its own line and the editor's", a.first);
            if (twice < 0) twice = a.first;
        } else if (train_types::editor_gives(a.first)) {
            patch::log("edit: check the track: the script's own this_train%d is a number the editor gives - an older editor's save "
                       "declares it again", a.first);
            if (editors < 0) editors = a.first;
        } else {
            continue;
        }
        ++n;
    }
    if (twice >= 0)
        edit_message_built([&] {
            return ui_printf(ui_format("MsgCheckTypeTwice", "check the track: the script declares this_train%d twice (its own line and an "
                                                            "older editor's) - the map does not start; save it: the editor's train "
                                                            "gets another number"),
                             twice);
        });
    else if (editors >= 0)
        edit_message_built([&] {
            return ui_printf(ui_format("MsgCheckTypeEditors", "check the track: the script's own this_train%d has a number the editor "
                                                              "gives its trains - an older editor's save declares it twice; the authors' "
                                                              "numbers are 81-84, 86-88, 91-94, 96-98"),
                             editors);
        });
    return n;
}

ArrivalsState& mission_arrivals() { return g_arrivals; }
FactoryState& mission_factories() { return g_mission.factories; }
int mission_reinforcement_waves() { return g_mission.reinforcements; }
int mission_waves_in_play() { return g_arrivals.on ? g_arrivals.waves : g_mission.reinforcements; }
// game/maps/script/reinforcement.lgc.patch keeps the pirates' small engine only in a script that defines
// CUSTOM_MAP (every script with the editor's blocks: the editor writes it; else as the script reads)
// and has no waves - not a campaign mission or a map folder of another script opened as it is - and
// there only one that stands on the map (editor_edit.cpp: reinforcement_marker).
bool mission_keeps_pirate_engines() {
    return (g_managed || g_parsed.defines.count("CUSTOM_MAP")) && mission_waves_in_play() < 1;
}
std::vector<int> mission_reinforcement_train() {
    std::vector<int> cars;
    for (size_t a = 0; a <= g_mission.train.size();) {
        const size_t b = g_mission.train.find(',', a);
        const int v = to_int(g_mission.train.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (v > 0) cars.push_back(v);
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return cars;
}
std::string mission_arrivals_refusal() {
    if (g_own_script && !g_arrivals.on)   // CONVERT would take the point locomotives away and write no arrivals
        return ui_text("ArrOwnScript", "THE EDITOR DOES NOT WRITE THIS MAP'S SCRIPT (MISSION SETTINGS)");
    if (g_arrivals.on || !g_arrivals_refusal) return "";
    return g_arrivals_refusal == 1 ? ui_text("ArrNoBlocks", "THIS MAP'S SCRIPT HAS NO EDITOR BLOCKS (A CAMPAIGN MISSION): SAVE "
                                                            "THE MAP UNDER A NEW NAME FIRST")
                                   : ui_text("ArrNoTact", "THIS SCRIPT'S MAIN() HAS NO LINE TRAINSTACT(); TO CALL THE ARRIVALS "
                                                          "FROM");
}
const std::vector<TrainTemplate>& mission_train_templates() { return templates(); }
const Flood& mission_flood() { return g_mission.flood; }
const Delivery& mission_delivery() { return g_mission.delivery; }
const EndRules& mission_end_rules() { return g_mission.end; }
std::string mission_goal_sentence(int kind) { return goal_sentence(g_mission, kind); }

// The authors' trains as the game's scripts have them, for the panels' TEMPLATE... lists: every
// int this_trainNN[] of maps\script\TrainsTactDeclares.lgc (with the name of the ATT_ define before
// it) and every one the missions redefine before including it (maps\lNN\lNN.lgc, lines that are
// not comments), the cars in the authors' order, each composition once per type. Read once.
const std::vector<AuthorTrain>& mission_author_trains() {
    static std::vector<AuthorTrain> list;
    static bool read = false;
    if (read) return list;
    read = true;
    std::map<int, std::string> names;   // type -> ATT_ name of TrainsTactDeclares.lgc
    auto scan = [&](const std::string& path, int mission) {
        std::string last_define;
        for (const std::string& raw : split_lines(read_file(path))) {
            const std::string line = trim(raw);
            if (starts_with(line, "//")) continue;
            if (starts_with(line, "#define ATT_")) {
                std::string rest = trim(line.substr(8));
                last_define = rest.substr(0, rest.find_first_of(" \t"));
                continue;
            }
            if (!starts_with(line, "int this_train")) continue;
            const size_t open = line.find('{'), close = line.find('}');
            const int type = to_int(line.substr(14, line.find('[') - 14), -1);
            if (open == std::string::npos || close == std::string::npos || type < 0) continue;
            std::vector<int> cars;
            std::string item;
            for (size_t k = open + 1; k <= close; ++k) {
                const char c = line[k];
                if (c == ',' || c == '}') {
                    const int v = to_int(trim(item), 0);
                    item.clear();
                    if (v <= 0) break;
                    cars.push_back(v);
                } else {
                    item += c;
                }
            }
            if (cars.empty()) continue;
            if (mission == 0 && !last_define.empty()) names[type] = last_define;
            const bool known = std::any_of(list.begin(), list.end(), [&](const AuthorTrain& t) { return t.type == type && t.cars == cars; });
            if (!known) list.push_back({type, mission, cars, ""});
        }
    };
    scan("maps\\script\\TrainsTactDeclares.lgc", 0);
    for (int m = 1; m <= 20; ++m) {
        char path[48];
        std::snprintf(path, sizeof path, "maps\\l%02d\\l%02d.lgc", m, m);
        scan(path, m);
    }
    for (AuthorTrain& t : list) t.att = names.count(t.type) ? names[t.type] : type_token_of(t.type);
    std::stable_sort(list.begin(), list.end(), [](const AuthorTrain& a, const AuthorTrain& b) {
        return a.type != b.type ? a.type < b.type : a.mission < b.mission;
    });
    patch::log("mission: %u trains of the authors (TrainsTactDeclares.lgc and the missions)", static_cast<unsigned>(list.size()));
    return list;
}

// The name a panel shows for an authors' train: the template's text (Tpl... of the ATT_ name, as
// TplLightGun for ATT_LIGHT_GUN), "(MISSION n)" for a mission's own.
std::string mission_author_train_name(const AuthorTrain& t) {
    std::string key = "Tpl", english;
    bool up = true;
    for (char c : t.att.substr(starts_with(t.att, "ATT_") ? 4 : 0)) {
        if (c == '_') {
            up = true;
            english += ' ';
            continue;
        }
        key += up ? c : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        english += c;
        up = false;
    }
    static const std::map<std::string, std::string> SAME = {
        {"TplKamikazeUnit", "TplBrander"}, {"TplHuyachilo0", "TplSuperRocket"}, {"TplHuyachilo1", "TplSuperMortar"}};
    for (size_t k = key.find("Mortair"); k != std::string::npos; k = key.find("Mortair")) key.replace(k, 7, "Mortar");
    if (key == "Tpl79") key = "TplDeffenceH";   // a mission's own: ATT_DEFFENCE_H has no this_train79 in the declares
    auto same = SAME.find(key);
    if (same != SAME.end()) key = same->second;
    // the authors' English words for the kinds (MORTAIR, AIR, FIRE, DESANT) as the templates name them
    for (const TrainTemplate& m : templates())
        if (key == m.key) english = m.english;
    const std::string name = ui_text(key.c_str(), english.c_str());
    if (t.mission == 0) return name;
    return ui_printf(ui_format("TplMission", "%s (MISSION %d)"), name.c_str(), t.mission);
}

void mission_ai_use(int& patrols, int& posts, int& start_trains, int& queue_trains, int* order_posts) {
    patrols = posts = 0;
    std::set<std::pair<int, int>> taken;   // the queue's and the arrivals' posts' points
    for (const EnemyTrain& t : g_mission.start) patrols += t.patrol;
    for (const FactoryTrain& t : g_mission.factories.queue)
        if (!t.factory && !(t.fx || t.fy)) {   // the enemy's plan
            patrols += t.task == TASK_PATROL;
            posts += t.task == TASK_GUARD;
            if (t.task == TASK_GUARD) taken.insert({t.tx, t.ty});
        }
    for (const Arrival& a : g_arrivals.list)
        if (ai_army(a.army)) {
            patrols += a.task == TASK_PATROL;
            posts += a.task == TASK_GUARD;
            if (a.task == TASK_GUARD) taken.insert({a.tx, a.ty});
        }
    // the enemy trains' orders (OrdersTact) and their plans' steps (637): a point already a post takes none more, and one
    // past the tenth is the runner's guard (settings_block's post), so they are counted apart - `posts` stays the ones
    // that attack past the tenth
    std::set<std::pair<int, int>> own;
    if (g_arrivals.on)
        for (const TrainPatrol& o : edit_train_patrols())
            if (ai_army(o.army)) {
                patrols += o.task == TASK_PATROL;
                if (o.task == TASK_GUARD && !taken.count({o.to_x, o.to_y})) own.insert({o.to_x, o.to_y});
                for (const PlanStep& s : o.plan.steps)
                    if (s.task == TASK_GUARD && !taken.count({s.x, s.y})) own.insert({s.x, s.y});
            }
    if (order_posts) *order_posts = static_cast<int>(own.size());
    start_trains = static_cast<int>(g_mission.start.size());
    queue_trains = 0;   // a wave each, an entry without end as many as the AI leads
    for (const FactoryTrain& t : g_mission.factories.queue)
        if (!t.factory && !(t.fx || t.fy)) queue_trains += t.times > 0 ? t.times : 16;
}

// The conditions, in the runner's numbers (MissionIf).
const std::vector<Condition>& mission_conditions() {
    static const std::vector<Condition> list = {
        {IF_NONE, "ArrIfNone", "ALWAYS", false, 0, 0, true},
        {IF_NO_TRAIN, "ArrIfNoTrain", "THE PLAYER HAS NO TRAIN", false, 0, 0, true},
        {IF_FEW_TRAINS, "ArrIfFewTrains", "THE PLAYER HAS FEWER TRAINS THAN", true, 2, 1, true},
        {IF_MANY_TRAINS, "ArrIfManyTrains", "THE PLAYER HAS MORE TRAINS THAN", true, 3, 1, true},
        {IF_FEW_UNITS, "ArrIfFewUnits", "THE PLAYER HAS FEWER UNITS THAN", true, 10, 1, true},
        {IF_NO_FACTORY, "ArrIfNoFactory", "THE PLAYER HAS NO FACTORY", false, 0, 0, true},
        {IF_NEUTRAL_FACTORY, "ArrIfNeutralFactory", "A NEUTRAL FACTORY STANDS", false, 0, 0, true},
        {IF_ENEMY_FEW_TRAINS, "ArrIfEnemyFewTrains", "THE ENEMY HAS FEWER TRAINS THAN", true, 2, 1, true},
        {IF_FEW_ATTACKERS, "ArrIfFewAttackers", "FEWER ENEMY ATTACKERS THAN", true, 1, 1, true},
        {IF_MONEY, "ArrIfMoney", "THE PLAYER PAYS", true, 300, 50, false},
        {IF_CAMPAIGN, "ArrIfCampaign", "NO TRAIN, A NEUTRAL FACTORY", false, 0, 0, true},
        {IF_OWN_FACTORY, "ArrIfOwnFactory", "NO TRAIN, A FACTORY OF ITS OWN", false, 0, 0, false},
        {IF_CARGO_DROPPED, "ArrIfCargoDropped", "THE CARGO IS DROPPED", false, 0, 0, false},
        {IF_TRIGGER, "ArrIfTrigger", "TRIGGER", true, 1, 1, true},
        {IF_LEVEL, "ArrIfLevel", "THE LEVEL IS AT LEAST", true, 2, 1, true},
    };
    return list;
}

std::string level_word(int level) {
    return level <= 1 ? ui_text("LevelEasy", "EASY") : level == 2 ? ui_text("LevelNormal", "NORMAL") : ui_text("LevelHard", "HARD");
}

// By its code (the list is in the panels' order: a later code may stand beside its kin); an unknown
// code is ALWAYS.
const Condition& mission_condition(int code) {
    const std::vector<Condition>& list = mission_conditions();
    for (const Condition& c : list)
        if (c.code == code) return c;
    return list.front();
}

bool Arrival::operator==(const Arrival& o) const {
    return army == o.army && cars == o.cars && x == o.x && y == o.y && z == o.z && entry == o.entry && first == o.first &&
           every == o.every && times == o.times && cond == o.cond && cond_n == o.cond_n && earlier == o.earlier &&
           task == o.task && tx == o.tx && ty == o.ty && tz == o.tz && tx2 == o.tx2 && ty2 == o.ty2 && raid == o.raid &&
           message == o.message && radius == o.radius && from_point == o.from_point && target == o.target;
}

// The runner's fights (editor-mission.md "Attacks, guards and targets of the arrivals"): what is the AI's stays the AI's
// - the enemy's attack from the entry, guard and patrol -, and a choice without its point or target is written as
// before (the others' stay, the enemy attacks).
int arrival_fight_task(const Arrival& a) {
    const bool point = a.tx || a.ty;
    switch (a.task) {
    case TASK_TARGET: return a.target && point ? -4 : 0;
    case TASK_ATTACK: return a.from_point && point ? -9 : !ai_army(a.army) ? -6 : 0;
    case TASK_GUARD: return !ai_army(a.army) && point ? -7 : 0;
    case TASK_DRIVE: return ai_army(a.army) && point ? -2 : 0;
    default: return 0;
    }
}


// The author's own script saved with `map`: written only when it is not there byte for byte as the
// map's own (`from`'s script; a save in place: its own) with the mark - a save under a new name or Run the
// level's copy gets it unchanged, the save that unticks the box adds the mark line and nothing else. No
// block, no title or header, no text is written; the custom maps page reads the map's name as always.
static void own_script_save(const std::string& map, const std::string& from) {
    const std::string script = script_of(map);
    std::string source = from.empty() ? std::string() : read_file(script_of(from));
    if (source.empty()) source = read_file(script);
    if (source.empty()) {
        patch::log("mission: no script for %s - the author's own script is not there", map.c_str());
        return;
    }
    const std::string data = with_own_mark(source);
    if (exists(script) && read_file(script) == data) {
        patch::log("mission: %s left as it is (%s) - the author's own script, the editor writes nothing into it", script.c_str(),
                   file_stamp(data).c_str());
    } else if (write_file(script, data)) {
        patch::log("mission: %s %s (%s) - the author's own script, nothing else written into it", script.c_str(),
                   data == source ? ("copied unchanged from " + script_of(from)).c_str() : "given the line \"// <editor off>\"",
                   file_stamp(data).c_str());
    }
    g_map = map;
    if (!editor_unsaved_map(map)) custom_maps_list();
}

static std::string g_save_note;   // mission_save_note
// A message of mission_save: the status line's (a Run's copy keeps it), and the save's own line (editor.cpp's
// "saved as ..." and the SAVED box), which is written after mission_save and took the status line's place - such a
// message was never seen (the stage's check of 569, 2026-12-22).
void save_message(const char* key, const char* english) {
    edit_message_text(key, english);
    g_save_note += std::string(g_save_note.empty() ? "" : " - ") + ui_text(key, english);
}
std::string mission_save_note() { return g_save_note; }

// A custom map whose script has no editor blocks (an author's own game, as LocoSnake): the script and its settings
// stay the author's, but Mission settings' texts - OBJECTIVES, WIN, LOSS and the briefing's pages - are files of
// their own, and a save writes those that changed into the files the script names (as they were read), when they
// lie in the map's folder. Before, they were dropped and the map opened again with the old ones.
void texts_into_own_files(const std::string& map) {
    if (own_name(map).empty()) return;   // the campaign, POLIGON, the template, the editor's scratch: as before
    const std::string folder = folder_of(map) + "\\";
    int written = 0;
    auto put = [&](const std::string& path, const std::wstring& text, const char* what) {
        if (path.empty() || read_text(path) == text) return;
        if (path.size() <= folder.size() || _strnicmp(path.c_str(), folder.c_str(), folder.size()) != 0 ||
            path.find("..") != std::string::npos) {
            patch::log("mission: %s is not in the map's folder - its %s not written", path.c_str(), what);
            return;
        }
        if (write_file(language_file(path), text_file(text))) ++written;
    };
    put(g_mission.objectives_file, g_mission.objectives, "objectives");
    put(g_mission.win_file, g_mission.win, "win text");
    put(g_mission.lose_file, g_mission.lose, "loss text");
    if (g_mission.brief.size() == g_mission.brief_files.size()) {
        for (size_t i = 0; i < g_mission.brief.size(); ++i) put(g_mission.brief_files[i], g_mission.brief[i], "briefing page");
    } else {
        patch::log("mission: %s - the briefing has %u pages, its list %u files: the briefing is not written", map.c_str(),
                   static_cast<unsigned>(g_mission.brief.size()), static_cast<unsigned>(g_mission.brief_files.size()));
    }
    if (written) patch::log("mission: %s has no editor blocks - %d of its texts written", script_of(map).c_str(), written);
}

void mission_save(const std::string& map, const std::string& from) {
    g_save_note.clear();
    // a mine's chance is rolled by the editor's block of main() (mine_block): a script the editor does not write
    // (the author's own, a campaign mission's) has none - the map's mines are then always there, which is said
    auto mines_not_written = [&](const char* why) {
        if (const int n = map_mine_chances(); n > 0) {
            patch::log("mission: %s - the chances of %d mines are not written", why, n);
            save_message("MsgMinesNotWritten",
                              "saved without the mines' chances: the editor does not write this map's script - its mines are always there");
        }
    };
    // the triggers are the editor's block of the script too (triggers_block): on a script it does not write nothing
    // sets them off - what waits for one stays as it is in play (one that appears never comes), which is said
    auto triggers_not_written = [&](const char* why) {
        if (trigger_mark::sources().empty() && trigger_mark::changes(0).empty()) return;
        patch::log("mission: %s - its triggers are not written", why);
        save_message("MsgTriggersOwnScript", "saved without the triggers: the editor does not write this map's script - what waits for "
                                                  "one stays as it is (one that appears never comes)");
    };
    // the wholes (citadel, Charybdis, fly nest, crusher, Scylla) work on any map - maps\script\wholes.lgc runs them
    // where the map's script does not (wholes.cpp), beside l04's and l18's citadels and crushers too -, but a kind
    // l06's own code works (Charybdis, the nests, Scylla) is all left to it, which is said
    auto wholes_left_to_script = [&](const std::string& script) {
        unsigned editor = 0, authors = 0;
        wholes_script_kinds(script, editor, authors);
        std::string names;
        for (int k = 0; k < wholes_kind_count(); ++k) {
            const int host = wholes_kind_host(k);
            if (!((authors & ~editor) >> k & 1u) || !wholes_kind_left_to_authors(k) || map_objects_of(host) == 0) continue;
            const char* name = object_name(host);
            names += (names.empty() ? "" : ", ") + std::string(name ? name : "?");
        }
        if (names.empty()) return;
        patch::log("mission: %s works its own %s - the editor's rules of those are not run", script.c_str(), names.c_str());
        g_save_note += std::string(g_save_note.empty() ? "" : " - ") + edit_wholes_line(names);
    };
    // ON LEVELS is the editor's line of main() (push_block): on a script it does not write those objects are there on
    // every level, which is said
    auto levels_not_written = [&](const char* why) {
        if (trigger_mark::leveled().empty()) return;
        patch::log("mission: %s - its ON LEVELS are not written", why);
        save_message("MsgLevelsOwnScript", "saved without ON LEVELS: the editor does not write this map's script - those objects are there on every level");
    };
    if (g_own_script) {
        own_script_save(map, from);
        mines_not_written("the author's own script");
        triggers_not_written("the author's own script");
        levels_not_written("the author's own script");
        wholes_left_to_script(script_of(map));
        return;
    }
    const std::string script = script_of(map);
    if (!exists(script)) {
        // a new map: the script of the map it comes from when that is an editor mission, else
        // the template's, which gets the old script's settings and push lines
        std::string base, origin = script_of(g_map);
        if (g_managed) base = read_file(script_of(g_map));
        if (base.empty()) base = template_read(origin = TEMPLATE_SCRIPT);
        if (base.empty()) base = read_file(origin = script_of(g_map));
        if (base.empty() || !write_file(script, base)) {
            patch::log("mission: no script for %s", map.c_str());
            return;
        }
        if (!g_managed) {
            for (const PushLine& l : g_script_lines)
                if (std::find(g_lines.begin(), g_lines.end(), l) == g_lines.end()) g_lines.push_back(l);
            g_script_lines.clear();
            for (const WallPoints& w : g_script_walls) g_walls.push_back(w);   // the view walls the same way
            g_script_walls.clear();
            g_script_wall_numbers.clear();
        }
        patch::log("mission: %s made from %s", script.c_str(), origin.c_str());
    }
    // the box ticked again: the mark goes, the rest as before
    const std::string disk = read_file(script), text = without_own_mark(disk);
    if (text != disk) patch::log("mission: %s - the line \"// <editor off>\" taken out, the editor writes the script", script.c_str());
    std::vector<std::string> lines = split_lines(text);
    const Blocks b = find_blocks(lines);
    if (!b.found()) {
        mines_not_written("no editor blocks");
        triggers_not_written("no editor blocks");
        levels_not_written("no editor blocks");
        wholes_left_to_script(script);
        texts_into_own_files(map);   // its texts are files of their own: those changed are written
        // only its title and header lines follow the map's name - and, when its match settings changed, they
        // are written into the author's script in place (pvp_into_own_script: the money define and the limits lines)
        std::string result = own_name(map).empty() ? text : custom_map_retitled(text, own_name(map));
        const bool pvp_changed = g_pvp_loaded_valid && !(g_mission.pvp == g_pvp_loaded);
        bool pvp_applied = false;
        if (pvp_changed) {
            const std::string applied = pvp_into_own_script(result, g_mission.pvp, g_pvp_loaded);
            if (!applied.empty()) {
                result = applied;
                pvp_applied = true;
            } else {
                patch::log("mission: %s has no editor blocks, its match settings are not written", script.c_str());
                save_message("MsgPvpNotWritten", "saved without the match rules: the script has no header.lgc include, or no MenuEnd line - see the editor log");
            }
        }
        if (!pvp_changed) patch::log("mission: %s has no editor blocks, its settings are not written", script.c_str());
        if (result != disk && write_file(script, result)) {
            if (pvp_applied) patch::log("mission: %s - its match rules written into its own script (the money define and the <editor pvp limits> lines)", script.c_str());
            else if (result != text) patch::log("mission: %s retitled after its name", script.c_str());
        }
        g_managed = false;
        g_map = map;
        return;
    }
    // a custom map has one name: its title (the custom maps page) and the briefing's header (the Esc
    // menu's first page) are its name in capitals, on every save - under a new name (Save as, the
    // new map's first save) or its own (a map saved before with another title gets its name now).
    // POLIGON, the template and the campaign keep their own; Run the level's copy keeps the map's.
    if (!own_name(map).empty()) g_mission.title = g_mission.header = from_pack(custom_map_name_title(own_name(map)));
    // the blocks anew: each one's lines after its first marker up to its last (main()'s keep the
    // indentation of their marker); a map converted to arrivals gets their two blocks, the runner
    // after header.lgc's line and its call after TrainsTact();
    auto indent_of = [&](int i) { return lines[i].substr(0, lines[i].find_first_not_of(" \t")); };
    if (b.arrivals() && !g_arrivals.on) {   // a new map on the template's script (it runs arrivals)
        g_arrivals.on = true;
        g_arrivals.waves = g_mission.reinforcements;
    }
    // what is written: a script that lost its TrainsTact(); (edited outside the editor) cannot run
    // the arrivals - they are not written, but the editor keeps them and says so
    ArrivalsState arrivals = g_arrivals;
    if (arrivals.on && !b.arrivals() && !(b.header >= 0 && b.trains_tact > b.header)) {
        patch::log("mission: %s has no TrainsTact(); after header.lgc - its arrivals are not written", script.c_str());
        save_message("MsgArrivalsNotWritten", "saved without the arrivals, limits and later units: the script has no TrainsTact();");
        arrivals.on = false;
    }
    struct Splice {
        int after, resume;   // the lines up to `after` stay, then `lines`, then from `resume` on
        std::vector<std::string> lines;
    };
    // the factories as they stand; a deleted one's units are not written
    Mission written = g_mission;
    written.factories.unlocks = edit_place_unlocks(g_mission.factories.unlocks);
    {   // the plans: the enemy's, and those of a factory that stands and is not the enemy's (its army)
        const std::vector<int> armies = edit_place_plans(g_mission.factories.queue);
        written.factories.queue.clear();
        for (size_t i = 0; i < armies.size(); ++i)
            if (armies[i] >= 0) {
                written.factories.queue.push_back(g_mission.factories.queue[i]);
                written.plan_armies.push_back(armies[i]);
            }
    }
    // ON LEVELS: the call in main()'s block, the extern's line in the triggers' block (after header.lgc's line)
    const size_t leveled = trigger_mark::leveled().size();
    const bool levels = leveled > 0 && b.header >= 0;
    if (leveled && !levels) {
        patch::log("mission: %s has no header.lgc line - its ON LEVELS are not written", script.c_str());
        save_message("MsgLevelsNotWritten", "saved without ON LEVELS: the script has no header.lgc line - those objects are there on every level");
    } else if (levels) {
        patch::log("mission: %u object(s) there only from a level up (ON LEVELS) written", static_cast<unsigned>(leveled));
    }
    std::vector<std::string> full;   // the trains no type number was left for (settings_block)
    std::vector<Splice> splices = {{b.open, b.close, settings_block(written, arrivals, map, author_types(lines, b), full)},
                                   {b.main_open, b.main_close, push_block(indent_of(b.main_open), levels)}};
    // main()'s block after TrainsTact(): the arrivals' call and the rising water (flood_tact); a map that runs no
    // arrivals gets the block for the water alone, and keeps it (emptied) when the water is taken away
    const bool tact_block = b.tact_open >= 0 && b.tact_close > b.tact_open;
    const bool delivery = delivery_placed(g_mission.delivery);   // a car to bring, with its place
    const bool can_tact = tact_block || (b.header >= 0 && b.trains_tact > b.header);
    const bool pumpkins = g_mission.pumpkins;   // their sowing at the start (pumpkins_tact)
    // the triggers (triggers_block): their block after header.lgc's line - first among the splices there, so it stays
    // above an arrivals' block put in at the same line -, emptied (its markers kept) when the map has none left; a map
    // that never had one gets nothing
    const std::vector<trigger_mark::Source> trig_list = trigger_mark::sources();
    const bool triggers = !trig_list.empty() && can_tact && b.header >= 0;
    const bool triggers_there = b.triggers_open >= 0 && b.triggers_close > b.triggers_open;
    // a map with ON LEVELS and no trigger: the block has the extern's line alone
    const std::vector<std::string> levels_only = {TRIGGER_FIRE_EXTERN};
    if (triggers_there)
        splices.push_back({b.triggers_open, b.triggers_close, triggers ? triggers_block(trig_list) : levels ? levels_only : std::vector<std::string>{}});
    else if (triggers || levels) {
        std::vector<std::string> block{TRIGGERS_OPEN};
        const std::vector<std::string> body = triggers ? triggers_block(trig_list) : levels_only;
        block.insert(block.end(), body.begin(), body.end());
        block.push_back(TRIGGERS_CLOSE);
        splices.push_back({b.header, b.header + 1, block});
    }
    if (!trig_list.empty() && !triggers) {
        patch::log("mission: %s has no TrainsTact(); after header.lgc - its triggers are not written", script.c_str());
        save_message("MsgTriggersNotWritten", "saved without the triggers: the script has no TrainsTact(); after header.lgc");
    } else if (triggers) {
        patch::log("mission: %u trigger(s) written, %u object(s) wait for one", static_cast<unsigned>(trig_list.size()),
                   static_cast<unsigned>(trigger_mark::changes(0).size()));
    }
    // a match on a script with its own match branch (sandbox's #ifdef PVP: PvpTact(); MenuEnd(); ... return;) never
    // reaches the tact's block above: the triggers' call goes right after that branch's PvpTact() as well, in its
    // markers (emptied when the map has no trigger left); the editor's own match function has it already (pvp_runner),
    // and returns before the script's branch, so no tact runs it twice
    if (b.pvp_trig_open >= 0 && b.pvp_trig_close > b.pvp_trig_open) {
        splices.push_back({b.pvp_trig_open, b.pvp_trig_close,
                           triggers ? std::vector<std::string>{indent_of(b.pvp_trig_open) + "TriggersTact();   // the triggers in a match"}
                                    : std::vector<std::string>{}});
    } else if (triggers && b.own_pvp_tact >= 0) {
        const std::string ind = indent_of(b.own_pvp_tact);
        splices.push_back({b.own_pvp_tact, b.own_pvp_tact + 1,
                           {ind + "// <editor pvp triggers> - written by the map editor when the map is saved",
                            ind + "TriggersTact();   // the triggers in a match", ind + "// </editor pvp triggers>"}});
    }
    {   // an object waiting for a trigger the map does not have: it stays as it is in play (one that appears never comes)
        int orphans = 0;
        for (uint8_t* o : trigger_mark::changes(0)) {
            const int t = trigger_mark::get(o).trigger;
            if (std::none_of(trig_list.begin(), trig_list.end(), [t](const trigger_mark::Source& s) { return s.mark.trigger == t; }))
                ++orphans;
        }
        if (orphans) {
            patch::log("mission: %d object(s) wait for a trigger the map does not have", orphans);
            save_message("MsgTriggerOrphans", "saved: an object waits for a trigger the map does not have - in play it stays as it is (one that appears never comes)");
        }
    }
    // how the mission ends (goals_block): when not as the game always had it, and always on a map with a table of
    // the armies - there the script's own two questions are answered by the roles
    // A map of the editor's fight rules (FACTIONS: every map the editor saved) or with a table of its own: "the
    // enemy" of the template's test is every army the player must beat by the roles (armies.lgc ArmyIsEnemy), not
    // army 1 alone - on Detour the pirates stood while the red army's last building fell and the mission was won.
    std::istringstream table_text(text);
    const ArmyMapRules map_rules = army_rules_read(table_text);
    const bool roles = map_rules.table || map_rules.factions;
    const bool arrivals_left = arrivals.on || text.find("ArrivalsLeft(int army)") != std::string::npos;
    const bool goals = (end_rules_written(g_mission.end) || roles) && can_tact;
    auto tact = [&](const std::string& indent) {
        std::vector<std::string> lines;
        if (goals) lines.push_back(indent + "GoalsTact();   // how the mission ends - first: the conditions opened");
        if (triggers) lines.push_back(indent + "TriggersTact();   // the triggers (the <editor triggers> block)");
        if (arrivals.on) lines.push_back(indent + "ArrivalsTact();");
        if (g_mission.flood.on) {
            const std::vector<std::string> water = flood_tact(indent);
            lines.insert(lines.end(), water.begin(), water.end());
        }
        if (delivery) {
            std::vector<std::string> car = delivery_tact(indent, g_mission.delivery.exit, g_mission.delivery.drop);
            if (goals) end_rules_calls(car, g_mission);
            lines.insert(lines.end(), car.begin(), car.end());
        }
        if (pumpkins) {
            const std::vector<std::string> sow = pumpkins_tact(indent, g_mission.flood.on || map_water_z() >= 0);
            lines.insert(lines.end(), sow.begin(), sow.end());
        }
        return lines;
    };
    if (delivery && !can_tact) {
        patch::log("mission: %s has no TrainsTact(); after header.lgc - its car to bring is not written", script.c_str());
        save_message("MsgDeliveryNotWritten", "saved without the car to bring: the script has no TrainsTact();");
    } else if (g_mission.delivery.on && !delivery) {
        patch::log("mission: the car to bring has no place yet - not written");
        save_message("MsgDeliveryNoPlace", "saved without the car to bring: pick its place first (Mission settings, TRANSPORT)");
    }
    for (const auto& [on, kind, key, english] :   // a targets' condition with no target marked: never met / never happens
         {std::make_tuple(g_mission.end.targets != 0, target_mark::DESTROY, "MsgTargetsNone",
                          "saved: DESTROY THE TARGETS has no target marked - it is never met (WIN CONDITIONS: TAKE THE SELECTED)"),
          std::make_tuple(g_mission.end.defend != 0, target_mark::DEFEND, "MsgDefendNone",
                          "saved: THE TARGETS LOST has no target marked - it never happens (WIN CONDITIONS: TAKE THE SELECTED)")})
        if (on && target_mark::list(kind).empty()) {
            patch::log("mission: %s", english);
            save_message(key, english);
        }
    if (end_rules_written(g_mission.end) && !can_tact) {
        patch::log("mission: %s has no TrainsTact(); after header.lgc - its win conditions are not written", script.c_str());
        save_message("MsgGoalsNotWritten", "saved without the win conditions: the script has no TrainsTact();");
    }
    if (pumpkins && !can_tact)
        patch::log("mission: %s has no TrainsTact(); after header.lgc - no pumpkins are sown on it", script.c_str());
    if (g_mission.flood.on && !can_tact) {
        patch::log("mission: %s has no TrainsTact(); after header.lgc - its rising water is not written", script.c_str());
        save_message("MsgFloodNotWritten", "saved without the rising water: the script has no TrainsTact();");
    }
    if (const int ways = edit_push_lines_no_way()) {
        patch::log("mission: %d push line(s) with no way between their ends - the game leaves them out", ways);
        save_message("MsgPushNoWay", "saved: a push line with no way along the track is left out by the game - see Check the track");
    }
    if (arrivals.on) {
        int left = 0;
        for (size_t i = 0; i < arrivals.list.size(); ++i)
            if (edit_arrival_no_track(arrivals.list[i])) {
                ++left;
                patch::log("mission: arrival %d - its entry %d,%d has no track: left out", static_cast<int>(i) + 1, arrivals.list[i].x,
                           arrivals.list[i].y);
            }
        if (left)
            save_message("MsgArrivalNoTrack", "saved: an arrival whose entry has no track is left out - see Train arrivals (NO TRACK)");
    }
    // the runner's line of the game's level (570): only when an arrival or a factory plan asks it
    const bool level_asked =
        std::any_of(arrivals.list.begin(), arrivals.list.end(), [](const Arrival& a) { return a.cond == IF_LEVEL; }) ||
        std::any_of(written.factories.queue.begin(), written.factories.queue.end(),
                    [](const FactoryTrain& q) { return q.when == WHEN_IF && q.cond == IF_LEVEL; });
    if (arrivals.on && !b.arrivals()) {
        const std::vector<std::string> runner = arrivals_runner(delivery_placed(g_mission.delivery) && g_mission.delivery.drop, arrivals_fight(arrivals), triggers, orders_fire(), level_asked, routes_on(), plans_on());
        std::vector<std::string> block{ARRIVALS_OPEN};
        block.insert(block.end(), runner.begin(), runner.end());
        block.push_back(ARRIVALS_CLOSE);
        // below a triggers' block already there (the runner's MissionIf asks its TriggerDone)
        const int after = triggers_there && b.triggers_open > b.header ? b.triggers_close : b.header;
        splices.push_back({after, after + 1, block});
        patch::log("mission: %s converted to arrivals", script.c_str());
    } else if (arrivals.on) {
        const std::vector<std::string> runner = arrivals_runner(delivery_placed(g_mission.delivery) && g_mission.delivery.drop, arrivals_fight(arrivals), triggers, orders_fire(), level_asked, routes_on(), plans_on());
        splices.push_back({b.arrivals_open, b.arrivals_close, runner});
    }
    if (tact_block) {
        splices.push_back({b.tact_open, b.tact_close, tact(indent_of(b.tact_open))});
    } else if (can_tact && (arrivals.on || g_mission.flood.on || delivery || pumpkins || goals || triggers)) {
        const std::string indent = indent_of(b.trains_tact);
        std::vector<std::string> block{indent + TACT_OPEN};
        const std::vector<std::string> body = tact(indent);
        block.insert(block.end(), body.begin(), body.end());
        block.push_back(indent + TACT_CLOSE);
        splices.push_back({b.trains_tact, b.trains_tact + 1, block});
    }
    // how the mission ends: its block after the arrivals' (or header.lgc's line), written only when not as before - a map
    // whose conditions came back to the game's own loses the block, markers and all, and is as it was
    if (b.goals_open >= 0 && b.goals_close > b.goals_open) {
        if (goals) {
            std::vector<std::string> body = goals_block(g_mission, roles, arrivals_left);
            splices.push_back({b.goals_open, b.goals_close, body});
        } else {
            splices.push_back({b.goals_open - 1, b.goals_close + 1, {}});
        }
    } else if (goals) {
        std::vector<std::string> block{GOALS_OPEN};
        const std::vector<std::string> body = goals_block(g_mission, roles, arrivals_left);
        block.insert(block.end(), body.begin(), body.end());
        block.push_back(GOALS_CLOSE);
        const int after = b.arrivals_close > b.arrivals_open && b.arrivals_open >= 0 ? b.arrivals_close : b.header;
        splices.push_back({after, after + 1, block});
    }
    // a match map (MULTIPLAYER): its one match function (PvpApply, pvp_runner) in a block after header.lgc's line,
    // called from the single line of its block before the menu check - written only when on, emptied (markers
    // kept, as the tact block) when off, so a map that is no match map saves byte for byte as it did
    {
        const bool on = g_mission.pvp.on;
        auto tact_lines = [](const std::string& indent) {
            return std::vector<std::string>{indent + "#ifdef PVP",
                                            indent + "if( PvpApply() ) return;   // the match map's one match function (the <editor pvp> block)",
                                            indent + "#endif"};
        };
        bool missing = false;
        // the block below the arrivals' one, whose ArrivalsTact it calls (a new arrivals' block goes in after header.lgc's
        // line, pushed before this one); a block an earlier save put above the arrivals' block is moved below it
        const bool arrivals_block = b.arrivals();
        // and below the triggers' block, whose TriggersTact it calls (616: a map with no arrivals' block got the match
        // block right after header.lgc's line, above the triggers' block - in a match the script did not compile,
        // "Undeclared identifier 'TriggersTact'"); one an earlier save put above it is moved below it the same way
        const bool triggers_block = b.triggers_open >= 0 && b.triggers_close > b.triggers_open;
        const int below = (std::max)(arrivals_block ? b.arrivals_close : b.header, triggers_block ? b.triggers_close : -1);
        const bool pvp_block = b.pvp_open >= 0 && b.pvp_close > b.pvp_open;
        const bool above_arrivals = arrivals_block && pvp_block && b.pvp_close < b.arrivals_open;
        const bool above_triggers = triggers_block && pvp_block && b.pvp_close < b.triggers_open;
        if (pvp_block && !(on && ((arrivals.on && above_arrivals) || (triggers && above_triggers)))) {
            splices.push_back({b.pvp_open, b.pvp_close, on ? pvp_runner(arrivals.on, triggers) : std::vector<std::string>{}});
        } else if (on && b.header >= 0) {
            if (b.pvp_open >= 0 && b.pvp_close > b.pvp_open) {
                splices.push_back({b.pvp_open - 1, b.pvp_close + 1, {}});
                patch::log("mission: %s - the match block moved below the %s block", script.c_str(),
                           triggers && above_triggers ? "triggers'" : "arrivals'");
            }
            std::vector<std::string> block{PVP_OPEN};
            const std::vector<std::string> body = pvp_runner(arrivals.on, triggers);
            block.insert(block.end(), body.begin(), body.end());
            block.push_back(PVP_CLOSE);
            splices.push_back({below, below + 1, block});
        } else if (on) {
            missing = true;
        }
        if (b.pvp_tact_open >= 0 && b.pvp_tact_close > b.pvp_tact_open) {
            splices.push_back({b.pvp_tact_open, b.pvp_tact_close,
                               on ? tact_lines(indent_of(b.pvp_tact_open)) : std::vector<std::string>{}});
        } else if (on && b.menu_end > 0) {
            const std::string indent = indent_of(b.menu_end);
            std::vector<std::string> block{indent + PVP_TACT_OPEN};
            const std::vector<std::string> body = tact_lines(indent);
            block.insert(block.end(), body.begin(), body.end());
            block.push_back(indent + PVP_TACT_CLOSE);
            splices.push_back({b.menu_end - 1, b.menu_end, block});
        } else if (on) {
            missing = true;
        }
        if (missing) {
            patch::log("mission: %s has no header.lgc include or no MenuEnd line - its match rules are not written", script.c_str());
            save_message("MsgPvpNotWritten", "saved without the match rules: the script has no header.lgc include, or no MenuEnd line - see the editor log");
        }
    }
    std::stable_sort(splices.begin(), splices.end(), [](const Splice& a, const Splice& c) { return a.after < c.after; });
    std::vector<std::string> out;
    int next = 0;
    for (const Splice& s : splices) {
        out.insert(out.end(), lines.begin() + next, lines.begin() + s.after + 1);
        out.insert(out.end(), s.lines.begin(), s.lines.end());
        next = s.resume;
    }
    out.insert(out.end(), lines.begin() + next, lines.end());
    const char* eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string data;
    for (size_t i = 0; i < out.size(); ++i) data += out[i] + (i + 1 < out.size() ? eol : "");
    if (!full.empty()) {
        // 580: a train no type number is left for (the editor's 28 taken - by its own trains and the script's) would be a
        // second this_train0, which the game declares itself: the script stays as it was, the trains are named
        auto named = [&] {
            std::string arr, plan, vid, out;
            for (const std::string& w : full) {
                std::string& s = w[0] == 'A' ? arr : w[0] == 'P' ? plan : vid;
                s += (s.empty() ? "" : ", ") + w.substr(1);
            }
            auto add = [&](const std::string& name, const std::string& nums) {
                if (!nums.empty()) out += (out.empty() ? "" : "; ") + name + " " + nums;
            };
            add(ui_text("MwArrivals", "ARRIVALS"), arr);
            add(ui_text("MwPlan", "FACTORY PLAN"), plan);
            add("VID", vid);
            return out;
        };
        auto full_text = [&] {
            return ui_printf(ui_format("MsgTrainTypesFull", "the map saved, its script not: no type number is left for a train of its "
                                                            "own (the editor has 28) - %s; the script stays as it was: give some trains "
                                                            "the same cars"),
                             named().c_str());
        };
        patch::log("mission: %s - %u train(s) with no type number left, the script not written", script.c_str(),
                   static_cast<unsigned>(full.size()));
        edit_message_built(full_text);
        g_save_note += std::string(g_save_note.empty() ? "" : " - ") + full_text();
    } else if (!write_file(script, data)) {
        return;
    }
    g_managed = true;
    g_map = map;
    // the texts - into the pack's copy when the map has one (SANDBOX's, lang\<code>\maps\...),
    // which the game reads instead of the root's
    const std::string folder = folder_of(map);
    auto write_text = [](const std::string& path, const std::string& data) { write_file(language_file(path), data); };
    write_text(folder + "\\objectives.txt", text_file(g_mission.objectives));
    write_text(folder + "\\win.txt", text_file(g_mission.win));
    write_text(folder + "\\loose.txt", text_file(g_mission.lose));
    if (g_mission.flood.on && !trim(to_pack(g_mission.flood.text)).empty())   // the rising water's warning (FLOOD_FILE)
        write_text(folder + "\\flood.txt", text_file(g_mission.flood.text));
    std::vector<std::wstring> pages = g_mission.brief;
    if (pages.empty()) pages.push_back(g_mission.objectives);
    std::string list;
    for (size_t i = 0; i < pages.size(); ++i) {
        const std::string page = folder + (i ? "\\brief" + std::to_string(i + 1) + ".txt" : "\\brief.txt");
        write_text(page, text_file(pages[i]));
        list += (i ? "\r\n" : "") + page;
    }
    // the high scores page stays last when the list had it and the folder has the page
    if (g_mission.scores_page && exists(folder + "\\hiscores.txt")) list += "\r\n" + folder + "\\hiscores.txt";
    write_file(folder + "\\brief.lst", list);
    patch::log("mission: %s written - %u push lines, %u start trains, %u in the queue, %u briefing pages",
               script.c_str(), static_cast<unsigned>(g_lines.size()), static_cast<unsigned>(g_mission.start.size()),
               static_cast<unsigned>(g_mission.factories.queue.size()), static_cast<unsigned>(pages.size()));
    // the custom maps page finds maps\<name>\<name>.map by itself (custom_maps.cpp): its list now,
    // for a new map or a new title (not for a scratch folder: the editor's new map, Run the level's copy)
    if (!editor_unsaved_map(map)) custom_maps_list();
}

// An arrival of the test file: words key=value - army=0-3, cars=5,20,20, at=x,y,z (the entry),
// first=, every=, times= (s, s, waves; 0 without end), if=<ArrivalIf number>, n=, earlier=0/1,
// task=none|attack|forts|guard|patrol|drive|target|take, to=x,y,z (its point; a target's place), to2=x,y (the
// patrol's second), raid=, msg=0/1, radius= (a guard's area, px), from=entry|point (an attack's), target=<VID>.
static bool arrival_of_line(const std::string& text, Arrival& a) {
    static const char* const TASKS[] = {"none", "attack", "forts", "guard", "patrol", "drive", "target", "", "take"};
    a = Arrival();
    for (size_t p = 0; p < text.size();) {
        const size_t e = text.find(' ', p);
        const std::string word = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? text.size() : e + 1;
        if (word.empty()) continue;
        const size_t eq = word.find('=');
        if (eq == std::string::npos) return false;
        const std::string key = word.substr(0, eq), value = word.substr(eq + 1);
        std::vector<int> v;
        for (size_t q = 0; q <= value.size();) {
            const size_t c = value.find(',', q);
            v.push_back(to_int(value.substr(q, c == std::string::npos ? std::string::npos : c - q)));
            if (c == std::string::npos) break;
            q = c + 1;
        }
        auto three = [&](int& x, int& y, int* z) {
            if (v.size() < 2) return false;
            x = v[0];
            y = v[1];
            if (z) *z = v.size() > 2 ? v[2] : 0;
            return true;
        };
        if (key == "army") a.army = (std::max)(0, (std::min)(3, v[0]));
        else if (key == "cars") a.cars = v;
        else if (key == "at") {
            if (!three(a.x, a.y, &a.z)) return false;
            a.entry = true;
        } else if (key == "first") a.first = v[0];
        else if (key == "every") a.every = v[0];
        else if (key == "times") a.times = v[0];
        else if (key == "if") a.cond = (std::max)(0, (std::min)(IF_COUNT - 1, v[0]));
        else if (key == "n") a.cond_n = v[0];
        else if (key == "earlier") a.earlier = v[0] != 0;
        else if (key == "raid") a.raid = v[0];
        else if (key == "msg") a.message = v[0] != 0;
        else if (key == "radius") a.radius = (std::max)(ARRIVAL_RADIUS_MIN, (std::min)(ARRIVAL_RADIUS_MAX, v[0]));
        else if (key == "target") a.target = v[0];
        else if (key == "from") {
            if (value != "entry" && value != "point") return false;
            a.from_point = value == "point";
        } else if (key == "to") {
            if (!three(a.tx, a.ty, &a.tz)) return false;
        } else if (key == "to2") {
            if (!three(a.tx2, a.ty2, nullptr)) return false;
        } else if (key == "task") {
            const auto t = std::find_if(std::begin(TASKS), std::end(TASKS), [&](const char* s) { return value == s; });
            if (t == std::end(TASKS)) return false;
            a.task = static_cast<int>(t - std::begin(TASKS));
        } else {
            return false;
        }
    }
    return a.entry && !a.cars.empty();
}

// A factory's plan entry of the test file: words key=value - cars=5,20,20 (the train as it leaves the
// factory), when=at|after|if, first= (s), if=<ArrivalIf number>, n=, times= (0 without end), every= (s),
// task=attack|guard|patrol (the enemy's) or none|drive|patrol (the others'), to=x,y[,z], to2=x,y, and
// factory=x,y for ours, the neutrals' or the pirates' factory there (without it: the enemy's plan).
static bool plan_of_line(const std::string& text, FactoryTrain& t) {
    static const char* const TASKS[] = {"none", "attack", "forts", "guard", "patrol", "drive"};
    static const char* const WHEN[] = {"at", "after", "if"};
    t = FactoryTrain();
    for (size_t p = 0; p < text.size();) {
        const size_t e = text.find(' ', p);
        const std::string word = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? text.size() : e + 1;
        if (word.empty()) continue;
        const size_t eq = word.find('=');
        if (eq == std::string::npos) return false;
        const std::string key = word.substr(0, eq), value = word.substr(eq + 1);
        std::vector<int> v;
        for (size_t q = 0; q <= value.size();) {
            const size_t c = value.find(',', q);
            v.push_back(to_int(value.substr(q, c == std::string::npos ? std::string::npos : c - q)));
            if (c == std::string::npos) break;
            q = c + 1;
        }
        if (key == "cars") t.cars = v;
        else if (key == "first") t.time = v[0];
        else if (key == "if") t.cond = (std::max)(1, (std::min)(IF_COUNT - 1, v[0]));
        else if (key == "n") t.cond_n = v[0];
        else if (key == "times") t.times = v[0];
        else if (key == "every") t.every = v[0];
        else if (key == "to" && v.size() >= 2) {
            t.tx = v[0];
            t.ty = v[1];
            t.tz = v.size() > 2 ? v[2] : 0;
        } else if (key == "to2" && v.size() >= 2) {
            t.tx2 = v[0];
            t.ty2 = v[1];
        } else if (key == "factory" && v.size() >= 2) {
            t.fx = v[0];
            t.fy = v[1];
        } else if (key == "when" || key == "task") {
            const char* const* list = key == "when" ? WHEN : TASKS;
            const int n = key == "when" ? 3 : 6, k = static_cast<int>(std::find_if(list, list + n, [&](const char* s) { return value == s; }) - list);
            if (k == n) return false;
            (key == "when" ? t.when : t.task) = k;
        } else {
            return false;
        }
    }
    return !t.cars.empty();
}

// Test mode (editor.cpp's WM_COPYDATA 40042): the settings of a file instead of the dialog - UTF-8
// lines "key: value" with the keys title, header, money, time (1-4), rain (0-2), weather (0-4), nuke (0/1),
// side (the player's side: 0 the game's green, 1 red, 2 yellow, 3 black), the rising water's flood (0/1),
// flood_kind (its tiles' VID: 204, 199, 205, 229, 293), flood_from, flood_to (levels), flood_start, flood_time (s),
// flood_repeat, flood_rain (0/1) and flood_text (the warning), a car to bring's delivery (0/1), delivery_vid,
// delivery_x, delivery_y (its place, screen coordinates), delivery_radius (px), delivery_lose (0/1), delivery_exit (0/1:
// the goal an exit, delivery_x, delivery_y then its line's end on the map), delivery_lx, delivery_ly (the line's end past
// the edge), delivery_show (0/1: the place shown in the game) and delivery_drop (0/1: destroyed, it leaves its cargo on
// the track), the pumpkins'
// pumpkins (0/1: they spread or not) and pumpkins_limit (1-999), view (0/1: the start view the map maker's) with
// view_x, view_y (its middle, map pixels),
// music (the files of music\ the level plays in turn, separated by commas, e.g. mus05.ogg, mus07.ogg;
// empty: none), limit,
// waves, train, start and queue (a line per train), objectives, win, lose and brief ("\n" in a
// value is a line end, "---" between briefing pages); the keys not given stay as they are. The
// lines "arrival: ..." (arrival_of_line) replace the map's arrivals and make the map run them
// ("arrivals: keep" keeps the authors' reinforcement waves, "arrivals:" alone sets them to 0); the
// lines "limit: army nvid max" and "unlock: x y nvid seconds" (a factory's place on the map) replace
// its unit limits and the units the factories get later, the lines "plan: ..." (plan_of_line) the
// factories' plans ("plans:" alone empties them); "own_script: 1" unticks "The editor writes the map's
// script", "own_script: 0" ticks it.
bool mission_settings_from_file(const std::string& path) {
    static const std::map<std::string, int> KEYS = {
        {"title", IDC_TITLE}, {"header", IDC_HEADER}, {"money", IDC_MONEY}, {"time", IDC_TIME},
        {"rain", IDC_RAIN}, {"weather", IDC_WEATHER}, {"nuke", IDC_NUKE}, {"side", IDC_SIDE}, {"limit", IDC_LIMIT}, {"waves", IDC_WAVES},
        {"train", IDC_TRAIN}, {"start", IDC_START}, {"queue", IDC_QUEUE}, {"objectives", IDC_OBJECTIVES},
        {"win", IDC_WIN}, {"lose", IDC_LOSE}, {"brief", IDC_BRIEF}, {"music", IDC_MUSIC},
        {"flies", IDC_FLIES}, {"flies_count", IDC_FLY_COUNT}, {"flood", IDC_FLOOD}, {"flood_kind", IDC_FLOOD_KIND},
        {"flood_from", IDC_FLOOD_FROM}, {"flood_to", IDC_FLOOD_TO}, {"flood_start", IDC_FLOOD_START}, {"flood_time", IDC_FLOOD_TIME},
        {"flood_repeat", IDC_FLOOD_REPEAT}, {"flood_rain", IDC_FLOOD_RAIN}, {"flood_text", IDC_FLOOD_TEXT},
        {"delivery", IDC_DELIVERY}, {"delivery_vid", IDC_DELIVERY_VID}, {"delivery_x", IDC_DELIVERY_X}, {"delivery_y", IDC_DELIVERY_Y},
        {"delivery_radius", IDC_DELIVERY_RADIUS}, {"delivery_lose", IDC_DELIVERY_LOSE}, {"delivery_exit", IDC_DELIVERY_EXIT},
        {"delivery_lx", IDC_DELIVERY_LX}, {"delivery_ly", IDC_DELIVERY_LY}, {"delivery_show", IDC_DELIVERY_SHOW},
        {"delivery_drop", IDC_DELIVERY_DROP}, {"end_beat", IDC_END_BEAT}, {"end_everything", IDC_END_EVERYTHING},
        {"end_win_all", IDC_END_WIN_ALL}, {"end_lose_all", IDC_END_LOSE_ALL}, {"goals_shown", IDC_GOALS_SHOWN},
        {"goal_beat", IDC_GOAL_BEAT}, {"goal_car", IDC_GOAL_CAR}, {"goal_everything", IDC_GOAL_EVERYTHING},
        {"goal_car_lost", IDC_GOAL_CAR_LOST}, {"end_survive", IDC_END_SURVIVE}, {"goal_survive", IDC_GOAL_SURVIVE},
        {"end_destroy_all", IDC_END_DESTROY_ALL}, {"goal_destroy_all", IDC_GOAL_DESTROY_ALL},
        {"end_targets", IDC_END_TARGETS}, {"goal_targets", IDC_GOAL_TARGETS}, {"end_defend", IDC_END_DEFEND}, {"goal_defend", IDC_GOAL_DEFEND},
        {"end_capture", IDC_END_CAPTURE}, {"goal_capture", IDC_GOAL_CAPTURE},
        {"pumpkins", IDC_PUMPKINS}, {"pumpkins_limit", IDC_PUMPKIN_LIMIT},
        {"pvp", IDC_PVP}, {"pvp_money", IDC_PVP_MONEY},   // MATCH MAP (1 / 0) and its START MONEY
        {"view", IDC_VIEW}, {"view_x", IDC_VIEW_X}, {"view_y", IDC_VIEW_Y},   // START VIEW (1 / 0) and its middle
        {"day_part", IDC_DAY_PART}, {"day_fade", IDC_DAY_FADE}};   // EACH LASTS and CHANGE OF LIGHT (seconds)
    Fields fields = current_fields();
    std::map<int, bool> cleared;
    ArrivalsState arrivals = g_arrivals;
    bool arrivals_given = false;
    FactoryState factories;   // the file's limits and later units replace the map's
    bool factories_given = false;
    int red_lights = -1;   // the file's PASS_RED_LIGHTS, -1 the map's
    int neutral_trains = -1;   // the file's NEUTRAL_TRAINS, -1 the map's
    int peaceful = -1;         // the file's FACTIONS_PEACEFUL, -1 the map's
    int own_script = -1;       // own_script: 1 the author's own script (the box unticked), 0 the editor writes it, -1 as it is
    bool orders_given = false;   // the file's orders replace the map's
    std::vector<FactoryTrain> plans;
    bool plans_given = false;
    for (const std::string& line : split_lines(read_file(path))) {
        const size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        const std::string name = trim(line.substr(0, colon));
        // via=x:y:z/x:y:z... a route's way points (screen, height)
        auto via = [](const std::string& k, std::vector<WayPoint>& way) {
            for (size_t at = 4; at < k.size() && way.size() < ROUTE_POINTS;) {
                const size_t end = (std::min)(k.find('/', at), k.size());
                const std::string p = k.substr(at, end - at);
                const size_t c1 = p.find(':'), c2 = c1 == std::string::npos ? c1 : p.find(':', c1 + 1);
                if (c1 != std::string::npos)
                    way.push_back({to_int(p.substr(0, c1)), to_int(p.substr(c1 + 1, c2 == std::string::npos ? c2 : c2 - c1 - 1)),
                                   c2 == std::string::npos ? 0 : to_int(p.substr(c2 + 1))});
                at = end + 1;
            }
        };
        static const char* const TASKS[] = {"", "attack", "", "guard", "patrol", "drive", "target", "area", "", "point", "wait"};
        auto task_word = [](const std::string& word) {
            for (int k = 1; k < 11; ++k)
                if (word == TASKS[k] && *TASKS[k]) return k;
            return 0;
        };
        if (name == "step") {   // step: drive|patrol|attack|guard|target|area|point|wait [x y z [target vid]] [radius=] [chase=] [stays=1]
                                // [via=...] [next=s] - a step more of the plan of the order: line before it (494)
            const std::vector<std::string> w = words_of(line.substr(colon + 1));
            PlanStep st;
            st.task = w.empty() ? 0 : task_word(w[0]);
            if (!st.task || g_patrols.empty() || !orders_given || g_patrols.back().plan.steps.size() + 1 >= PLAN_STEPS) {
                patch::log("mission test: a wrong step line (or no order: line before it): %s", line.c_str());
                return false;
            }
            auto number = [&](size_t k) { return w.size() > k && w[k].find('=') == std::string::npos ? to_int(w[k]) : 0; };
            st.x = number(1), st.y = number(2), st.z = number(3);
            if (st.task == TASK_TARGET) st.target = number(4);
            for (const std::string& k : w)
                if (k.rfind("radius=", 0) == 0) st.radius = to_int(k.substr(7));
                else if (k.rfind("chase=", 0) == 0) st.chase = to_int(k.substr(6));
                else if (k.rfind("stays=", 0) == 0) st.stays = to_int(k.substr(6)) != 0;
                else if (k.rfind("next=", 0) == 0) st.next = to_int(k.substr(5));
                else if (k.rfind("via=", 0) == 0) via(k, st.way);
            g_patrols.back().plan.steps.push_back(st);
            continue;
        }
        if (name == "plan_end") {   // plan_end: keep|stop|repeat - the plan of the order: line before it (494)
            const std::string v = trim(line.substr(colon + 1));
            if (g_patrols.empty() || !orders_given || (v != "keep" && v != "stop" && v != "repeat")) {
                patch::log("mission test: a wrong plan_end line: %s", line.c_str());
                return false;
            }
            g_patrols.back().plan.end = v == "stop" ? PLAN_STOP : v == "repeat" ? PLAN_REPEAT : PLAN_KEEP;
            continue;
        }
        if (name == "order") {   // order: vid x y drive|patrol|attack|guard|target|area|point|wait [to_x to_y to_z [target vid]] [rebuild=n] [wait=s] [start=s] [stays=1] (a car of the map)
                                 // [via=x:y:z/x:y:z...] (a route's way points) [next=s] (its NEXT AFTER, WAIT's time: a plan's first step)
            const std::vector<std::string> w = words_of(line.substr(colon + 1));
            const int task = w.size() > 3 ? task_word(w[3]) : 0;
            if (w.size() < 4 || !task) {
                patch::log("mission test: a wrong order line: %s", line.c_str());
                return false;
            }
            TrainPatrol t{to_int(w[0]), to_int(w[1]), to_int(w[2]), w.size() > 4 ? to_int(w[4]) : 0, w.size() > 5 ? to_int(w[5]) : 0};
            t.task = task;
            t.to_z = w.size() > 6 && w[6].find('=') == std::string::npos ? to_int(w[6]) : 0;
            if (task == TASK_TARGET) t.target = w.size() > 7 ? to_int(w[7]) : 0;   // target x y z vid
            for (const std::string& k : w)   // rebuild=<n, -1 always> wait=<s>: built again when lost
                if (k.rfind("rebuild=", 0) == 0) t.rebuild = to_int(k.substr(8));
                else if (k.rfind("start=", 0) == 0) t.wait = to_int(k.substr(6));
                else if (k.rfind("radius=", 0) == 0) t.radius = to_int(k.substr(7));
                else if (k.rfind("chase=", 0) == 0) t.chase = to_int(k.substr(6));
                else if (k.rfind("stays=", 0) == 0) t.stays = to_int(k.substr(6)) != 0;
                else if (k.rfind("wait=", 0) == 0) t.rebuild_wait = to_int(k.substr(5));
                else if (k.rfind("next=", 0) == 0) t.plan.next = to_int(k.substr(5));
                else if (k.rfind("via=", 0) == 0) via(k, t.way);
            if (!orders_given) g_patrols.clear();
            orders_given = true;
            g_patrols.push_back(t);
            continue;
        }
        if (name == "own_script") {   // own_script: 0|1 (Mission settings: "The editor writes the map's script" ticked / unticked)
            own_script = to_int(trim(line.substr(colon + 1))) != 0;
            continue;
        }
        if (name == "red_lights") {   // red_lights: <mask> (PASS_RED_LIGHTS: 4 the neutrals, 8 the pirates)
            red_lights = to_int(trim(line.substr(colon + 1))) & 15;
            continue;
        }
        if (name == "peaceful") {   // peaceful: <mask> (FACTIONS_PEACEFUL: 4 the neutrals, 8 the pirates)
            peaceful = to_int(trim(line.substr(colon + 1))) & 12;
            continue;
        }
        if (name == "neutral_trains") {   // neutral_trains: 0|1 (NEUTRAL_TRAINS: the enemy fires at neutral trains)
            neutral_trains = to_int(trim(line.substr(colon + 1))) != 0;
            continue;
        }
        if (name == "limit" || name == "unlock") {   // limit: army nvid max / unlock: x y nvid seconds
            std::vector<int> v;
            for (const std::string& w : words_of(line.substr(colon + 1))) v.push_back(to_int(w));
            if (v.size() != (name == "limit" ? 3u : 4u)) {
                patch::log("mission test: a wrong %s line: %s", name.c_str(), line.c_str());
                return false;
            }
            factories_given = true;
            if (name == "limit") factories.limits.push_back({v[0], v[1], v[2]});
            else factories.unlocks.push_back({v[0], v[1], v[2], v[3], nullptr});
            continue;
        }
        if (name == "plan" || name == "plans") {
            if (!plans_given) plans.clear();   // the file's plans replace the map's
            plans_given = true;
            FactoryTrain t;
            if (name == "plan" && !plan_of_line(trim(line.substr(colon + 1)), t)) {
                patch::log("mission test: a wrong plan line: %s", line.c_str());
                return false;
            }
            if (name == "plan") plans.push_back(t);
            continue;
        }
        if (name == "arrivals" || name == "arrival") {
            if (!arrivals_given) arrivals.list.clear();   // the file's arrivals replace the map's
            arrivals_given = true;
            arrivals.on = true;
            if (name == "arrivals") arrivals.waves = trim(line.substr(colon + 1)) == "keep" ? arrivals.waves : 0;
            Arrival a;
            if (name == "arrival" && !arrival_of_line(trim(line.substr(colon + 1)), a)) {
                patch::log("mission test: a wrong arrival line: %s", line.c_str());
                return false;
            }
            if (name == "arrival") arrivals.list.push_back(a);
            continue;
        }
        auto key = KEYS.find(trim(line.substr(0, colon)));
        if (key == KEYS.end()) continue;
        std::string value = trim(line.substr(colon + 1));
        for (size_t at = value.find("\\n"); at != std::string::npos; at = value.find("\\n", at + 2))
            value.replace(at, 2, "\r\n");
        std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0), L'\0');
        if (!wide.empty())
            MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), &wide[0], static_cast<int>(wide.size()));
        std::wstring& field = fields[key->second];
        const bool list = key->second == IDC_START || key->second == IDC_QUEUE;
        if (list && cleared[key->second]) field += L"\r\n" + wide;
        else field = wide;
        cleared[key->second] = true;
    }
    Mission n = g_mission;
    const bool english = ui_english(true);   // LocoFix.log in English
    const std::string error = apply_fields(fields, n);
    ui_english(english);
    if (!error.empty()) {
        patch::log("mission test: %s", error.c_str());
        return false;
    }
    if (arrivals.on && !g_arrivals.on && g_arrivals_refusal) {
        patch::log("mission test: the map cannot run arrivals (reason %d)", g_arrivals_refusal);
        return false;
    }
    if (factories_given) {
        n.factories.limits = factories.limits;
        n.factories.unlocks = factories.unlocks;
    }
    if (red_lights >= 0) n.factories.ai.red_lights = red_lights;
    if (neutral_trains >= 0) n.factories.ai.neutral_trains = neutral_trains;
    if (peaceful >= 0) n.factories.ai.peaceful = peaceful;
    if (plans_given) n.factories.queue = plans;   // the factories are found by their places (edit_level_held, a save)
    if (n.pvp.on && !g_mission.pvp.on) {   // MATCH MAP switched on, as the panel says it (mission_change)
        const std::string note = match_map_switch_note(g_map);
        if (!note.empty()) {
            edit_message_line(note);
            patch::log("mission test: %s", note.c_str());
        }
    }
    g_mission = n;
    g_arrivals = arrivals;
    if (own_script >= 0) g_own_script = own_script != 0;
    patch::log("mission test: settings of %s - %u start trains, %u in the queue, %u arrivals%s", path.c_str(),
               static_cast<unsigned>(n.start.size()), static_cast<unsigned>(n.factories.queue.size()),
               static_cast<unsigned>(g_arrivals.list.size()), g_own_script ? ", the author's own script" : "");
    return true;
}
std::vector<std::string> mission_music_files() {
    std::vector<std::string> out;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA("music\\*.ogg", &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string name = f.cFileName;
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && _stricmp(name.c_str(), "musicmenu.ogg") != 0) out.push_back(name);
    } while (FindNextFileA(h, &f));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
    return out;
}
