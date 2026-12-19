// Whose orders a unit takes, and the rules of a train with several armies' cars: see unit_commander.h.
#include "unit_commander.h"

#include "army_roles.h"
#include "patch.h"

namespace {

constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_UPLINK = 0x44, V_CLASS = 0x10, E_PREV = 0xa4, E_NEXT = 0xa8;
constexpr int CLASS_TRAIN = 0x15;
// The class a method is written for is the object's C++ class, not what its VID says (a mod's objects.res may give
// a VID another class): an Engine has the vtable 0x47536c.
constexpr uintptr_t VT_ENGINE = 0x47536c;
constexpr uintptr_t ENGINE_FIND_LOCOMOTIVE = 0x407fa0;   // Engine method -> the train's first car that pulls, or 0
constexpr uintptr_t TRAIN_HAS_ARMY = 0x407fe0;           // Engine method (army) -> the train has a car of that army
using FindLocomotive_t = void*(__fastcall*)(void* car, void* edx);
using HasArmy_t = int(__fastcall*)(void* car, void* edx, uint32_t army);

template <typename T>
T& at(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

uint32_t army_of(void* unit) { return (at<uint32_t>(unit, O_FLAGS) >> 10) & (ARMY_COUNT - 1); }

bool is_train(void* unit) {
    void* vid = at<void*>(unit, O_VID);
    return at<uintptr_t>(unit, 0) == VT_ENGINE && vid && at<int>(vid, V_CLASS) == CLASS_TRAIN;
}

bool same_train(void* engine, void* car) {
    for (size_t link : {E_PREV, E_NEXT}) {
        void* p = engine;
        for (int k = 0; p && k < 256; ++k, p = at<void*>(p, link))
            if (p == car) return true;
    }
    return false;
}

// The train's first car: the head of its chain.
void* first_car(void* car) {
    void* p = car;
    for (int k = 0; k < 256 && at<void*>(p, E_PREV); ++k) p = at<void*>(p, E_PREV);
    return p;
}

// The car that says whose a train is, where the roles were chosen (a table of the map, a match's players): its
// locomotive - the first car that pulls -, and in a train without one (its locomotive lost, cars left coupled on
// the track) its first car. So cars of several armies coupled together are one train with one owner also when
// nothing pulls them: selected, spared and taken over as a whole, not car by car. THE one place of that rule
// (docs/dev/armies.md "The player of any army").
void* train_owner_car(void* car) {
    void* locomotive = reinterpret_cast<FindLocomotive_t>(ENGINE_FIND_LOCOMOTIVE)(car, nullptr);
    return locomotive ? locomotive : first_car(car);
}

int g_installed = 0;
constexpr int SITES = 3;

}  // namespace

uint32_t unit_commander(void* unit) {
    if (!army_train_by_locomotive() || !is_train(unit)) return army_of(unit);
    return army_of(train_owner_car(unit));
}

extern "C" int __cdecl unit_takes_orders(void* unit, uint32_t army) { return unit && unit_commander(unit) == army ? 1 : 0; }

// Object_FindTarget's candidate that a shooter leaves alone though its army is one to fire at (0x44a120). Only a
// shooter of a player's army has such a rule (the computer's, the pirates' and nobody's guns never had one).
//   The original's roles: a train with a car of the shooter's army in it - the player's car that the enemy coupled
//   to its train is to be got back, not shot at, and the whole train is safe from the player's unordered fire.
//   A level with a table or with a match's players: only a car of a train that takes the shooter's army's orders -
//   the cars its side's locomotive tows, to be taken over at a repair point - and a car of the train the shooter
//   stands on itself (a towed car's gun does not fire at its own train). The original's rule, given to two
//   players, made a train that towed one car of the other player safe from all of that player's fire that is not
//   ordered, the forts' guns too ("coupling another's car gives a complete shield", seen in a match 2026-12-13,
//   changes.md 333): every other car of the other army is a target, whatever train it is in.
extern "C" int __cdecl train_spared(void* shooter, void* candidate) {
    if (!shooter || !candidate) return 0;
    const uint32_t army = army_of(shooter);
    if (!army_is_player(static_cast<int>(army))) return 0;
    if (!army_train_by_locomotive()) {   // the engine's own test, word for word: the VID's class, then Train_HasArmy
        void* vid = at<void*>(candidate, O_VID);
        return vid && at<int>(vid, V_CLASS) == CLASS_TRAIN && reinterpret_cast<HasArmy_t>(TRAIN_HAS_ARMY)(candidate, nullptr, army) ? 1 : 0;
    }
    if (!is_train(candidate)) return 0;
    if (unit_commander(candidate) == army) return 1;
    void* top = shooter;   // a gun is linked to its car: the top of its links
    for (int k = 0; k < 8 && at<void*>(top, O_UPLINK); ++k) top = at<void*>(top, O_UPLINK);
    return is_train(top) && same_train(top, candidate);
}

// Engine_HandleContact, after a coupling of two armies' trains (0x40acfc): which cars of the new train keep those
// who have them as their target - the others get Car_ReleasePursuers (0x40b050: whoever pursues the car loses that
// order).
//   The original's roles: a player's cars keep them, every other car is let go (the player coupling an enemy's car
//   makes his units leave it; the enemy coupling the player's car does nothing for the enemy's).
//   A level with a table or with a match's players: the cars of the army that coupled (`coupler`, a car of the
//   train that drove in) keep them, the cars it took are let go - the first rule for whoever couples.
extern "C" int __cdecl train_keeps_pursuers(void* car, void* coupler) {
    if (!army_train_by_locomotive()) return army_is_player(static_cast<int>(army_of(car))) ? 1 : 0;
    return army_of(car) == army_of(coupler) ? 1 : 0;
}

// The input's "a train to couple to has a car of one's own in it" (Player_HandleMouse 0x431839, in the place of
// Train_HasArmy; a match's check of the command asks it too). The original's roles: just that - the player may
// couple to the enemy's train that has taken a car of his. A level with a table or with a match's players: not when
// another army's car with power is in the train - whoever coupled the car has it, and one's own locomotive coupled
// to it would make one train of two armies' locomotives (changes.md 329).
int __fastcall train_couples_own(void* other, void*, uint32_t army) {
    if (!reinterpret_cast<HasArmy_t>(TRAIN_HAS_ARMY)(other, nullptr, army)) return 0;
    if (!army_train_by_locomotive()) return 1;
    void* p = first_car(other);
    for (int k = 0; p && k < 256; ++k, p = at<void*>(p, E_NEXT)) {
        void* vid = at<void*>(p, O_VID);
        void* weapon = vid ? at<void*>(vid, 0x404) : nullptr;
        if (weapon && at<float>(weapon, 0x10) != 0.0f && army_of(p) != army) return 0;   // power, as Train_IsUnpowered reads it
    }
    return 1;
}

// Object_FindTarget 0x44a120 ... 0x44a13d (mov eax,[edi+0x28] / test ah,0xc / jne take / the candidate's class / push 0 /
// Train_HasArmy / jne skip): edi the shooter, esi the candidate; eax, ecx and edx are free there.
extern "C" uintptr_t g_train_spared_take = 0x44a13e, g_train_spared_skip = 0x44a163;
extern "C" __declspec(naked) void train_spared_stub() {
    __asm {
        push esi
        push edi
        call train_spared
        add esp, 8
        test eax, eax
        jnz skip
        jmp dword ptr [g_train_spared_take]
    skip:
        jmp dword ptr [g_train_spared_skip]
    }
}
// Engine_HandleContact 0x40acfc (mov eax,[ebx+0x28] / test ah,0xc, then je: keep the car's pursuers): ebx the car, esi
// the train that drove in. ZF set to keep; ecx and edx as they were, eax is not used after it.
extern "C" __declspec(naked) void train_keeps_stub() {
    __asm {
        push ecx
        push edx
        push esi
        push ebx
        call train_keeps_pursuers
        add esp, 8
        pop edx
        pop ecx
        cmp eax, 1
        ret
    }
}

bool train_sides_installed() { return g_installed == SITES; }

void install_train_sides() {
    static const uint8_t SPARED[] = {0x8B, 0x47, 0x28, 0xF6, 0xC4, 0x0C, 0x75, 0x16, 0x8B, 0x46, 0x1C, 0x83, 0x78, 0x10, 0x15,   // not a role: the engine's test this patch takes out
                                     0x75, 0x0D, 0x6A, 0x00, 0x8B, 0xCE, 0xE8, 0xA6, 0xDE, 0xFB, 0xFF, 0x85, 0xC0, 0x75, 0x25};
    static const uint8_t KEEPS[] = {0x8B, 0x43, 0x28, 0xF6, 0xC4, 0x0C, 0x74, 0x07};   // ... / je 0x40ad0b - not a role: as above
    static const uint8_t COUPLES[] = {0xE8, 0xA2, 0x67, 0xFD, 0xFF};                   // call Train_HasArmy
    if (patch::check(0x44a120, SPARED, sizeof SPARED)) {
        patch::write_call(0x44a120, nullptr, 0, reinterpret_cast<void*>(&train_spared_stub), 5, true);
        ++g_installed;
    } else patch::log("skipped a train's spared cars @ 0044A120: unexpected bytes");
    if (patch::check(0x40acfc, KEEPS, sizeof KEEPS)) {
        patch::write_call(0x40acfc, nullptr, 0, reinterpret_cast<void*>(&train_keeps_stub), 6);
        ++g_installed;
    } else patch::log("skipped a coupled train's pursuers @ 0040ACFC: unexpected bytes");
    if (patch::check(0x431839, COUPLES, sizeof COUPLES)) {
        patch::write_call(0x431839, nullptr, 0, reinterpret_cast<void*>(&train_couples_own), 5);
        ++g_installed;
    } else patch::log("skipped the train to couple to @ 00431839: unexpected bytes");
    patch::log("trains of several armies: %d of %d rules ask the roles (spared cars, pursuers after a coupling, coupling to one's own car)", g_installed, SITES);
}
