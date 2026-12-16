// The waters' marks in play (water_play.cpp) and the walkers' regions (water_regions.cpp): what the later stages read
// while a level runs - the drawing hooks, WaterAt, the water creatures, World_FindRegionAt's hook.
#pragma once
#include <cstdint>
#include <vector>

namespace water_play {

// An object of the level that carried a mark {ACT_LAYER 174, id, 0, "Watr"} when the level was loaded to be played: the
// mark is out of its stack now (the engine never sees it), its id kept here.
struct Marked {
    uint8_t* object;
    uint8_t* vid;
    uint32_t created;   // GameObject +0x18: with the VID it tells this object from another made later at its address
    int id;             // the water's
    int nvid;
    bool region;        // a region (class 23): a water's own region
};
// Every marked object in the order of the world's layer lists at the load - the same on both machines of a match (the
// same map loaded the same way); rebuilt at every load, empty in the held editor and on a map without marks.
const std::vector<Marked>& marked();
// The water's id of an object as the level was loaded, 0 none (its address, VID and creation time checked).
int id_of(uint8_t* object);
// Whether the level has a water's own region marked (World_FindRegionAt's hook does nothing otherwise).
bool any_region();

}  // namespace water_play

// frame_limit.cpp's Level_Load wrapper, after the level is loaded (`held`: in the editor, where the marks stay in the stacks).
void water_level_loaded(void* world, bool held);
// locofix.cpp: World_FindRegionAt's hook (water_regions.cpp).
void install_water_regions();
