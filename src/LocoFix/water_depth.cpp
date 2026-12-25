// The water over a unit: the script function GetUnitWaterZ(int unit) (171), for the drowning rule of gametact.lgc
// (changes.md 441, editor-mission.md "The water's depth").
//
// The missions' rule (gametact.lgc, block #ifdef WATER_Z): every second each unit below WATER_Z takes 1 + its depth / 3
// damage, and 300 (it explodes) when it is more than 25 below. l11, l16 and l17 define WATER_Z themselves, the level of
// their one water. The editor writes one WATER_Z for a whole map too, the highest of its light, dark and swamp water
// (map_water_z, editor_edit.cpp) - so on a map with waters at different levels a train in a shallow lake at 38 was 25
// below a lake at 63 somewhere else and exploded at once, and a unit on dry ground lower than that lake drowned there.
// The editor now writes WATER_Z_LOCAL beside that WATER_Z (not with the rising water), and under it gametact.lgc
// measures the depth from the water over the unit itself: this function. Without the marker - the missions, which keep
// their WATER_Z some levels below the surface on purpose (l11 60 / 50, l16 16 / 12, l17 63 / 55), hand-written
// scripts, editor maps saved before - the rule is the original's.
//
// The water's tiles are the missions' 128 px squares (MAP_RULES.md 2, water_layers.h KINDS): light water 204, dark 199,
// swamp 205 and 229 - the kinds whose splash is water, not the lava (lava_robots.cpp has its own rule). A tile covers
// the places of the map within its VID's half sizes round its x, y (the map's coordinates, as lava_robots.cpp compares
// them); the answer is the level of the highest tile covering the unit's place, rounded as the editor reads a level
// (water_layers.h level_of), 0 when no tile covers it - also for a value that is no object, a null or removed one.
// A 750 region's light water (a rectangle's picture: l01, l05, cliffwood, SHEN-KA-DOO, sheets of the editor before
// 2026-12-17) counts as the tiles do since changes.md 510 - water is water: its rectangle on the map (x, y, half its
// width and height round it, as World_FindRegionAt and the editor's model water_layers.h take it) at its own level. The
// missions with one (l01, l05) define no WATER_Z, so the rule never runs there.
//
// Only the world is read (the tiles' places and levels, the unit's place): both machines of a match run gametact.lgc
// and get the same answer. The tiles are taken once per step of the world (its game time and frame count), so a tile
// laid or taken away counts at once and a whole second's units cost one pass over the four kinds' layers.
#include "patch.h"
#include "script_value.h"
#include "water_spared.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr int EXTERN_GET_UNIT_WATER_Z = 171;   // extern GetUnitWaterZ(int unit) 171; (export.lgc.patch)
constexpr int EXTERN_IS_MINE = 67;             // extern IsMine(int unit) 67; (export.lgc.patch)
constexpr uintptr_t G_WORLD = 0x4a9d38;        // World* g_world
constexpr uintptr_t G_GAME_TIME = 0x4a9d64;
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;   // void __thiscall Script_PushInt(Script*, int)

// the kinds of water (water_layers.h KINDS with splash 1), and the light water's region
constexpr int WATER_VIDS[] = {204, 199, 205, 229, 750};

// World, ObjectList, GameObject, Vid (re/types.txt)
constexpr int W_FRAME_COUNT = 0x20;
constexpr int W_LAYERS = 0x4c;   // ObjectList[16]: count +4, items +0xc
constexpr int W_SCRIPT = 0x14c, W_SCRIPT_COUNT = 0x150, W_SCRIPT_VALUES = 0x158;
constexpr int W_VID_COUNT = 0x290;
constexpr int W_VIDS = 0x294;
constexpr int O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38;
constexpr int RG_WIDTH = 0x90, RG_HEIGHT = 0x94;   // a region's rectangle (editor_edit.cpp, water_regions.cpp)
constexpr int VID_REGION_WATER = 750;
constexpr int V_NVID = 0x04, V_HALF_X = 0x334, V_HALF_Y = 0x338, V_LAYER = 0x33c, V_COUNT = 0x358;
constexpr uint32_t OBJ_REMOVED = 0x100;
constexpr uint8_t VALUE_OBJECT = 0x10;

using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);

template <typename T> T at(const uint8_t* p, int offset) { return *reinterpret_cast<const T*>(p + offset); }

uint8_t* vid_by_number(uint8_t* w, int nvid) {
    return nvid < at<int>(w, W_VID_COUNT) ? reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid] : nullptr;
}

struct Tile {
    float left, right, top, bottom, z;
};
std::vector<Tile> g_tiles;
const uint8_t* g_tiles_world = nullptr;
uint32_t g_tiles_time = 0;
int g_tiles_frame = -1;

void gather_tiles(uint8_t* w, bool force = false) {
    const uint32_t time = *reinterpret_cast<const uint32_t*>(G_GAME_TIME);
    const int frame = at<int>(w, W_FRAME_COUNT);
    if (w == g_tiles_world && time == g_tiles_time && frame == g_tiles_frame && !force) return;
    g_tiles_world = w;
    g_tiles_time = time;
    g_tiles_frame = frame;
    g_tiles.clear();
    for (int nvid : WATER_VIDS) {
        uint8_t* kind = vid_by_number(w, nvid);
        if (!kind) continue;
        const int* count = reinterpret_cast<const int*>(kind + V_COUNT);
        // no tile of the kind on the map (a region is counted in no army: its layer is read)
        if (nvid != VID_REGION_WATER && count[0] + count[1] + count[2] + count[3] <= 0) continue;
        const int layer = at<int>(kind, V_LAYER);
        if (layer < 0 || layer >= 16) continue;
        const uint8_t* list = w + W_LAYERS + layer * 0x10;
        const int n = at<int>(list, 0x04);
        uint8_t* const* items = at<uint8_t* const*>(list, 0x0c);
        if (!items) continue;
        const float half_x = at<float>(kind, V_HALF_X), half_y = at<float>(kind, V_HALF_Y);
        for (int i = 0; i < n; ++i) {
            const uint8_t* o = items[i];   // deleted objects leave null slots
            if (!o || at<uint8_t*>(o, O_VID) != kind || (at<uint32_t>(o, O_FLAGS) & OBJ_REMOVED)) continue;
            const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
            const float hx = nvid == VID_REGION_WATER ? at<float>(o, RG_WIDTH) / 2 : half_x;
            const float hy = nvid == VID_REGION_WATER ? at<float>(o, RG_HEIGHT) / 2 : half_y;
            g_tiles.push_back({x - hx, x + hx, y - hy, y + hy, at<float>(o, O_Z)});
        }
    }
}

// The level of the highest water over a place of the map (the gathered tiles and 750 regions), 0 none.
int water_z_at(float x, float y) {
    bool found = false;
    float high = 0;
    for (const Tile& t : g_tiles)
        if (x >= t.left && x <= t.right && y >= t.top && y <= t.bottom && (!found || t.z > high)) high = t.z, found = true;
    return found ? static_cast<int>(std::floor(high + 0.5f)) : 0;
}

// The level of the highest water over the object's place, 0 none.
int water_z_over(uint8_t* w, const uint8_t* unit) {
    if (!unit || !at<uint8_t*>(unit, O_VID) || (at<uint32_t>(unit, O_FLAGS) & OBJ_REMOVED)) return 0;
    gather_tiles(w);
    return water_z_at(at<float>(unit, O_X), at<float>(unit, O_Y));
}

}  // namespace

// The editor's preview of the still water's drowning (editor_edit.cpp): the same answer as GetUnitWaterZ for a place,
// the water read again when `refresh` (the held level does not step, so the cache's key does not change with an edit).
int water_surface_at(float x, float y, bool refresh) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w) return 0;
    gather_tiles(w, refresh);
    return water_z_at(x, y);
}

// GetUnitWaterZ(int unit): pops the unit, pushes the level of the water over it (0 none).
// IsMine(int unit): pops the unit, pushes 1 when it is a mine - 86 or a mod's type that takes 86's script events
// (water_spared.h is_mine, the editor's own test) -, else 0 (also for a value that is no object, a null or removed one).
// gametact.lgc's drowning spares a mine by it: a mine is buried, under the ground and not under the water.
bool water_depth_extern(uint8_t* w, int function) {
    if (function != EXTERN_GET_UNIT_WATER_Z && function != EXTERN_IS_MINE) return false;
    int32_t& count = *reinterpret_cast<int32_t*>(w + W_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(w + W_SCRIPT_VALUES);
    uint8_t* unit = nullptr;
    if (count > 0) {
        const sv::Value& top = values[--count];
        if (top.flags & VALUE_OBJECT) unit = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(top.value)));
    }
    int answer = 0;
    if (function == EXTERN_GET_UNIT_WATER_Z) {
        answer = water_z_over(w, unit);
    } else if (unit && !(at<uint32_t>(unit, O_FLAGS) & OBJ_REMOVED)) {
        if (const uint8_t* vid = at<uint8_t*>(unit, O_VID)) answer = is_mine(at<int>(vid, V_NVID)) ? 1 : 0;
    }
    reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(w + W_SCRIPT, nullptr, answer);
    return true;
}
