// The cars a map gives, checked as the level reads them, and the two faults that break a map put right (597).
//
// A car (B_ENGINE) keeps in the map its two ends on the rails and the cars in front and behind (Engine_Action's
// load, 0x406cb0 at 0x4073aa-0x4073d4): RailPos_Load (0x4354d0) finds each end's rail point by its x, y, z among the
// map's points and leaves the end on none (dot 0) when there is none; Level_ReadSprdId (0x41f0f0) turns the ids of
// the cars in front and behind into objects of the map (IdMap_Find, 0 when there is none). An end on no point is
// what ended the game at the editor's next save (RailPos_Save 0x435400 writes the point's x unchecked: C0000005
// reading 0xE0, the map_tool place --from maps of 588); a car in front or behind that is not there, or is not a car,
// is a train the map does not have.
//
// The four calls are taken (patch::write_call; Engine_Action itself is car_guns.cpp's): the ends are the engine's own
// call, the ids are read as Level_ReadSprdId reads them - the file's 4 bytes, -1 the end marker, else IdMap_Find - so
// the id that found nothing is known. Each fault is a line in LocoFix.log, always (they are rare and are what a map's
// maker needs); after the level is loaded (frame_limit.cpp's Level_Load wrapper) one line counts the cars read and
// the faults, and the trains' links are checked both ways (a car's car in front has it behind).
// What is put right, each with its line (no car of any map the game ships is touched - all 475 read without a fault):
//  1. a car with a broken end (end_fault: on no rail point, or on a point without the link it was saved along - the
//     editor of 0.2.15-beta.3 and beta.4 could save that, F86: "RAIL: Read error", then Train_Update's crash; such
//     an end is made one on no point as the car is read) is taken out of its train and put on the rails ALONE,
//     never coupled: on the nearest free stretch of track (a point whose points within three links hold no car),
//     found along the track from the point nearest to it, at most 400 px away - the engine's own Engine_PutOnRails from that point, so nothing
//     is there to couple to (and should it couple all the same, it is taken off again); with no free stretch in reach
//     or no track it stays a car on no rails, alone. Each with its line: where it went and how far;
//  2. a car in front or behind that is not a car of the map is none (an id that finds nothing already is);
//  3. a belt at the save (Engine_Action's two RailPos_Save calls, 0x40734d / 0x407359): a broken end is written
//     as 0,0,0 with no next point - no read through the missing point or link, and the next load finds
//     no point there again.
// 1 and 2 are switched off in test mode by the registry value CarRepair = 0 (the belt alone, for the tests). Every
// load: the editor's, a played level's, a restart's; the game's own old-format maps (Engine_PutOnRails for a version
// under 6) are not read here.
#include "patch.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

char g_level[260] = "?";   // the map being loaded (car_guard_level_loading)

constexpr uintptr_t AT_FRONT = 0x4073aa, AT_REAR = 0x4073b6, AT_AHEAD = 0x4073c2, AT_BEHIND = 0x4073d4;
constexpr uintptr_t AT_SAVE_FRONT = 0x40734d, AT_SAVE_REAR = 0x407359;
constexpr uintptr_t RAILPOS_LOAD = 0x4354d0, RAILPOS_SAVE = 0x435400, READ_SPRD_ID = 0x41f0f0, IDMAP_FIND = 0x4229c0;
constexpr uintptr_t ENGINE_PUT_ON_RAILS = 0x4095b0, ENGINE_LEAVE_DOTS = 0x40a1e0, RAILMAP_FIND_NEAREST_3D = 0x4350e0;
constexpr uintptr_t G_RAIL_MAP = 0x5ced30, OBJECT_MOVE_TO = 0x446640;   // Object_MoveTo: the map hash's cell kept right

// Engine, GameObject, Vid, World, IdMap, PtrArray, RailPos (re/types.txt)
constexpr size_t E_FLAGS = 0xa0, E_PREV = 0xa4, E_NEXT = 0xa8, E_FRONT = 0xc8, E_REAR = 0xd8;
constexpr size_t RP_DOT = 0x00, RP_DISTANCE = 0x04, RP_LINK = 0x0c;
constexpr size_t D_LINKCOUNT = 0x18, D_LINKS = 0x1c, LINK_SIZE = 0x14, L_DOT = 0x00, L_LENGTH = 0x04;   // RailDot, RailLink
constexpr size_t D_OCCUPANT = 0xdc, D_X = 0xe0, D_Y = 0xe4, D_Z = 0xe8;
constexpr int FREE_REACH = 400;   // px along the track a repaired car may be put from its nearest point
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38;
constexpr size_t V_NUMBER = 0x04, V_CLASS = 0x10;
constexpr size_t W_IDMAP = 0x1e4, IDMAP_OBJECTS = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16, B_ENGINE = 0x15;
constexpr uint32_t REMOVED = 0x100, REVERSED = 1;
constexpr int SHOWN = 64;   // fault lines a level writes at most (the count goes on)

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using RailPosLoad_t = void(__fastcall*)(void* pos, void* edx, void* file);
using Read_t = int(__fastcall*)(void* file, void* edx, void* buffer, int size);
using Write_t = int(__fastcall*)(void* file, void* edx, const void* buffer, int size);
using IdMapFind_t = void*(__fastcall*)(void* map, void* edx, int id);
using PutOnRails_t = void(__fastcall*)(void* car, void* edx);
using FindDot3D_t = uint8_t*(__fastcall*)(void* map, void* edx, int x, int y, int z);
using MoveTo_t = void(__fastcall*)(void* object, void* edx, float x, float y, float z);

bool g_repair = true;       // 1 and 2 (CarRepair, test mode)
uint8_t* g_car = nullptr;   // the car being read (its front end's call)
void* g_world = nullptr;
int g_ids[2] = {0, 0};
void* g_found[2] = {nullptr, nullptr};
int g_cars = 0, g_faults = 0, g_put = 0, g_left = 0;
struct OffRails { uint8_t* car; unsigned id; };
std::vector<OffRails> g_off;   // the cars read with an end on no point, for 1 after the load

int vid_number(uint8_t* o) { return o && at<uint8_t*>(o, O_VID) ? at<int>(at<uint8_t*>(o, O_VID), V_NUMBER) : -1; }
int class_of(uint8_t* o) { return o && at<uint8_t*>(o, O_VID) ? at<int>(at<uint8_t*>(o, O_VID), V_CLASS) : -1; }

// A car end the engine cannot use - the ONE test of a broken end (the load's lines, the repair, the save's belt): on
// no rail point (RailPos_Load found none at its x, y, z), or on a point without the link it was saved along
// (RailDot_FindLink -1, the engine's "RAIL: Read error"). nullptr for a good end.
const char* end_fault(uint8_t* pos) {
    if (!at<void*>(pos, RP_DOT)) return "stands on no rail point of the map";
    if (at<int>(pos, RP_LINK) < 0) return "stands on a rail point with no link toward the point it was saved with";
    return nullptr;
}

// The id the map gives the object (the load's id map), else 0.
unsigned saved_id(void* world, void* o) {
    if (!world) return 0;
    uint8_t* map = static_cast<uint8_t*>(world) + W_IDMAP;
    const int n = at<int>(map, LIST_COUNT);
    void** ids = at<void**>(map, LIST_ITEMS);
    void** objects = at<void**>(map + IDMAP_OBJECTS, LIST_ITEMS);
    if (!ids || !objects || n != at<int>(map + IDMAP_OBJECTS, LIST_COUNT)) return 0;
    for (int i = 0; i < n; ++i)
        if (objects[i] == o) return static_cast<unsigned>(reinterpret_cast<uintptr_t>(ids[i]));
    return 0;
}

void line(uint8_t* car, unsigned id, const char* text) {
    patch::log("car check: %s: car id %u VID %d at %d,%d: %s", g_level, id, vid_number(car),
               static_cast<int>(at<float>(car, O_X)), static_cast<int>(at<float>(car, O_Y)), text);
}

void fault(uint8_t* car, const char* what, unsigned other = 0) {
    if (++g_faults > SHOWN) return;
    char text[160];
    wsprintfA(text, what, other);
    line(car, saved_id(g_world, car), text);
}

void __fastcall front_read(void* pos, void* edx, void* file) {
    g_car = static_cast<uint8_t*>(pos) - E_FRONT;
    g_ids[0] = g_ids[1] = 0;
    g_found[0] = g_found[1] = nullptr;
    reinterpret_cast<RailPosLoad_t>(RAILPOS_LOAD)(pos, edx, file);
}

void __fastcall rear_read(void* pos, void* edx, void* file) {
    reinterpret_cast<RailPosLoad_t>(RAILPOS_LOAD)(pos, edx, file);
}

void* read_id(void* world, void* file, int slot) {   // Level_ReadSprdId, the id kept
    int id = 0;
    reinterpret_cast<Read_t>((*static_cast<void***>(file))[0])(file, nullptr, &id, 4);
    void* found = id == -1 ? reinterpret_cast<void*>(-1)
                           : reinterpret_cast<IdMapFind_t>(IDMAP_FIND)(static_cast<uint8_t*>(world) + W_IDMAP, nullptr, id);
    g_world = world;
    g_ids[slot] = id;
    g_found[slot] = found;
    return found;
}

// The neighbour read in `slot` checked: what the car is given (2: none for one that is no car).
void* neighbour(uint8_t* car, int slot) {
    static const char* const SIDE[] = {"in front", "behind"};
    const unsigned id = static_cast<unsigned>(g_ids[slot]);
    uint8_t* other = static_cast<uint8_t*>(g_found[slot]);
    char what[120];
    if (g_ids[slot] == -1) {
        wsprintfA(what, "the car %s is the end marker -1%s", SIDE[slot], g_repair ? " - none instead" : "");
        fault(car, what);
        return g_repair ? nullptr : other;
    }
    if (id && !other) {
        wsprintfA(what, "the car %s, id %%u, is no object of the map", SIDE[slot]);
        fault(car, what, id);
    } else if (other && class_of(other) != B_ENGINE) {
        wsprintfA(what, "the car %s, id %%u, is no car (VID %d)%s", SIDE[slot], vid_number(other),
                  g_repair ? " - none instead" : "");
        fault(car, what, id);
        if (g_repair) return nullptr;
    }
    return other;
}

void* __fastcall ahead_read(void* world, void*, void* file) {
    read_id(world, file, 0);
    return g_car ? neighbour(g_car, 0) : g_found[0];
}

void* __fastcall behind_read(void* world, void*, void* file) {
    read_id(world, file, 1);
    uint8_t* car = g_car;
    if (!car) return g_found[1];
    ++g_cars;
    const char* front = end_fault(car + E_FRONT);
    const char* rear = end_fault(car + E_REAR);
    char what[120];
    if (front) { wsprintfA(what, "its front end %s", front); fault(car, what); }
    if (rear) { wsprintfA(what, "its rear end %s", rear); fault(car, what); }
    if ((front || rear) && g_repair) {
        g_off.push_back({car, saved_id(world, car)});
        // an end without its link is made an end on no point before the engine occupies the points with it (its
        // Engine_OccupyDots and every later step read the link): one broken state, put right after the load
        if (front) at<void*>(car, E_FRONT) = nullptr;
        if (rear) at<void*>(car, E_REAR) = nullptr;
    }
    void* behind = neighbour(car, 1);
    g_car = nullptr;
    return behind;
}

// 3: an end on no point written as 0,0,0 and no next point (RailPos_Save's own record: six shorts, distance << 16).
void end_saved(void* pos, void* edx, void* file, size_t end) {
    const char* broken = end_fault(static_cast<uint8_t*>(pos));
    if (!broken) {
        reinterpret_cast<RailPosLoad_t>(RAILPOS_SAVE)(pos, edx, file);
        return;
    }
    const auto write = reinterpret_cast<Write_t>((*static_cast<void***>(file))[1]);
    const short zero = 0;
    for (int k = 0; k < 6; ++k) write(file, nullptr, &zero, 2);
    const int distance = at<int>(pos, RP_DISTANCE) << 16;
    write(file, nullptr, &distance, 4);
    uint8_t* car = static_cast<uint8_t*>(pos) - end;   // the id the save writes is the object's address
    char text[160];
    wsprintfA(text, "saved: its %s end (it %s) written as 0,0,0", end == E_FRONT ? "front" : "rear", broken);
    line(car, static_cast<unsigned>(reinterpret_cast<uintptr_t>(car)), text);
}

void __fastcall front_saved(void* pos, void* edx, void* file) { end_saved(pos, edx, file, E_FRONT); }
void __fastcall rear_saved(void* pos, void* edx, void* file) { end_saved(pos, edx, file, E_REAR); }

bool in_level(void* w, uint8_t* car) {   // still a car of the level's lists
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i)
            if (items[i] == car) return class_of(car) == B_ENGINE;
    }
    return false;
}

// 1: the nearest FREE stretch of track - a rail point (with links) whose points within three links all hold no car
// (RailDot.occupant 0) - found from the point nearest to the car (RailMap_FindNearestDot3D) along the track, the
// shortest way first (the links' lengths, the map's order of points and links on ties - the same on both machines of
// a match), at most FREE_REACH px away. Engine_FindAdjacentCar couples only to a car on the front or rear point or
// on the points their links lead to, so on such a stretch it finds none.
int link_count(uint8_t* dot) { return at<int>(dot, D_LINKCOUNT); }
uint8_t* link_dot(uint8_t* dot, int k) { return at<uint8_t*>(dot, D_LINKS + k * LINK_SIZE + L_DOT); }
int link_length(uint8_t* dot, int k) { return at<int>(dot, D_LINKS + k * LINK_SIZE + L_LENGTH); }

bool free_around(uint8_t* dot) {   // the point and its points within three links hold no car (the rear end of a car put
                                   // there may stand a link on, and FindAdjacentCar looks one link past each end)
    uint8_t* seen[64];
    int n = 0;
    seen[n++] = dot;
    int from = 0;
    for (int depth = 1; depth <= 3; ++depth) {
        const int to = n;
        for (int i = from; i < to; ++i)
            for (int k = 0; k < link_count(seen[i]) && k < 6; ++k) {
                uint8_t* next = link_dot(seen[i], k);
                bool known = !next;
                for (int j = 0; j < n && !known; ++j) known = seen[j] == next;
                if (!known && n < 64) seen[n++] = next;
            }
        from = to;
    }
    for (int i = 0; i < n; ++i)
        if (at<void*>(seen[i], D_OCCUPANT)) return false;
    return true;
}

uint8_t* free_stretch(uint8_t* start, int* way) {
    struct Node { uint8_t* dot; int distance; bool done; };
    std::vector<Node> nodes{{start, 0, false}};
    for (;;) {
        int best = -1;
        for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
            if (!nodes[i].done && (best < 0 || nodes[i].distance < nodes[best].distance)) best = i;
        if (best < 0) return nullptr;
        nodes[best].done = true;
        uint8_t* dot = nodes[best].dot;
        const int d = nodes[best].distance;
        if (link_count(dot) > 0 && free_around(dot)) {
            *way = d;
            return dot;
        }
        for (int k = 0; k < link_count(dot) && k < 6; ++k) {
            uint8_t* next = link_dot(dot, k);
            const int nd = d + link_length(dot, k);
            if (!next || nd > FREE_REACH) continue;
            bool known = false;
            for (Node& m : nodes)
                if (m.dot == next) {
                    known = true;
                    if (!m.done && nd < m.distance) m.distance = nd;
                }
            if (!known) nodes.push_back({next, nd, false});
        }
    }
}

void take_off(uint8_t* car) {   // out of any train, on no point
    for (size_t side : {E_PREV, E_NEXT}) {
        uint8_t* other = at<uint8_t*>(car, side);
        const size_t back = side == E_PREV ? E_NEXT : E_PREV;
        if (other && class_of(other) == B_ENGINE && at<uint8_t*>(other, back) == car) at<uint8_t*>(other, back) = nullptr;
        at<uint8_t*>(car, side) = nullptr;
    }
}

// 1: out of its train, alone on the nearest free stretch of track as the engine puts a car (Engine_PutOnRails, from
// the car's place moved onto that stretch's point) - never coupled: the repair takes away what ends the game, it
// does not make the train again (the map's maker sees the line and puts it right in the editor).
void put_on_rails(void* w, const OffRails& off) {
    uint8_t* car = off.car;
    if (!in_level(w, car)) return;
    take_off(car);
    reinterpret_cast<PutOnRails_t>(ENGINE_LEAVE_DOTS)(car, nullptr);   // the end it still had on a point
    at<void*>(car, E_FRONT) = at<void*>(car, E_REAR) = nullptr;
    at<uint32_t>(car, E_FLAGS) &= ~REVERSED;   // set at the load from the direction against no point
    const float fx = at<float>(car, O_X), fy = at<float>(car, O_Y), fz = at<float>(car, O_Z);
    const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
    char text[200];
    uint8_t* nearest = reinterpret_cast<FindDot3D_t>(RAILMAP_FIND_NEAREST_3D)(reinterpret_cast<void*>(G_RAIL_MAP), nullptr,
                                                                              x0, y0, static_cast<int>(fz));
    int way = 0;
    uint8_t* dot = nearest ? free_stretch(nearest, &way) : nullptr;
    if (!nearest) {
        ++g_left;
        line(car, off.id, "no rail point to put it on (the map has no track) - left a car on no rails, alone");
        return;
    }
    if (!dot) {
        ++g_left;
        wsprintfA(text, "no free stretch of track within %d px of the nearest rail point %d,%d - left a car on no rails, alone",
                  FREE_REACH, at<int>(nearest, D_X), at<int>(nearest, D_Y));
        line(car, off.id, text);
        return;
    }
    // moved as the engine moves an object (its cell of the map hash with it - written straight, the hash kept the old
    // cell and the level's release could not delete the car), then put on the rails from there
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(car, nullptr, static_cast<float>(at<int>(dot, D_X)),
                                               static_cast<float>(at<int>(dot, D_Y)), static_cast<float>(at<int>(dot, D_Z)));
    reinterpret_cast<PutOnRails_t>(ENGINE_PUT_ON_RAILS)(car, nullptr);
    if (at<uint8_t*>(car, E_PREV) || at<uint8_t*>(car, E_NEXT) || !at<void*>(car, E_FRONT) || !at<void*>(car, E_REAR)) {
        const bool coupled = at<uint8_t*>(car, E_PREV) || at<uint8_t*>(car, E_NEXT);
        take_off(car);
        reinterpret_cast<PutOnRails_t>(ENGINE_LEAVE_DOTS)(car, nullptr);
        at<void*>(car, E_FRONT) = at<void*>(car, E_REAR) = nullptr;
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(car, nullptr, fx, fy, fz);
        ++g_left;
        line(car, off.id, coupled ? "put on the free stretch it coupled to a car all the same - taken off again: a car on no rails, alone"
                                  : "the engine put it on no point of the free stretch - a car on no rails, alone");
        return;
    }
    ++g_put;
    const int x1 = static_cast<int>(at<float>(car, O_X)), y1 = static_cast<int>(at<float>(car, O_Y));
    const int dx = x1 - x0, dy = y1 - y0;
    int moved = 0;
    while ((moved + 1) * (moved + 1) <= dx * dx + dy * dy) ++moved;
    wsprintfA(text, "put on the map's rails at %d,%d, alone (%d px from %d,%d; %d px along the track from its nearest point)",
              x1, y1, moved, x0, y0, way);
    line(car, off.id, text);
}

bool read_switch() {   // CarRepair = 0 in test mode: 1 and 2 off
    char test[8] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) || test[0] != '1') return true;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Gromada\\Locoland", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return true;
    DWORD value = 1, size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, "CarRepair", nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return !(r == ERROR_SUCCESS && type == REG_DWORD && value == 0);
}

}  // namespace

// frame_limit.cpp's Level_Load wrapper, before a level loads.
void car_guard_level_loading(const char* map) {
    lstrcpynA(g_level, map ? map : "?", sizeof g_level);
    g_car = nullptr;
    g_cars = g_faults = g_put = g_left = 0;
    g_off.clear();
}

// frame_limit.cpp's Level_Load wrapper, after the level is loaded: 1, the trains' links both ways, then the count.
void car_guard_level_loaded(void* w) {
    if (!w) return;
    for (const OffRails& off : g_off) put_on_rails(w, off);
    g_off.clear();
    int cars = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* car = items[i];
            if (!car || class_of(car) != B_ENGINE || (at<uint32_t>(car, O_FLAGS) & REMOVED)) continue;
            ++cars;
            uint8_t* prev = at<uint8_t*>(car, E_PREV);
            uint8_t* next = at<uint8_t*>(car, E_NEXT);
            if (prev && class_of(prev) == B_ENGINE && at<uint8_t*>(prev, E_NEXT) != car)
                fault(car, "its car in front does not have it behind");
            if (next && class_of(next) == B_ENGINE && at<uint8_t*>(next, E_PREV) != car)
                fault(car, "its car behind does not have it in front");
        }
    }
    patch::log("car check: %s: %d cars read from the map, %d in the level, %d fault(s), %d car(s) put on the rails alone, "
               "%d left on no rails%s%s", g_level, g_cars, cars, g_faults, g_put, g_left,
               g_faults > SHOWN ? " (the first 64 shown)" : "", g_repair ? "" : " - CarRepair 0: none put right");
}

void install_car_guard() {
    const struct { uintptr_t at; uintptr_t to; void* hook; } calls[] = {
        {AT_FRONT, RAILPOS_LOAD, reinterpret_cast<void*>(&front_read)},
        {AT_REAR, RAILPOS_LOAD, reinterpret_cast<void*>(&rear_read)},
        {AT_AHEAD, READ_SPRD_ID, reinterpret_cast<void*>(&ahead_read)},
        {AT_BEHIND, READ_SPRD_ID, reinterpret_cast<void*>(&behind_read)},
        {AT_SAVE_FRONT, RAILPOS_SAVE, reinterpret_cast<void*>(&front_saved)},
        {AT_SAVE_REAR, RAILPOS_SAVE, reinterpret_cast<void*>(&rear_saved)},
    };
    for (const auto& c : calls) {
        uint8_t expected[5] = {0xE8};
        const int32_t rel = static_cast<int32_t>(c.to - (c.at + 5));
        memcpy(expected + 1, &rel, 4);
        if (!patch::check(c.at, expected, sizeof expected)) {
            patch::log("skipped the car check: unexpected bytes at %08X", static_cast<unsigned>(c.at));
            return;
        }
    }
    g_repair = read_switch();
    for (const auto& c : calls) patch::write_call(c.at, nullptr, 0, c.hook, 5);
    if (!g_repair) patch::log("car check: CarRepair 0 (test mode) - faults only logged, the save's belt still on");
}
