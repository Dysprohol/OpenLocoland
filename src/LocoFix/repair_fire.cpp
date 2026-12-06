// A repaired car keeps burning after a capture (BUGS.md F45).
//
// At half hp Object_SetHp starts the object's ANI_WOUND, whose child - for every train car and gun
// the fire generator VID 300, a Linker - is linked to the object and burns until the hp rises
// above half again: then Object_SetHp deletes the first object of that VID in the link chain
// (Object_DeleteLinkedOfVid), one only. A car gets a second fire when Object_SetArmy takes it to
// an army of a lower maxHp (the player's army has 1.5 times the hp of the others): the army is
// changed first and the scaled hp then set, so Object_SetHp compares the car's old hp, still of
// the old army's scale, with the new army's half and starts ANI_WOUND again - for a car at 34-50 %
// of its hp. That is what a repair point does when it takes over the player's wagons brought by
// an enemy locomotive (Building_UpdateWorkshop). Repaired there, the car is whole again and still
// burns: one of its two fires is left, and nothing deletes it until the car falls to half hp and
// comes back up.
//
// The hook at Object_SetHp's entry lets it run and then, when the hp went up and is above half,
// deletes the object's own fire generators still linked to it - the Linkers of its ANI_WOUND
// child VID whose parent (Linker +0x80) is the object. Nothing else is touched: a gun's fire is
// the gun's (its own Object_SetHp), damage and a death (hp below 1) are left as they were, and in
// every other case there is no such Linker left by then (the engine has deleted the one there was).
#include "patch.h"

namespace {

constexpr uintptr_t OBJECT_SET_HP = 0x44a840;

// GameObject
constexpr int O_VID = 0x1c;
constexpr int O_FLAGS = 0x28;     // bits 10-11 army
constexpr int O_LINK = 0x40;
constexpr int O_UPLINK = 0x44;
constexpr int O_HP = 0x54;
constexpr int LINKER_PARENT = 0x80;
// Vid
constexpr int V_CLASS = 0x10;
constexpr int V_CHILD = 0x200;    // Vid*[17], per animation
constexpr int V_MAX_HP_ARMY = 0x388;
constexpr int ANI_WOUND = 13;
constexpr int B_LINKER = 12;

using SetHp_t = void(__fastcall*)(uint8_t* object, void* edx, int hp);
using Delete_t = void*(__fastcall*)(uint8_t* object, void* edx, int flags);
SetHp_t g_set_hp = nullptr;

template <typename T> T& at(uint8_t* p, int offset) { return *reinterpret_cast<T*>(p + offset); }

void __fastcall set_hp(uint8_t* object, void* edx, int hp) {
    const int before = at<int>(object, O_HP);
    g_set_hp(object, edx, hp);
    uint8_t* vid = at<uint8_t*>(object, O_VID);
    if (hp < 1 || !vid || at<int>(object, O_HP) <= before) return;
    uint8_t* fire = at<uint8_t*>(vid, V_CHILD + ANI_WOUND * 4);
    if (!fire || at<int>(fire, V_CLASS) != B_LINKER) return;
    const int army = (at<uint32_t>(object, O_FLAGS) >> 10) & 3;
    if (at<int>(object, O_HP) <= at<int>(vid, V_MAX_HP_ARMY + army * 4) / 2) return;
    uint8_t* prev = object;
    for (uint8_t* p = at<uint8_t*>(object, O_LINK); p;) {
        uint8_t* next = at<uint8_t*>(p, O_LINK);
        if (at<uint8_t*>(p, O_VID) == fire && at<uint8_t*>(p, LINKER_PARENT) == object) {
            // out of the chain as Object_DeleteLinkedOfVid takes it, then its Delete(1)
            at<uint8_t*>(prev, O_LINK) = next;
            if (next) at<uint8_t*>(next, O_UPLINK) = prev;
            at<uint8_t*>(p, O_LINK) = nullptr;
            at<uint8_t*>(p, O_UPLINK) = nullptr;
            (*reinterpret_cast<Delete_t*>(at<uint8_t*>(p, 0)))(p, nullptr, 1);
        } else {
            prev = p;
        }
        p = next;
    }
}

}  // namespace

void install_repair_fire() {
    // push esi / push edi / mov edi,[esp+0xc] / mov esi,ecx
    const uint8_t start[] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x8B, 0xF1};
    g_set_hp = reinterpret_cast<SetHp_t>(
        patch::hook(OBJECT_SET_HP, start, sizeof start, reinterpret_cast<void*>(&set_hp), "Object_SetHp"));
}
