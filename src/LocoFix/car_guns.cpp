// More guns than one on a mod's car, and guns that leave the train they are to ram alone (docs/dev/mods.md "More guns on
// a car"). Nothing of it is in the engine's code while no mod asks for it.
//
// What the engine does. A car's gun is an object of its own, the car's link (Vid +0x5c, made by Object_CreateLinked
// 0x44aaf0), and an object's links are a chain (GameObject +0x40 link, +0x44 uplink) that moves, shows, hides, changes
// army and is deleted with it (Object_MoveTo, Object_ShowChain, Object_SetArmy, Object_Destruct). A part of the chain
// takes its shots from the car's store: the ammunition calls (ACT 0x5c, 0x5d) go up the chain. But only the first part
// is ever aimed: Engine_Action (0x406cb0) at the end of a car's animation step (ACT 0x82) runs Engine_UpdateAttack
// (0x408040), which gives car.link its target and lets it fire; and Object_SetDirection (0x448660) keeps only the first
// part at its place when the car turns. Every other place compares the first link's VID with the one the car's VID links
// (Vid +0x5c) before it takes it for the car's gun, so parts behind it, or in its place while it is shot off, are not
// mistaken for it.
//
// So here, for a car whose type a mod gave `nextGun`:
//  - Object_CreateLinked is followed by the extra guns: each made at its place and put at the end of the chain. It runs
//    in the car's constructor (a level loaded, a save loaded, a car built) and when a lost gun is made again - then the
//    extra ones are there already;
//  - Object_SetDirection is followed by each extra gun put at its place for the car's new direction, by the same tables
//    and the same rounding to the picture's directions as the car's own gun;
//  - ACT 62 (another type for the car) takes the extra guns off first: the engine takes only the old type's own link;
//  - ACT 0x82 of the car is followed by a step of each extra gun: a target out of its reach is dropped, a new one is
//    looked for with the engine's own Object_FindTarget (the armies' rules and all), and Object_UpdateAttack turns it
//    and fires. A gun turns `gunArc` to either side of `gunFacing` and no further (may_target asks), and turns back
//    there when it has nothing to shoot at. It fires on its own only when the car's gun would (behave bit 0), and at the
//    train's ordered target first. The engine looks for a target with one chance in four a step, by rand(); here every
//    gun has its quarter of a half second by the game's clock instead, so the game's random sequence stays as it was;
//  - Object_Destruct of the car's own gun deletes what is linked behind it: the extra guns are taken off first and put
//    back on the car after it. When the car itself goes they go with it, one after another;
//  - a fire on a damaged car or on its gun (a Linker, VID 300) comes to the end of the chain, behind the extra guns: it is
//    kept on what it burns on, and the gun's goes with the gun (it reads its place from the gun);
//  - Object_SetAnimation passes a car's death (15, 16) to its own gun: to the extra ones too;
//  - the glow of the player's train and of the car under the cursor (GameWorld_Run gives the car and its own gun a colour
//    with Object_SetGamma before the picture is drawn and takes it back after) goes to the extra guns too.
// All damage still goes to the car's own gun while it stands, then to the car.
//
// `ramHoldFire` on a car: while its train has the order to ram (COM_ENGINE_CLASH), no gun of the train picks a car of the
// train to be rammed. Without it the guns, which reach much further than the ram, often destroy the target on the way: the
// order loses its goal and the train stops short of it (the original's way, kept for every other train). Once the two
// trains stand against each other the guns may fire at it again. The car's own gun asks nobody about a target it already has
// (Engine_UpdateAttack), so one of that train is taken from it before the car's step.
//
// `spreadFire` on a gun (the car's own or an extra one): when it looks for a target, those the other guns of its train are
// shooting at are left out (may_target asks), so the guns of a train share out what comes. With nothing else in its reach
// it takes one of those, by the engine's choice, and what it has it keeps, as every gun does: a gun is never without work
// for it. An ordered target does not come from Object_FindTarget, so on an order all of them fire at it.
//
// Everything is worked out from the game's state (positions, directions, the game's clock) and in the simulation, never
// from the drawing, so a network match stays the same on both machines (docs/dev/determinism-rules.md).
#include "car_guns.h"

#include "mod_looks.h"
#include "patch.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr int TYPES = 2048;
constexpr int MOST = 8;   // extra guns of one car at most
CarGun g_guns[TYPES];
bool g_guns_any = false, g_hold_any = false, g_spread_any = false;
bool g_height_any = false;   // a type with minTargetHeight

constexpr uintptr_t G_WORLD = 0x4a9d38, G_EMPTY_VID = 0x5d3a60, G_GAME_TIME = 0x4a9d64, G_PREV_GAME_TIME = 0x4a9d60;
constexpr uintptr_t SIN_TABLE = 0x47c894, COS_TABLE = 0x47cc94, SIN_Y_TABLE = 0x47d094, COS_Y_TABLE = 0x47d494;   // float[256]
constexpr uintptr_t ENGINE_ACTION = 0x406cb0, SET_DIRECTION = 0x448660, SET_ANIMATION = 0x4488c0, SET_GAMMA = 0x448a20;
constexpr uintptr_t MOVE_TO = 0x446640, SET_ARMY = 0x448550, SET_COMMAND = 0x449b10, ROTATE_TOWARDS = 0x449c70, APPEND_LINK = 0x449de0;
constexpr uintptr_t FIND_TARGET = 0x449ea0, UPDATE_ATTACK = 0x44b4f0, CAN_ATTACK = 0x44b360;
constexpr uintptr_t DIRECTION_OF_VECTOR = 0x426350;

// GameObject, Unit, Engine, Vid, Weapon, World (re/types.txt)
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_GOAL = 0x3c, O_LINK = 0x40, O_UPLINK = 0x44;
constexpr size_t O_ANIMATION = 0x48, O_DIRECTION = 0x4c, O_TIMER = 0x50, U_AMMO = 0x80, U_BEHAVE = 0x8c, E_PREV = 0xa4, E_NEXT = 0xa8;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_WEAPON_INDEX = 0x40, V_LINK = 0x5c, V_N_DIR = 0x64, V_CHILD_FIGHT = 0x220, V_CHILD_COUNT_FIGHT = 0x264;
constexpr size_t V_FRAME_SPEED = 0x2a2, V_DIR_HALF_STEP = 0x340, V_WEAPON = 0x404;
constexpr size_t W_LENGTH = 0x08, W_BATTLE_RANGE = 0x18, W_BEHAVE = 0x34, W_DEAD_ZONE = 0x40;
constexpr size_t WORLD_VID_COUNT = 0x290, WORLD_VIDS = 0x294, WORLD_CREATE_OBJECT = 0x20;
constexpr size_t W_GRID = 0x204, W_GRID_WIDTH = 0x208, W_GRID_HEIGHT = 0x20c, V_SPRITE_TYPE = 0x0c;   // World's GRID; Vid
constexpr uint32_t U_AVIA = 0x8;
constexpr size_t L_X = 0x70, L_Y = 0x74, L_DIRECTION = 0x7c, L_PARENT = 0x80;   // Linker
constexpr int B_ENGINE = 0x15, B_LINKER = 12, ANI_FIGHT = 8, ANI_DEATH = 15, ACT_NEXT_COMMAND = 0x82, ACT_CHANGE_VID = 62;
constexpr uint32_t JUST_BUILT = 0x1, COMMAND = 0x7c, ARMY = 0xc00;
constexpr uint32_t COM_ENGINE_CLASH = 27 << 2, COM_ENGINE_ATTACK = 28 << 2;
constexpr int COM_ATTACK = 3, COM_DISTATTACK = 5, BEH_AGGRESSIVE = 1;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
float table(uintptr_t t, int direction) { return reinterpret_cast<const float*>(t)[direction & 0xff]; }
uint8_t* vid_of(void* o) { return at<uint8_t*>(o, O_VID); }

using Action_t = int(__fastcall*)(uint8_t* o, void* edx, int act, int a, int b, int c);
using SetInt_t = void(__fastcall*)(uint8_t* o, void* edx, int value);
using SetGamma_t = void(__fastcall*)(uint8_t* o, void* edx, const uint32_t* gamma);
using MoveTo_t = void(__fastcall*)(uint8_t* o, void* edx, float x, float y, float z);
using SetCommand_t = int(__fastcall*)(uint8_t* o, void* edx, int command, uint8_t* goal);
using RotateTowards_t = int(__fastcall*)(uint8_t* o, void* edx, int direction, int elapsed);
using Link_t = int(__fastcall*)(uint8_t* o, void* edx, uint8_t* other);
using FindTarget_t = uint8_t*(__fastcall*)(uint8_t* o, void* edx);
using UpdateAttack_t = int(__fastcall*)(uint8_t* o, void* edx, int elapsed);
using CreateObject_t = uint8_t*(__fastcall*)(uint8_t* world, void* edx, uint8_t* vid, float x, float y, float z, uint32_t direction,
                                             uint8_t* parent);
using Delete_t = void*(__fastcall*)(uint8_t* o, void* edx, int flags);
using DirectionOfVector_t = int(__cdecl*)(int dx, int dy, int* length);

Action_t g_engine_action = nullptr;
SetInt_t g_set_direction = nullptr, g_set_animation = nullptr;
SetGamma_t g_set_gamma = nullptr;
FindTarget_t g_find_target = nullptr;

// What a mod gave the type; nullptr for one no mod gave anything.
const CarGun* gun_of(uint8_t* vid) {
    const int n = vid ? at<int>(vid, V_NVID) : -1;
    return n >= 0 && n < TYPES ? &g_guns[n] : nullptr;
}

// Whether the object is a car whose type has extra guns.
bool has_guns(uint8_t* o) {
    uint8_t* v = vid_of(o);
    if (!v || at<int>(v, V_CLASS) != B_ENGINE) return false;
    const CarGun* g = gun_of(v);
    return g && g->next > 0;
}

// The extra guns of a car: calls f(the part, what the mod gave its type, its number) for each that stands, in their order.
// The next is read first, so f may take the part away.
template <typename F> void each_gun(uint8_t* car, F f) {
    int type = gun_of(vid_of(car))->next, n = 0;
    uint8_t* part = at<uint8_t*>(car, O_LINK);
    while (part && type > 0 && type < TYPES && n < MOST) {
        uint8_t* after = at<uint8_t*>(part, O_LINK);
        if (vid_of(part) && at<int>(vid_of(part), V_NVID) == type) {
            f(part, g_guns[type], n++);
            type = g_guns[type].next;
        }
        part = after;
    }
}

struct Place {
    float x, y, z;
};
// Where a gun sits on its car, as Object_CreateLinked and Object_SetDirection work out the car's own gun's place
// (linkOffsetY ahead, linkOffsetX to its right: direction 0 is up the screen, 64 to the right), the direction rounded to
// one the car's picture has.
Place place_of(uint8_t* car, const CarGun& g) {
    uint8_t* v = vid_of(car);
    int d = at<int>(car, O_DIRECTION) & 0xff;
    if (const int n = at<int>(v, V_N_DIR)) d = static_cast<int>(((at<int>(v, V_DIR_HALF_STEP) + d) & 0xffu) * n & 0xffffff00u) / n;
    return {table(COS_TABLE, d) * g.right + table(SIN_TABLE, d) * g.ahead + at<float>(car, O_X),
            table(SIN_Y_TABLE, d) * g.right - table(COS_Y_TABLE, d) * g.ahead + at<float>(car, O_Y), at<float>(car, O_Z) + g.up};
}

// The fires of a car and of its own gun (their ANI_WOUND's child, a Linker) hang at the end of the chain, behind the extra
// guns: each is put back at its place on what it burns on, as Object_SetDirection does for a Linker right behind the
// thing that turns.
void place_fires(uint8_t* car) {
    int n = 0;
    for (uint8_t* p = at<uint8_t*>(car, O_LINK); p && n < 2 * MOST; p = at<uint8_t*>(p, O_LINK), ++n) {
        uint8_t* on = vid_of(p) && at<int>(vid_of(p), V_CLASS) == B_LINKER ? at<uint8_t*>(p, L_PARENT) : nullptr;
        if (!on) continue;
        const int turned = (at<int>(on, O_DIRECTION) - at<int>(p, L_DIRECTION)) & 0xff;
        const float right = at<float>(p, L_X), back = at<float>(p, L_Y);
        reinterpret_cast<MoveTo_t>(MOVE_TO)(p, nullptr, table(COS_TABLE, turned) * right - table(SIN_TABLE, turned) * back + at<float>(on, O_X),
                                            table(SIN_Y_TABLE, turned) * right + table(COS_Y_TABLE, turned) * back + at<float>(on, O_Y),
                                            at<float>(p, O_Z));
    }
}

int home_of(uint8_t* car, const CarGun& g) { return (at<int>(car, O_DIRECTION) + g.facing) & 0xff; }

uint8_t* car_of(void* part) {
    uint8_t* o = static_cast<uint8_t*>(part);
    for (int depth = 0; o && depth < MOST + 2; ++depth, o = at<uint8_t*>(o, O_UPLINK))
        if (vid_of(o) && at<int>(vid_of(o), V_CLASS) == B_ENGINE) return o;
    return nullptr;
}

float distance(void* a, void* b) {   // Object_FindTarget's: the longer side and half the shorter
    float dx = at<float>(a, O_X) - at<float>(b, O_X), dy = at<float>(a, O_Y) - at<float>(b, O_Y);
    dx = dx < 0 ? -dx : dx;
    dy = dy < 0 ? -dy : dy;
    return dx > dy ? dx + dy * 0.5f : dy + dx * 0.5f;
}

uint8_t* first_car(uint8_t* car) {
    for (int n = 0; n < 1000 && at<uint8_t*>(car, E_PREV); ++n) car = at<uint8_t*>(car, E_PREV);
    return car;
}

bool in_train(uint8_t* first, uint8_t* car) {
    for (uint8_t* c = first; c; c = at<uint8_t*>(c, E_NEXT))
        if (c == car) return true;
    return false;
}

float length_of(uint8_t* car) {
    uint8_t* w = at<uint8_t*>(vid_of(car), V_WEAPON);
    return w ? at<float>(w, W_LENGTH) : 0;
}

// Whether the shooter's train is on its way to ram the target's and keeps its guns quiet at it (ramHoldFire): until the
// two stand against each other, car to car.
bool held(uint8_t* car, void* target) {
    if ((at<uint32_t>(car, O_FLAGS) & COMMAND) != COM_ENGINE_CLASH) return false;
    uint8_t* goal = at<uint8_t*>(car, O_GOAL);
    uint8_t* hit = car_of(target);
    if (!goal || !hit || !vid_of(goal) || at<int>(vid_of(goal), V_CLASS) != B_ENGINE) return false;
    uint8_t* ours = first_car(car);
    uint8_t* theirs = first_car(goal);
    if (!in_train(theirs, hit)) return false;
    bool asked = false;
    for (uint8_t* c = ours; c && !asked; c = at<uint8_t*>(c, E_NEXT)) {
        const CarGun* g = gun_of(vid_of(c));
        asked = g && g->hold;
    }
    if (!asked) return false;
    for (uint8_t* a = ours; a; a = at<uint8_t*>(a, E_NEXT))
        for (uint8_t* b = theirs; b; b = at<uint8_t*>(b, E_NEXT))
            if (distance(a, b) <= (length_of(a) + length_of(b)) * 0.5f + 6) return false;   // against each other
    return true;
}

// Whether the target lies where an extra gun turns to.
bool in_arc(uint8_t* part, uint8_t* car, const CarGun& g, void* target) {
    if (g.arc >= 128) return true;
    const int to = reinterpret_cast<DirectionOfVector_t>(DIRECTION_OF_VECTOR)(
        static_cast<int>(at<float>(target, O_X) - at<float>(part, O_X)), static_cast<int>(at<float>(target, O_Y) - at<float>(part, O_Y)), nullptr);
    int off = (to - home_of(car, g)) & 0xff;
    if (off > 128) off = 256 - off;
    return off <= g.arc;
}

// The object is one of its car's extra guns (not the car's own one, nor another car's type used as a plain link).
const CarGun* extra_gun(uint8_t* part, uint8_t* car) {
    const CarGun* found = nullptr;
    if (part != car && has_guns(car)) each_gun(car, [&](uint8_t* p, const CarGun& g, int) { if (p == part) found = &g; });
    return found;
}

// Object_UpdateAttack for an extra gun. It takes a shell of the car's store for each it throws (Unit +0x80, in 64ths);
// a gun whose shots are a belt (shotsPerShell) takes that part of one.
void fire(uint8_t* car, uint8_t* part, const CarGun& g, int elapsed) {
    const auto attack = reinterpret_cast<UpdateAttack_t>(UPDATE_ATTACK);
    int& store = at<int>(car, U_AMMO);
    const int thrown = at<int>(vid_of(part), V_CHILD_COUNT_FIGHT), whole = (thrown < 0 ? -thrown : thrown) * 64, had = store;
    if (g.free) {   // its own cartridges: the store lends the shot and is as it was after it
        store = whole;
        attack(part, nullptr, elapsed);
        store = had;
        return;
    }
    if (g.belt <= 1 || had <= 0) {
        attack(part, nullptr, elapsed);
        return;
    }
    const int lent = had < whole ? whole - had : 0;   // the last of a shell is still a shot
    store = had + lent;
    attack(part, nullptr, elapsed);
    if (store == had + lent) {   // it did not fire (or the store is one that never empties)
        store = had;
        return;
    }
    const int took = whole / g.belt;
    store = had > took ? had - took : 0;
}

// Whether an extra "gun" fires at all: one without a shot or a weapon is a part that only sits there (a lamp).
bool shoots(uint8_t* vid) { return at<uint8_t*>(vid, V_CHILD_FIGHT) && at<int>(vid, V_WEAPON_INDEX); }

// Whether an extra gun fires on its own: when the car's own gun would. A car without one has no such behaviour (Unit_Construct
// 0x44c0a0 takes it from the gun it links), so there each extra gun goes by its own weapon's.
bool fires_alone(uint8_t* car, uint8_t* w) {
    const uint32_t behave = at<uint8_t*>(vid_of(car), V_LINK) ? at<uint32_t>(car, U_BEHAVE) : at<uint32_t>(w, W_BEHAVE);
    return (behave & BEH_AGGRESSIVE) != 0;
}

// A step of one extra gun (Engine_UpdateAttack's work for the car's own one).
void step(uint8_t* car, uint8_t* part, const CarGun& g, int n) {
    uint8_t* v = vid_of(part);
    if (!shoots(v)) return;
    uint8_t* w = at<uint8_t*>(v, V_WEAPON);
    const auto command = [&](int com, uint8_t* goal) { reinterpret_cast<SetCommand_t>(SET_COMMAND)(part, nullptr, com, goal); };
    const auto reaches = [&](uint8_t* target) {
        const float d = distance(part, target);
        return d < at<float>(w, W_BATTLE_RANGE) && d > at<float>(w, W_DEAD_ZONE) && in_arc(part, car, g, target);
    };
    const uint32_t now = *reinterpret_cast<uint32_t*>(G_GAME_TIME), passed = now - *reinterpret_cast<uint32_t*>(G_PREV_GAME_TIME);
    const int pace = at<uint16_t>(v, V_FRAME_SPEED), elapsed = pace > static_cast<int>(passed) ? pace : static_cast<int>(passed);

    const uint32_t flags = at<uint32_t>(car, O_FLAGS);
    uint8_t* ordered = (flags & COMMAND) == COM_ENGINE_ATTACK ? at<uint8_t*>(car, O_GOAL) : nullptr;
    const auto ordered_here = [&](uint8_t* o) {   // the train's ordered target, whoever's it is
        return o && o == ordered && reinterpret_cast<Link_t>(CAN_ATTACK)(part, nullptr, o) != 0 && car_guns_high_enough(part, o);
    };
    uint8_t* goal = at<uint8_t*>(part, O_GOAL);
    if (goal && at<int>(part, O_ANIMATION) != ANI_FIGHT) {
        const bool gone = vid_of(goal) == *reinterpret_cast<uint8_t**>(G_EMPTY_VID);   // it was destroyed under a shot: only its place
        const bool ours = ((at<uint32_t>(goal, O_FLAGS) ^ flags) & ARMY) == 0;         // taken over by our side; not a role: the same army or another
        if (gone || !reaches(goal) || (!ordered_here(goal) && (ours || (ordered_here(ordered) && reaches(ordered)) || held(car, goal)))) {
            command(0, nullptr);
            goal = nullptr;
        }
    }
    if (!goal) {
        uint8_t* target = ordered_here(ordered) && reaches(ordered) ? ordered : nullptr;
        if (!target && fires_alone(car, w) && (at<int>(part, O_TIMER) || ((now >> 7) + n) % 4 == 0)) {
            target = reinterpret_cast<FindTarget_t>(FIND_TARGET)(part, nullptr);
            if (target && !reaches(target)) target = nullptr;   // seen, not yet in range
        }
        if (target) command(COM_DISTATTACK, target);
        goal = target;
    }
    if (goal)
        fire(car, part, g, elapsed);
    else if (!at<int>(part, O_TIMER))
        reinterpret_cast<RotateTowards_t>(ROTATE_TOWARDS)(part, nullptr, home_of(car, g), elapsed);
}

// The car's own gun drops a target it had before the order to ram came: Engine_UpdateAttack keeps one while it is in reach
// and asks nobody again.
void own_gun_holds(uint8_t* car) {
    uint8_t* gun = at<uint8_t*>(car, O_LINK);
    if (!gun || !vid_of(gun) || vid_of(gun) != at<uint8_t*>(vid_of(car), V_LINK) || at<int>(gun, O_ANIMATION) == ANI_FIGHT) return;
    uint8_t* goal = at<uint8_t*>(gun, O_GOAL);
    if (goal && held(car, goal)) reinterpret_cast<SetCommand_t>(SET_COMMAND)(gun, nullptr, 0, nullptr);
}

// Out of the chain as Object_DeleteLinkedOfVid (0x449e50) takes a part, then its Delete(1).
void take_away(uint8_t* part) {
    uint8_t *before = at<uint8_t*>(part, O_UPLINK), *after = at<uint8_t*>(part, O_LINK);
    if (before) at<uint8_t*>(before, O_LINK) = after;
    if (after) at<uint8_t*>(after, O_UPLINK) = before;
    at<uint8_t*>(part, O_LINK) = at<uint8_t*>(part, O_UPLINK) = nullptr;
    (*at<Delete_t*>(part, 0))(part, nullptr, 1);
}

// The car's extra guns taken off, each with the fire that burns on it.
void take_guns(uint8_t* car) {
    std::vector<uint8_t*> guns, fires;
    each_gun(car, [&](uint8_t* part, const CarGun&, int) { guns.push_back(part); });
    for (uint8_t* p = at<uint8_t*>(car, O_LINK); p; p = at<uint8_t*>(p, O_LINK))
        if (vid_of(p) && at<int>(vid_of(p), V_CLASS) == B_LINKER && std::find(guns.begin(), guns.end(), at<uint8_t*>(p, L_PARENT)) != guns.end())
            fires.push_back(p);
    for (uint8_t* p : fires) take_away(p);
    for (uint8_t* p : guns) take_away(p);
}

int __fastcall Engine_Action_guns(uint8_t* car, void* edx, int act, int a, int b, int c) {
    if (act == ACT_CHANGE_VID && g_guns_any && has_guns(car)) {   // it takes only the old type's own link off (0x447143)
        take_guns(car);
        const int result = g_engine_action(car, edx, act, a, b, c);
        car_guns_linked(car);   // the new type's are made by Object_CreateLinked; these when the type was refused and stays
        return result;
    }
    if (act == ACT_NEXT_COMMAND && g_hold_any && vid_of(car)) own_gun_holds(car);
    const int result = g_engine_action(car, edx, act, a, b, c);
    if (act != ACT_NEXT_COMMAND || !g_guns_any || !has_guns(car)) return result;
    if (at<int>(car, O_ANIMATION) >= ANI_DEATH || (at<uint32_t>(car, O_FLAGS) & JUST_BUILT)) return result;
    each_gun(car, [&](uint8_t* part, const CarGun& g, int n) {
        if (at<int>(part, O_ANIMATION) < ANI_DEATH) step(car, part, g, n);
    });
    return result;
}

void __fastcall Object_SetDirection_guns(uint8_t* o, void* edx, int direction) {
    uint8_t* behind = g_guns_any ? at<uint8_t*>(o, O_LINK) : nullptr;
    if (!behind) return g_set_direction(o, edx, direction);
    if (!has_guns(o)) {
        g_set_direction(o, edx, direction);
        if (!vid_of(behind) || at<int>(vid_of(behind), V_CLASS) != B_LINKER || at<uint8_t*>(behind, L_PARENT) == o) return;
        uint8_t* car = car_of(o);   // the last gun turned and took a fire that is not its own around with it
        if (car && has_guns(car)) place_fires(car);
        return;
    }
    const int before = at<int>(o, O_DIRECTION);
    g_set_direction(o, edx, direction);
    if (at<int>(o, O_DIRECTION) == before) return;
    each_gun(o, [&](uint8_t* part, const CarGun& g, int) {
        const Place p = place_of(o, g);
        reinterpret_cast<MoveTo_t>(MOVE_TO)(part, nullptr, p.x, p.y, p.z);   // moves what is behind it as well: each is placed after it
        if (!shoots(vid_of(part))) g_set_direction(part, nullptr, home_of(o, g));   // turns with its car
    });
    place_fires(o);
}

void __fastcall Object_SetAnimation_guns(uint8_t* o, void* edx, int animation) {
    if (g_guns_any && (animation == ANI_DEATH || animation == ANI_DEATH + 1) && at<uint8_t*>(o, O_LINK) && has_guns(o))
        each_gun(o, [&](uint8_t* part, const CarGun&, int) { g_set_animation(part, nullptr, animation); });
    g_set_animation(o, edx, animation);
}

void __fastcall Object_SetGamma_guns(uint8_t* o, void* edx, const uint32_t* gamma) {
    if (vid_of(o) && mod_look_night(at<int>(vid_of(o), V_NVID))) return;   // a lamp shines the same on the chosen train
    g_set_gamma(o, edx, gamma);
    if (g_guns_any && at<uint8_t*>(o, O_LINK) && has_guns(o))
        each_gun(o, [&](uint8_t* part, const CarGun&, int) {
            if (!mod_look_night(at<int>(vid_of(part), V_NVID))) g_set_gamma(part, nullptr, gamma);
        });
}

// The targets a gun with spreadFire leaves out while it looks for its own.
constexpr int MOST_TAKEN = 256;
uint8_t* g_taken[MOST_TAKEN];
int g_taken_count = 0;

bool is_gun(uint8_t* o) { return vid_of(o) && at<uint8_t*>(vid_of(o), V_CHILD_FIGHT) && at<int>(vid_of(o), V_WEAPON_INDEX); }

bool in_range(uint8_t* gun, uint8_t* target) {
    uint8_t* w = at<uint8_t*>(vid_of(gun), V_WEAPON);
    const float d = distance(gun, target);
    return d < at<float>(w, W_BATTLE_RANGE) && d > at<float>(w, W_DEAD_ZONE);
}

// What the other guns of the train are shooting at: one that is destroyed (only its place is left) or out of that gun's
// reach is nobody's.
void take_others_targets(uint8_t* car, uint8_t* gun) {
    for (uint8_t* c = first_car(car); c; c = at<uint8_t*>(c, E_NEXT)) {
        int n = 0;
        for (uint8_t* p = c; p && n < 2 * MOST && g_taken_count < MOST_TAKEN; p = at<uint8_t*>(p, O_LINK), ++n) {
            if (p == gun || !is_gun(p)) continue;
            const uint32_t com = (at<uint32_t>(p, O_FLAGS) & COMMAND) >> 2;
            uint8_t* goal = at<uint8_t*>(p, O_GOAL);
            if (!goal || com < COM_ATTACK || com > COM_DISTATTACK || vid_of(goal) == *reinterpret_cast<uint8_t**>(G_EMPTY_VID)) continue;
            if (in_range(p, goal)) g_taken[g_taken_count++] = goal;
        }
    }
}

uint8_t* __fastcall Object_FindTarget_spread(uint8_t* o, void* edx) {
    uint8_t* gun = o;   // the engine asks for a car: the gun on it is what looks, as Object_FindTarget has it
    for (int n = 0; g_spread_any && n < MOST; ++n) {
        uint8_t* on = at<uint8_t*>(gun, O_LINK);
        if (!on || vid_of(on) != at<uint8_t*>(vid_of(gun), V_LINK) || !is_gun(on)) break;
        gun = on;
    }
    const CarGun* g = g_spread_any && is_gun(gun) ? gun_of(vid_of(gun)) : nullptr;
    uint8_t* car = g && g->spread ? car_of(gun) : nullptr;
    if (!car) return g_find_target(o, edx);
    g_taken_count = 0;
    take_others_targets(car, gun);
    if (!g_taken_count) return g_find_target(o, edx);
    uint8_t* own = g_find_target(o, edx);
    g_taken_count = 0;
    if (own && in_range(gun, own)) return own;
    uint8_t* any = g_find_target(o, edx);   // nothing else to shoot at from here: it helps
    return any && in_range(gun, any) ? any : own ? own : any;
}

bool spread_hook() {
    static int done = 0;   // 1 taken, -1 not possible
    if (done) return done > 0;
    done = -1;
    const uint8_t start[] = {0x83, 0xEC, 0x24, 0x53, 0x55};   // sub esp,0x24 / push ebx / push ebp
    if (!patch::check(FIND_TARGET, start, sizeof start)) {
        patch::log("skipped the mods' guns that share out their targets: unexpected bytes at %08X", static_cast<unsigned>(FIND_TARGET));
        return false;
    }
    g_find_target = reinterpret_cast<FindTarget_t>(patch::hook(FIND_TARGET, start, sizeof start, reinterpret_cast<void*>(&Object_FindTarget_spread),
                                                               "Object_FindTarget (a mod's spreadFire)"));
    if (g_find_target) done = 1;
    return done > 0;
}

// Object_CanAttack (0x44b360, thiscall: the object, the target): 1 when the object's weapon, or its own gun's (the link of
// its type's linkNvid), aims at the target's kind. It is the order's test, never Object_FindTarget's - its three callers:
//  - Engine_SetTrainCommand (call at 0x407b35): an order to attack gives the car's own gun the target at once; on "no" the
//    gun gets no command (the train still takes the order and drives);
//  - Engine_UpdateAttack (0x4081c3): under the order, each step, the car's own gun gets the target when it comes within
//    reach; on "no" it gets nothing and fires on its own as before;
//  - Object_Attack (0x44b442, ACT_ATTACK of a unit): on "no" a unit that is no cannon and does not answer ACT 0x9f
//    takes no attack command.
// The player's cursor asks none of it (Player_HandleMouse 0x431a17: the attack cursor by the army and the reach alone), so
// a target of the wrong kind shows the attack cursor and is ordered as any - and the train's guns do not fire at it.
// With minTargetHeight the gun whose kind lets the target through must also take it by its height, so an order is
// refused as a target of another kind is; car_guns.cpp's extra guns ask it of their ordered target too (ordered_here).
using CanAttack_t = int(__fastcall*)(uint8_t* o, void* edx, uint8_t* target);
CanAttack_t g_can_attack = nullptr;

// The ground's grid under a thing: GetGroundZ's cell (0x420ec0, 8 px, no blending), kept on the grid - it reads none past
// its edge. Two reads of the grid's place, the same on every machine.
float ground_under(uint8_t* t) {
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    const short* grid = world ? at<short*>(world, W_GRID) : nullptr;
    const int gw = grid ? at<int>(world, W_GRID_WIDTH) : 0, gh = grid ? at<int>(world, W_GRID_HEIGHT) : 0;
    if (gw <= 0 || gh <= 0) return 0;
    const float x = at<float>(t, O_X) / 8, y = at<float>(t, O_Y) / 8;
    const int cx = x < 0 ? 0 : x >= gw ? gw - 1 : static_cast<int>(x), cy = y < 0 ? 0 : y >= gh ? gh - 1 : static_cast<int>(y);
    return grid[cy * gw + cx];
}

bool aims_at(uint8_t* gun, uint8_t* target) {    uint8_t* v = vid_of(gun);
    if (!v || !shoots(v) || !vid_of(target)) return false;
    uint8_t* w = at<uint8_t*>(v, V_WEAPON);
    return w && (at<uint32_t>(vid_of(target), V_SPRITE_TYPE) & at<uint32_t>(w, 0)) != 0;
}

// The original's "no" stays; its "yes" turns into "no" only when a height test refused it: a shooter of the two the
// original asks (the object, its own gun) whose type has minTargetHeight aims at the target's kind and finds it too
// low, and no other of the two would fire at it. Any other "yes" - a reason of the original's we do not repeat here, a
// game's own type - is passed on untouched.
bool has_height(uint8_t* o) {
    const CarGun* g = gun_of(vid_of(o));
    return g && g->min_height > 0;
}

int __fastcall Object_CanAttack_height(uint8_t* o, void* edx, uint8_t* target) {
    const int yes = g_can_attack(o, edx, target);
    if (!yes || !g_height_any || !target) return yes;
    uint8_t* gun = at<uint8_t*>(o, O_LINK);
    if (gun && vid_of(gun) != at<uint8_t*>(vid_of(o), V_LINK)) gun = nullptr;
    bool refused = false, fires = false;
    uint8_t* by = nullptr;
    for (uint8_t* s : {o, gun}) {
        if (!s || !aims_at(s, target)) continue;
        if (has_height(s) && !car_guns_high_enough(s, target)) refused = true, by = s;
        else fires = true;
    }
    if (!refused || fires) return yes;
    // A line of its own (as view walls' "drops its attack"): once a shooter and target, the first 200 - the original is
    // asked every step while the order stands. Only the log; the answer is the same on every machine.
    static std::set<std::pair<const uint8_t*, const uint8_t*>> logged;
    if (logged.size() < 200 && logged.insert({o, target}).second) {
        patch::log("mods: VID %d's attack on VID %d at %d,%d refused by height - VID %d takes no target %d px above the ground "
                   "(minTargetHeight %g)", at<int>(vid_of(o), V_NVID), at<int>(vid_of(target), V_NVID),
                   static_cast<int>(at<float>(target, O_X)), static_cast<int>(at<float>(target, O_Y)), at<int>(vid_of(by), V_NVID),
                   static_cast<int>(at<float>(target, O_Z) - ground_under(target)),
                   std::floor(static_cast<double>(gun_of(vid_of(by))->min_height) * 10 + 0.5) / 10);
    }
    return 0;
}

bool height_hook() {
    static int done = 0;   // 1 taken, -1 not possible
    if (done) return done > 0;
    done = -1;
    const uint8_t start[] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x85, 0xF6};   // push esi / mov esi,[esp+8] / test esi,esi
    if (!patch::check(CAN_ATTACK, start, sizeof start)) {
        patch::log("skipped the mods' guns that take only high targets on an order: unexpected bytes at %08X", static_cast<unsigned>(CAN_ATTACK));
        return false;
    }
    g_can_attack = reinterpret_cast<CanAttack_t>(patch::hook(CAN_ATTACK, start, sizeof start, reinterpret_cast<void*>(&Object_CanAttack_height),
                                                             "Object_CanAttack (a mod's minTargetHeight)"));
    if (g_can_attack) done = 1;
    return done > 0;
}

// The chosen train's glow (Object_SetGamma), the first time a mod has extra guns or a lamp (nightLight): the guns glow with
// their car, a lamp shines the same on the chosen train or the one under the pointer (614: before it, a mod with lamps and
// no extra gun left the lamp to the engine's glow). False when the place is not as it should be.
bool gamma_hook() {
    static int done = 0;   // 1 taken, -1 not possible
    if (done) return done > 0;
    done = -1;
    const uint8_t gamma[] = {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x68};   // push esi / mov esi,ecx / mov eax,[esi+0x68]
    if (!patch::check(SET_GAMMA, gamma, sizeof gamma)) {
        patch::log("skipped the glow of a mod's extra guns and lamps on the chosen train: unexpected bytes at %08X",
                   static_cast<unsigned>(SET_GAMMA));
        return false;
    }
    g_set_gamma = reinterpret_cast<SetGamma_t>(patch::hook(SET_GAMMA, gamma, sizeof gamma, reinterpret_cast<void*>(&Object_SetGamma_guns),
                                                           "Object_SetGamma (a mod's extra guns and lamps)"));
    done = g_set_gamma ? 1 : -1;
    return done > 0;
}

// The hooks, the first time a mod asks for extra guns or for held fire: false when a place is not as it should be.
bool hooks() {
    static int done = 0;   // 1 taken, -1 not possible
    if (done) return done > 0;
    done = -1;
    const uint8_t action[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};   // mov eax,fs:[0] / push -1
    const uint8_t direction[] = {0x51, 0x55, 0x56, 0x8B, 0xF1};                  // push ecx / push ebp / push esi / mov esi,ecx
    const uint8_t animation[] = {0x53, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10};      // push ebx / push esi / push edi / mov edi,[esp+0x10]
    if (!patch::check(ENGINE_ACTION, action, sizeof action) || !patch::check(SET_DIRECTION, direction, sizeof direction) ||
        !patch::check(SET_ANIMATION, animation, sizeof animation)) {
        patch::log("skipped the mods' extra guns: unexpected bytes at %08X, %08X or %08X", static_cast<unsigned>(ENGINE_ACTION),
                   static_cast<unsigned>(SET_DIRECTION), static_cast<unsigned>(SET_ANIMATION));
        return false;
    }
    if (!gamma_hook()) return false;   // says so itself
    g_engine_action = reinterpret_cast<Action_t>(patch::hook(ENGINE_ACTION, action, sizeof action, reinterpret_cast<void*>(&Engine_Action_guns),
                                                             "Engine_Action (a mod's extra guns)"));
    g_set_direction = reinterpret_cast<SetInt_t>(patch::hook(SET_DIRECTION, direction, sizeof direction,
                                                             reinterpret_cast<void*>(&Object_SetDirection_guns),
                                                             "Object_SetDirection (a mod's extra guns)"));
    g_set_animation = reinterpret_cast<SetInt_t>(patch::hook(SET_ANIMATION, animation, sizeof animation,
                                                             reinterpret_cast<void*>(&Object_SetAnimation_guns),
                                                             "Object_SetAnimation (a mod's extra guns)"));
    done = g_engine_action && g_set_direction && g_set_animation ? 1 : -1;
    return done > 0;
}

uint8_t* g_dying = nullptr;   // a car's own gun being deleted, the car, and its extra guns taken off meanwhile
uint8_t* g_car = nullptr;
uint8_t* g_rest = nullptr;

}  // namespace

void car_guns_use(const std::map<int, CarGun>& guns) {
    for (CarGun& g : g_guns) g = CarGun();
    g_guns_any = g_hold_any = g_spread_any = false;
    bool extra = false;
    for (const auto& [nvid, g] : guns) extra |= g.next > 0;
    bool hold = false;
    for (const auto& [nvid, g] : guns) hold |= g.hold;
    bool spread = false;
    for (const auto& [nvid, g] : guns) spread |= g.spread;
    if ((extra || hold) && !hooks()) extra = hold = false;
    if (spread && !spread_hook()) spread = false;
    for (const auto& [nvid, g] : guns) {
        if (nvid < 0 || nvid >= TYPES) continue;
        g_guns[nvid] = g;
        if (!extra) g_guns[nvid].next = 0;
        g_guns[nvid].hold = g.hold && hold;
        g_guns[nvid].spread = g.spread && spread;
        if (g.hold && hold) patch::log("mods: a train with VID %d leaves the train it is to ram alone (ramHoldFire)", nvid);
        if (g.spread && spread) patch::log("mods: the gun VID %d leaves the targets of its train's other guns alone (spreadFire)", nvid);
    }
    g_guns_any = extra;
    g_hold_any = hold;
    g_spread_any = spread;
    g_height_any = false;
    for (const auto& [nvid, g] : guns)
        if (nvid >= 0 && nvid < TYPES && g.min_height > 0) {
            g_height_any = true;
            patch::log("mods: VID %d takes a target that is no flier only %g px or more above the ground, never a train (minTargetHeight)",
                       nvid, std::floor(static_cast<double>(g.min_height) * 10 + 0.5) / 10);   // to a tenth, as the report
        }
    if (g_height_any) height_hook();   // an order's test too (a failed hook says so in the log; the gun's own choice still holds)
    if (extra)
        for (const auto& [nvid, g] : guns)
            if (g.next > 0) patch::log("mods: VID %d is followed by the gun VID %d (nextGun)", nvid, g.next);
}

bool car_guns_lamps() { return gamma_hook(); }

void car_guns_linked(uint8_t* car) {
    if (!g_guns_any || !has_guns(car)) return;
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    int standing = 0, type = gun_of(vid_of(car))->next;
    each_gun(car, [&](uint8_t*, const CarGun& g, int) { ++standing, type = g.next; });
    for (int n = standing; n < MOST && type > 0 && type < TYPES && type < at<int>(world, WORLD_VID_COUNT); ++n) {
        uint8_t* vid = at<uint8_t*>(world, WORLD_VIDS + 4 * type);
        if (!vid) return;
        const CarGun& g = g_guns[type];
        const Place p = place_of(car, g);
        const auto create = reinterpret_cast<CreateObject_t>(at<uint8_t**>(world, 0)[WORLD_CREATE_OBJECT / 4]);
        uint8_t* part = create(world, nullptr, vid, p.x, p.y, p.z, home_of(car, g), nullptr);
        if (!part) return;
        reinterpret_cast<Link_t>(APPEND_LINK)(car, nullptr, part);
        reinterpret_cast<SetInt_t>(SET_ARMY)(part, nullptr, (at<uint32_t>(car, O_FLAGS) >> 10) & 3);
        type = g.next;
    }
}

void car_guns_dying(uint8_t* o) {
    if (!g_guns_any) return;
    uint8_t* car = at<uint8_t*>(o, O_UPLINK);
    uint8_t* rest = at<uint8_t*>(o, O_LINK);
    if (!car || !rest || at<uint8_t*>(car, O_LINK) != o || !has_guns(car) || extra_gun(o, car) || g_dying) return;
    // its own fire burns on it and asks it for its place: that stays with it and goes too, the rest is taken off
    at<uint8_t*>(o, O_LINK) = nullptr;
    uint8_t *own_end = o, *kept = nullptr, *kept_end = nullptr;
    for (uint8_t *p = rest, *after = nullptr; p; p = after) {
        after = at<uint8_t*>(p, O_LINK);
        const bool own = vid_of(p) && at<int>(vid_of(p), V_CLASS) == B_LINKER && at<uint8_t*>(p, L_PARENT) == o;
        uint8_t*& end = own ? own_end : kept_end;
        at<uint8_t*>(p, O_LINK) = nullptr;
        at<uint8_t*>(p, O_UPLINK) = end;
        if (end) at<uint8_t*>(end, O_LINK) = p;
        else kept = p;
        end = p;
    }
    if (!kept) return;
    g_dying = o;
    g_car = car;
    g_rest = kept;
}

void car_guns_dead(uint8_t* o) {
    if (!g_dying || o != g_dying) return;   // another object that goes within that deletion
    uint8_t* car = g_car;
    uint8_t* rest = g_rest;
    g_dying = g_car = g_rest = nullptr;
    reinterpret_cast<Link_t>(APPEND_LINK)(car, nullptr, rest);
}

// minTargetHeight: a target that is no flier (U_Avia) only when it stands that high above the ground's grid under it, and
// a train's car or what rides on one (a gun, of any army) never. Asked per candidate of a shooter whose type has the field;
// while no mod asks, one test of g_height_any. Two reads of the grid's place, the same on every machine.
bool car_guns_high_enough(void* shooter, void* target) {
    if (!g_height_any || !shooter || !target) return true;
    const CarGun* g = gun_of(vid_of(static_cast<uint8_t*>(shooter)));
    if (!g || g->min_height <= 0) return true;
    uint8_t* t = static_cast<uint8_t*>(target);
    if (!vid_of(t)) return true;
    if (at<uint32_t>(vid_of(t), V_SPRITE_TYPE) & U_AVIA) return true;
    if (car_of(t)) return false;
    return at<float>(t, O_Z) - ground_under(t) >= g->min_height;

}

int car_guns_reach(uint8_t* car) {
    if (!g_guns_any || !car || !has_guns(car)) return 0;
    int best = 0;
    const bool shells = at<int>(car, U_AMMO) / 64 > 0;
    each_gun(car, [&](uint8_t* p, const CarGun& g, int) {
        uint8_t* v = vid_of(p);
        uint8_t* w = v && shoots(v) ? at<uint8_t*>(v, V_WEAPON) : nullptr;
        if (!w || (!g.free && !shells)) return;
        const float r = at<float>(w, W_BATTLE_RANGE);
        if (r > 0 && r < 100000) best = (std::max)(best, static_cast<int>(r));
    });
    return best;
}

bool car_guns_may_target(void* shooter, void* target) {
    for (int n = 0; n < g_taken_count; ++n)
        if (g_taken[n] == target) return false;
    if (!g_guns_any && !g_hold_any) return true;
    uint8_t* part = static_cast<uint8_t*>(shooter);
    uint8_t* car = car_of(part);
    if (!car) return true;
    if (g_hold_any && held(car, target)) return false;
    const CarGun* g = g_guns_any ? extra_gun(part, car) : nullptr;
    return !g || in_arc(part, car, *g, target);
}
