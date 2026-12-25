// The player's mods (mods.cpp): what the editor's palette needs of them.
#pragma once

#include <map>
#include <string>
#include <vector>

struct ModPaletteObject {
    int nvid;
    std::string group;     // a palette group's key (GroupIndustry ...), GroupMods by default
    int army;              // the army it is placed in with AS IN THE MISSIONS
    std::string english;   // the name when strings.ini has none (the mod's English one, else its folder and number)
};

// The object types the mods in use added, for the palette (empty while mods are off or none applied).
std::vector<ModPaletteObject> mods_palette();

// The cars of those (the types their palette.tsv puts into a vehicles' group, GroupTrain...), for the Arrivals
// panel's click-and-hold strip after the game's units.
std::vector<int> mods_cars();

// The cheat keys' build mode's things (dokeys.lgc's mods' box, ModVehicle(n)): the mods' vehicles, then their mines,
// then the rest of their units and creatures (GroupUnits), each in the mods' order; and how each is made
// (ModThingKind(n)): 0 at the cursor as a vehicle or a robot, 1 a mine (the player's, as 086), 2 a flier (as 040), 3 on
// the ground (as 545).
std::vector<int> mods_build_things();
int mods_build_kind(int nvid);

// The script's ModVehicle(n), ModVehicles(), MouseScreenX/Y(), ModBoxWidth() (externs 220-223, 227) and ModCount(), ModName(n),
// ModState(n) (224-226; restart.cpp's dispatch):
// true when `function` was one of them.
bool mods_extern(unsigned char* world, int function);

// Whether a number is a mod's object type now (its number comes from the merge: mods_merge.h, numbers.tsv).
bool mods_object(int nvid);
// Whether the game opened the merged objects.res (mods\.merged\) in place of its own: mods are in use and the merge
// was written. mp.cpp's handshake compares the mods only then - the folder stays on the disk when mods are switched off.
bool mods_opened_merged();
bool mods_objects_opened();   // the game has opened objects.res - for lan.cpp's match test thread only (603)

// Whether a type is one a mod in use gave syncWithParent: a part of it takes the phase of the type it is linked on
// (linked_phase.cpp; docs/dev/mods.md "A part in step with its parent").
bool mods_in_step(int nvid);

// What a factory takes for a type a mod in use gave `price` (0 or more), -1 for one that costs its build time in seconds,
// as the engine has it (factory_price.cpp; docs/dev/mods.md "In a factory").
int mods_price(int nvid);

// A mod's object type by its name, mod:name (the folder and the name in its objects.tsv), which every game numbers its
// own way: the editor's clipboard carries the name, so a paste in another game finds its own number. Empty / -1: none.
std::string mods_name_of(int nvid);
int mods_number_of(const std::string& name);

// The frame of a mod's type's icon in the editor's palette atlas (VID 944 and its copies), -1 when it has none there.
int mods_palette_frame(int nvid);

// The mods' types that wear the army colours of the game's VID `nvid` (a picture of their own: mods.cpp plan_colours);
// army_colours.cpp gives them every colour the scripts give that VID.
const std::vector<int>& mods_colour_followers(int nvid);

// The mods' types with a colour of their own (591, the field colour): nvid -> its 4 bytes (mods_merge.h colour_bytes:
// red, green, blue as signed levels, then the ready colour's number from 1, 0 for the levels); none with mods off or
// before the game opened objects.res. editor_vid_colour.cpp paints them once, before level_types takes the types.
const std::map<int, std::string>& mods_kind_colours();

// level_save.cpp, after a map was saved: the table of the mods' objects it holds, beside it (<map>.mods).
void mods_map_saved(const std::string& map);

// A mod's type as a map's script names it (mods.cpp "a map's script"): "folder:name" of a mod's type in use, else "".
std::string mods_id(int nvid);

// The number a mod's type ("folder:name") has now, -1 when its mod is not in use.
int mods_number(const std::string& id);

// Whether the mods in use are numbered as a fresh copy of the same mods numbers them (606, mods_merge.h plain_numbering):
// the match page tells a game that is not to delete its mods\.merged\numbers.tsv.
bool mods_numbering_plain();

// A map's own script writing a mod's type as a plain number (605; mods_merge.h plain_type_numbers): what the editor
// says when such a map opens renumbered, and writes by name at a save the map maker agrees to.
struct PlainUse {
    int line;
    int number;
    std::string id;   // the name the map's .mods gives the number ("" when it gives none: a type only the script makes)
    int now;          // that name's number in this game (-1: its mod is not in use; unused when `id` is "")
};
struct PlainCheck {
    std::vector<PlainUse> uses;
    bool renumbered = false;   // a number of the map's .mods stands for its name no more here (the map opens renumbered)
};
// `map`: a map's game path (maps\<name>\<name>.map); its .mods as the disk has it now (number -> "mod:name").
std::map<int, std::string> mods_map_table(const std::string& map);
// Run the level's copy `copy` of a map opened renumbered: its .mods is written with this game's numbers, so its script's
// plain numbers are read by `table`, the .mods the map was opened with (empty: by its own again).
void mods_map_reads_by(const std::string& copy, const std::map<int, std::string>& table);
// The plain numbers of the script beside `map` (<name>.lgc), named by `table` where it names them.
PlainCheck mods_plain_check(const std::string& map, const std::map<int, std::string>& table);
// The script beside `map` written with the numbers `table` names by name ("<now>/*mod:name*/"); how many, `left` the
// plain numbers it does not name (they stay). 0: none to write; -1: the file could not be replaced and is as it was
// (written whole or not at all, mods_merge.h replace_file).
int mods_name_plain(const std::string& map, const std::map<int, std::string>& table, int& left);

// The game's type whose script events a mod's type takes (its events.tsv, docs/dev/mods.md "A type's script events"),
// -1 when it takes none or its mod is not in use: the editor tells a mod's mine by it (86).
int mods_events_of(int nvid);

// The mods a map uses (mods_merge.h map_mods, docs/dev/mods.md "The mods a map uses"), as the editor says them at a save
// and packs them at File > Export map.
struct MapModUse {
    std::string id;     // the mod's folder name
    std::string name;   // mod.ini's name= in the language pack's code page, with "(id)" when another mod has that name
    std::string rel;    // the copy to pack, relative to the game folder (mods\<id>, maps\<map>\mods\<id>); "" when none is found
    std::string why;    // what of the map uses it (for the log)
};
struct MapModsUse {
    std::vector<MapModUse> used;     // in the order of their ids
    std::vector<std::string> left;   // the mods of the map's own mods folder that nothing uses (not packed)
};
// `map`: maps\<name>\<name>.map, saved (its <name>.mods table and its scripts are read from the disk).
MapModsUse mods_map_use(const std::string& map);

// The mod a mod's object type comes from, as the editor names it (MapModUse::name), "" for a type of the game.
std::string mods_title_of(int nvid);

// Whether the next start would take other mods, or other copies of them, than this one did - after a map was imported
// with mods of its own (they are found as the game starts).
bool mods_found_again_differ();

// Whether the map maps\<folder>\ brings a mod along (maps\<folder>\mods\<id>) that this run did not take in - imported
// after the game started: opened before a new start, its objects of that mod would be left out. A map without mods, or
// whose mods this run found (applied, or a copy left for another of the same id), never waits.
bool mods_map_waits(const std::string& folder);

// The mods in use, in the order they were applied (a mod after those its requires= names), for the editor's Paint tool,
// which reads each one's own textures\ folder (editor_ground.cpp): empty while mods are off (the launcher's box, with no
// map bringing one along) or none applied. A mod switched off, left out or not chosen (another copy of it is) has none.
struct ModFolder {
    std::string id;      // the mod's folder name
    std::string rel;     // its folder, relative to the game folder (mods\<id>, maps\<map>\mods\<id>)
    std::string title;   // as the editor names it (mods_title_of): mod.ini's name= in the pack's code page, "(id)" on a twin
};
std::vector<ModFolder> mods_in_use();

// A line added to logs\mods.txt after it was written (UTF-8; the editor's textures, read at their first use).
void mods_report_add(const std::string& line);

// A mod's own script (mods_scripts.cpp, docs/dev/mods.md "A mod's script"), known from the first level load on: ready to run
// on the maps that use the mod; or left out, and why ("" when it runs or the mod has none).
bool mods_script_ready(const std::string& id);
std::string mods_script_left_out(const std::string& id);
// The mods' scripts of the level just loaded and of the level before, for the editor's status line ("a, b" each, "" none).
struct ModScriptsState {
    std::string joined;          // the mods whose scripts the level joins
    std::string unused;          // the mods in use with a script ready that its map does not use
    std::string no_table;        // of those, the ones whose objects the map holds without a <map>.mods table
    std::string before;          // the level before: the mods whose scripts it joined
    bool before_started = false; // ... and whether they started (its first step of play came)
    std::string before_unused;   // the level before: its mods with a script it did not use
};
void mods_scripts_state(ModScriptsState& state);
