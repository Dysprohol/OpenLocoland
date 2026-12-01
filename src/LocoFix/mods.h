// The player's mods (mods.cpp): what the editor's palette needs of them.
#pragma once

#include <string>
#include <vector>

constexpr int MOD_FIRST_NVID = 1600, MOD_LAST_NVID = 1999;   // the object types mods may add (mods_merge.h)

struct ModPaletteObject {
    int nvid;
    std::string group;     // a palette group's key (GroupIndustry ...), GroupMods by default
    int army;              // the army it is placed in with AS IN THE MISSIONS
    std::string english;   // the name when strings.ini has none (the mod's English one, else its folder and number)
};

// The object types the mods in use added, for the palette (empty while mods are off or none applied).
std::vector<ModPaletteObject> mods_palette();
