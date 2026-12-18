// The player of any army (docs/dev/armies.md "The player of any army").
//
// The original game has one player and its army is army 0: the engine's interface tests an object's army bits for
// zero where it means "ours" - what may be selected, what is one's own target, which army pays for a build, whose
// selected train shows its route - and gives the mouse to players[0]. The engine itself already keeps "the army of
// this machine's player" apart (World.army, +0x21c: the messages, the state bar, the mouse tip go by it); it only
// never set it to anything but 0.
//
// Here, in every game - the single one, the editor's test play, a network match: at a level's start World.army and
// the four players' types are set from the roles' table (army_roles.h; a match says only which player's number sits
// at this machine), and each of those tests asks the player's army instead of army 0. With the original roles the
// player's army is 0 and every answer is the engine's own. A match used to patch these itself, for its two armies
// (mp.cpp); it now only checks that they are in.
//
// Whose orders a unit takes is unit_commander.h's rule; what a click attacks is the table's (factions.cpp).
#include <windows.h>

#include <cstdint>

#include "army_roles.h"
#include "local_army.h"
#include "patch.h"
#include "unit_commander.h"

int mp_local_player();   // mp.cpp: the number of this machine's player in a match, -1 outside one
int det_local_army();    // determinism.cpp: a test's LOCOFIX_DET_ARMY - the army to look from, -1 without it

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t WORLD_ARMY = 0x21c, WORLD_PLAYERS = 0x220, PLAYER_TYPE = 0x08;
// Player.type (PlayerBase_Construct): Player_HandleInput works only for type 1 (and 3) - this machine's mouse and
// keys. World_Construct makes the four as 1, 2, 0, 0.
constexpr int TYPE_NONE = 0, TYPE_LOCAL = 1, TYPE_OTHER = 2;

template <typename T>
T& at(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

int g_installed = 0, g_sites = 0;
int g_logged_army = -1;

}  // namespace

// The army of this machine's player, by the roles: in a match the one of its player's number, else the level's
// first player's. (A table always has a player's army: army_rules_read refuses one that has none.) A test may look
// from another army (the determinism probe's LOCOFIX_DET_ARMY).
int local_seat_army() {
    const int probe = det_local_army();
    if (probe >= 0 && probe < ARMY_COUNT) return probe;
    const int seat = mp_local_player();
    const int army = seat >= 0 ? player_army(seat) : first_player_army();
    return army >= 0 ? army : 0;
}

// Player_HandleMouse's target (edi): 1 when it takes the local player's orders - "ours", never to be rammed.
extern "C" int __cdecl own_army_target(void* target) { return unit_takes_orders(target, static_cast<uint32_t>(local_army())); }
// Player_CanBuild: 1 when the player's army pays for what its depots build.
extern "C" int __cdecl own_army_pays(int army) { return army_pays(army) ? 1 : 0; }

namespace {

// Player_CanSelect (0x432364: mov edx,[eax+0x28] / test dh,0xc - "the unit is army 0"): the unit takes the orders
// of the player's (ecx) army. ZF for the je that follows; eax, ecx and edx as the original leaves them.
__declspec(naked) void can_select() {
    __asm {
        mov edx, [eax + 0x28]
        push eax
        push ecx
        push edx
        push dword ptr [ecx + 0x0c]
        push eax
        call unit_takes_orders
        add esp, 8
        cmp eax, 1
        pop edx
        pop ecx
        pop eax
        ret
    }
}
// Player_HandleMouse (0x431503: mov eax,[edi+0x28] / test ah,0xc - "the target is ours, army 0"): the target takes
// the local player's orders. ZF for the je that follows, eax the target's flags.
__declspec(naked) void own_target() {
    __asm {
        push ecx
        push edx
        push edi
        call own_army_target
        add esp, 4
        cmp eax, 1
        pop edx
        pop ecx
        mov eax, [edi + 0x28]
        ret
    }
}
// Player_CanBuild (0x4323b2: mov ecx,[edi+0xc] / test ecx,ecx, then jne past Player_CanAfford - "only army 0 pays"):
// ZF when the player's (edi) army pays (army_roles.h, army_pays). eax (the VID's number, pushed next) and edx kept.
__declspec(naked) void build_pays() {
    __asm {
        push eax
        push edx
        push dword ptr [edi + 0x0c]
        call own_army_pays
        add esp, 4
        cmp eax, 1
        pop edx
        pop eax
        mov ecx, [edi + 0x0c]
        ret
    }
}
// (Player_CanBuild's other test of army 0 - whose depots' queues count against a unit limit, 0x432417 - asks the
// player's own army since unit_limit.cpp, in every game.)
// World_ShowsUnitInfo (0x41e8c2: mov eax,[ecx+0x220] - players[0], whose selected unit gets the highlight): the
// local player, players[World.army].
__declspec(naked) void info_player() {
    __asm {
        mov eax, [ecx + 0x21c]
        and eax, 3
        mov eax, [ecx + eax * 4 + 0x220]
        ret
    }
}
// Train_Update / Train_Stop (0x408b2a, 0x40bb41: mov ecx,[eax+0x28] / test ch,0xc - "the flagman is army 0", eax
// the flagman): the route markers (Train_ShowRoute) for the local player's flagman. ZF for the jne, ecx its flags.
__declspec(naked) void flagman_army() {
    __asm {
        mov ecx, [eax + 0x28]
        push ecx
        push edx
        shr ecx, 10
        and ecx, 3
        mov edx, 0x4a9d38       // g_world
        mov edx, [edx]
        cmp ecx, [edx + 0x21c]
        pop edx
        pop ecx
        ret
    }
}
// GameWorld_Run (0x423729: test [eax+0x28],esi / jne 0x4238e2 and 0x423a34: test [eax+0x28],esi / jne 0x423a9e,
// esi = 0xc00, eax the flagman): the route markers kept up for the local player's flagman.
}  // namespace
extern "C" uintptr_t g_own_route1_take = 0x423732, g_own_route1_skip = 0x4238e2;
extern "C" uintptr_t g_own_route2_take = 0x423a39, g_own_route2_skip = 0x423a9e;
namespace {
__declspec(naked) void route1() {
    __asm {
        push ecx
        push edx
        mov ecx, [eax + 0x28]
        shr ecx, 10
        and ecx, 3
        mov edx, 0x4a9d38       // g_world
        mov edx, [edx]
        cmp ecx, [edx + 0x21c]
        pop edx
        pop ecx
        jne skip
        jmp dword ptr [g_own_route1_take]
    skip:
        jmp dword ptr [g_own_route1_skip]
    }
}
__declspec(naked) void route2() {
    __asm {
        push ecx
        push edx
        mov ecx, [eax + 0x28]
        shr ecx, 10
        and ecx, 3
        mov edx, 0x4a9d38       // g_world
        mov edx, [edx]
        cmp ecx, [edx + 0x21c]
        pop edx
        pop ecx
        jne skip
        jmp dword ptr [g_own_route2_take]
    skip:
        jmp dword ptr [g_own_route2_skip]
    }
}

struct Site {
    uintptr_t address;
    const uint8_t* bytes;
    size_t size;
    void* stub;
    bool jump;
    const char* what;
};

}  // namespace

// frame_limit.cpp's Level_Load wrapper, in every game (after the roles are read, before the level loads): this
// machine's player is the one the roles say. The one writer of World.army and of the players' types.
void own_army_level_start() {
    void* world = *reinterpret_cast<void**>(G_WORLD);
    if (!world) return;
    const int local = local_seat_army();
    at<int>(world, WORLD_ARMY) = local;
    for (int a = 0; a < ARMY_COUNT; ++a) {
        void* player = at<void*>(world, WORLD_PLAYERS + 4 * a);
        if (!player) continue;
        // the mouse and the keys for the local player's army alone; an army played from elsewhere - another
        // machine's player, the computer that builds and attacks - is the engine's type 2, the rest its type 0
        const ArmyRole& r = army_role(a);
        at<int>(player, PLAYER_TYPE) = a == local ? TYPE_LOCAL : r.control == ArmyControl::Player || r.ai == ArmyAI::Full ? TYPE_OTHER : TYPE_NONE;
    }
    if (local != g_logged_army) {
        g_logged_army = local;
        patch::log("own army: this machine's player has army %d (World.army and the players' types set at the level's start)", local);
    }
}

// Every one of the engine's "ours is army 0" tests asks the player's army (mp.cpp: a match needs all of them).
bool own_army_installed() { return g_sites > 0 && g_installed == g_sites; }

void install_own_army() {
    static const uint8_t SELECT[] = {0x8B, 0x50, 0x28, 0xF6, 0xC6, 0x0C};   // mov edx,[eax+0x28] / test dh,0xc - not a role: the engine's test this patch takes out
    static const uint8_t TARGET[] = {0x8B, 0x47, 0x28, 0xF6, 0xC4, 0x0C};   // mov eax,[edi+0x28] / test ah,0xc - not a role: as above
    static const uint8_t PAYS[] = {0x8B, 0x4F, 0x0C, 0x85, 0xC9};           // mov ecx,[edi+0xc] / test ecx,ecx - not a role: as above (the player's army is 0)
    static const uint8_t INFO[] = {0x8B, 0x81, 0x20, 0x02, 0x00, 0x00};     // mov eax,[ecx+0x220] - not a role: as above (players[0])
    static const uint8_t FLAGMAN[] = {0x8B, 0x48, 0x28, 0xF6, 0xC5, 0x0C};  // mov ecx,[eax+0x28] / test ch,0xc - not a role: as above
    static const uint8_t ROUTE1[] = {0x85, 0x70, 0x28, 0x0F, 0x85, 0xB0, 0x01, 0x00, 0x00};   // test [eax+0x28],esi / jne 0x4238e2 - not a role: as above
    static const uint8_t ROUTE2[] = {0x85, 0x70, 0x28, 0x75, 0x65};         // test [eax+0x28],esi / jne 0x423a9e - not a role: as above
    const Site sites[] = {
        {0x432364, SELECT, sizeof SELECT, &can_select, false, "Player_CanSelect's own army"},
        {0x431503, TARGET, sizeof TARGET, &own_target, false, "Player_HandleMouse's own target"},
        {0x4323b2, PAYS, sizeof PAYS, &build_pays, false, "Player_CanBuild's army that pays"},
        {0x41e8c2, INFO, sizeof INFO, &info_player, false, "the drawing's player of the selection"},
        {0x408b2a, FLAGMAN, sizeof FLAGMAN, &flagman_army, false, "Train_Update's flagman"},
        {0x40bb41, FLAGMAN, sizeof FLAGMAN, &flagman_army, false, "Train_Stop's flagman"},
        {0x423729, ROUTE1, sizeof ROUTE1, &route1, true, "the first route markers' flagman"},
        {0x423a34, ROUTE2, sizeof ROUTE2, &route2, true, "the second route markers' flagman"},
    };
    g_sites = static_cast<int>(sizeof sites / sizeof sites[0]);
    for (const Site& s : sites) {
        if (!patch::check(s.address, s.bytes, s.size)) {
            patch::log("skipped the player's own army in %s @ %08X: unexpected bytes", s.what, static_cast<unsigned>(s.address));
            continue;
        }
        patch::write_call(s.address, nullptr, 0, s.stub, s.size, s.jump);
        ++g_installed;
    }
    patch::log("own army: %d of %d tests of army 0 ask the player's army", g_installed, g_sites);
}
