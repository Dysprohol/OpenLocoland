// View walls (docs/dev/editor-mission.md "View walls"; GitHub issue #14 point 2): lines a map's author draws so that
// units on one side do not see - and so do not pick, fire at or drive to fire at - units on the other. The geometry is
// view_walls.h's; this file reads a map's walls as its level loads and asks them where the engine chooses and fires.
//
// The walls are the map script's `#define VIEW_WALL<n> "x,y;x,y;..."` lines (map x and y, whole pixels; read by
// map_script_defines, red_lights.cpp, as the editor's other settings are). No object and no script function: a map
// without them plays exactly as before - every hook below returns at its first test -, and an older version reads
// defines it does not use and plays the map as if there were no wall.
//
// Where the engine is asked (each site's bytes checked before it is written):
//  - Object_CanSee (0x44b4a0), the original's own empty test (`mov eax,1 / ret 4`), which Object_FindTarget asks for
//    every candidate in range: every unit that fires on its own chooses there (Unit_Action, Engine_UpdateAttack,
//    Creature_Action, the aircraft, the balloons);
//  - Object_UpdateAttack (0x44b792), the shot itself, after the range test: a goal behind a wall is "out of range"
//    (the engine's own 1 / 2: a standing gun drops it and chooses again, a moving unit goes nearer), so an order or a
//    script's ACT_ATTACK does not fire through either;
//  - Train_GetGoalRangeState (0x40b2c0): a train attacking a goal it does not see is not "in range" - it does not stop
//    there and, standing, sets off again (Train_Update asks one frame in five);
//  - the route search (RailDot_Search, 0x432e2a): a rail point within shooting distance of the goal ends the route only
//    when the goal is seen from it, else the search goes on as for a point out of range. When no point sees it the
//    search ends at the point nearest the goal, as for a goal out of reach in the original: the train drives there
//    and stands, and its guns fire once they see;
//  - the grudge of a neutral's armed units (factions.cpp note_hit asks view_walls_see): they answer a hit they see.
// Not blocked: a shell already flying and its splash; an attack on a point (the goal the empty-VID marker - a blind
// shot over the wall, the player's or a script's, which keeps the mortars useful); flying units, as seekers and as
// targets (they see over a wall; Object_FindTarget skips CanSee for a flier already).
//
// Test mode (LOCOFIX_TEST=1) only, and never in a network match: LOCOFIX_VIEW_WALLS=off leaves a map's walls unread
// (the same map with and without them), =log writes the blocked choices to LocoFix.log (the first 200 of a level,
// then every 500th of each kind).
#include "patch.h"
#include "view_walls.h"
#include "car_guns.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

std::unordered_map<std::string, std::string> map_script_defines(const char* map);   // red_lights.cpp
bool mp_on();                                                                         // mp.cpp

namespace {

constexpr uintptr_t CAN_SEE = 0x44b4a0;           // Object_CanSee: mov eax,1 / ret 4
constexpr uintptr_t FIRE = 0x44b792;              // Object_UpdateAttack, in range: mov edx,[esi+0x1c] / mov eax,[esi]
constexpr uintptr_t FIRE_ON = 0x44b797;
constexpr uintptr_t FIRE_OUT_OF_RANGE = 0x44b77b; // the result 1 / 2 of a goal out of range
constexpr uintptr_t RANGE_STATE = 0x40b2c0;       // Train_GetGoalRangeState: push ebx / push ebp / push esi / push edi / mov edi,ecx
constexpr uintptr_t ROUTE_IN_RANGE = 0x432e2a;    // RailDot_Search, a point within shooting distance: mov eax,[g_searchBestDot]
constexpr uintptr_t ROUTE_ON = 0x432e2f;
constexpr uintptr_t ROUTE_NEXT = 0x432eb5;        // the point is not an end
constexpr uintptr_t G_SEARCH_BEST_DOT = 0x5d1604;
constexpr uintptr_t G_SEARCH_GOAL = 0x5d1468;
constexpr uintptr_t G_EMPTY_VID = 0x5d3a60;       // Vid*: the markers' type (ACT_COOR_ATTACK's goal)
constexpr uintptr_t ENGINE_GET_FIRST = 0x409570;
constexpr uintptr_t ENGINE_GET_LAST = 0x409590;
constexpr uintptr_t BEGIN_SEARCH = 0x435180;
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;            // g_railMap (RailMap_BeginSearch's this)      // RailMap_BeginSearch: push ebx / push ebp / mov ebp,[esp+0x14]
constexpr size_t MAP_DOT_COUNT = 0x14, MAP_DOT_ITEMS = 0x1c;   // RailMap +0x10 PtrArray dots: count +4, items +0xc
constexpr int COM_ENGINE_ATTACK = 0x1c, COM_ENGINE_ONEATTACK = 0x1d;

// GameObject, Vid, Engine, RailDot (re/types.txt)
constexpr size_t O_VID = 0x1c, O_X = 0x30, O_Y = 0x34, O_GOAL = 0x3c, O_LINK = 0x40, O_UPLINK = 0x44;
constexpr size_t V_NVID = 0x04, V_SPRITE_TYPE = 0x0c, V_LINK = 0x5c;
constexpr size_t E_ATTACK_CAR = 0xac, E_NEXT_CAR = 0xa8;   // Engine.attackCar; the next car (Engine_GetNext)
constexpr size_t DOT_X = 0xe0, DOT_Y = 0xe4;
constexpr uint32_t U_AVIA = 8;

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

std::vector<view_walls::Wall> g_walls;   // the level's; empty: every hook returns at once
bool g_log = false;

enum Kind { CHOICE, SHOT, TRAIN_RANGE, ROUTE_POINT, GRUDGE, ROUTE_GOAL, KINDS };
const char* const KIND_NAME[KINDS] = {"a target choice", "a shot", "a train's range", "a route's end", "a grudge",
                                      "a route's goal point"};
unsigned g_count[KINDS] = {};
unsigned g_lines = 0;

bool test_mode() {
    char value[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
}

view_walls::Point place(const void* o) { return {view_walls::whole_pixel(at<float>(o, O_X)), view_walls::whole_pixel(at<float>(o, O_Y))}; }

// A flier, or something riding on one (a gun on an airship's cart has its carrier's uplink): above every wall.
bool flies(const void* o) {
    for (int depth = 0; o && depth < 4; ++depth, o = at<const void*>(o, O_UPLINK)) {
        const void* vid = at<const void*>(o, O_VID);
        if (vid && (at<uint32_t>(vid, V_SPRITE_TYPE) & U_AVIA)) return true;
    }
    return false;
}

bool is_marker(const void* o) { return at<const void*>(o, O_VID) == *reinterpret_cast<const void* const*>(G_EMPTY_VID); }

int nvid(const void* o) {
    const void* vid = o ? at<const void*>(o, O_VID) : nullptr;
    return vid ? at<int>(vid, V_NVID) : -1;
}

void note(Kind kind, view_walls::Point from, int from_vid, const void* to) {
    const unsigned n = ++g_count[kind];
    if (!g_log || (g_lines >= 200 && n % 500 != 0)) return;
    ++g_lines;
    const view_walls::Point p = place(to);
    patch::log("view walls: blocked %s (%u) - VID %d at %d,%d does not see VID %d at %d,%d", KIND_NAME[kind], n, from_vid,
               from.x, from.y, nvid(to), p.x, p.y);
}

// Whether `self` sees `target` (no walls, a flier or a marker: yes).
bool sees(const void* self, const void* target, Kind kind) {
    if (g_walls.empty() || !self || !target || flies(self) || flies(target) || is_marker(target)) return true;
    const view_walls::Point p = place(self);
    if (view_walls::sees(g_walls, p, place(target))) return true;
    note(kind, p, nvid(self), target);
    return false;
}

// ---- Object_CanSee ----
int __fastcall can_see(void* self, void*, void* target) { return sees(self, target, CHOICE) ? 1 : 0; }

// ---- the shot ----
int __cdecl shot_blocked(void* self) {
    if (g_walls.empty()) return 0;
    return sees(self, at<void*>(self, O_GOAL), SHOT) ? 0 : 1;
}

uintptr_t g_fire_on = FIRE_ON, g_fire_out = FIRE_OUT_OF_RANGE;
int g_tmp = 0;

// In place of `mov edx,[esi+0x1c] / mov eax,[esi]`: esi the object; the stack and the x87 stack as at the jump in.
__declspec(naked) void fire_test() {
    __asm {
        pushad
        push esi
        call shot_blocked
        add esp, 4
        mov g_tmp, eax
        popad
        cmp g_tmp, 0
        jne out_of_range
        mov edx, [esi + 0x1c]
        mov eax, [esi]
        jmp dword ptr [g_fire_on]
    out_of_range:
        jmp dword ptr [g_fire_out]
    }
}

// ---- a train's range ----
using RangeState_t = int(__thiscall*)(void* car);
RangeState_t g_range_state = nullptr;   // the original, through its trampoline
int walled_range(void* car, int result);   // below, with the route's goal point

int __fastcall range_state(void* car, void*) {
    const int result = g_range_state(car);
    if (g_walls.empty() || result == 2) return result;   // no walls, or not an attack: the original
    return walled_range(car, result);
}

// ---- the route search ----
int __cdecl route_point_blocked(void* dot) {
    if (g_walls.empty()) return 0;
    const void* goal = *reinterpret_cast<void* const*>(G_SEARCH_GOAL);
    if (!dot || !goal || flies(goal) || is_marker(goal)) return 0;
    const view_walls::Point p{view_walls::clamp_coord(at<int>(dot, DOT_X)), view_walls::clamp_coord(at<int>(dot, DOT_Y))};
    if (view_walls::sees(g_walls, p, place(goal))) return 0;
    note(ROUTE_POINT, p, -1, goal);
    return 1;
}

uintptr_t g_route_on = ROUTE_ON, g_route_next = ROUTE_NEXT, g_best_dot = G_SEARCH_BEST_DOT;

// In place of `mov eax,[g_searchBestDot]`: ebp the point; ecx (the shooting distance) and the rest are kept.
__declspec(naked) void route_test() {
    __asm {
        pushad
        push ebp
        call route_point_blocked
        add esp, 4
        mov g_tmp, eax
        popad
        cmp g_tmp, 0
        jne not_an_end
        mov eax, g_best_dot
        mov eax, [eax]
        jmp dword ptr [g_route_on]
    not_an_end:
        jmp dword ptr [g_route_next]
    }
}

// ---- where a train attacking drives ----
//
// A train ordered to attack drives to its goal object with no goal point of its own (Train_Update: RailPos_FindRoute
// with the engine's goalDot, 0 for an attack): RailDot_Search ends the route at shooting distance or else at the rail
// point nearest to the goal, and the train stops on the way where Train_GetGoalRangeState says the goal is in range.
// Behind a wall the nearest point does not see the goal: the train stood there, could not fire, set off again and came
// back. So when the rail point nearest to the goal does not see it, the search gets a goal point, and the train does
// one of two defined things (Goal below): it drives to where it sees and reaches the goal, or drops the order -
//   IN_REACH      the nearest rail point (the engine's octagonal distance) whose stretch of track within the train's
//                 length sees the goal and which is within the attacking car's reach: it drives there and stops on the
//                 way where the attacking car sees and reaches the goal;
//   OUT_OF_REACH  points see it, none within reach: the attack is dropped where the train is (walled_range below) - it
//                 stops, as for a goal it has no route to, and waits for its player;
//   NONE_SEES     no point sees it (walled in all round): the same - the attack is dropped where the train is.
// The attacking car's reach is its gun's battleRange (the weapon record of the turret linked to it, or the airship
// cart's own - as Train_GetAttackRange reads it), truncated to whole pixels; a train with no attacking car: the longest
// reach of its cars that have ammo. Every number is an integer of the map, the points in the rail map's order: the
// same on every machine. A map with no walls never gets here: every hook returns the original first when the wall list
// is empty.
using BeginSearch_t = int(__thiscall*)(void* map, void* goal_dot, void* goal, int command, void* engine);
BeginSearch_t g_begin_search = nullptr;

int octagonal(view_walls::Point a, view_walls::Point b) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x, dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    return dx > dy ? dx + dy / 2 : dy + dx / 2;
}
view_walls::Point dot_place(const void* dot) {
    return {view_walls::clamp_coord(at<int>(dot, DOT_X)), view_walls::clamp_coord(at<int>(dot, DOT_Y))};
}

enum Goal { AS_BEFORE, IN_REACH, OUT_OF_REACH, NONE_SEES };
const char* const GOAL_NAME[] = {"as before", "in reach", "out of reach: the attack dropped", "nothing sees it: stands"};

// An answer: the goal point for an attack on a goal in one cell of the map, for one train's length and reach.
//
// The answer is a function of its key alone - the goal's 8 px cell (the goal point is chosen for the cell's middle, at
// most 4 px from the goal: half of stretch_sees' step), the rail map, the train's length and its reach, each rounded -
// never of the order in which trains asked: kept answers only spare a scan. So two trains of different reach at one
// goal each get their own, and a goal that moves costs one scan per cell it enters (per length and reach that ask).
struct SeeingMemo {
    const void* map = nullptr;
    view_walls::Point cell{-1, -1};   // the goal's cell's middle
    int count = -1, radius = -1, need = -1, reach = -1;
    void* dot = nullptr;
    int index = -1;                   // the dot's place in the rail map's list, checked before a kept answer is used
    view_walls::Point at_dot{-1, -1};
    Goal kind = AS_BEFORE;
};
constexpr size_t MEMOS = 16;
std::vector<SeeingMemo> g_seen;   // replaced in turn - which one goes changes only what a later answer costs
size_t g_seen_next = 0;

// A rail point is freed in play when its last rail goes - a script's Destroy, Genocide, ReplaceUnit or act 134, act 60
// that makes a rail's points anew (engine_acts.cpp's dot_release) - and the count alone may come back the same. So the
// kept answers go at every release (engine_acts.cpp calls this), and one is used only while its point is still in the
// list at its index and place (a point freed and another made at its address and index is a live point all the same).
bool kept_dot_holds(const SeeingMemo& m, int count, void* const* items) {
    if (!m.dot) return true;
    return items && m.index >= 0 && m.index < count && items[m.index] == m.dot && dot_place(m.dot).x == m.at_dot.x &&
           dot_place(m.dot).y == m.at_dot.y;
}

// What the searches cost (written at the level's end): scans of the rail points, the points scanned, the longest scan.
struct Cost {
    unsigned scans = 0, memo_hits = 0, max_points = 0;
    uint64_t points = 0, ticks = 0, max_ticks = 0;
};
Cost g_cost;
// The cost in LocoFix.log (only this machine's log: nothing of the game's state) - at the level's end, and as it goes at
// the 1st, 2nd, 4th, 8th... scan (a network match never reaches the level's end in a test).
void log_cost(const char* when) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    const double us = f.QuadPart ? 1e6 / static_cast<double>(f.QuadPart) : 0;
    patch::log("view walls: %s - goal point scans %u (answers kept: %u), %llu rail points scanned, the most in one scan %u, "
               "%.0f us in all, %.0f us the longest",
               when, g_cost.scans, g_cost.memo_hits, static_cast<unsigned long long>(g_cost.points), g_cost.max_points,
               static_cast<double>(g_cost.ticks) * us, static_cast<double>(g_cost.max_ticks) * us);
}
// Whether the track sees the goal from everywhere within `radius` of a rail point (along its links, through the points
// beyond while the radius lasts): places every 8 px on each link's straight line. The rail points of a straight track
// lie far apart, so the points alone say nothing of the places between them, where the train's cars stand.
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, LINK_SIZE = 0x14;   // RailDot.linkCount, links[6]; RailLink.dot +0
bool stretch_sees(void* from, int radius, view_walls::Point goal) {
    std::vector<std::pair<void*, int>> todo{{from, radius}};   // (a rail point, the length left from it)
    std::vector<void*> done;
    while (!todo.empty()) {
        void* dot = todo.back().first;
        const int left = todo.back().second;
        todo.pop_back();
        if (std::find(done.begin(), done.end(), dot) != done.end()) continue;
        done.push_back(dot);
        const view_walls::Point a = dot_place(dot);
        const int links = (std::min)(at<int>(dot, DOT_LINK_COUNT), 6);
        for (int i = 0; i < links; ++i) {
            void* other = *reinterpret_cast<void* const*>(reinterpret_cast<const uint8_t*>(dot) + DOT_LINKS + i * LINK_SIZE);
            if (!other) continue;
            const view_walls::Point b = dot_place(other);
            const int64_t dx = b.x - a.x, dy = b.y - a.y;
            int length = 0;
            while (static_cast<int64_t>(length + 1) * (length + 1) <= dx * dx + dy * dy) ++length;   // whole pixels, no floats
            for (int s = 8; s <= (std::min)(length, left); s += 8) {
                const view_walls::Point p{static_cast<int>(a.x + dx * s / length), static_cast<int>(a.y + dy * s / length)};
                if (!view_walls::sees(g_walls, p, goal)) return false;
            }
            if (left > length) todo.push_back({other, left - length});
        }
    }
    return true;
}

// A car's reach: its gun's battleRange (Train_GetAttackRange's reading: the turret linked to the car when it is the
// car's own turret VID, or the airship cart's own weapon), 0 with no gun or no ammo - or a mod's extra guns' longest
// (car_guns_reach: nextGun guns with shells, freeShots ones with none), whichever is longer.
constexpr size_t CAR_AMMO = 0x80, VID_KIND = 0x04, VID_TURRET = 0x5c, VID_WEAPON = 0x404, WEAPON_RANGE = 0x18;
constexpr int VID_KIND_AIRSHIP_CART = 0x23;
int own_reach(const void* car);
int car_reach(const void* car) {
    if (!car) return 0;
    return (std::max)(own_reach(car), car_guns_reach(static_cast<uint8_t*>(const_cast<void*>(car))));
}
int own_reach(const void* car) {
    if (at<int>(car, CAR_AMMO) / 64 <= 0) return 0;
    const void* vid = at<const void*>(car, O_VID);
    if (!vid) return 0;
    const void* weapon = nullptr;
    if (at<int>(vid, VID_KIND) == VID_KIND_AIRSHIP_CART) {
        weapon = at<const void*>(vid, VID_WEAPON);
    } else {
        const void* link = at<const void*>(car, O_LINK);
        const void* link_vid = link ? at<const void*>(link, O_VID) : nullptr;
        if (!link_vid || link_vid != at<const void*>(vid, VID_TURRET)) return 0;
        weapon = at<const void*>(link_vid, VID_WEAPON);
    }
    if (!weapon) return 0;
    const float r = at<float>(weapon, WEAPON_RANGE);
    return r > 0 && r < 100000 ? static_cast<int>(r) : 0;
}

// What a goal point must give this train (view_walls::needs_of): its length and the attacking car's place in it and
// reach (no attacking car: the longest reach of its cars with ammo, that car measured). Integers of the map only.
using view_walls::TrainNeeds;
TrainNeeds train_needs(void* engine) {
    const void* attacker = at<const void*>(engine, E_ATTACK_CAR);
    int length = 0, offset = 0, best = -1;
    view_walls::Point prev{};
    int n = 0;
    for (void* c = reinterpret_cast<void*(__thiscall*)(void*)>(ENGINE_GET_FIRST)(engine); c && n < 64; c = at<void*>(c, E_NEXT_CAR), ++n) {
        const view_walls::Point p = place(c);
        if (n) length += octagonal(prev, p);
        prev = p;
        const int r = car_reach(c);
        if (attacker ? c == attacker : r > best) best = r, offset = length;
    }
    return view_walls::needs_of(length, offset, best);
}

// The goal point for an attack on `goal` by a train of these needs (see the head of this part); kept in g_seen.
const SeeingMemo& seeing_dot(void* map, const void* goal, const TrainNeeds& t) {
    const int count = at<int>(map, MAP_DOT_COUNT);
    void* const* items = at<void* const*>(map, MAP_DOT_ITEMS);
    const view_walls::Point at_goal = place(goal), g{view_walls::goal_cell(at_goal.x), view_walls::goal_cell(at_goal.y)};
    for (const SeeingMemo& m : g_seen)
        if (m.map == map && m.cell.x == g.x && m.cell.y == g.y && m.count == count && m.radius == t.radius && m.need == t.need &&
            m.reach == t.reach && kept_dot_holds(m, count, items)) {
            ++g_cost.memo_hits;
            return m;
        }
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);   // the cost's log only
    SeeingMemo m;
    m.map = map, m.cell = g, m.count = count, m.radius = t.radius, m.need = t.need, m.reach = t.reach;
    if (count > 0 && items) {
        std::vector<std::pair<int, int>> order;   // (distance to the goal, index) of the points that see it
        int nearest = -1, nearest_distance = 0;
        bool nearest_sees = false;
        for (int i = 0; i < count; ++i) {
            const view_walls::Point p = dot_place(items[i]);
            const int d = octagonal(p, g);
            const bool s = view_walls::sees(g_walls, p, g);
            if (nearest < 0 || d < nearest_distance) nearest = i, nearest_distance = d, nearest_sees = s;
            if (s) order.push_back({d, i});
        }
        if (nearest >= 0 && !nearest_sees) {   // the nearest sees it: the search as before
            std::sort(order.begin(), order.end());
            for (const auto& o : order)   // nearest first: in reach, with room for the train
                if (t.need > 0 && o.first <= t.need && stretch_sees(items[o.second], t.radius, g)) {
                    m.dot = items[o.second], m.index = o.second, m.kind = IN_REACH;
                    break;
                }
            if (!m.dot && !order.empty()) m.dot = items[order.front().second], m.index = order.front().second, m.kind = OUT_OF_REACH;   // none in reach
            if (!m.dot) m.dot = items[nearest], m.index = nearest, m.kind = NONE_SEES;
            m.at_dot = dot_place(m.dot);
        }
    }
    QueryPerformanceCounter(&t1);
    const uint64_t ticks = static_cast<uint64_t>(t1.QuadPart - t0.QuadPart);
    ++g_cost.scans;
    g_cost.points += count > 0 ? count : 0;
    g_cost.ticks += ticks;
    g_cost.max_ticks = (std::max)(g_cost.max_ticks, ticks);
    g_cost.max_points = (std::max)(g_cost.max_points, static_cast<unsigned>(count > 0 ? count : 0));
    if ((g_cost.scans & (g_cost.scans - 1)) == 0) log_cost("so far");
    if (g_seen.size() < MEMOS) {
        g_seen.push_back(m);
        return g_seen.back();
    }
    const size_t i = g_seen_next;
    g_seen[i] = m;
    g_seen_next = (g_seen_next + 1) % MEMOS;
    return g_seen[i];
}

// The answer for the engine's goal now.
const SeeingMemo& goal_answer(void* engine, const void* goal) {
    return seeing_dot(reinterpret_cast<void*>(G_RAIL_MAP), goal, train_needs(engine));
}

int __fastcall begin_search(void* map, void*, void* goal_dot, void* goal, int command, void* engine) {
    if (g_walls.empty()) return g_begin_search(map, goal_dot, goal, command, engine);   // no walls: the original
    if (engine && goal && !goal_dot && (command == COM_ENGINE_ATTACK || command == COM_ENGINE_ONEATTACK) && !flies(goal) &&
        !is_marker(goal)) {
        const SeeingMemo& m = seeing_dot(map, goal, train_needs(engine));
        if (m.dot && m.kind == IN_REACH) {   // else the range test drops the attack
            const unsigned n = ++g_count[ROUTE_GOAL];
            if (g_log && (g_lines < 200 || n % 500 == 0)) {
                ++g_lines;
                const view_walls::Point p = dot_place(m.dot), g = place(goal);
                patch::log("view walls: %s (%u) - VID %d's train drives to %d,%d (%s, reach %d, the goal within %d) for VID %d at %d,%d",
                           KIND_NAME[ROUTE_GOAL], n, nvid(engine), p.x, p.y, GOAL_NAME[m.kind], m.reach, m.need, nvid(goal), g.x, g.y);
            }
            goal_dot = m.dot;
        }
    }
    return g_begin_search(map, goal_dot, goal, command, engine);
}

// The range test's answer with walls (range_state above): 1 where the train is to stand. Where no rail point both sees
// the goal and has it within reach (OUT_OF_REACH; none sees it at all: NONE_SEES), the attack is dropped there and then,
// as Train_Update drops an order it finds no route for (Engine_SetTrainCommand with nothing, 0x40b889): the train stops where it is - behind the wall,
// out of the goal's sight - and waits for its player. (Standing at the nearest point that sees, the first answer
// tried, left it in the sight of a goal that outranged it: case E's train was shot to pieces there.)
constexpr uintptr_t ENGINE_SET_TRAIN_COMMAND = 0x4078f0;
int walled_range(void* car, int result) {
    void* goal = at<void*>(car, O_GOAL);
    if (!goal || flies(goal) || is_marker(goal)) return result;
    if (result == 1) {
        // The car whose guns the original measured: the train's attacking car when it has one, else its first car.
        void* from = at<void*>(car, E_ATTACK_CAR);
        if (!from) from = reinterpret_cast<void*(__thiscall*)(void*)>(ENGINE_GET_FIRST)(car);
        if (!from || sees(from, goal, TRAIN_RANGE)) return 1;
    }
    const SeeingMemo& m = goal_answer(car, goal);
    if (m.kind != OUT_OF_REACH && m.kind != NONE_SEES) return 0;   // a point in reach sees it: drives there
    const unsigned n = ++g_count[ROUTE_GOAL];
    if (g_log && (g_lines < 200 || n % 500 == 0)) {
        ++g_lines;
        const view_walls::Point p = place(car), g = place(goal);
        patch::log("view walls: %s (%u) - VID %d's train at %d,%d drops its attack on VID %d at %d,%d: %s (reach %d, the goal within %d)",
                   KIND_NAME[ROUTE_GOAL], n, nvid(car), p.x, p.y, nvid(goal), g.x, g.y,
                   m.kind == NONE_SEES ? "no rail point sees it" : "no rail point within its reach sees it", m.reach, m.need);
    }
    reinterpret_cast<void(__thiscall*)(void*, int, int, int, int)>(ENGINE_SET_TRAIN_COMMAND)(car, 0, 0, 0, 0);
    return 1;   // Train_Stop: it stands
}

bool g_installed = false;

}  // namespace

// engine_acts.cpp's dot_release: a rail point is released in play - the kept answers go (they may name it).
void view_walls_rail_point_released() {
    g_seen.clear();
    g_seen_next = 0;
}

// factions.cpp's note_hit: whether an armed unit sees the object hit.
int view_walls_see(void* self, void* target) { return sees(self, target, GRUDGE) ? 1 : 0; }

// frame_limit.cpp's Level_Load wrapper, before a level loads.
void view_walls_level_loading(const char* map) {
    const bool had = !g_walls.empty();
    if (had) {
        std::string counts;
        for (int k = 0; k < KINDS; ++k) counts += std::string(k ? ", " : "") + KIND_NAME[k] + " " + std::to_string(g_count[k]);
        patch::log("view walls: the level before blocked %s", counts.c_str());
    }
    g_walls.clear();
    if (g_cost.scans || g_cost.memo_hits) log_cost("the level before");

    g_seen.clear();
    g_seen.reserve(MEMOS);
    g_seen_next = 0;
    g_cost = Cost();
    for (unsigned& c : g_count) c = 0;
    g_lines = 0;
    char value[16] = {};
    const bool test = test_mode() && !mp_on();
    const DWORD n = test ? GetEnvironmentVariableA("LOCOFIX_VIEW_WALLS", value, sizeof value) : 0;
    const bool off = n && std::strcmp(value, "off") == 0;
    g_log = n && std::strcmp(value, "log") == 0;
    if (!g_installed) return;
    std::map<long, view_walls::Wall> walls;   // by the define's number: the same order on every machine
    for (const auto& d : map_script_defines(map)) {
        const std::string& name = d.first;
        long index = 0;
        if (!view_walls::wall_define(name, index)) continue;   // VIEW_WALLS and others
        view_walls::Wall wall;
        std::string why;
        if (!view_walls::read_wall(d.second, wall, why)) {
            patch::log("view walls: %s left out - %s", name.c_str(), why.c_str());
            continue;
        }
        walls[index] = std::move(wall);
    }
    size_t segments = 0;
    for (auto& w : walls) {
        segments += w.second.segments.size();
        g_walls.push_back(std::move(w.second));
    }
    if (off && !g_walls.empty()) {
        patch::log("view walls: %s - %u walls of %u segments not used (LOCOFIX_VIEW_WALLS=off)", map ? map : "?",
                   static_cast<unsigned>(g_walls.size()), static_cast<unsigned>(segments));
        g_walls.clear();
    } else if (!g_walls.empty() || had) {
        patch::log("view walls: %s - %u walls of %u segments", map ? map : "?", static_cast<unsigned>(g_walls.size()),
                   static_cast<unsigned>(segments));
    }
}

void install_view_walls() {
    const uint8_t can_see_bytes[] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0xC2, 0x04, 0x00};
    const uint8_t fire_bytes[] = {0x8B, 0x56, 0x1C, 0x8B, 0x06};
    const uint8_t fire_out_bytes[] = {0x8B, 0x4E, 0x28, 0x33, 0xC0};   // mov ecx,[esi+0x28] / xor eax,eax
    const uint8_t range_bytes[] = {0x53, 0x55, 0x56, 0x57, 0x8B, 0xF9};
    const uint8_t route_bytes[] = {0xA1, 0x04, 0x16, 0x5D, 0x00};
    const uint8_t route_next_bytes[] = {0x81, 0x3D, 0xF8, 0xE9, 0x47, 0x00};   // cmp [g_searchBestCost],0xffff
    const uint8_t begin_bytes[] = {0x53, 0x55, 0x8B, 0x6C, 0x24, 0x14};          // push ebx / push ebp / mov ebp,[esp+0x14]
    if (!patch::check(CAN_SEE, can_see_bytes, sizeof can_see_bytes) || !patch::check(FIRE, fire_bytes, sizeof fire_bytes) ||
        !patch::check(FIRE_OUT_OF_RANGE, fire_out_bytes, sizeof fire_out_bytes) ||
        !patch::check(RANGE_STATE, range_bytes, sizeof range_bytes) || !patch::check(ROUTE_IN_RANGE, route_bytes, sizeof route_bytes) ||
        !patch::check(ROUTE_NEXT, route_next_bytes, sizeof route_next_bytes) || !patch::check(BEGIN_SEARCH, begin_bytes, sizeof begin_bytes)) {
        patch::log("skipped view walls: unexpected bytes");
        return;
    }
    g_range_state = reinterpret_cast<RangeState_t>(patch::hook(RANGE_STATE, range_bytes, sizeof range_bytes,
                                                               reinterpret_cast<void*>(&range_state), "Train_GetGoalRangeState"));
    if (!g_range_state) return;
    g_begin_search = reinterpret_cast<BeginSearch_t>(patch::hook(BEGIN_SEARCH, begin_bytes, sizeof begin_bytes,
                                                                 reinterpret_cast<void*>(&begin_search), "RailMap_BeginSearch"));
    if (!g_begin_search) return;
    patch::redirect(CAN_SEE, can_see_bytes, sizeof can_see_bytes, reinterpret_cast<void*>(&can_see), "Object_CanSee");
    patch::write_call(FIRE, nullptr, 0, reinterpret_cast<void*>(&fire_test), sizeof fire_bytes, true);
    patch::write_call(ROUTE_IN_RANGE, nullptr, 0, reinterpret_cast<void*>(&route_test), sizeof route_bytes, true);
    g_installed = true;
}
