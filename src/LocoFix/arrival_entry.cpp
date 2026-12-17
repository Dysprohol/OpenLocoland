// EntryTrain(x, y, reach): the train standing in the way of an arrival's entry, for the arrivals' runner
// (editor_mission.cpp ArrivalTry; editor-mission.md "Train arrivals").
//
// A wave of an arrival waits while a train is in the way of its entry: its cars are made one by one by Create on the
// entry's rail point, and the engine lays a car made on an occupied place on the nearest free track - so a train
// standing there would get the new cars beside it or on another line. Until 2026-12-10 the runner asked
// FindNearestSprite for any car within 180 px of the entry: on a map with two entries on parallel lines 112 px apart
// (the maintainer's "Road to home") the first train made at one entry held the other's wave, and two arrivals AT THE
// START came one after the other. The rail network knows which track a car stands on: every rail point the car's two
// ends hold has the car as its occupant (RailDot +0xdc, set by Engine_PutOnRails / the moves, cleared by
// Engine_LeaveDots). So the runner asks here: from the entry's rail point (the point with links nearest to x, y by its
// screen position, as SetPushLine and the runner's Create take their points), along the links both ways - into the
// map and out past its edge - as far as `reach` px of track, the first point found with a car on it. Only the track
// of that entry, its branches within the reach included: a train on a parallel line that does not join it there is
// not in the way, two entries on one line still wait for each other.
//
// Returns 0 when the way is free, else 1 + the car's VID * 4 + its army (the runner logs them). Reads only the rail
// map and the cars' places, in the order of the points' links - the same on every machine of a network match, and it
// changes nothing.
//
// An entry with no rail point within ENTRY_NO_TRACK px (the track taken away after the arrival was added, a script
// edited by hand): 1, "VID 0 stands on its entry's track", so the runner waits and never makes a car there - it would
// be made where no rail is, and the level hung at its start (2026-12-11, a test map whose arrivals' entry -89,1299 had
// no track). Every runner since EntryTrain asks this first; the editor leaves such an arrival out of the script when
// the map is saved (editor_mission.cpp, arrival_times). Said once in LocoFix.log per entry.
#include "patch.h"
#include "script_value.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

constexpr int EXTERN_ENTRY_TRAIN = 150;
constexpr int EXTERN_PLAYER_ORDER = 180;   // PlayerOrder(int unit, int reset): not implemented by the engine (export.lgc
                                           // has 180 only as a commented-out PrintText)
constexpr int ENTRY_NO_TRACK = 8;   // px on the screen from the entry's point to the nearest rail point   // EntryTrain(int x, int y, int reach): not implemented by the engine
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;   // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c;
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, LINK_SIZE = 0x14, LINK_LENGTH = 0x4, DOT_OCCUPANT = 0xdc;
constexpr size_t DOT_X = 0xe0, DOT_Y = 0xe4, DOT_Z = 0xe8;
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, V_NUMBER = 0x4;
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;   // void __thiscall Script_PushInt(Script*, int)
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

int entry_train(int x, int y, int reach) {
    const uint8_t* map = reinterpret_cast<const uint8_t*>(G_RAIL_MAP);
    const int count = at<int>(map, RAIL_MAP_COUNT);
    const void* const* items = at<const void* const*>(map, RAIL_MAP_ITEMS);
    const void* start = nullptr;
    int best = 0x7fffffff;
    for (int i = 0; items && i < count; ++i) {   // RailMap_FindNearestDot: squared ints, the first of equals
        const void* d = items[i];
        if (!d || at<int>(d, DOT_LINK_COUNT) < 1) continue;
        const int dx = at<int>(d, DOT_X) - x, dy = at<int>(d, DOT_Y) - at<int>(d, DOT_Z) - y;
        if (dx * dx + dy * dy < best) best = dx * dx + dy * dy, start = d;
    }
    if (!start || best > ENTRY_NO_TRACK * ENTRY_NO_TRACK) {
        static std::vector<std::pair<int, int>> said;
        if (std::find(said.begin(), said.end(), std::make_pair(x, y)) == said.end()) {
            said.push_back({x, y});
            patch::log("ARRIVAL at the entry %d,%d: no track there (the nearest rail point %s) - it waits, no car is made", x, y,
                       start ? "farther than 8 px" : "none");
        }
        return 1;
    }
    struct Step { const void* dot; int length; };
    std::vector<Step> todo{{start, 0}};
    std::vector<const void*> seen{start};
    for (size_t k = 0; k < todo.size(); ++k) {   // breadth first, in the links' order
        const Step s = todo[k];
        if (const uint8_t* car = at<const uint8_t*>(s.dot, DOT_OCCUPANT)) {
            const uint8_t* vid = at<const uint8_t*>(car, O_VID);
            return 1 + (vid ? at<int>(vid, V_NUMBER) : 0) * 4 + ((at<uint32_t>(car, O_FLAGS) >> 10) & 3);
        }
        const int links = at<int>(s.dot, DOT_LINK_COUNT);
        for (int l = 0; l < links && l < 6; ++l) {
            const uint8_t* link = static_cast<const uint8_t*>(s.dot) + DOT_LINKS + l * LINK_SIZE;
            const void* n = at<const void*>(link, 0);
            const int length = s.length + at<int>(link, LINK_LENGTH);
            if (!n || length > reach) continue;
            bool known = false;
            for (const void* o : seen) known = known || o == n;
            if (known) continue;
            seen.push_back(n);
            todo.push_back({n, length});
        }
    }
    return 0;
}

}  // namespace

int player_order(const void* car, bool reset);   // player_orders.cpp

// The hook of Script_CallExtern (restart.cpp). True when it was EntryTrain or PlayerOrder - the arrivals' runner's
// (PlayerOrder(int unit, int reset) 180, player_orders.cpp: a player's own order to a train the runner leads).
bool arrival_entry_extern(uint8_t* world, int function) {
    if (function == EXTERN_PLAYER_ORDER) {
        const int reset = pop_int(world);   // the arguments: the last on top
        int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
        auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
        const void* car = nullptr;   // an object value (flags 0x10); a unit gone reads as the int 0
        if (count > 0) {
            const sv::Value& top = values[--count];
            if (top.flags & 0x10) car = reinterpret_cast<const void*>(static_cast<uintptr_t>(static_cast<uint32_t>(top.value)));
        }
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, player_order(car, reset != 0));
        return true;
    }
    if (function != EXTERN_ENTRY_TRAIN) return false;
    const int reach = pop_int(world);   // the arguments: the last on top
    const int y = pop_int(world);
    const int x = pop_int(world);
    reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, entry_train(x, y, reach));
    return true;
}
