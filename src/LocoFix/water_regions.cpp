// A water's region holds no walker (the maintainer, 2026-12-16: "a water's region is a water's region, don't mix"; the
// stage 3 plan, section 7). World_FindRegionAt (0x404060) gives a civilian (CivRobot, class 20) or a creature (class 25:
// the dragon, the golem, the fish, the tornado) the region it stands in - layer 7's objects from the last back, the first
// region (spriteType bit 0x40, class 0x17) whose rectangle on the map holds the point, of any VID - and Creature_Move,
// Creature_Action, CivRobot_Move and CivRobot_Action then refuse a step out of it unless the new point lies in a region of
// the same VID; CivRobot_FindNearestObject takes houses in such a region only. Its callers (8 call sites) push x and y and
// put the walker in ECX, and it returns with ret 8.
//
// The hook leaves the regions out that a water's own mark made its (water_play.cpp's table: marked when the level was
// loaded, a region of the water's), for every walker alike, so only walking areas, fogs and plain regions hold. On a level
// with no such region - every mission, every map made before the water tools, the held editor - it calls the engine's own
// function and nothing changes, to the bit. With one, it walks layer 7 as the engine does (water_layers.h
// region_index_at) and answers the same but for the regions left out. It reads only the level's objects and the marks the
// map carries, so both machines of a match answer alike.
#include "water_play.h"
#include "water_layers.h"
#include "patch.h"

namespace {

constexpr uintptr_t FIND_REGION_AT = 0x404060;
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr int LAYER_REGIONS = 7;
constexpr size_t O_VID = 0x1c, O_X = 0x30, O_Y = 0x34;
constexpr size_t V_SPRITE_TYPE = 0x0c, V_CLASS = 0x10;
constexpr size_t RG_WIDTH = 0x90, RG_HEIGHT = 0x94;   // editor_edit.cpp's (Region_Action saves them)
constexpr uint32_t TYPE_REGION = 0x40;
constexpr int B_REGION = 0x17;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using FindRegion_t = uint8_t*(__fastcall*)(void* walker, void* edx, float x, float y);
FindRegion_t g_original = nullptr;

uint8_t* __fastcall find_region(void* walker, void* edx, float x, float y) {
    if (!water_play::any_region()) return g_original(walker, edx, x, y);
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    uint8_t* list = w + W_LAYERS + LAYER_REGIONS * LIST_SIZE;
    const int n = at<int>(list, LIST_COUNT);
    uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
    const int i = water::region_index_at(
        items ? n : 0,
        [items](int k) {
            water::RegionSeen r;
            uint8_t* o = items[k];
            uint8_t* v = o ? at<uint8_t*>(o, O_VID) : nullptr;
            if (!v) return r;
            r.present = true;
            r.region = (at<uint32_t>(v, V_SPRITE_TYPE) & TYPE_REGION) && at<int>(v, V_CLASS) == B_REGION;
            if (!r.region) return r;
            r.x = at<float>(o, O_X), r.y = at<float>(o, O_Y), r.w = at<float>(o, RG_WIDTH), r.h = at<float>(o, RG_HEIGHT);
            r.skip = water_play::id_of(o) != 0;
            return r;
        },
        x, y);
    return i < 0 ? nullptr : items[i];
}

}  // namespace

void install_water_regions() {
    // push ecx; mov ecx, [g_world]: whole instructions, no relative jump
    const uint8_t expected[] = {0x51, 0x8b, 0x0d, 0x38, 0x9d, 0x4a, 0x00};
    g_original = reinterpret_cast<FindRegion_t>(
        patch::hook(FIND_REGION_AT, expected, sizeof expected, reinterpret_cast<void*>(&find_region), "World_FindRegionAt (water regions)"));
}
