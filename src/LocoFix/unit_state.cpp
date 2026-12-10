// A train car's life and ammunition as the map's author set them in the editor (its LIFE and AMMO rows).
//
// A map does not keep either: Unit_Action saves and restores a unit's behave and its build list, the engine's Engine_Action
// its rail places, and a car of a loaded map has its army's full hit points (Vid.maxHpArmy) and its gun's full load. So
// the editor's values ride in the car's own command stack, as a held frame does (frozen.cpp): {ACT_UNIT_STATE 171, life
// in percent, shells, MAGIC} at the bottom of the stack, which Level_Save writes with the object (ACT_SAVE) and a map
// loaded again has. When a level is loaded LocoFix puts them on the car with the engine's own acts - ACT_SET_HP (88) with
// var1 0, a share of the army's full value, on the car and its turret (Object_GetHp255: a gun car's health is its
// turret's), and ACT_ADD_AMMO (93), shells - and, in a level that is played, takes the command out of the stack: the
// engine never runs it. In the editor's held level it stays, so a save keeps it.
// Life is kept as a share, not as hit points: the difficulty's SetHpCoeff (Vid_SetHpCoeff, the level's script when it
// starts) changes the army's full value and rescales every object's hit points by the same factor, so a car at 40 % is
// at 40 % at every difficulty. Without LocoFix the engine would meet the command once the car's stack runs and log it as
// an act it does not have (Object_Action); the car keeps full life and ammunition.
#include "unit_state.h"
#include "patch.h"

#include <algorithm>

namespace {

constexpr uintptr_t VID_GET_AMMO = 0x40c2a0;   // Vid_GetAmmo: the gun's load, 999999 no limit

// GameObject, Unit, Vid, World (re/types.txt)
constexpr size_t O_VID = 0x1c, O_LINK = 0x40, O_HP = 0x54, O_COMMANDS = 0x58, O_AMMO = 0x80;
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t V_NUMBER = 0x04, V_CLASS = 0x10, V_LINK = 0x5c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16, B_ENGINE = 0x15;
constexpr int ACT_SET_HP = 88, ACT_ADD_AMMO = 93;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using Action_t = int(__fastcall*)(void* o, void* edx, int act, int v1, int v2, int v3);
using VidInt_t = int(__fastcall*)(uint8_t* v, void* edx);
using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom

int action(uint8_t* o, int act, int v1, int v2) { return reinterpret_cast<Action_t>(at<void**>(o, 0)[1])(o, nullptr, act, v1, v2, 0); }
int class_of(uint8_t* o) { return at<uint8_t*>(o, O_VID) ? at<int>(at<uint8_t*>(o, O_VID), V_CLASS) : -1; }

// The state command of the object's stack: its index, else -1.
int state_index(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (count <= 0 || !items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == unit_state::ACT_UNIT_STATE && items[4 * i + 3] == unit_state::MAGIC) return i;
    return -1;
}

int field(uint8_t* o, int k) {
    const int i = o ? state_index(o) : -1;
    return i < 0 ? -1 : at<int*>(o + O_COMMANDS, LIST_ITEMS)[4 * i + k];
}

void take_out(uint8_t* o) {   // the command holds no reference: no release
    for (int i = state_index(o); i >= 0; i = state_index(o)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
}

// The car's turret: its linked object of the VID the car's VID links to.
uint8_t* turret_of(uint8_t* car) {
    uint8_t* t = at<uint8_t*>(car, O_LINK);
    uint8_t* v = at<uint8_t*>(car, O_VID);
    return t && v && at<uint8_t*>(v, V_LINK) && at<uint8_t*>(t, O_VID) == at<uint8_t*>(v, V_LINK) ? t : nullptr;
}

void put(uint8_t* car, int life, int shells) {
    const int share = life < 0 ? 100 : (std::max)(1, (std::min)(100, life));
    action(car, ACT_SET_HP, 0, share);
    if (uint8_t* t = turret_of(car)) action(t, ACT_SET_HP, 0, share);
    if (const int most = unit_state::max_shells(car)) {
        const int want = shells < 0 ? most : (std::min)(most, shells), now = at<int>(car, O_AMMO) / 64;
        if (want != now) action(car, ACT_ADD_AMMO, want - now, 0);
    }
}

}  // namespace

namespace unit_state {

int life(uint8_t* car) { return field(car, 1); }
int shells(uint8_t* car) { return field(car, 2); }

int max_shells(uint8_t* car) {
    uint8_t* v = car ? at<uint8_t*>(car, O_VID) : nullptr;
    const int n = v ? reinterpret_cast<VidInt_t>(VID_GET_AMMO)(v, nullptr) : 0;
    return n > 0 && n != 999999 ? n : 0;
}

void set(uint8_t* car, int life, int shells) {
    if (!car) return;
    if (life >= 100) life = -1;
    if (shells >= 0 && shells >= max_shells(car)) shells = -1;
    take_out(car);
    if (life >= 0 || shells >= 0) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(car + O_COMMANDS, nullptr, ACT_UNIT_STATE, life, shells, MAGIC);
    put(car, life, shells);
}

void apply(uint8_t* car) {
    if (car) put(car, life(car), shells(car));
}

}  // namespace unit_state

void unit_state_level_loaded(void* w, bool held) {
    if (!w) return;
    int count = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* o = items[i];
            if (!o || state_index(o) < 0) continue;
            const int life = unit_state::life(o), shells = unit_state::shells(o);
            if (class_of(o) == B_ENGINE) put(o, life, shells);
            if (!held) take_out(o);
            if (++count <= 64)
                patch::log("unit state: VID %d at %.0f,%.0f: life %d %%, shells %d of %d (hp %d)%s", at<int>(at<uint8_t*>(o, O_VID), V_NUMBER),
                           at<float>(o, 0x30), at<float>(o, 0x34), life < 0 ? 100 : life, at<int>(o, O_AMMO) / 64, unit_state::max_shells(o),
                           at<int>(o, O_HP), held ? "" : " - the command taken out");
        }
    }
    if (count) patch::log("unit state: %d cars of the map with the author's life or ammunition", count);
}
