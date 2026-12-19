// The units' bars and marks for every army (changes.md 403, docs/dev/armies.md "What a player sees").
//
// Unit_Draw (0x44c240, the drawing method of the units' classes - the cars, the factories, the repair points ...)
// draws a unit's info when World_ShowsUnitInfo says so (the key I, World flag 0x400, or the object under the cursor
// of the player): its health bar (VID 462: Object_GetHp255; a factory's and a repair point's the wide one), its second
// bar (the ammunition, VID 461: Unit_GetAmmo255; a factory's progress, Depo_GetProgress255), then the unit's number
// (+0x84) and the activity point (Unit_GetBehaveIndicator 0x44cba0, a car of class 0x15). The original's tests:
//   0x44c25d  army = flags >> 10 & 3; army >= 2: nothing at all - the neutrals' and the pirates' units never showed
//             a bar (a player's report of 2026-12-13: no bar with the key I for neutrals and pirates);
//   0x44c270  a hidden object (VID flag 0x20000, a mine on the rails) of army 1: nothing (the enemy's mines unseen);
//   0x44c46c, 0x44c561  "the unit is army 0": the number and the activity point for army 0's units alone.
// Here, only what is drawn changes (nothing of the simulation reads it):
//   the bars for the units of every army - the test at 0x44c25d is the one of unit_info_drawn, which leaves out only
//   a hidden object of an army that is neither the viewing player's nor its ally (army_sees_hidden, army_roles.cpp): in
//   the single game army 1's as before, and the neutrals' and the pirates' as well (they had no bar at all); and
//   the money crate and the creatures (NO_BAR below): no bar - the crates showed health bars (a player's picture,
//   2026-12-19), and the flies, birds and bears are no one's units to watch;
//   the number and the activity point for the viewing player's own army (local_army(), local_army.h: 0 in the single
//   game, the local army in a network match) - they are that player's orders. Until 2026-12-18 the match's own
//   patches (mp.cpp) gave the local army those two and hid the other's mines; they are these, in every game.
// Who is looking is asked of local_army() alone (view only), whose objects it is shown of the roles' table.
#include "army_roles.h"
#include "local_army.h"
#include "patch.h"

namespace {

constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, V_NVID = 4, V_FLAGS = 0x14;
// No bar, whatever the army: the money crate (169, army 3 in the campaign, a thing to pick up) and the creatures - the
// dragon-fly 268, the bird 416, the winter hornet 422, the fish shoal 418, the tornado 421, the pumpkin
// 545, the polar bears 511-514 (the maintainer: "the mobs' bars out, all of them", 2026-12-19)
constexpr int NO_BAR[] = {169, 268, 416, 418, 421, 422, 511, 512, 513, 514, 545};
// The golem (409, a creature that fights) keeps its bars like a unit (the maintainer: "the golem may have it, it will be seen")
constexpr int VID_GOLEM = 409;
// and by class, whatever the VID (a mod's too): the civil robots (20 - miners, engineers, the ones on parade: they do not
// fight; the maintainer: "the robots that do not attack have bars, though they do not matter", 2026-12-19) and the
// creatures (25)
constexpr int V_CLASS = 0x10, B_CIV_ROBOT = 20, B_CREATURE = 25;
// The local player's object under the cursor (Player +0x24, World_ShowsUnitInfo's): such a minor thing shows its bar there
// alone (the maintainer: "unless the cursor is on it a moment, but surely not with I").
constexpr size_t P_UNDER_CURSOR = 0x24;
constexpr uint32_t VID_HIDDEN = 0x20000;   // drawn only for its own side (a mine on the rails)

constexpr uintptr_t ARMY_TEST = 0x44c25d;   // mov ecx,[esi+0x28] ... cmp al,2 / jge 0x44c625 ... the hidden test
constexpr size_t ARMY_TEST_SIZE = 0x31;     // up to 0x44c28e: mov eax,[eax+4] (eax the VID)
constexpr uintptr_t OWN_TESTS[] = {0x44c46c, 0x44c561};   // mov eax,[esi+0x28] / test ah,0xc (the jne after them stays)

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

bool g_logged = false;

}  // namespace

extern "C" uintptr_t g_unit_info_take = 0x44c28e, g_unit_info_skip = 0x44c625;

// 1: the unit's bars are drawn (its army any), 0: not - a money crate or a creature, or a hidden object of an army not on the
// viewing player's side.
extern "C" int __cdecl unit_info_drawn(const uint8_t* unit) {
    const int army = static_cast<int>(at<uint32_t>(unit, O_FLAGS) >> 10 & 3);
    const int viewer = local_army();
    if (!g_logged) {
        g_logged = true;
        patch::log("unit info: the bars for every army, the numbers and activity points for the viewing army %d", viewer);
    }
    const uint8_t* vid = at<const uint8_t*>(unit, O_VID);
    for (int n : NO_BAR)   // the money crate and the creatures: never a bar, not even under the cursor
        if (at<int>(vid, V_NVID) == n) return 0;
    const int c = at<int>(vid, V_CLASS);
    if (c == B_CREATURE && at<int>(vid, V_NVID) != VID_GOLEM) return 0;
    if (c == B_CIV_ROBOT) {   // a robot that does not fight: its bar under the cursor only, never by the key I
        const uint8_t* player = local_player();
        return player && at<const uint8_t*>(player, P_UNDER_CURSOR) == unit ? 1 : 0;
    }
    if (!(at<uint32_t>(vid, V_FLAGS) & VID_HIDDEN)) return 1;
    return army_sees_hidden(viewer, army) ? 1 : 0;
}

// 1: the unit is of the viewing player's own army (its number and its activity point are drawn).
extern "C" int __cdecl unit_info_own(const uint8_t* unit) {
    return static_cast<int>(at<uint32_t>(unit, O_FLAGS) >> 10 & 3) == local_army() ? 1 : 0;
}

namespace {

// At 0x44c25d (esi the unit): on to 0x44c28e with eax the VID, as the original goes on, or to the end (0x44c625).
__declspec(naked) void army_test() {
    __asm {
        push esi
        call unit_info_drawn
        add esp, 4
        test eax, eax
        je skip
        mov eax, [esi + 0x1c]
        jmp dword ptr [g_unit_info_take]
    skip:
        jmp dword ptr [g_unit_info_skip]
    }
}

// At 0x44c46c and 0x44c561: ZF set for the viewing player's own army (the jne after it skips the others), eax the
// unit's flags as the original leaves them.
__declspec(naked) void own_army() {
    __asm {
        push ecx
        push edx
        push esi
        call unit_info_own
        add esp, 4
        pop edx
        pop ecx
        cmp eax, 1              // ZF: the viewing player's own army
        mov eax, [esi + 0x28]   // mov leaves the flags
        ret
    }
}

}  // namespace

void install_unit_info() {
    // 0x44c25d .. 0x44c28d: mov ecx,[esi+0x28] / mov eax,ecx / shr eax,0xa / and eax,3 / cmp al,2 / jge 0x44c625 /
    // mov eax,[esi+0x1c] / test [eax+0x14],0x20000 / je 0x44c28e / and ecx,0xc00 / cmp ecx,0x400 / je 0x44c625
    const uint8_t army_test_bytes[ARMY_TEST_SIZE] = {
        0x8B, 0x4E, 0x28, 0x8B, 0xC1, 0xC1, 0xE8, 0x0A, 0x83, 0xE0, 0x03, 0x3C, 0x02, 0x0F, 0x8D, 0xB5, 0x03, 0x00, 0x00,   // not a role: the engine's test this patch takes out, the roles answer
        0x8B, 0x46, 0x1C, 0xF7, 0x40, 0x14, 0x00, 0x00, 0x02, 0x00, 0x74, 0x12, 0x81, 0xE1, 0x00, 0x0C, 0x00, 0x00,
        0x81, 0xF9, 0x00, 0x04, 0x00, 0x00, 0x0F, 0x84, 0x97, 0x03, 0x00, 0x00};   // not a role: the engine's test this patch takes out, the roles answer
    if (patch::check(ARMY_TEST, army_test_bytes, sizeof army_test_bytes))
        patch::write_call(ARMY_TEST, nullptr, 0, reinterpret_cast<void*>(&army_test), 5, true);
    else
        patch::log("skipped the units' bars for every army @ %08X: unexpected bytes", static_cast<unsigned>(ARMY_TEST));
    const uint8_t army0[] = {0x8B, 0x46, 0x28, 0xF6, 0xC4, 0x0C};   // not a role: the engine's test this patch takes out, the roles answer
    for (uintptr_t site : OWN_TESTS)
        if (patch::check(site, army0, sizeof army0))
            patch::write_call(site, nullptr, 0, reinterpret_cast<void*>(&own_army), sizeof army0);
        else
            patch::log("skipped the viewing army's unit marks @ %08X: unexpected bytes", static_cast<unsigned>(site));
}
