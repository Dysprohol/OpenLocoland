// The player's mods (mods.cpp): what the editor's palette needs of them.
#pragma once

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

// The script's ModVehicle(n), ModVehicles(), MouseScreenX/Y(), ModBoxWidth() (externs 220-223, 227) and ModCount(), ModName(n),
// ModState(n) (224-226; restart.cpp's dispatch):
// true when `function` was one of them.
bool mods_extern(unsigned char* world, int function);

// Whether a number is a mod's object type now (its number comes from the merge: mods_merge.h, numbers.tsv).
bool mods_object(int nvid);

// A mod's object type by its name, mod:name (the folder and the name in its objects.tsv), which every game numbers its
// own way: the editor's clipboard carries the name, so a paste in another game finds its own number. Empty / -1: none.
std::string mods_name_of(int nvid);
int mods_number_of(const std::string& name);

// The frame of a mod's type's icon in the editor's palette atlas (VID 944 and its copies), -1 when it has none there.
int mods_palette_frame(int nvid);

// The mods' types that wear the army colours of the game's VID `nvid` (a picture of their own: mods.cpp plan_colours);
// army_colours.cpp gives them every colour the scripts give that VID.
const std::vector<int>& mods_colour_followers(int nvid);

// level_save.cpp, after a map was saved: the table of the mods' objects it holds, beside it (<map>.mods).
void mods_map_saved(const std::string& map);
