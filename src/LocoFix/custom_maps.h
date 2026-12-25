// The maps of the custom maps page (custom_maps.cpp): found in maps\ by themselves, their names,
// renaming and deleting them.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The folder of maps\ that holds the players' campaigns: maps\custom_story\<campaign>\campaign.ini
// (campaigns.cpp). Not a map, and not a name for one.
constexpr const char* CAMPAIGNS_FOLDER = "custom_story";

// Where a player's map lies (maps_place.cpp, docs/dev/maps-folders.md): its name's path maps\<name>\... everywhere,
// its folder in maps\custom_maps\<name>\ when there. The path to give Windows for a game path (any other path as it is):
std::string maps_place_path(const std::string& path);
// Test mode: the cost of the placing so far, said once a level is loaded (test_map.cpp) - with the line said when the
// engine opens the level's .map, the difference is one load's.
void maps_place_say_cost(const char* loaded);
// The other way: maps\custom_maps\<name>\... from the disk (a dialog, a scan) as the name's path maps\<name>\....
std::string maps_place_name(const std::string& path);
// The map's folder lies in maps\custom_maps\ (any case).
bool maps_place_custom(const std::string& name);
// The move of the players' maps and campaigns at the old place into custom_maps\ / custom_story\ (maps_move.cpp):
// at the start and when maps\ changed. True when a folder waited for a copy under way (look again in 3 s).
bool maps_move_run(bool start);
// The main menu's notice of the last move, once (menu_version.cpp): its line, "" when none is due; then _shown.
std::string maps_moved_notice();
void maps_moved_notice_shown();
// The folders of custom_maps\ read again (custom_maps.cpp, when maps\ changed); one made there.
void maps_place_refresh();
void maps_place_added(const std::string& name);

// What is wrong with `name` as the name of a new map - its folder in maps\ and its files
// <name>.map ... - in the pack's words, or empty when it can be used.
std::string map_name_problem(const std::string& name);
// The rules in one sentence (the dialogs show it).
const char* map_name_rule();
// maps\<folder>\<folder>.map is there (any case).
bool custom_map_exists(const std::string& folder);
// The folder of one of the game's 20 missions: l01 ... l20 (any case). The one rule for "a mission's folder";
// l00 and l21 ... l99 are names a player's map may have.
bool mission_folder(const std::string& folder);
// `path` lies in a mission's folder: maps\lNN\... with lNN one of mission_folder's (any case, `\` only).
bool mission_path(const std::string& path);
// A folder of the game or of the editor (the campaign's lNN, script, outro, the template,
// the scratch _new..., _run): never renamed, deleted or overwritten.
bool game_map_folder(const std::string& folder);
// A map the release ships and an update writes again: the template and the try-out map SANDBOX - the
// one list. The editor saves it only under a name of its own (editor.cpp release_map), and it is
// never deleted or renamed (the page's delete icon, the editor's Rename or delete).
bool custom_map_release_folder(const std::string& folder);
// A custom map has one name: its folder's. Its title - on the page, the script's "// title:" and
// BRIEF_HEADER - is that name in capitals (custom_map_name_title). Not for the game's folders:
// The template and the campaign keep the titles of their scripts.
bool custom_map_named(const std::string& folder);
// The title of the name `name`: ASCII capitals without quotes, at most 24 characters.
std::string custom_map_name_title(const std::string& name);
// A map's script under the name `name`: its "// title:" and BRIEF_HEADER lines become the name's
// title (editor_exchange.cpp renames and imports every map this way).
std::string custom_map_retitled(const std::string& script, const std::string& name);
// The title the page shows for it: its name's.
std::string custom_map_title(const std::string& folder);
// Looks through maps\ and writes maps\custom_maps\custom.lst for the menu (only when it changed).
void custom_maps_list();
// The maps the page would list, in its order: folder and title (the launcher's window of the mods, mods_window.cpp).
// Only looks: a folder whose files carry another name is not renamed here (the page does that), so it is not listed.
std::vector<std::pair<std::string, std::string>> custom_maps_found();
// Why the map of the folder cannot be opened now, in the pack's words (capitals, for the menu's
// font: `menu`) - empty when it can.
std::string custom_map_problem(const std::string& folder, bool menu);
// The same for the map <dir>\<name>.map of any folder (a campaign's map: maps\custom_story\<campaign>\<name>).
std::string map_folder_problem(const std::string& dir, const std::string& name, bool menu);
// maps\<from>\ copied as maps\<to>\ with its files and paths renamed (as an import under a new name
// does); the old folder is deleted (custom_map_delete) when `remove_old` and the new one is complete.
// False with `error` (the pack's words): nothing changed then.
bool custom_map_rename(const std::string& from, const std::string& to, bool remove_old, std::string& error);
// maps\<folder>\ to the Recycle Bin, and off the page (Delete the map). False with `error`.
bool custom_map_remove(const std::string& folder, std::string& error);
// maps\<folder>\ deleted for good, its files and the folder (the old folder of a map moved under a new
// name: Rename, or Save under a new name), off the page; the maps whose ground lies in it keep a copy
// first. False when something of it is left: `left` names those files (under the folder).
bool custom_map_delete(const std::string& folder, std::string& left);
// The maps whose ground image lies in maps\<folder>\ (saved from that map) get a copy of it in
// their own folder, so they keep it when the folder is renamed or deleted.
void custom_maps_keep_grounds(const std::string& folder);
// frame_limit.cpp's Level_Load wrapper: a map that is not there - the main menu instead (the game
// would stay on a black screen); outside the editor, a custom map whose script does not compile -
// the main menu instead too (the engine's compiler would end the game), which says why.
const char* custom_maps_level_guard(const char* map);
// The script of the custom map being played outside the editor, "" for any other level (the
// campaign, the menu, the editor's): script_check.cpp's hook of exit.
std::string custom_maps_level_script();
// restart.cpp's hook of Script_CallExtern: the externs of the custom maps page (204-206, 209); false
// when `function` is not one of them.
bool custom_maps_extern(uint8_t* world, int function);
