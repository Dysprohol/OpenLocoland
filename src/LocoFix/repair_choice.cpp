// The repair point a train goes to: the key R of the player and the enemy's AI (docs/dev/engine.md "The repair
// point a train goes to", BUGS.md F57).
//
// The original: Train_GoToNearestRepair (0x4088e0, the key R) takes the repair point (VID 104) nearest to the train
// in a straight line (FindNearestSprite 0x420840: the longer side plus half the shorter) among those of army 0 AND
// army 2 alike - the player's own and the neutral ones not yet captured -, and only when there is none the nearest
// ruin of one (VID 105, the destroyed repair point); then Engine_MoveToPoint. A neutral point repairs nobody of the
// player's (Building_UpdateWorkshop repairs only its own army's cars), so a train sent there stands, unless the
// map's script captures the point as it passes; and a straight line can be the whole map by the rails. The enemy's
// AI (TrainsTact, maps\script\trainstact.lgc) sends every train to one point, the last repair point of army 1 in
// the unit list, chosen once at the level's start.
//
// Here, for every side (the maintainer, 2026-12-10: "own before the not captured, the same for everyone, it is a
// repair of the game's mechanics", "the nearest one logically by the route"): the classes in order - the train's own
// army's repair points, then the neutral ones (army 2), then the ruins of both - and the first class that has any
// gives the point; within it the nearest by the route the train would really drive, measured by the engine's own
// route search (RailPos_GetRouteLength 0x4352e0 from the first car's front, as Train_StartRoute measures a route
// when the train sets off: one-way lines, dead ends, room to reverse, other moving trains' links). A point the
// search does not reach is no candidate while another of the class is reached; when none is, the class's nearest
// in a straight line, as before. A class with one point takes it without any search - so a map with at most one
// point of each class (the 20 missions) plays as before, step for step. The enemy's AI asks for its own army's
// points only (extern 188 RepairPointFor, trainstact.lgc.patch): it captures nothing, so a neutral point would
// only hold it. The classes are by the train's engine's army, not its first car's: a car taken from another
// army keeps that army in its flags (BUGS.md F53), and classes by it sent a train to the wrong side's point.
//
// The pick reads only the world (the objects' armies and places, the rails, the trains): the same on both machines
// of a match, where the key is a command of its army that runs here at the turn's step (mp.cpp's C_REPAIR). The
// search writes the train's route (Engine.path) - put back after the measuring - and the search's own globals, which
// every search sets again.
#include "editor_text.h"
#include "patch.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <windows.h>

bool mp_repair_command(void* train);   // mp.cpp: in a match's input phase, the key's command is queued (true)
bool mp_on();                          // mp.cpp: the network mode

namespace {

constexpr uintptr_t TRAIN_GO_TO_NEAREST_REPAIR = 0x4088e0;
constexpr uintptr_t FIND_NEAREST_SPRITE = 0x420840;     // World method (mask, x, y, range) -> object
constexpr uintptr_t ENGINE_MOVE_TO_POINT = 0x4089b0;    // Engine method (x, y, z, unused, screen)
constexpr uintptr_t ENGINE_GET_FIRST = 0x409570;        // Engine method -> the first car
constexpr uintptr_t RAILMAP_NEAREST_DOT_3D = 0x4350e0;  // RailMap method (int x, y, z) -> RailDot
constexpr uintptr_t RAILPOS_ROUTE_LENGTH = 0x4352e0;    // RailPos method (goalDot, goal, command, engine) -> cost
constexpr uintptr_t SCRIPT_PUSH_OBJECT = 0x4427b0;      // Script method (object)
constexpr uintptr_t MESSAGE_TEXT = 0x4325b0;            // Player method (String* text, float x, y): script 114
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;

constexpr int EXTERN_REPAIR_POINT_FOR = 188;   // RepairPointFor(int unit): trainstact.lgc.patch
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
constexpr size_t WORLD_PLAYERS = 0x220;        // Player*[4], by army
constexpr float NO_PLACE = -999999.0f;         // a message with no place on the map (the scripts' -999999)
constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x4, LIST_ITEMS = 0xc;
constexpr int LAYERS = 13;                     // FindNearestSprite's layers 0-12
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_UPLINK = 0x44;
constexpr size_t V_NVID = 0x4, V_CLASS = 0x10;
constexpr size_t E_FRONT = 0xc8, E_PATH = 0x108, E_PATH_LENGTH = 0xacc, PATH_BYTES = 0x9c4;
constexpr size_t E_NEXT = 0xa8;   // Engine: nextCar (E_PREV 0xa4 the prevCar Engine_GetFirst follows)
constexpr int B_ENGINE = 21;
constexpr int VID_REPAIR = 104, VID_RUIN = 105;
constexpr int COM_ENGINE_MOVE = 0x17;
constexpr int NO_ROUTE = 0xffff;               // g_searchBestCost when the search did not reach the point
constexpr int ARMY_NEUTRAL = 2;
constexpr float RANGE = 15000.0f;              // the original's range
constexpr int MAX_POINTS = 64;

using Find_t = uint8_t*(__fastcall*)(uint8_t* world, void* edx, uint32_t mask, float x, float y, float range);
using Move_t = int(__fastcall*)(uint8_t* engine, void* edx, float x, float y, float z, int unused, int screen);
using First_t = uint8_t*(__fastcall*)(uint8_t* engine, void* edx);
using Dot_t = uint8_t*(__fastcall*)(uint8_t* map, void* edx, int x, int y, int z);
using Route_t = int(__fastcall*)(uint8_t* pos, void* edx, uint8_t* dot, uint8_t* goal, int command, uint8_t* engine);
using PushObject_t = void(__fastcall*)(uint8_t* script, void* edx, uint8_t* object);
using Go_t = int(__fastcall*)(uint8_t* engine, void* edx);
using MessageText_t = void(__fastcall*)(uint8_t* player, void* edx, char** text, float x, float y);

struct Value {   // a value of the script's stack, as script_value.h has it
    uint8_t flags;   // 0x10: an object
    uint8_t reserved[3];
    int32_t value;
    char* text;
};

template <typename T> T& at(uint8_t* p, size_t offset) { return *reinterpret_cast<T*>(p + offset); }
uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }
int army_of(uint8_t* o) { return static_cast<int>((at<uint32_t>(o, O_FLAGS) >> 10) & 3); }

struct Class {
    const char* name;
    int nvid;
    uint32_t armies;   // bit per army
};

struct Pick {
    uint8_t* point = nullptr;
    const char* klass = "none";
    int army = 0;         // the train's own army (its engine's): the classes are picked by it
    int cost = -1;        // route cost; -1: taken without a search (one point) or in a straight line
    int points = 0;       // of the class
    int reached = 0;      // of them, reached by the route search
    double ms = 0;        // the searches' time (the log only)
    char costs[200] = ""; // each searched point's place and cost (the log only)
};

// The class's points in FindNearestSprite's order (layers 0-12, each list from its end), as it walks for the mask
// of a VID: top objects (no uplink) of that VID whose army is one of the class's.
int points_of(const Class& c, uint8_t** out) {
    int n = 0;
    uint8_t* w = world();
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = at<int>(list, LIST_COUNT) - 1; items && i >= 0; --i) {
            uint8_t* o = items[i];
            if (!o || at<uint8_t*>(o, O_UPLINK)) continue;
            uint8_t* vid = at<uint8_t*>(o, O_VID);
            if (!vid || at<int>(vid, V_NVID) != c.nvid || !(c.armies & (1u << army_of(o)))) continue;
            if (n < MAX_POINTS) out[n++] = o;
        }
    }
    return n;
}

// The route cost from the train's first car to the rail point nearest to the object (the point Engine_MoveToPoint
// would give it), NO_ROUTE when the search does not reach it. The first car's route is put back.
int route_cost(uint8_t* first, uint8_t* object) {
    uint8_t* map = reinterpret_cast<uint8_t*>(G_RAIL_MAP);
    uint8_t* dot = reinterpret_cast<Dot_t>(RAILMAP_NEAREST_DOT_3D)(
        map, nullptr, static_cast<int>(at<float>(object, O_X)), static_cast<int>(at<float>(object, O_Y)),
        static_cast<int>(at<float>(object, O_Z)));
    if (!dot || !at<uint8_t*>(first, E_FRONT)) return NO_ROUTE;
    static uint8_t path[PATH_BYTES];
    std::memcpy(path, first + E_PATH, PATH_BYTES);
    const int length = at<int>(first, E_PATH_LENGTH);
    int cost = reinterpret_cast<Route_t>(RAILPOS_ROUTE_LENGTH)(first + E_FRONT, nullptr, dot, nullptr, COM_ENGINE_MOVE, first);
    std::memcpy(first + E_PATH, path, PATH_BYTES);
    at<int>(first, E_PATH_LENGTH) = length;
    if (cost < 0) cost = -cost;   // the train turns round first
    return cost >= NO_ROUTE ? NO_ROUTE : cost;
}

// The train's army is its engine's (the car the key R and a match's command pass): the first car may be a
// car taken from another army, which keeps that army in its flags (BUGS.md F53) - classes by the front car
// sent an army-0 train to an army-3 point as its own. A wagon passed instead: its train's engine is walked
// to from the first car; none found: the passed car's.
int train_army(uint8_t* car, uint8_t* first) {
    auto is_engine = [](uint8_t* o) {
        uint8_t* vid = at<uint8_t*>(o, O_VID);
        return vid && at<int>(vid, V_CLASS) == B_ENGINE;
    };
    if (is_engine(car)) return army_of(car);
    for (uint8_t* o = first; o; o = at<uint8_t*>(o, E_NEXT)) {
        if (is_engine(o)) return army_of(o);
        if (at<uint8_t*>(o, E_NEXT) == first) break;   // a cycle back to the first car: no engine among the cars
    }
    return army_of(car);
}

Pick pick_point(uint8_t* car, bool own_only) {
    Pick p;
    uint8_t* first = reinterpret_cast<First_t>(ENGINE_GET_FIRST)(car, nullptr);
    if (!first) first = car;
    const int army = train_army(car, first);
    p.army = army;
    const Class classes[3] = {
        {"own", VID_REPAIR, 1u << army},
        {"not captured", VID_REPAIR, army == ARMY_NEUTRAL ? 0u : 1u << ARMY_NEUTRAL},
        {"ruin", VID_RUIN, (1u << army) | (1u << ARMY_NEUTRAL)},
    };
    const int count = own_only ? 1 : 3;
    uint8_t* points[MAX_POINTS];
    for (int k = 0; k < count; ++k) {
        const Class& c = classes[k];
        if (!c.armies) continue;
        const int n = points_of(c, points);
        if (!n) continue;
        p.klass = c.name;
        p.points = n;
        if (n == 1) {
            p.point = points[0];
            return p;
        }
        LARGE_INTEGER t0, t1, f;
        QueryPerformanceCounter(&t0);
        int best = NO_ROUTE;
        for (int i = 0; i < n; ++i) {
            const int cost = route_cost(first, points[i]);
            if (cost < NO_ROUTE) ++p.reached;
            const size_t used = std::strlen(p.costs);
            if (used + 40 < sizeof p.costs)
                std::snprintf(p.costs + used, sizeof p.costs - used, cost < NO_ROUTE ? "%s%.0f,%.0f: %d" : "%s%.0f,%.0f: none",
                              used ? "; " : "", at<float>(points[i], O_X), at<float>(points[i], O_Y), cost);
            if (cost < best) best = cost, p.point = points[i];
        }
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&f);
        p.ms = 1000.0 * static_cast<double>(t1.QuadPart - t0.QuadPart) / static_cast<double>(f.QuadPart);
        if (p.point) {
            p.cost = best;
            return p;
        }
        // none reached by the rails: the class's nearest in a straight line, the original's measure
        uint32_t mask = 0x800u | static_cast<uint32_t>(c.nvid);
        for (int a = 0; a < 4; ++a)
            if (c.armies & (1u << a)) mask |= 0x10000u << a;
        p.point = reinterpret_cast<Find_t>(FIND_NEAREST_SPRITE)(world(), nullptr, mask, at<float>(first, O_X),
                                                                at<float>(first, O_Y), RANGE);
        if (p.point) return p;
    }
    p.klass = "none";
    return p;
}

void log_pick(const char* who, uint8_t* car, const Pick& p) {
    if (!p.point) {
        patch::log("repair: %s train of army %d at %.0f,%.0f -> no repair point", who, p.army, at<float>(car, O_X),
                   at<float>(car, O_Y));
        return;
    }
    patch::log("repair: %s train of army %d at %.0f,%.0f -> %s point at %.0f,%.0f (army %d), %s; %d of the class, %d "
               "reached, %.2f ms", who, p.army, at<float>(car, O_X), at<float>(car, O_Y), p.klass,
               at<float>(p.point, O_X), at<float>(p.point, O_Y), army_of(p.point),
               p.points == 1 ? "the only one" : p.cost >= 0 ? "nearest by the route" : "none reached: nearest in a straight line",
               p.points, p.reached, p.ms);
    if (p.costs[0]) patch::log("repair:   route costs %s", p.costs);
}

Go_t g_go = nullptr;

// What the key R does when the player has no repair point of their own, said on the message lines of the train's
// army's player, as the scripts' MessageText does: going to a neutral one, which a map may let them capture (its
// place is the line's click), or none to go to (a ruin repairs nobody either). Not in a match: a message's line is
// an object of the world, made for one machine's player only.
void tell(uint8_t* car, const Pick& p) {
    if (mp_on() || (p.point && p.klass[0] == 'o')) return;   // the own point: nothing to tell
    const int army = p.army;
    uint8_t* player = at<uint8_t*>(world(), WORLD_PLAYERS + 4 * army);
    if (!player) return;
    const bool capture = p.point && p.klass[0] == 'n';
    static std::string text;
    text = capture ? ui_text("PlayRepairCapture", "NO REPAIR POINT OF YOURS - THE TRAIN GOES TO CAPTURE ONE!")
                   : ui_text("PlayRepairNone", "NO REPAIR POINT OF YOURS!");
    char* chars = text.data();
    reinterpret_cast<MessageText_t>(MESSAGE_TEXT)(player, nullptr, &chars, capture ? at<float>(p.point, O_X) : NO_PLACE,
                                                  capture ? at<float>(p.point, O_Y) : NO_PLACE);
}

// Train_GoToNearestRepair (thiscall Engine*): the key R of the flagman's train, and mp.cpp's C_REPAIR.
int __fastcall go_to_repair(uint8_t* car, void*) {
    if (mp_repair_command(car)) return 0;
    const Pick p = pick_point(car, false);
    log_pick("the key R:", car, p);
    tell(car, p);
    if (!p.point) return 0;
    reinterpret_cast<Move_t>(ENGINE_MOVE_TO_POINT)(car, nullptr, at<float>(p.point, O_X), at<float>(p.point, O_Y),
                                                   at<float>(p.point, O_Z), 0, 0);
    return 0;
}

}  // namespace

// mp.cpp's C_REPAIR at the turn's step: the same as the key outside a match.
void repair_choice_go(void* car) {
    const Pick p = pick_point(static_cast<uint8_t*>(car), false);
    log_pick("a match's command:", static_cast<uint8_t*>(car), p);
    if (p.point)
        reinterpret_cast<Move_t>(ENGINE_MOVE_TO_POINT)(static_cast<uint8_t*>(car), nullptr, at<float>(p.point, O_X),
                                                       at<float>(p.point, O_Y), at<float>(p.point, O_Z), 0, 0);
}

// RepairPointFor(int unit) (188): the repair point of the unit's own army its train goes to (trainstact.lgc.patch,
// the enemy's AI), 0 when its army has none or the unit is no train car.
bool repair_choice_extern(uint8_t* w, int function) {
    if (function != EXTERN_REPAIR_POINT_FOR) return false;
    int32_t& count = at<int32_t>(w, WORLD_SCRIPT_COUNT);
    auto* values = at<Value*>(w, WORLD_SCRIPT_VALUES);
    uint8_t* car = nullptr;
    if (count > 0) {
        const Value& top = values[--count];
        if (top.flags & 0x10) car = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(top.value)));
    }
    uint8_t* vid = car ? at<uint8_t*>(car, O_VID) : nullptr;
    uint8_t* point = nullptr;
    if (vid && at<int>(vid, V_CLASS) == B_ENGINE) {
        const Pick p = pick_point(car, true);
        if (p.points > 1) log_pick("the AI's", car, p);   // one point: as before, nothing to tell
        point = p.point;
    }
    reinterpret_cast<PushObject_t>(SCRIPT_PUSH_OBJECT)(w + WORLD_SCRIPT, nullptr, point);
    return true;
}

void install_repair_choice() {
    // LOCOFIX_TEST_NO_REPAIR_HOOK=1 (tests): the hook is left out, as on an exe whose bytes differ - a match must then
    // refuse to start (mp.cpp)
    char test[8] = "";
    if (GetEnvironmentVariableA("LOCOFIX_TEST_NO_REPAIR_HOOK", test, sizeof test) && test[0] == '1') {
        patch::log("repair: LOCOFIX_TEST_NO_REPAIR_HOOK - Train_GoToNearestRepair is not hooked");
        return;
    }
    // sub esp,8 / push esi / mov esi,ecx
    const uint8_t start[] = {0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF1};
    g_go = reinterpret_cast<Go_t>(patch::hook(TRAIN_GO_TO_NEAREST_REPAIR, start, sizeof start,
                                              reinterpret_cast<void*>(&go_to_repair), "Train_GoToNearestRepair"));
}

// mp.cpp: a match starts only with the key R hooked - unhooked, the original would run in the input phase on the
// pressing machine alone, never as the match's C_REPAIR command.
bool repair_choice_hooked() { return g_go != nullptr; }
