// The network mode (docs/dev/lockstep-design.md): two players, army 0 against army 1, each on his own machine, in
// lockstep - both machines run the same simulation from the same commands, only the commands and the state's hash
// go over the network.
//
//   Locoland.exe --no-launcher --test-map <map> --mp-army <0|1>
//                [--mp-host <port> | --mp-join <host[:port]> | --mp-relay-host <relay:port> | --mp-relay-join <relay:port>]
//                [--mp-key <64 hex>]
//                [--mp-seed <n>] [--mp-speed <0.5-2.0>] [--mp-money <n>] [--mp-log <file>]
//
// --mp-army alone is the loopback mode: one machine, its own commands through the same queue and delay.
// --mp-host / --mp-join: TCP to the other machine; the host plays army 0 by convention, the joiner army 1.
// --mp-relay-host / --mp-relay-join: the same two, but each connects out to a magic-wormhole Transit Relay, which
// glues the two connections that give it the same token: nobody listens.
// The token comes from the match key, so these need --mp-key.
// --mp-key: the match key of the menu's HOST GAME / JOIN GAME (lan.cpp, docs/dev/lockstep-design.md): before anything
// else on the connection both sides prove they have it (lan_auth.h); the host takes no other connection, the joiner
// talks to no other host. Such a match goes back to the menu's MULTIPLAYER page when it ends. Without --mp-key (by
// hand, tools' tests) the connection is taken as it comes, unencrypted - only with LOCOFIX_MP_NOKEY=1; otherwise the
// game ends at once with the reason (a network game must not take whoever comes by mistake).
//
// What it does:
// - The simulation the same on both machines: the determinism probe's machinery (determinism.cpp, checked in
//   docs/dev/lockstep-design.md section 4) runs as the mode's engine: a fixed 16 ms step, a virtual real time, the x87
//   control word, a view generator apart from the simulation's (scene, sound, the interface's phases), the squall
//   in the step, interface objects without random numbers, zeroed heap blocks, CivRobot +0xb4; the world's hash
//   every step (logs\mp_det.txt). Objects of the simulation get a number of the mode's own when they are made
//   (GameWorld_CreateObject, interface types left out): commands name objects by it.
// - Commands: while Player_HandleInput runs (the frame's input phase, det_mark), the engine's functions that
//   change the world - Action with ACT 9 / 32 / 35 / 37 / 150 / 151 on any object class, Engine_MoveToPoint,
//   Engine_SetTrainCommand, Train_Detach, Object_ClearCommands, Player_SetFlagman, the depot queue's functions,
//   Train_ToggleFire, Unit_ToggleBehave, Train_GoToNearestRepair, Player_SetBarSlot - do not run: they become a
//   command of the local army for turn T + DELAY (a turn is TURN_STEPS steps; DELAY the match's, picked by the
//   host). At the start of a turn's first step the turn's commands of army 0 and then of army 1 run through the
//   same functions, on both machines. The game
//   speed is the host's --mp-speed (0.5-2.0) for the whole match (the keys' change is taken back). Arguments: an object as its number, a rail point as its index in g_railMap, a
//   player as its army, anything else as it is.
// - The network: at the start of each turn a packet goes to the other machine - the commands given since the
//   last one (for turn T + DELAY) and the hash of the turn's first step; the turn waits for the other machine's
//   packet of turn T - DELAY, the one with its commands for this turn, so a network quicker than DELAY turns is
//   never waited for. A different hash is written to the log as DESYNC (LOCOFIX_MP_STRICT=1: the game ends).
// - The interface's "the player is army 0" (docs/dev/lockstep-design.md, section 7), the local army's instead (as
//   before for army 0): Player_CanSelect, Player_HandleMouse's own target, Player_CanBuild's money check (every
//   army), and the four enemy tests (through factions.cpp's g_factions_enemy_bits). Train_GoToNearestRepair is
//   repair_choice.cpp's always: the train's own army's repair points first, the same rule for both armies.
// - PvP in the scripts: maps\script\pvp.lgc opens as pvp_on.lgc (#define PVP 1, options.cpp), pvp_tact.lgc has
//   the match's rules and result; LocalArmy() (extern 199, restart.cpp) only picks the end screen. The script
//   variables of this machine's own (the music, the Esc menu, the end screen, the registry's player) are left out of
//   the hash (LOCOFIX_DET_SVSKIP below).
// LOCOFIX_MP_FUZZ=<seed>[,<period>] (tests): random commands of the local army into the queue, as a player would
// give them. LOCOFIX_MP_KILL=<army>,<step> (tests): that army destroyed, to see the end of a match.
// LOCOFIX_MP_CHATTEST=1 (tests): at step 100 a chat line as if the player typed it (a desync's report leaves it out).
// LOCOFIX_MP_HOLD=<ms> (tests): this side stands still once, at step 400 (a turn's edge), for that long - as a machine
// that stalls; the other side then waits for its packet.
// LOCOFIX_MP_FRAMEADD=<ms> (tests): every picture of this side takes that much longer - a machine whose frames come
// slower than the other's, so it is the one waited for. LOCOFIX_MP_OLDPACE=1 (tests): the wait for the other machine
// counted as time owed, as before the fix of the pace (changes.md 229), to see the lock it made.
#include <winsock2.h>   // before patch.h's windows.h (which would bring the old winsock.h)
#include <ws2tcpip.h>
#include "editor_text.h"
#include "lan_auth.h"
#include "mods.h"
#include "mp_files.h"
#include "mp_pause.h"

#include "patch.h"
#include "game_loop.h"
#include "wormhole.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <cstring>
#include <deque>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

extern "C" int g_det_phase;           // determinism.cpp: the phase of the frame ('i' while Player_HandleInput runs)
extern "C" int g_mp_army = 0;         // the local army, for the naked stubs below
extern "C" uint32_t g_factions_enemy_bits;   // factions.cpp: the army bits of the player's enemy (its enemy tests)

// The match held (docs/dev/lockstep-design.md section 14): GameWorld_Run's choice between the world's objects and
// the menu's alone (0x423afb: test byte [edi+4],0x10 / je 0x423b1d - the engine's paused game) takes the menu's also
// while the match is held, without the pause flag, which would leave out the players' input as well.
extern "C" int g_mp_held = 0;
extern "C" uintptr_t g_mp_menu_objects = 0x423b01, g_mp_world_objects = 0x423b1d;
extern "C" __declspec(naked) void mp_objects_or_menu() {
    __asm {
        test byte ptr [edi + 4], 0x10
        jnz menu_only
        cmp dword ptr [g_mp_held], 0
        jnz menu_only
        jmp dword ptr [g_mp_world_objects]
    menu_only:
        jmp dword ptr [g_mp_menu_objects]
    }
}

// Whose orders a unit takes (mp_commander, below): a train's cars their locomotive's army, anything else its own.
extern "C" int __cdecl mp_can_command(void* unit, uint32_t army);
// Player_CanSelect (0x432364: mov edx,[eax+0x28] / test dh,0xc - "the unit is army 0"): the unit takes the orders
// of the player's (ecx) army. ZF for the je that follows, eax, ecx and edx as before.
extern "C" __declspec(naked) void mp_can_select_army() {
    __asm {
        mov edx, [eax + 0x28]
        push eax
        push ecx
        push edx
        push dword ptr [ecx + 0x0c]
        push eax
        call mp_can_command
        add esp, 8
        cmp eax, 1
        pop edx
        pop ecx
        pop eax
        ret
    }
}
// Player_HandleMouse (0x431503: mov eax,[edi+0x28] / test ah,0xc - "the target is ours, army 0"): the target takes
// the local army's orders (a train to ram: never one's own, which is its locomotive's army's).
extern "C" __declspec(naked) void mp_target_own_army() {
    __asm {
        push ecx
        push edx
        push g_mp_army
        push edi
        call mp_can_command
        add esp, 8
        cmp eax, 1
        pop edx
        pop ecx
        mov eax, [edi + 0x28]
        ret
    }
}
// Object_FindTarget (0x44a120 ... 0x44a13d): a shooter of army 0 does not take a train with a car of army 0 in it (the
// player's car the enemy coupled to its train - it is to be got back, to a repair point, not shot at); army 1 has no
// such test. In a match that rule, given to both players, made any train that towed one car of the other player safe
// from all of that player's fire that is not ordered - the forts' guns too, which take no orders (the maintainer saw
// it in a game, 2026-12-13: "coupling another's car gives a complete shield"). So in a match a shooter of army 0 or 1
// spares (mp_spare, below) only a car of a train that takes its own army's orders - the cars its side's locomotive
// tows, to be taken over at a repair point - and a car of the train it stands on itself (a towed car's gun does not
// fire at its own train). Every other car of the other army is a target, whatever train it is in: the cars of a
// player's train that tows the other's car are shot at one by one, and with all of them gone the car is its first
// army's train again. The neutrals and the pirates keep the engine's rule, which never applied to them. edi the
// shooter, esi the candidate; eax, ecx and edx are free.
extern "C" int __cdecl mp_spare(void* shooter, void* candidate);
extern "C" uintptr_t g_mp_own_cars_take = 0x44a13e, g_mp_own_cars_skip = 0x44a163;
extern "C" __declspec(naked) void mp_own_cars() {
    __asm {
        push esi
        push edi
        call mp_spare
        add esp, 8
        test eax, eax
        jnz skip
        jmp dword ptr [g_mp_own_cars_take]
    skip:
        jmp dword ptr [g_mp_own_cars_skip]
    }
}
// Engine_HandleContact (0x40acfc: mov eax,[ebx+0x28] / test ah,0xc / je): after a coupling of two armies' trains every
// car of the new train that is not of army 0 gets Car_ReleasePursuers (0x40b050: whoever has it as its target loses
// that order) - green coupling a red car makes green's units let the car go, red coupling a green car does nothing
// for red's. In the network mode the cars not of the coupling train's army (esi, the one that drove in) - army 0's
// rule for both. ZF set: keep the car's pursuers (the je that follows); eax as the original leaves it is not used.
// The interface's own "army 0" in the drawing (docs/dev/lockstep-design.md, section 7): the local army's instead.
// World_ShowsUnitInfo (0x41e8c2: mov eax,[ecx+0x220] - players[0]): the local player (World.army, +0x21c), whose
// selected unit (+0x24) gets the highlight.
extern "C" __declspec(naked) void mp_info_player() {
    __asm {
        mov eax, [ecx + 0x21c]
        and eax, 3
        mov eax, [ecx + eax * 4 + 0x220]
        ret
    }
}
// Train_Update / Train_Stop (0x408b2a, 0x40bb41: mov ecx,[eax+0x28] / test ch,0xc - "the local flagman is army 0",
// eax the flagman): the route markers (Train_ShowRoute) for the local army's flagman. ZF for the jne, ecx as before.
extern "C" __declspec(naked) void mp_flagman_army() {
    __asm {
        mov ecx, [eax + 0x28]
        push ecx
        shr ecx, 10
        and ecx, 3
        cmp ecx, g_mp_army
        pop ecx
        ret
    }
}
// Unit_DrawInfo (0x44c46c, 0x44c561: mov eax,[esi+0x28] / test ah,0xc - "the unit is army 0"): the local army's
// units get their numbers and the flagman's marker. ZF for the jne, eax as before.
extern "C" __declspec(naked) void mp_info_army() {
    __asm {
        mov eax, [esi + 0x28]
        push eax
        shr eax, 10
        and eax, 3
        cmp eax, g_mp_army
        pop eax
        ret
    }
}
// GameWorld_Run (0x423729: test [eax+0x28],esi / jne 0x4238e2 and 0x423a34: test [eax+0x28],esi / jne 0x423a9e,
// esi = 0xc00, eax the local flagman): the route markers kept up for the local army's flagman.
extern "C" uintptr_t g_mp_route1_take = 0x423732, g_mp_route1_skip = 0x4238e2;
extern "C" uintptr_t g_mp_route2_take = 0x423a39, g_mp_route2_skip = 0x423a9e;
extern "C" __declspec(naked) void mp_route1() {
    __asm {
        push ecx
        mov ecx, [eax + 0x28]
        shr ecx, 10
        and ecx, 3
        cmp ecx, g_mp_army
        pop ecx
        jne skip
        jmp dword ptr [g_mp_route1_take]
    skip:
        jmp dword ptr [g_mp_route1_skip]
    }
}
extern "C" __declspec(naked) void mp_route2() {
    __asm {
        push ecx
        mov ecx, [eax + 0x28]
        shr ecx, 10
        and ecx, 3
        cmp ecx, g_mp_army
        pop ecx
        jne skip
        jmp dword ptr [g_mp_route2_take]
    skip:
        jmp dword ptr [g_mp_route2_skip]
    }
}
// GameWorld_Run's gate (0x42367a-0x423694: the window not active and no debug flag, or g_graphics flag 0x1 - the GDI
// mode of WM_ENTERMENULOOP / WM_ENTERSIZEMOVE - holds the game time back and returns before the frame). It comes after
// Game_Step, where the network mode already counted the step and ran its turn's commands (determinism.cpp's wrapper,
// mp_step): the frame's simulation (the script, the objects) would be left out on this machine alone, and the two games
// part. Here the frame always goes on, and in those cases without drawing (g_mp_nodraw: no BeginScene, no scene, no
// present - lost_surfaces.cpp, determinism.cpp, frame_limit.cpp); eax = World flags, as the code at 0x4236ae wants it.
extern "C" int g_mp_nodraw = 0;   // this frame is not drawn
extern "C" int g_mp_skipdraw = 0;   // a step between two pictures (run_steps): not drawn either
extern "C" int g_mp_test_lost = 0;   // LOCOFIX_MP_NODRAWTEST mode 3: lost_surfaces.cpp takes the surfaces as lost
extern "C" uintptr_t g_mp_gate_run = 0x4236ae;
extern "C" __declspec(naked) void mp_gate() {
    __asm {
        mov eax, [edi + 4]
        mov ecx, 0x4a9a14
        mov ecx, [ecx]
        mov edx, g_mp_skipdraw
        mov g_mp_nodraw, edx
        test al, 8
        jz nodraw
        test byte ptr [ecx], 1
        jz run
    nodraw:
        mov g_mp_nodraw, 1
    run:
        jmp dword ptr [g_mp_gate_run]
    }
}
extern "C" __declspec(naked) void mp_coupling_army() {
    __asm {
        mov eax, [ebx + 0x28]
        xor eax, [esi + 0x28]
        test ah, 0x0c
        ret
    }
}
// Engine_HandleContact (0x40acd0: call Engine_SetTrainCommand(0, 0, 0, 0), ecx = esi, the train that drove in - right
// after every coupling, of one army's trains or of two's): the other armies' orders to couple to the new train are
// called off first (mp_cancel_links), then the original call, its four arguments and return address as they are.
extern "C" void __cdecl mp_cancel_links(void* coupler);
extern "C" uintptr_t g_mp_set_command = 0x4078f0;
extern "C" __declspec(naked) void mp_coupled() {
    __asm {
        push ecx
        push ecx
        call mp_cancel_links
        add esp, 4
        pop ecx
        jmp dword ptr [g_mp_set_command]
    }
}
void install_determinism();           // determinism.cpp
void install_heap_guard();            // heap_guard.cpp (tests: LOCOFIX_MP_HEAPGUARD)
bool heap_guard_check();
bool heap_guard_on();
void heap_guard_stats(size_t* blocks, size_t* bytes, size_t* quarantined);
void install_recorder();              // recorder.cpp (the seed of the simulation's random numbers)
unsigned det_step();                  // determinism.cpp: the step about to run (0 = the level's first)
unsigned det_next_step();             // determinism.cpp: the step the next Game_Step starts
uint32_t det_last_hash();             // determinism.cpp: the world's hash at the start of that step
uint32_t det_script_logic(const uint8_t* world, bool* readable);   // determinism.cpp: the script's code without its texts
std::string language_code();          // language.cpp: the game's language ("en")
bool det_is_ui_vid(const void* vid);  // determinism.cpp
int det_script_int(const char* name); // determinism.cpp
void controls_card_match_start();     // controls_card.cpp: the keys shown at the match's start
void det_request_dump(unsigned step); // determinism.cpp: every object and script variable of that step to the log
void det_flush();                     // determinism.cpp: its log written out
void desync_report(bool hosting, const std::string& facts, const std::wstring& ended, bool ask);   // report.cpp: the zip, the question
extern "C" IMAGE_DOS_HEADER __ImageBase;
extern "C" uintptr_t g_det_target[5];   // determinism.cpp: what its wrappers of GameWorld_Run's calls call (0: the script)
extern "C" void det_wrap_0();          // determinism.cpp: its wrapper of the script's call
bool menu_open();                       // below: this machine's Esc menu is open
int interface_scale();                  // interface_scale.cpp: the interface's size, 1-3

void repair_choice_go(void* car);   // repair_choice.cpp
bool repair_choice_hooked();        // repair_choice.cpp: the key R's hook is in (installed before install_mp)
// mp_files.cpp: the files the match compares, by name (docs/dev/lockstep-design.md "Which files differ")
uint32_t mp_group_hash(const mp_files::Group& g);
void mp_group_states(mp_files::Group& g);
mp_files::Group mp_script_group(const std::string& map);
mp_files::Group mp_map_group(const std::string& map);
mp_files::Group mp_objects_group();
mp_files::Group mp_mods_group();
mp_files::Group mp_modlist_group();
mp_files::Group mp_langscripts_group();
std::string mp_edition_code();
char mp_file_state(const std::string& rel);
void mp_record_refusal(const std::string& where, const std::string& detail, const std::string& page);
std::string mp_detail(const std::string& group, const std::vector<mp_files::Item>& items, mp_files::Whose w);
void mp_mods_scripts_add(mp_files::Group& g);
void mp_refusal_words(const std::vector<mp_files::Group>& mine, const std::vector<mp_files::Group>& theirs, size_t width, size_t lines,
                      std::string& page, std::string& detail);

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_OBJECT_MAP = 0x4a9c10, G_RAIL_MAP = 0x5ced30;
constexpr size_t WORLD_FLAGS = 0x04, WORLD_SPEED = 0x0c, WORLD_LAYERS = 0x4c, WORLD_ARMY = 0x21c, WORLD_PLAYERS = 0x220;
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28;
constexpr unsigned TURN_STEPS = 4;
// DELAY: the turns between a command given and its turn, the match's own: the host picks it from the echoes before
// the Hellos (pick_delay) and sends it in its Hello. LOCOFIX_MP_DELAY=<1..8> (tests): the host's pick, whatever the echoes.
unsigned DELAY = 2;
constexpr unsigned MAX_DELAY = 8;
bool g_delay_forced = false;
// The most commands of one machine in a turn (64 ms): a player gives a few; a packet with more is not this protocol
// (the match ends), and what the local input gave above it waits for the next turn.
constexpr unsigned MAX_TURN_COMMANDS = 64;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }

bool g_on = false;
int g_army = 0;
FILE* g_log = nullptr;

// ---- object numbers ----
std::unordered_map<const void*, uint32_t> g_id_of;
std::unordered_map<uint32_t, void*> g_obj_of;
uint32_t g_next_id = 1;

using CreateObject_t = void*(__fastcall*)(void*, void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
CreateObject_t g_create_object = nullptr;
// GameWorld_CreateObject can give back an object it has already deleted: a train that finds no rail under it
// ("rail 1" in the engine's error log; campaign maps' scripts make such when the place is taken) deletes itself in
// its construction and the pointer comes back all the same. Such an object is not read and gets no number - the
// number would name released memory (seen under the checking heap: its VID read as 0xDDDDDDDD).
// g_released: the blocks released on the game's thread while a CreateObject runs (the outermost one clears it).
std::vector<const void*> g_released;
int g_creating = 0;
void* __fastcall CreateObject_mp(void* w, void* edx, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f) {
    const size_t mark = g_released.size();
    ++g_creating;
    void* o = g_create_object(w, edx, a, b, c, d, e, f);
    --g_creating;
    const bool gone = o && std::find(g_released.begin() + mark, g_released.end(), o) != g_released.end();
    if (!g_creating) g_released.clear();
    if (gone) return o;
    if (o && !det_is_ui_vid(at<void*>(o, O_VID))) {
        auto old = g_id_of.find(o);
        if (old != g_id_of.end()) g_obj_of.erase(old->second);   // the address of a deleted object, used again
        g_id_of[o] = g_next_id;
        g_obj_of[g_next_id] = o;
        ++g_next_id;
    }
    return o;
}

// An object's number ends with the object: when its block is released (the C runtime's free -> HeapFree through the
// exe's import; objects are made and deleted on the game's thread). Without this the number kept the address, and
// alive() below said yes again as soon as ANY object lay there - also one the mode does not number (an interface
// object, made in another order and at other addresses on each machine): a command naming an object long gone
// (LOCOFIX_MP_STRESS sends such; a changed game can) then ran on one machine, on whatever lay at that address, and
// was skipped on the other - seen as X / SKIP differences and a passing DESYNC in a stressed pair.
constexpr uintptr_t IAT_HEAP_FREE = 0x4750dc;
BOOL(WINAPI* g_heap_free)(HANDLE, DWORD, LPVOID) = nullptr;
DWORD g_game_thread = 0;
BOOL WINAPI HeapFree_mp(HANDLE heap, DWORD flags, LPVOID p) {
    if (p && GetCurrentThreadId() == g_game_thread) {
        if (g_creating && g_released.size() < 4096) g_released.push_back(p);
        auto it = g_id_of.find(p);
        if (it != g_id_of.end()) { g_obj_of.erase(it->second); g_id_of.erase(it); }
    }
    return g_heap_free(heap, flags, p);
}

// Whether o is an object of this step's world: in a layer list (an object can be out of the world for a while).
bool alive(void* o) {
    uint8_t* w = world();
    if (!w || !o) return false;
    for (int l = 0; l < 16; ++l) {
        uint8_t* list = w + WORLD_LAYERS + l * 0x10;
        const int count = at<int>(list, 0x04);
        void** items = at<void**>(list, 0x0c);
        for (int i = 0; items && i < count; ++i)
            if (items[i] == o) return true;
    }
    return false;
}

// ---- arguments ----
enum Tag : uint8_t { RAW = 0, OBJ = 1, DOT = 2, PLAYER = 3 };
struct Arg {   // 8 bytes on the wire: the tag, three zero bytes, the value
    uint8_t tag = RAW;
    uint8_t pad[3] = {};
    uint32_t v = 0;
    Arg() = default;
    Arg(uint8_t t, uint32_t value) : tag(t), v(value) {}
};

int dot_index(uint32_t v) {
    uint8_t* map = reinterpret_cast<uint8_t*>(G_RAIL_MAP);
    const int count = at<int>(map, 0x10 + 0x04);
    void** items = at<void**>(map, 0x10 + 0x0c);
    for (int i = 0; items && i < count; ++i)
        if (reinterpret_cast<uint32_t>(items[i]) == v) return i;
    return -1;
}

Arg encode(uint32_t v) {
    if (!v) return {RAW, 0};
    auto it = g_id_of.find(reinterpret_cast<const void*>(v));
    if (it != g_id_of.end() && alive(reinterpret_cast<void*>(v))) return {OBJ, it->second};
    if (uint8_t* w = world())
        for (int a = 0; a < 4; ++a)
            if (at<uint32_t>(w, WORLD_PLAYERS + 4 * a) == v) return {PLAYER, static_cast<uint32_t>(a)};
    const int dot = dot_index(v);
    if (dot >= 0) return {DOT, static_cast<uint32_t>(dot)};
    return {RAW, v};
}

bool decode(const Arg& a, uint32_t& out) {
    switch (a.tag) {
    case RAW: out = a.v; return true;
    case OBJ: {
        auto it = g_obj_of.find(a.v);
        if (it == g_obj_of.end() || !alive(it->second)) return false;
        out = reinterpret_cast<uint32_t>(it->second);
        return true;
    }
    case PLAYER: out = world() ? at<uint32_t>(world(), WORLD_PLAYERS + 4 * (a.v & 3)) : 0; return out != 0;
    case DOT: {
        uint8_t* map = reinterpret_cast<uint8_t*>(G_RAIL_MAP);
        const int dots = at<int>(map, 0x10 + 0x04);
        if (dots <= 0 || a.v >= static_cast<uint32_t>(dots)) return false;   // unsigned: no negative index from a packet
        out = reinterpret_cast<uint32_t>(at<void**>(map, 0x10 + 0x0c)[a.v]);
        return true;
    }
    }
    return false;
}

// ---- commands ----
enum Type : uint8_t {
    C_ACTION = 1, C_MOVE, C_SETCMD, C_DETACH, C_CLEAR, C_FLAGMAN, C_DEPO_REPLACE, C_DEPO_REMOVE, C_DEPO_PAUSE,
    C_DEPO_UP, C_DEPO_DOWN, C_FIRE, C_BEHAVE, C_REPAIR, C_BARSLOT, C_SPEED, C_TRAIN_DEATH, C_KILL,
    C_PAUSE   // protocol 11: the pause's rules (mp_pause.h), no function of the engine
};
const char* const TYPE_NAMES[] = {"?", "action", "move", "setcmd", "detach", "clear", "flagman", "depo-replace",
                                  "depo-remove", "depo-pause", "depo-up", "depo-down", "fire", "behave", "repair",
                                  "barslot", "speed", "train-death", "kill", "pause"};
// The messages of the match (Command, PacketHead, Hello) go as they lie in memory: every field at its natural
// alignment, the gaps as fields of their own, the sizes pinned below - the same bytes from any compiler.
// Their numbers are little-endian and their floats IEEE 754, as on the x86 this DLL is made for.
#if !defined(_M_IX86)
#error "the match's messages are laid out for 32-bit x86 (little-endian)"
#endif
static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float) == 4, "a float as IEEE 754 single");
struct Command {
    uint8_t type, army, nargs, pad;
    Arg self;
    Arg args[6];
};
static_assert(sizeof(Arg) == 8 && offsetof(Arg, v) == 4 && std::has_unique_object_representations_v<Arg>, "an Arg's bytes");
static_assert(sizeof(Command) == 60 && offsetof(Command, self) == 4 && std::has_unique_object_representations_v<Command>,
              "a Command's bytes");

std::vector<Command> g_pending;                    // the local army's commands since the last packet
std::map<unsigned, std::vector<Command>> g_turns;   // turn -> the commands to run at its start (both armies)
std::map<unsigned, std::vector<Command>> g_mine_for;   // a network match: turn -> this machine's commands for it, sent
std::map<unsigned, uint32_t> g_hash_of;               // a network match: turn -> this machine's hash of its first step
bool g_executing = false;

bool intercepting() { return g_on && !g_executing && g_det_phase == 'i'; }

void pause_note(int which);   // the pause's line of a moment on the screen (below)
constexpr int NOTE_NO_ORDERS = 1, NOTE_TOO_SOON = 2, NOTE_LAPSED = 3;

void enqueue(Type type, const void* self, std::initializer_list<uint32_t> args) {
    // the match held (section 14): a selection and a bar slot still go; any other order becomes none - a click that
    // only selects (the clicked unit's salute, ACT 9) says nothing, anything else says why
    if (g_mp_held && type != C_FLAGMAN && type != C_BARSLOT) {
        const bool salute = type == C_ACTION && args.size() && *args.begin() == 9;
        if (!salute) pause_note(NOTE_NO_ORDERS);
        if (g_log) std::fprintf(g_log, "I %u a%d %s - none: the match is paused\n", det_step(), g_army, TYPE_NAMES[type]);
        return;
    }
    Command c = {};
    c.type = type;
    c.army = static_cast<uint8_t>(g_army);
    c.self = encode(reinterpret_cast<uint32_t>(self));
    for (uint32_t a : args) c.args[c.nargs++] = encode(a);
    g_pending.push_back(c);
    // the step it was given in: with the Q line (sent) and the X line (run) the order's way through the turns
    if (g_log) std::fprintf(g_log, "I %u a%d %s\n", det_step(), c.army, TYPE_NAMES[c.type]);
}

// The originals (trampolines) and the stubs that take their place while the input phase runs.
using F0 = int(__fastcall*)(void*, void*);
using F1 = int(__fastcall*)(void*, void*, uint32_t);
using F2 = int(__fastcall*)(void*, void*, uint32_t, uint32_t);
using F4 = int(__fastcall*)(void*, void*, uint32_t, uint32_t, uint32_t, uint32_t);
using F5 = int(__fastcall*)(void*, void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
F5 o_move = nullptr;
F4 o_setcmd = nullptr;
F1 o_detach = nullptr, o_flagman = nullptr, o_depo_remove = nullptr, o_depo_pause = nullptr, o_depo_up = nullptr,
   o_depo_down = nullptr;
F0 o_clear = nullptr, o_fire = nullptr, o_behave = nullptr;
F2 o_depo_replace = nullptr, o_barslot = nullptr;
constexpr uintptr_t PLAYERBASE_SET_FLAGMAN = 0x42e060;

int __fastcall s_move(void* t, void* e, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t f) {
    if (!intercepting()) return o_move(t, e, a, b, c, d, f);
    enqueue(C_MOVE, t, {a, b, c, d, f});
    return 0;
}
int __fastcall s_setcmd(void* t, void* e, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    if (!intercepting()) return o_setcmd(t, e, a, b, c, d);
    enqueue(C_SETCMD, t, {a, b, c, d});
    return 0;
}
#define STUB1(name, type)                                              \
    int __fastcall s_##name(void* t, void* e, uint32_t a) {           \
        if (!intercepting()) return o_##name(t, e, a);                 \
        enqueue(type, t, {a});                                         \
        return 0;                                                      \
    }
#define STUB0(name, type)                                              \
    int __fastcall s_##name(void* t, void* e) {                        \
        if (!intercepting()) return o_##name(t, e);                    \
        enqueue(type, t, {});                                          \
        return 0;                                                      \
    }
#define STUB2(name, type)                                              \
    int __fastcall s_##name(void* t, void* e, uint32_t a, uint32_t b) { \
        if (!intercepting()) return o_##name(t, e, a, b);              \
        enqueue(type, t, {a, b});                                      \
        return 0;                                                      \
    }
STUB1(detach, C_DETACH)
STUB1(flagman, C_FLAGMAN)
STUB1(depo_remove, C_DEPO_REMOVE)
STUB1(depo_pause, C_DEPO_PAUSE)
STUB1(depo_up, C_DEPO_UP)
STUB1(depo_down, C_DEPO_DOWN)
STUB0(clear, C_CLEAR)
STUB0(fire, C_FIRE)
STUB0(behave, C_BEHAVE)
// Train_GoToNearestRepair (the key R) is LocoFix's own always (repair_choice.cpp: the train's own army's repair points
// first, the nearest by the route); in a match its key is a command of the train's army, queued here in the input
// phase and run by execute's C_REPAIR at the turn's step, from the simulation's state alone.
bool repair_command(void* train) {
    if (!intercepting()) return false;
    enqueue(C_REPAIR, train, {});
    return true;
}
STUB2(depo_replace, C_DEPO_REPLACE)
STUB2(barslot, C_BARSLOT)

// Action (vtable slot 1 of the world's classes): the acts that change the world are commands, the rest (the many
// queries) run at once.
std::map<uintptr_t, F4> g_action_orig;   // vtable -> the class's original Action
bool world_act(uint32_t act) { return act == 9 || act == 32 || act == 35 || act == 37 || act == 150 || act == 151; }
F4 action_of(void* self) {
    auto it = g_action_orig.find(at<uintptr_t>(self, 0));
    return it == g_action_orig.end() ? nullptr : it->second;
}
int __fastcall s_action(void* t, void* e, uint32_t act, uint32_t a, uint32_t b, uint32_t c) {
    F4 orig = action_of(t);
    if (intercepting() && world_act(act)) {
        enqueue(C_ACTION, t, {act, a, b, c});
        return 0;
    }
    return orig ? orig(t, e, act, a, b, c) : 0;
}

// `why` on a line of its own after it (mp-test's summarize.py compares the whole of "<what> <step> a<army> <type> ..."
// of Q, X, REJECT and SKIP lines)
void log_command(const char* what, unsigned step, const Command& c, const char* why = nullptr) {
    if (!g_log) return;
    std::fprintf(g_log, "%s %u a%d %s self %d:%u", what, step, c.army, c.type <= C_PAUSE ? TYPE_NAMES[c.type] : "?", c.self.tag,
                 c.self.v);
    // nargs as the packet says, up to 255: only the six there are (the left-out ones are logged before this check too)
    const int n = c.nargs < 6 ? c.nargs : 6;
    for (int i = 0; i < n; ++i) std::fprintf(g_log, " %d:%u", c.args[i].tag, c.args[i].v);
    std::fputc('\n', g_log);
    if (why) std::fprintf(g_log, "  - %s\n", why);
}

float g_speed = 1.0f;   // the game speed both machines agree on
float g_match_speed = 1.0f;   // --mp-speed: the host's choice for the whole match (0.5-2.0), the joiner takes it
int g_match_money = -1;       // --mp-money: each army's money at the start (HOST GAME's, 0-20000); -1 not given:
                              // the map's PVP_MONEY (pvp_tact.lgc, MatchMoney - extern 198, restart.cpp)

// The D key's end of a vehicle (C_KILL): what dokeys.lgc's Action(Flagman(0), act_death) does in a single game. The
// script's Action (extern 79, 0x43eb1a) sends an act below 17 not to the object's Action (vtable slot 1) but to
// Object_OldAction (0x4488c0, thiscall, the act alone), where act_death (15) puts the object into its death for good
// - the vtable's Action only takes the hit points to 0 there, and damage (ACT_DAMAGE) first brings a heavily damaged
// car down to its platform with full hit points.
constexpr uintptr_t OBJECT_OLD_ACTION = 0x4488c0;
void kill_unit(void* t) {
    if (alive(t)) reinterpret_cast<F1>(OBJECT_OLD_ACTION)(t, nullptr, 15);
}

// Every command is checked before it runs, alike on both machines (a command left out is left out on both: REJECT in
// the log), against what the local input can give (docs/dev/lockstep-design.md, section 6):
// - its army is the machine it came from (stamped in mp_step, not taken from the packet); its own object - the train,
//   the car, the factory - takes that army's orders (mp_commander: a train its locomotive's army's), its player is that army's, a selected unit is that army's or none: a
//   changed game cannot give orders to the other side's units;
// - its own object is a numbered object or a player, never a raw address, and of the class its function is written
//   for (an engine's method on a factory would read the factory as an engine);
// - each argument is of the kind and in the range the command takes: an object as a numbered object, a rail point as
//   a rail point, a number in the range the input gives (a queue index in the queue, a vehicle from the factory's
//   list, a coordinate on the map, a bar slot 0-9), the number of arguments exact; Action only with the acts the
//   input gives (9, 32, 35, 37, 150, 151), an attack's target and a salute's unit a Unit (is_unit: never a shell, an
//   effect or a rail, whose smaller block the act would read as a Unit's), the target the other army's or a neutral train;
// - an order the engine would take but the input never gives is left out too (the rules before owned()): coupling
//   to a train that has its locomotive and no car of one's own, ramming one's own train, an attack or an attack of a
//   point by anything but a train, an attack on a hidden mine or on what is only captured, a salute of the other
//   player's units (but the golem) or of a dying unit, a unit over its limit, a queue entry replaced on credit;
// - C_SPEED is no longer given (the match's speed is the host's): left out, before anything of it is read.
// A packet from the other machine is data: nothing in it may become an address, an index outside its array or a
// call of a function on an object of another class.
constexpr int CLASS_TRAIN = 0x15, VID_FACTORY = 102;
int class_of(void* o) { void* v = at<void*>(o, O_VID); return v ? at<int>(v, 0x10) : -1; }
int nvid_of(void* o) { void* v = at<void*>(o, O_VID); return v ? at<int>(v, 0x04) : -1; }
// The class a method is written for is the object's C++ class, not what its VID says: World_CreateObject (0x423ee0)
// makes an Engine (0xad0 bytes, vtable 0x47536c) for spriteClass 0x15 and a Depo (0x498 bytes, vtable 0x47533c) for
// spriteClass 0x18, so the vtable is the proof (a mod's objects.res may give VID 102 another class).
constexpr uintptr_t VT_ENGINE = 0x47536c, VT_DEPO = 0x47533c;
bool is_train(void* o) { return at<uintptr_t>(o, 0) == VT_ENGINE && class_of(o) == CLASS_TRAIN; }
bool is_factory(void* o) { return at<uintptr_t>(o, 0) == VT_DEPO && nvid_of(o) == VID_FACTORY; }
// A Unit: the C++ classes built on Unit (ctor 0x44c0a0, vtable 0x475a94) - Engine, Depo, Building (0x475274),
// Creature (0x475318) and CivRobot (0x4759b0) on it, Avia (0x475220) on its base 0x475854, and class 7 (0x4754c0).
// The rest of the world's classes - the shells (Cannon 0x4752bc), the effects (0x475538, 0x475558, 0x4755a0), Rail,
// Region, Terrain and GameObject itself - are smaller and have no Unit fields. An act's target and the salute's
// unit are Units: the input gives them as the unit under the cursor; a shell or an effect given instead would be read
// by the act's code at a Unit's offsets past its own heap block.
bool is_unit(void* o) {
    switch (at<uintptr_t>(o, 0)) {
    case 0x475a94: case VT_ENGINE: case VT_DEPO: case 0x475274: case 0x475318: case 0x4759b0: case 0x475220:
    case 0x475854: case 0x4754c0: return true;
    }
    return false;
}
uint32_t army_of(void* o) { return (at<uint32_t>(o, O_FLAGS) >> 10) & 3; }
bool zero(const Command& c, int i) { return c.args[i].tag == RAW && c.args[i].v == 0; }
bool obj_arg(const Command& c, int i) { return c.args[i].tag == OBJ; }
bool dot_or_zero(const Command& c, int i) { return c.args[i].tag == DOT || zero(c, i); }
bool obj_or_zero(const Command& c, int i) { return c.args[i].tag == OBJ || zero(c, i); }
bool num_below(const Command& c, int i, uint32_t below) { return c.args[i].tag == RAW && c.args[i].v < below; }
bool coord(const Command& c, int i, float lo, float hi) {
    if (c.args[i].tag != RAW) return false;
    float f;
    std::memcpy(&f, &c.args[i].v, 4);
    return f == f && f >= lo && f <= hi;   // not NaN, in the range
}
bool in_build_list(void* factory, uint32_t nvid) {
    const int n = at<int>(factory, 0x94);
    const short* items = at<short*>(factory, 0x9c);
    for (int k = 0; items && k < n && k < 256; ++k)
        if (static_cast<uint32_t>(static_cast<uint16_t>(items[k])) == nvid) return true;
    return false;
}
bool same_train(void* engine, void* car) {
    for (size_t link : {size_t(0xa4), size_t(0xa8)}) {
        void* p = engine;
        for (int k = 0; p && k < 256; ++k, p = at<void*>(p, link))
            if (p == car) return true;
    }
    return false;
}

// What the input never gives although the engine would take it (docs/dev/lockstep-design.md, section 6): the rules
// below are Player_HandleMouse's, HandleInput's and the factory panel's own, read from the world alone - never from a
// player's panel or cursor, which only that player's machine has.
constexpr uintptr_t ENGINE_FIND_LOCOMOTIVE = 0x407fa0;   // Engine method -> the train's first car that pulls, or 0
constexpr uintptr_t TRAIN_HAS_ARMY = 0x407fe0, TRAIN_IS_UNPOWERED = 0x408970, TRAINSTATS_COMPUTE = 0x40bee0,
                    OBJECT_HAS_TOWER_NEARBY = 0x432240, VID_BUILD_TIME_SEC = 0x44e440, G_DEFAULT_VID = 0x5d3a60;
constexpr size_t O_ANIMATION = 0x48, VID_SPRITE_TYPE = 0x0c, VID_FLAGS = 0x14;
constexpr uint32_t VID_INVISIBLE_FOR_ENEMY = 0x20000;   // Object_Construct hides such an object from the other armies
constexpr int ANI_DEATH = 15, VID_GOLEM = 409, VID_AIRSHIP_CART = 35, CLASS_DEPO = 0x18, QUEUE_ENTRIES = 100;
// Coupling (Player_HandleMouse 0x431804): to a train with a car of one's own army in it (Train_HasArmy), or to one
// without a working locomotive (Train_IsUnpowered, called by the input alone: Engine_CanCoupleWith 0x40ab30 couples
// whatever has the link command, so a train of the other player with its locomotive could be coupled and towed off).
// In a match a car of one's own is not enough when another army's car with power is in the train (the original let
// the player couple to the enemy's train that had taken a car of his): the other player coupled the car, and one's
// own locomotive coupled to it would make one train of both players' locomotives, driven by both (changes.md 329).
// couple_own stands in for Train_HasArmy in the input (0x431839), so the cursor offers what the rule lets through.
int __fastcall couple_own(void* other, void*, uint32_t army) {
    if (!reinterpret_cast<F1>(TRAIN_HAS_ARMY)(other, nullptr, army)) return 0;
    void* p = other;
    for (int k = 0; k < 256 && at<void*>(p, 0xa4); ++k) p = at<void*>(p, 0xa4);
    for (int k = 0; p && k < 256; ++k, p = at<void*>(p, 0xa8)) {
        void* vid = at<void*>(p, O_VID);
        void* weapon = vid ? at<void*>(vid, 0x404) : nullptr;
        if (weapon && at<float>(weapon, 0x10) != 0.0f && army_of(p) != army) return 0;   // power, as Train_IsUnpowered reads it
    }
    return 1;
}
bool may_couple(void* other, uint32_t army) {
    return couple_own(other, nullptr, army) || reinterpret_cast<F0>(TRAIN_IS_UNPOWERED)(other, nullptr);
}
// Whose orders a unit takes. A train is its locomotive's army's (Engine_FindLocomotive 0x407fa0: the first car
// that pulls), whatever army its other cars have: the cars a player's locomotive tows are that player's to select,
// to order and to destroy, and the player they came from has no say in the train while the locomotive is coupled
// (the car's own army gave both players the train: the one whose car was towed could drive it off or end all of it
// with Ctrl+D, changes.md 332). A train without a locomotive, and anything that is no train, is its own army's.
uint32_t mp_commander(void* unit) {
    if (!is_train(unit)) return army_of(unit);
    void* locomotive = reinterpret_cast<void*>(reinterpret_cast<F0>(ENGINE_FIND_LOCOMOTIVE)(unit, nullptr));
    return army_of(locomotive ? locomotive : unit);
}
}   // namespace
extern "C" int __cdecl mp_can_command(void* unit, uint32_t army) { return unit && mp_commander(unit) == army; }
// Object_FindTarget's candidate a shooter leaves alone (mp_own_cars, above): a car of a train that takes the
// shooter's army's orders, or of the train the shooter is on (a gun is linked to its car: the top of its links).
extern "C" int __cdecl mp_spare(void* shooter, void* candidate) {
    if (!shooter || !candidate || army_of(shooter) > 1 || !is_train(candidate)) return 0;
    if (mp_commander(candidate) == army_of(shooter)) return 1;
    void* top = shooter;
    for (int k = 0; k < 8 && at<void*>(top, 0x44); ++k) top = at<void*>(top, 0x44);
    return is_train(top) && same_train(top, candidate);
}
namespace {
// A player whose selected unit no longer takes their orders (the other player's locomotive coupled the train) has
// nothing selected: at the step it happens, on both machines (the flagman is the world's).
void drop_lost_flagmen(uint8_t* w, unsigned step) {
    for (uint32_t army = 0; army < 2; ++army) {
        void* player = at<void*>(w, WORLD_PLAYERS + 4 * army);
        void* flagman = player ? at<void*>(player, 0x10) : nullptr;
        if (!flagman || !is_train(flagman) || mp_commander(flagman) == army) continue;
        if (g_log) std::fprintf(g_log, "U %u a%u: the selected train is army %u's now, no longer selected\n", step, army, mp_commander(flagman));
        const bool before = g_executing;
        g_executing = true;
        if (static_cast<int>(army) == g_army) o_flagman(player, nullptr, 0);
        else reinterpret_cast<F1>(PLAYERBASE_SET_FLAGMAN)(player, nullptr, 0);
        g_executing = before;
    }
}
}   // namespace
// A coupling made a train with `coupler` (a car of the train that drove in) in it, and the train has a locomotive. A
// train of another army than the coupler's that is on its way to couple to a car of that train (COM_ENGINE_LINK, its
// goal in the train) stops: the order was given to cars that stood alone (may_couple), and Engine_CanCoupleWith asks
// at the contact only for the link command and its goal; Object_CancelAttacksOn (0x40b050) calls off only the
// attacks. So while green's locomotive was coupling a red car, red's locomotive ordered to the same car a moment
// later still drove up and coupled, and the train had both players' locomotives and took both players' orders; and
// had red's come first, green's would have coupled red's whole train. The single player's enemy gives no such
// orders. The command is the same on every car of a train: asked of the first one, given once
// (Engine_SetTrainCommand stops the whole train). A train's army here is the one whose orders it takes
// (mp_commander). And a train of the coupler's own army that is on its way to ram a car of that train
// (COM_ENGINE_CLASH) stops as well: the cars were another army's when the order was given, and are part of one's own
// train now.
extern "C" void __cdecl mp_cancel_links(void* coupler) {
    constexpr size_t O_GOAL = 0x3c, E_PREV = 0xa4;
    constexpr uint32_t COMMAND_BITS = 0x7c, COM_ENGINE_LINK = 26, COM_ENGINE_CLASH = 27;
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map || !coupler || !o_setcmd || reinterpret_cast<F0>(TRAIN_IS_UNPOWERED)(coupler, nullptr)) return;
    const uint32_t army = mp_commander(coupler);
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
        void* u = units[i];
        if (!u || !is_train(u) || at<void*>(u, E_PREV)) continue;
        const uint32_t command = (at<uint32_t>(u, O_FLAGS) & COMMAND_BITS) >> 2;
        const bool own = mp_commander(u) == army;
        if (!(command == COM_ENGINE_LINK && !own) && !(command == COM_ENGINE_CLASH && own)) continue;
        void* goal = at<void*>(u, O_GOAL);
        if (!goal || same_train(u, goal) || !same_train(coupler, goal)) continue;
        if (g_log)
            std::fprintf(g_log, own ? "L %u a%u: the order to ram is called off (army %u coupled the train)\n"
                                    : "L %u a%u: the order to couple is called off (army %u coupled the train)\n",
                         det_step(), mp_commander(u), army);
        o_setcmd(u, nullptr, 0, 0, 0, 0);
    }
}
namespace {
// Ramming (0x4314a0 - 0x43153f, 0x431b91): the train can drive - TrainStats' power / mass * 8 over 7, which is power
// not below mass (compared, not divided: the same whatever the compiler) - or the car is the airship's cart.
bool can_ram(void* car) {
    if (nvid_of(car) == VID_AIRSHIP_CART) return true;
    uint8_t stats[0x80] = {};   // TrainStats (fields up to +0x3c)
    reinterpret_cast<F1>(TRAINSTATS_COMPUTE)(stats, nullptr, reinterpret_cast<uint32_t>(car));
    const float power = at<float>(stats, 0x0c), mass = at<float>(stats, 0x10);
    return mass > 0.0f && power >= mass;
}
// An attack's target as the cursor gives it (0x4318c9, 0x431a3f): a sprite type over 2, not an object its type hides
// from the other armies (a mine: never under the other player's cursor), and not what the cursor captures instead -
// Object_HasTowerNearby (0x432240, the object alone, its `this` unused): a fort or a mining plant no tower guards.
bool attackable(void* target) {
    void* vid = at<void*>(target, O_VID);
    if (!vid || at<uint32_t>(vid, VID_SPRITE_TYPE) <= 2 || (at<uint32_t>(vid, VID_FLAGS) & VID_INVISIBLE_FOR_ENEMY)) return false;
    return !reinterpret_cast<F1>(OBJECT_HAS_TOWER_NEARBY)(nullptr, nullptr, reinterpret_cast<uint32_t>(target));
}
// The type of a number as the factory's functions take it (Depo_AddToQueue 0x404df1): the world's, else the default one.
void* vid_by_number(uint8_t* w, uint32_t nvid) {
    void* v = static_cast<int>(nvid) < at<int>(w, 0x290) ? at<void*>(w, 0x294 + 4 * nvid) : nullptr;
    return v ? v : *reinterpret_cast<void**>(G_DEFAULT_VID);
}
int price_of(void* vid) { return vid ? reinterpret_cast<F0>(VID_BUILD_TIME_SEC)(vid, nullptr) : 0; }
// The unit limits (Player_CanBuild 0x432390, which only greys the panel's entry - Depo_AddToQueue and
// Depo_ReplaceInQueue know none): the army's units of the type and those in its factories' queues against the type's
// limit for the army (+0x348), all four armies' and the queued against the total one (+0x344); below 0 is no limit.
// Not Player_CanBuild itself: it reads the player's panel (Player_CanAfford: the entry picked there), which the
// other machine does not have, and counts army 0's queues for every army. `but` / `index`: the entry being replaced.
bool within_limits(uint8_t* w, uint32_t army, uint32_t nvid, void* but = nullptr, uint32_t index = 0) {
    void* vid = vid_by_number(w, nvid);
    if (!vid) return false;
    const int max_army = at<int>(vid, 0x348 + 4 * army), max_all = at<int>(vid, 0x344);
    if (max_army < 0 && max_all < 0) return true;
    int queued = 0;
    if (const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP)) {
        void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
        for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
            void* u = units[i];
            if (!u || at<uintptr_t>(u, 0) != VT_DEPO || class_of(u) != CLASS_DEPO || army_of(u) != army) continue;
            const int n = (std::min)(at<int>(u, 0x494), QUEUE_ENTRIES);
            for (int k = 0; k < n; ++k)
                if (at<uint16_t>(u, 0xa4 + 2 * k) == nvid && !(u == but && static_cast<uint32_t>(k) == index)) ++queued;
        }
    }
    int all = queued;
    for (int k = 0; k < 4; ++k) all += at<int>(vid, 0x358 + 4 * k);
    if (max_army >= 0 && at<int>(vid, 0x358 + 4 * army) + queued >= max_army) return false;
    return max_all < 0 || all < max_all;
}

bool owned(const Command& c, uint32_t self, const uint32_t* a) {
    if (c.army > 1) return false;
    uint8_t* w = world();
    if (!w) return false;
    const float map_w = at<float>(w, 0x28), map_h = at<float>(w, 0x2c), margin = 2000.0f;
    const auto n = [&](int want) { return c.nargs == want; };
    if (c.type == C_FLAGMAN || c.type == C_BARSLOT) {
        if (c.self.tag != PLAYER || (c.self.v & 3) != c.army) return false;
        if (c.type == C_FLAGMAN) {   // the unit selected: this army's train or factory, or none
            if (!n(1)) return false;
            if (zero(c, 0)) return true;
            if (!obj_arg(c, 0)) return false;
            void* u = reinterpret_cast<void*>(a[0]);
            return mp_commander(u) == c.army && (is_train(u) || is_factory(u));
        }
        if (!n(2) || !obj_arg(c, 0) || !num_below(c, 1, 10)) return false;   // (unit, slot 0-9)
        void* u = reinterpret_cast<void*>(a[0]);
        return mp_commander(u) == c.army && is_train(u);
    }
    if (c.self.tag != OBJ) return false;
    void* t = reinterpret_cast<void*>(self);
    // the salute (ACT 9, no arguments) goes to the unit clicked, of any side (HandleInput 0x43211d): only it may be another's
    const bool salute = c.type == C_ACTION && c.nargs == 4 && c.args[0].tag == RAW && c.args[0].v == 9;
    if (mp_commander(t) != c.army && !salute) return false;   // a train: its locomotive's army
    const bool train = is_train(t), factory = is_factory(t);
    const int queue = factory ? at<int>(t, 0x494) : 0;
    switch (c.type) {
    case C_ACTION: {
        if (!n(4) || c.args[0].tag != RAW || !zero(c, 3)) return false;
        switch (a[0]) {
        case 9: {   // the salute of the unit clicked (HandleInput 0x43211d): one's own or a pirate's (army 3) unit, a
                    // neutral that is no train, of the other player only the golem - and never a unit in its death
                    // (Object_Action sets the animation at once, which would take the unit out of its dying)
            if (!is_unit(t) || !zero(c, 1) || !zero(c, 2) || at<int>(t, O_ANIMATION) == ANI_DEATH) return false;
            const uint32_t side = army_of(t);
            if (side == (c.army ^ 1u)) return nvid_of(t) == VID_GOLEM;
            return side != 2 || class_of(t) != CLASS_TRAIN;
        }
        case 32: {   // ACT_ATTACK (unit): as the input gives it (Player_HandleMouse 0x431a1c): a Unit of the other army, or a
                     // neutral train (army 2) that the cursor can give (attackable), and only to the selected train
                     // (never to a fort's gun or a mine, which no one selects)
            if (!train || !obj_arg(c, 1) || a[1] == self || !zero(c, 2)) return false;
            void* target = reinterpret_cast<void*>(a[1]);
            const uint32_t side = army_of(target);
            return is_unit(target) && (side == (c.army ^ 1u) || (side == 2 && is_train(target))) && attackable(target);
        }
        case 35:   // ACT_BUILD_UNIT (nvid): from the factory's list, within the unit limits
            return factory && num_below(c, 1, 0x10000) && in_build_list(t, a[1]) && zero(c, 2) && within_limits(w, c.army, a[1]);
        case 37: return train && num_below(c, 1, static_cast<uint32_t>(map_w + margin)) && num_below(c, 2, static_cast<uint32_t>(map_h + margin));   // ACT_COOR_ATTACK (x, y)
        case 150: case 151: {   // ACT_LINK_ENGINE / ACT_CLASH_ENGINE (engine): a car of another train
            if (!train || !obj_arg(c, 1) || a[1] == self || !zero(c, 2)) return false;
            void* other = reinterpret_cast<void*>(a[1]);
            if (!is_train(other) || same_train(t, other)) return false;
            if (a[0] == 150) return may_couple(other, c.army);
            return mp_commander(other) != c.army && can_ram(t);   // never one's own train (0x431503)
        }
        }
        return false;
    }
    case C_MOVE:   // Engine_MoveToPoint (x, y, z, unused, screen)
        return train && n(5) && coord(c, 0, -margin, map_w + margin) && coord(c, 1, -margin, map_h + margin) &&
               coord(c, 2, -10000.0f, 10000.0f) && zero(c, 3) && num_below(c, 4, 2);
    case C_SETCMD:   // Engine_SetTrainCommand (command, goal, goal's rail point, patrol's rail point)
        // only what the input gives (HandleInput 0x430dec, 0x430e86, 0x4315a8, 0x4319f5): stop (0, 0, 0, 0), mine
        // (0x18, 0, rail point) and patrol (0x19, 0, rail point) - never a goal object. The engine keeps 5 bits of
        // the command, so any other number is one of its 32 commands (link 0x1a, attack 0x1c ...) with a goal whose
        // class nothing has checked: those come only through Action, which checks it.
        if (!train || !n(4) || c.args[0].tag != RAW || !zero(c, 1)) return false;
        if (a[0] == 0) return zero(c, 2) && zero(c, 3);
        return (a[0] == 0x18 || a[0] == 0x19) && dot_or_zero(c, 2) && dot_or_zero(c, 3);
    case C_DETACH: {   // Train_Detach (a car of this train)
        if (!(train && n(1) && obj_arg(c, 0))) return false;
        void* car = reinterpret_cast<void*>(a[0]);
        if (!is_train(car) || !same_train(t, car)) return false;
        // a train without a locomotive is nobody's as a whole (mp_commander: each car its own army's): a player
        // uncouples only a car of their own there, not the other player's cars standing in the same train
        return reinterpret_cast<F0>(ENGINE_FIND_LOCOMOTIVE)(t, nullptr) || army_of(car) == c.army;
    }
    case C_DEPO_REMOVE: case C_DEPO_PAUSE:   // (index in the queue)
        return factory && n(1) && num_below(c, 0, static_cast<uint32_t>(queue > 0 ? queue : 0));
    case C_DEPO_UP:      return factory && n(1) && num_below(c, 0, static_cast<uint32_t>(queue > 0 ? queue : 0)) && a[0] >= 1;
    case C_DEPO_DOWN:    return factory && n(1) && num_below(c, 0, static_cast<uint32_t>(queue > 1 ? queue - 1 : 0));
    case C_DEPO_REPLACE: {   // (index, nvid from the factory's list)
        if (!(factory && n(2) && num_below(c, 0, static_cast<uint32_t>(queue > 0 ? queue : 0)) && num_below(c, 1, 0x10000) &&
              in_build_list(t, a[1])) || a[0] >= static_cast<uint32_t>(QUEUE_ENTRIES))
            return false;
        // Depo_ReplaceInQueue (0x404fd0) gives the old price back and takes the new one without a look at the money
        // (the panel's Player_CanAfford does it): the difference must be there, and the new unit within its limits
        const uint32_t old = at<uint16_t>(t, 0xa4 + 2 * a[0]);
        if (old == a[1]) return true;
        void* player = at<void*>(w, WORLD_PLAYERS + 4 * c.army);
        if (!player || at<int>(player, 0x04) + price_of(vid_by_number(w, old)) < price_of(vid_by_number(w, a[1]))) return false;
        return within_limits(w, c.army, a[1], t, a[0]);
    }
    case C_FIRE: case C_REPAIR: case C_TRAIN_DEATH: return train && n(0);
    case C_CLEAR: case C_BEHAVE: case C_KILL: return (train || factory) && n(0);   // the selected unit, as the input
    default: return false;   // anything else
    }
}

// The commands left out are written to the log, but not without end: a machine that sends nothing else would fill
// the other one's disk (MAX_TURN_COMMANDS a turn, some 15 turns a second).
unsigned g_left_out = 0;
constexpr unsigned LEFT_OUT_LOGGED = 5000;
bool log_left_out() {
    if (++g_left_out == LEFT_OUT_LOGGED + 1 && g_log) std::fprintf(g_log, "REJECT / SKIP: more than %u, no longer written\n", LEFT_OUT_LOGGED);
    return g_left_out <= LEFT_OUT_LOGGED;
}

// The salutes the players' commands gave (ACT 9: a click on a unit - a creature's coin, ai_default_event.lgc's
// AddDenguOf asks SaluteArmy, army_roles.cpp): the unit, its creation time (an address used again is another object)
// and the army whose command it was. Written as the command runs, at the same step on both machines; the script's
// handler runs later, in the unit's update. The newest SALUTES_KEPT are kept.
struct Salute {
    void* unit;
    uint32_t created;
    uint32_t army;
};
std::vector<Salute> g_salutes;
constexpr size_t SALUTES_KEPT = 256, O_CREATE_TIME = 0x18;
void note_salute(void* unit, uint32_t army) {
    const uint32_t created = at<uint32_t>(unit, O_CREATE_TIME);
    for (size_t i = 0; i < g_salutes.size(); ++i)
        if (g_salutes[i].unit == unit) {
            g_salutes.erase(g_salutes.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    if (g_salutes.size() >= SALUTES_KEPT) g_salutes.erase(g_salutes.begin());
    g_salutes.push_back({unit, created, army});
}

void execute(const Command& c, unsigned step) {
    // not a command of this protocol (a broken or changed packet); C_SPEED is no longer one (the match's speed is the
    // host's, from the handshake) - it used to skip the decoding of its object, and owned() then read through 0
    if (c.type < C_ACTION || c.type > C_KILL || c.type == C_SPEED || c.nargs > 6) {
        if (g_log && log_left_out()) std::fprintf(g_log, "REJECT %u a%u type %u nargs %u\n", step, c.army, c.type, c.nargs);
        return;
    }
    uint32_t self = 0, a[6] = {};
    bool ok = decode(c.self, self);
    for (int i = 0; ok && i < c.nargs; ++i) ok = decode(c.args[i], a[i]);
    if (ok && !owned(c, self, a)) {
        if (log_left_out()) log_command("REJECT", step, c);
        return;
    }
    if (ok || log_left_out()) log_command(ok ? "X" : "SKIP", step, c);
    if (!ok) return;
    void* t = reinterpret_cast<void*>(self);
    g_executing = true;
    switch (c.type) {
    case C_ACTION:
        if (a[0] == 9) note_salute(t, c.army);   // whose click it was (owned(): a unit, alive)
        if (F4 f = action_of(t)) f(t, nullptr, a[0], a[1], a[2], a[3]);
        break;
    case C_MOVE: o_move(t, nullptr, a[0], a[1], a[2], a[3], a[4]); break;
    case C_SETCMD: o_setcmd(t, nullptr, a[0], a[1], a[2], a[3]); break;
    case C_DETACH: o_detach(t, nullptr, a[0]); break;
    case C_CLEAR: o_clear(t, nullptr); break;
    case C_FLAGMAN:   // the other army's player: only the world's part (Player_SetFlagman also switches the local panel)
        if (c.army == g_army) o_flagman(t, nullptr, a[0]);
        else reinterpret_cast<F1>(PLAYERBASE_SET_FLAGMAN)(t, nullptr, a[0]);
        break;
    case C_DEPO_REPLACE: o_depo_replace(t, nullptr, a[0], a[1]); break;
    case C_DEPO_REMOVE: o_depo_remove(t, nullptr, a[0]); break;
    case C_DEPO_PAUSE: o_depo_pause(t, nullptr, a[0]); break;
    case C_DEPO_UP: o_depo_up(t, nullptr, a[0]); break;
    case C_DEPO_DOWN: o_depo_down(t, nullptr, a[0]); break;
    case C_FIRE: o_fire(t, nullptr); break;
    case C_BEHAVE: o_behave(t, nullptr); break;
    case C_REPAIR: repair_choice_go(t); break;
    case C_BARSLOT: o_barslot(t, nullptr, a[0], a[1]); break;
    case C_TRAIN_DEATH:   // dokeys.lgc's Ctrl+D: every engine of the flagman's train, ACT_FIRST_ENGINE / ACT_NEXT_ENGINE
        if (F4 f = action_of(t)) {
            std::vector<void*> engines;
            for (void* e = reinterpret_cast<void*>(f(t, nullptr, 154, 0, 0, 0)); e && engines.size() < 256;) {
                engines.push_back(e);
                F4 fe = action_of(e);
                e = fe ? reinterpret_cast<void*>(fe(e, nullptr, 156, 0, 0, 0)) : nullptr;
            }
            // a train without a locomotive is nobody's as a whole (mp_commander): only the cars of the army that
            // gave the order end, the other player's cars standing in the same train stay
            const bool whole = reinterpret_cast<F0>(ENGINE_FIND_LOCOMOTIVE)(t, nullptr) != 0;
            for (void* e : engines)
                if (whole || army_of(e) == c.army) kill_unit(e);
        }
        break;
    case C_KILL: kill_unit(t); break;
    }
    g_executing = false;
}

// ---- the network ----
SOCKET g_sock = INVALID_SOCKET;
bool g_net = false;
std::string g_host;   // --mp-join host
std::string g_relay;   // with g_relayed: the relay's address (wormhole.h relay_url)
bool g_relayed = false;   // --mp-relay-host / --mp-relay-join: the connection goes out to a Transit Relay
int g_port = 0;
bool g_hosting = false;
bool g_keyed = false;          // --mp-key given: a match of the menu (lan.cpp), back to its page when it ends
uint8_t g_key[lan_auth::KEY];  // the match key
lan_auth::LogGate g_stranger_log;   // the lines about strangers at the match's port, a few a second (lan_auth.h)
std::string g_peer_ip;         // the host of a menu's match: the joiner's address from the menu (LOCOFIX_MP_PEER)
std::string g_key_error;       // --mp-key given wrong: the match ends with it at its connection (not a single game)
bool g_strict = false;
std::map<unsigned, std::pair<uint32_t, std::vector<Command>>> g_received;   // turn -> its packet's step hash, commands
uint32_t g_desyncs = 0;
unsigned g_desync_end = 0;   // a desync in a match of the menu: the step whose state goes into the report, then the end
unsigned g_desync_turn = 0, g_desync_step = 0;   // the first desync, for the report's text
uint32_t g_desync_mine = 0, g_desync_theirs = 0;
int64_t g_waited = 0;   // performance-counter ticks spent waiting for the other machine's turn packet since the last frame
// For the PACE line: since the last one, the waits for the other machine's turn packet (their sum, how many turns
// waited longer than 1 ms, the longest) and the pictures whose further steps stood for a packet not yet here.
int64_t g_wait_sum = 0, g_wait_max = 0;
unsigned g_wait_turns = 0, g_frames_held = 0;
bool g_match_over = false;   // pvp_result (pvp_tact.lgc) set: each machine shows its own end, the hashes no longer agree
unsigned g_over_turn = 0;    // the turn that saw it: the hashes of the turns before it, played before the end, still compared

struct PacketHead { uint32_t magic, turn, step, hash, count; };
static_assert(sizeof(PacketHead) == 20 && std::has_unique_object_representations_v<PacketHead>, "a packet head's bytes");
int evil_test();   // LOCOFIX_MP_EVILTEST (tests, below)
unsigned evil_step();
constexpr uint32_t MAGIC = 0x4c4f434d;   // "MCOL"

// ---- a connection lost in the middle of a match (docs/dev/lockstep-design.md section 12) ----
// The two games still hold the same match: each stands at a turn's edge, waiting for the other's packet. So a
// connection that breaks - closed, reset, or silent for LOST_MS - ends no match: both connect again (recover) and
// each sends the turns' packets the other has not got (resume). Only a game that says it leaves (BYE) ends it at
// once.
constexpr uint32_t BYE_MAGIC = 0x4559424d;      // "MBYE": this game leaves the match, the other need not wait for it
constexpr uint32_t RESUME_MAGIC = 0x5352424d;   // "MBRS": the first record each way of a connection made again
constexpr DWORD LOST_MS = 5000;                 // a turn's packet that long overdue: the connection is taken as lost
constexpr unsigned MAX_RECOVERIES = 10;         // in one match; after them a lost connection ends it, as before
constexpr unsigned KEEP_TURNS = 64;             // this side's packets kept to send again (the other is 2 * DELAY + 2 back at most)
// The tries of one recovery: the first at once, then after 2, 4, 8, 16, 32 and 64 s (a relay limits how often one may
// come); the try after the 64 s is the last. A try that reached the relay or listens waits for the other game until
// RECOVER_MS from the recovery's start.
constexpr DWORD RETRY_WAITS_S[] = {2, 4, 8, 16, 32, 64};
constexpr unsigned RETRIES = sizeof RETRY_WAITS_S / sizeof RETRY_WAITS_S[0];
constexpr DWORD RECOVER_MS = 180000;
// One try's connection (to the relay or to the host) gets this long: without a network nothing answers, and the
// system's own wait (about 20 s) would make the loop of tries that do not get out that slow.
constexpr DWORD AGAIN_CONNECT_MS = 3000;
struct Retry { std::string why; };   // thrown by fail() on the recovery's thread: this try did not work
// A try that did not get out: the relay or the host was not reached at all - no network on this side, its name not
// found, nothing answered the connection. No relay counted such a try, so it is not one of the RETRIES and the next
// comes after the same wait as this one; only a try that reached the other end and failed there makes the wait longer.
bool g_unreached = false;
struct Fatal { std::string why; };   // thrown there too: the match cannot go on (the other game resumes another match)
DWORD g_recover_thread = 0;          // the thread of a recovery under way
bool g_again = false;                // connect_peer makes the match's connection again
DWORD g_again_by = 0;                // ... and may wait for the other game until then (GetTickCount)
bool g_resumable = false;            // the handshake is done: from now a lost connection is made again
unsigned g_recoveries = 0;
const char* g_lost = nullptr;        // the connection is lost (why) and not yet made again
bool g_bye_sent = false;
unsigned g_recv_next = 0;            // the turn of the other machine's next packet (they come in order)
std::map<unsigned, std::string> g_sent;   // turn -> this machine's packet of it as it was sent (the last KEEP_TURNS)
// The host's: the key before g_key, while the joiner may still hold it - from the host's proof of a connection until
// the joiner's first record on it (host_proof, recv_message). g_token_prev: the relay's token of the next try is that
// key's; g_other_token: this try ended only to take the other token next (recover_thread does not count it).
uint8_t g_prev_key[lan_auth::KEY];
bool g_have_prev = false, g_token_prev = false, g_other_token = false;
bool g_drop_proof = false;   // LOCOFIX_MP_DROPPROOF=1 (tests): the joiner breaks its next connection made again after its proof
DWORD ms_until(DWORD by, DWORD now) { return static_cast<int32_t>(by - now) > 0 ? by - now : 1; }
bool g_dragging = false;             // the window is being moved by its title bar (drag_message, below)
bool recoverable() { return g_resumable && !g_match_over && g_recoveries < MAX_RECOVERIES; }

// Every byte of the match goes through these three.
int net_send(const char* p, int n) { return send(g_sock, p, n, 0); }
int net_recv(char* p, int n) { return recv(g_sock, p, n, 0); }
bool net_wait(long ms) {   // something to read within ms milliseconds
    fd_set set;
    timeval tv = {ms / 1000, (ms % 1000) * 1000};
    FD_ZERO(&set);
    FD_SET(g_sock, &set);
    return select(0, &set, nullptr, nullptr, &tv) > 0;
}

bool send_all(const void* p, int n) {
    const char* b = static_cast<const char*>(p);
    while (n > 0) {
        const int k = net_send(b, n);
        if (k <= 0) return false;
        b += k; n -= k;
    }
    return true;
}
bool recv_all(void* p, int n, const lan_auth::Deadline* by = nullptr) {   // by: all of it by then
    char* b = static_cast<char*>(p);
    while (n > 0) {
        if (by && !by->readable(g_sock)) return false;
        const int k = net_recv(b, n);
        if (k <= 0) return false;
        b += k; n -= k;
    }
    return true;
}

// The match's messages (docs/dev/lockstep-design.md section 3): after the proof of the match key every message - the
// Hello, a turn's packet, a chat line - is one record of g_ch (lan_auth::Channel): in a match of the menu
// (--mp-key) encrypted with AES-256-GCM under the keys of the proof's X25519 secret; in the tests' unkeyed match
// (--mp-host / --mp-join without --mp-key) as it is.
constexpr unsigned MAX_RECORD = 4096;   // more than any message: a turn's packet of MAX_TURN_COMMANDS + 1 commands
lan_auth::Channel g_ch;

// LOCOFIX_MP_LAG=<ms> (tests): every record of this side held that long before it goes, as over a slow network (one
// way); the records keep their order. A thread of its own sends them when due, so a wait for the other machine
// does not hold them back.
int g_lag_ms = 0;
struct Lagged { std::chrono::steady_clock::time_point due; std::string bytes; };
std::mutex g_lag_mu;
std::condition_variable g_lag_cv;
std::deque<Lagged> g_lag_q;
bool g_lag_failed = false;
void lag_sender() {
    std::unique_lock<std::mutex> l(g_lag_mu);
    for (;;) {
        if (g_lag_q.empty()) { g_lag_cv.wait(l); continue; }
        if (std::chrono::steady_clock::now() < g_lag_q.front().due) { g_lag_cv.wait_until(l, g_lag_q.front().due); continue; }
        const std::string b = std::move(g_lag_q.front().bytes);
        g_lag_q.pop_front();
        l.unlock();
        const bool sent = send_all(b.data(), static_cast<int>(b.size()));
        l.lock();
        if (!sent) g_lag_failed = true;
    }
}

// One message: a, then b (may be empty), as one record - in one send, so with TCP_NODELAY one segment.
bool send_message(const void* a, int na, const void* b = nullptr, int nb = 0) {
    std::string m(static_cast<const char*>(a), static_cast<size_t>(na));
    if (nb > 0) m.append(static_cast<const char*>(b), static_cast<size_t>(nb));
    const std::string r = g_ch.seal(m.data(), m.size(), MAX_RECORD);
    if (r.empty()) return false;
    if (g_lag_ms > 0) {
        static bool started = false;
        if (!started) { started = true; std::thread(lag_sender).detach(); }
        std::lock_guard<std::mutex> l(g_lag_mu);
        g_lag_q.push_back({std::chrono::steady_clock::now() + std::chrono::milliseconds(g_lag_ms), r});
        g_lag_cv.notify_one();
        return !g_lag_failed;
    }
    return send_all(r.data(), static_cast<int>(r.size()));
}

}  // namespace

// repair_choice.cpp's key R: true when it became a command of the match (see repair_command)
bool mp_repair_command(void* train) { return repair_command(train); }

// A part of the match that could not go in (install_mp, and determinism.cpp's probe under it): every one is said in
// LocoFix.log, and the match does not start - the game ends with the first of them as the reason (mp_register_class),
// never a match that plays on without it (one step a picture, a frame held back, a rule of army 0).
bool g_mp_installing = false;
std::string g_hook_error;
bool mp_installing() { return g_mp_installing; }
bool factions_enemy_tests();   // factions.cpp: its enemy_test answers the player's four tests of the enemy
void mp_hook_missing(const char* what) {
    patch::log("mp: %s - the match will not start", what);
    if (g_hook_error.empty()) g_hook_error = what;
}

bool restart_args(const std::string& args);   // restart.cpp
std::string lan_back_args(const std::string& result);   // lan.cpp
std::string match_result_text();   // below: how a decided match ended for this side ("" when it is not decided)
namespace {

// This game leaves the match and says so (once): the other one ends at once instead of waiting for a connection
// to come back.
void send_bye() {
    if (g_sock == INVALID_SOCKET || !g_resumable || g_lost || g_bye_sent) return;
    g_bye_sent = true;
    const PacketHead bye = {BYE_MAGIC, 0, 0, 0, 0};
    send_message(&bye, sizeof bye);
}

void fail(const char* why) {
    if (g_recover_thread && GetCurrentThreadId() == g_recover_thread) throw Retry{why};   // a try of the recovery
    send_bye();
    patch::log("mp: %s - the game ends", why);
    if (g_log) { std::fprintf(g_log, "END %s\n", why); std::fflush(g_log); }
    if (g_keyed) {   // a match of the menu: back to its MULTIPLAYER page, with the reason in words
        std::string said = why;
        const bool gone = said.compare(0, 24, "the other player is gone") == 0 || said.compare(0, 28, "nothing from the other playe") == 0;
        const std::string result = match_result_text();
        if (gone && !result.empty()) said = result;   // the other player left the end screen first: the match's result
        else if (gone) said = "The other player left the match.";
        else if (!said.empty() && said[0] >= 'a' && said[0] <= 'z')
            said[0] = static_cast<char>(said[0] - 'a' + 'A');
        if (restart_args(lan_back_args(said))) ExitProcess(3);
    }
    char quiet[8] = {};   // LOCOFIX_MP_NOBOX=1: no message box (the tests run unattended)
    if (!GetEnvironmentVariableA("LOCOFIX_MP_NOBOX", quiet, sizeof quiet) || quiet[0] != '1') {
        const std::string text = std::string("The network game ends:\n\n") + why;
        MessageBoxA(nullptr, text.c_str(), "OpenLocoland", MB_OK | MB_ICONWARNING | MB_TOPMOST);
    }
    ExitProcess(3);
}

// --mp-key: both sides prove they have the match key and agree on the keys of the records (lan_auth.h,
// docs/dev/lockstep-design.md section 3). The host sends "OLM2", its nonce and an X25519 public key of this connection
// alone; the joiner its nonce, its public key and its proof; the host its proof - HMACs of the match key over both
// nonces and both public keys. Host: one who connected without a right proof is dropped, the host waits for the
// others and the next; joiner: the match ends.
constexpr size_t PUB = x25519::SIZE;
// The key of the next connection: HMAC(this connection's key, MATCH_RECOVERY | its X25519 secret | its transcript).
// Every connection that proves itself - the first and each one made again - takes it for g_key (the match key
// itself is gone with the first), so the next connection goes the same way with a key of its own - its token at
// the relay, the proofs, the records' keys - and nobody who saw a token on the way knows the next one before it is
// used, nor can come to the relay with an old one.
// The two sides do not take it at the same moment: the host when it sends its proof, the joiner when it has checked
// it. A connection that breaks between the two leaves the joiner with the key before. So the host keeps that one
// (g_prev_key) until the joiner's first record of the connection shows it has the new one, and until then takes a
// proof made with either; at the relay, where the token is the key's, it waits UNSURE_MS under one token and then
// under the other, by turns (the joiner waits under its one token until the recovery's end).
constexpr DWORD UNSURE_MS = 20000;
constexpr const char* MATCH_RECOVERY = "OL-LAN-2 match recovery";
std::string match_transcript(const uint8_t* nh, const uint8_t* nj, const uint8_t* ph, const uint8_t* pj) {
    using lan_auth::bytes;
    return bytes(nh, lan_auth::NONCE) + bytes(nj, lan_auth::NONCE) + bytes(ph, PUB) + bytes(pj, PUB);
}
// The host's side, for one who connected: several are proved at once (connect_peer), each its answer within
// lan_auth::FIRST_MS of the accept - one who connects again and again, or sends slowly, keeps nobody else out.
struct Joiner {
    SOCKET s = INVALID_SOCKET;
    std::string ip;
    DWORD at = 0;   // the accept
    uint8_t nh[lan_auth::NONCE], mine[PUB], pub[PUB], in[lan_auth::NONCE + PUB + 32];
    size_t got = 0;   // of in
};
bool send_to(SOCKET s, const void* p, int n) { return send(s, static_cast<const char*>(p), n, 0) == n; }
void forget(Joiner& j) {   // its private key with it
    SecureZeroMemory(j.mine, sizeof j.mine);
    if (j.s != INVALID_SOCKET) closesocket(j.s);
    j.s = INVALID_SOCKET;
}
bool host_hello(Joiner& j) {   // "OLM2", the nonce, the public key of this connection
    if (!lan_auth::random(j.nh, sizeof j.nh) || !lan_auth::key_pair(j.mine, j.pub)) return false;
    char head[4 + lan_auth::NONCE + PUB];
    std::memcpy(head, "OLM2", 4);
    std::memcpy(head + 4, j.nh, sizeof j.nh);
    std::memcpy(head + 4 + lan_auth::NONCE, j.pub, PUB);
    return send_to(j.s, head, sizeof head);
}
bool host_proof(Joiner& j) {   // all of the joiner's answer is in: its proof right, ours sent, the records' keys agreed
    uint8_t expect[32], proof[32], secret[PUB];
    const std::string t = match_transcript(j.nh, j.in, j.pub, j.in + lan_auth::NONCE);
    const uint8_t* key = g_key;   // the key the joiner proved: ours, or the one before while it may still hold that
    lan_auth::mac(key, lan_auth::MATCH_JOIN, t, "", expect);
    bool ok = lan_auth::same(j.in + lan_auth::NONCE + PUB, expect, 32);
    if (!ok && g_have_prev) {
        key = g_prev_key;
        lan_auth::mac(key, lan_auth::MATCH_JOIN, t, "", expect);
        ok = lan_auth::same(j.in + lan_auth::NONCE + PUB, expect, 32);
    }
    if (ok) {
        uint8_t next[lan_auth::KEY];
        lan_auth::mac(key, lan_auth::MATCH_HOST, t, "", proof);
        ok = lan_auth::secret(j.mine, j.in + lan_auth::NONCE, secret) &&
             g_ch.start(key, lan_auth::MATCH_KEY_HOST, lan_auth::MATCH_KEY_JOIN, lan_auth::bytes(secret, PUB) + t, true);
        if (ok) {   // the next connection's key is ours from here; the joiner's once it has our proof (MATCH_RECOVERY)
            lan_auth::mac(key, MATCH_RECOVERY, lan_auth::bytes(secret, PUB) + t, "", next);
            if (key == g_key) std::memcpy(g_prev_key, g_key, sizeof g_prev_key);   // else the one before stays that
            std::memcpy(g_key, next, sizeof g_key);
            g_have_prev = true;
            g_token_prev = false;
            ok = send_to(j.s, proof, sizeof proof);
        }
        SecureZeroMemory(next, sizeof next);
    }
    SecureZeroMemory(secret, sizeof secret);
    return ok;
}
bool relay_host_proof() {   // the host at the relay: the one connection there is, its hello and its proof in turn
    Joiner j;
    j.s = g_sock;
    const lan_auth::Deadline first(lan_auth::FIRST_MS);   // the joiner's answer is all of its handshake: FIRST_MS for it
    const bool ok = host_hello(j) && recv_all(j.in, sizeof j.in, &first) && host_proof(j);
    SecureZeroMemory(j.mine, sizeof j.mine);
    return ok;
}
void join_proof() {
    uint8_t nj[lan_auth::NONCE], mine[PUB], pub[PUB], out[lan_auth::NONCE + PUB + 32], proof[32], expect[32], secret[PUB];
    char head[4 + lan_auth::NONCE + PUB];
    const lan_auth::Deadline by(lan_auth::HANDSHAKE_MS);   // all of the host's side: a byte at a time holds us no longer
    if (!recv_all(head, sizeof head, &by) || std::memcmp(head, "OLM2", 4) != 0)
        fail("the host did not answer as a hosted game of the menu (or it was stopped)");
    const uint8_t* nh = reinterpret_cast<const uint8_t*>(head + 4);
    const uint8_t* their = nh + lan_auth::NONCE;
    if (!lan_auth::random(nj, sizeof nj) || !lan_auth::key_pair(mine, pub)) fail("no random numbers from the system");
    const std::string t = match_transcript(nh, nj, their, pub);
    std::memcpy(out, nj, sizeof nj);
    std::memcpy(out + lan_auth::NONCE, pub, PUB);
    lan_auth::mac(g_key, lan_auth::MATCH_JOIN, t, "", out + lan_auth::NONCE + PUB);
    if (!send_all(out, sizeof out)) fail("the host refused the connection (not the game you joined?)");
    if (g_again && g_drop_proof) {   // tests: the connection breaks between the two proofs, once
        g_drop_proof = false;
        closesocket(g_sock);
        g_sock = INVALID_SOCKET;
        fail("LOCOFIX_MP_DROPPROOF");
    }
    if (!recv_all(proof, sizeof proof, &by)) fail("the host refused the connection (not the game you joined?)");
    lan_auth::mac(g_key, lan_auth::MATCH_HOST, t, "", expect);
    if (!lan_auth::same(proof, expect, 32)) fail("the host did not prove it is the game you joined");
    const bool keys = lan_auth::secret(mine, their, secret) &&
                      g_ch.start(g_key, lan_auth::MATCH_KEY_HOST, lan_auth::MATCH_KEY_JOIN, lan_auth::bytes(secret, PUB) + t, false);
    if (keys) {   // the host has proved it has this connection's keys: the next connection's key is ours now
        uint8_t next[lan_auth::KEY];
        lan_auth::mac(g_key, MATCH_RECOVERY, lan_auth::bytes(secret, PUB) + t, "", next);
        std::memcpy(g_key, next, sizeof g_key);
        SecureZeroMemory(next, sizeof next);
    }
    SecureZeroMemory(mine, sizeof mine);
    SecureZeroMemory(secret, sizeof secret);
    if (!keys) fail("no keys for the match's connection (the host's key is not one, or the system has no AES-GCM)");
}

// One record of the other machine, as it was sent: the match ends when it is not one or (--mp-key) its tag is wrong.
// by: all of it by then (a turn's wait, below, or the handshake's), or the match ends with late.
// lost: when given, a connection that broke or was late sets it (and "" comes back) instead of ending the match.
std::string recv_message(const char* what, const lan_auth::Deadline* by = nullptr,
                         const char* late = "nothing from the other player for 60 s", bool* lost = nullptr) {
    uint8_t len[2];
    if (!recv_all(len, 2, by)) {
        if (lost) { *lost = true; return ""; }
        fail(by && by->over() ? late : what);
    }
    const unsigned n = len[0] | static_cast<unsigned>(len[1]) << 8;
    if (n == 0 || n > MAX_RECORD) fail("the other player sent a message that is not one");
    std::string m(g_ch.body(n), '\0');
    if (!recv_all(&m[0], static_cast<int>(m.size()), by)) {
        if (lost) { *lost = true; return ""; }
        fail(by && by->over() ? late : what);
    }
    if (!g_ch.open(len, m)) fail("a message of the other player was changed on the way (its tag is wrong)");
    if (g_have_prev) {   // the joiner has this connection's keys, so the next one's too: the key before is done with
        SecureZeroMemory(g_prev_key, sizeof g_prev_key);
        g_have_prev = g_token_prev = false;
    }
    return m;
}

// --mp-relay-host / --mp-relay-join: both games connect out to the Transit
// Relay and send it one line, `please relay <token> for side <side>`; the relay answers `ok` when the two
// connections of one token are there, and from then on passes every byte from one to the other. The token is an
// HMAC of the match key (it tells the relay, and one who reads the line on the way, nothing of the key); the side
// 8 random bytes, so that the relay does not take the two for one. What follows `ok` is the match's own
// connection, the proof of the match key first: one who took the other game's place at the relay fails it.
//
// A risk that stays, and comes with the Transit Relay protocol itself: the line goes to the relay as plain TCP, so
// the relay and anyone on the way of either game read the token, and can come to the relay with it before the
// other game does. Such a one cannot prove the match key, so it reads nothing and plays nothing - but the relay has
// then glued the token's two connections and the real player finds nobody: the match does not start (both games
// go back to the menu, and a new code makes a new token). Nothing worse than that: a match kept from starting.
// A connection made again has a token of its own each time (MATCH_RECOVERY), so one who read a token cannot use it
// against a later connection.
constexpr const char* RELAY_TOKEN = "OL-LAN-2 relay token";
void relay_connect(DWORD start) {
    // the relay, and then the other game at it: it loads for a while; a connection made again: until the recovery's end
    // the host that cannot tell which key the joiner holds (g_have_prev): UNSURE_MS under one's token, then the other's
    const bool unsure = g_again && g_hosting && g_have_prev;
    const DWORD WAIT_MS = g_again ? (unsure ? (std::min)(UNSURE_MS, ms_until(g_again_by, start)) : ms_until(g_again_by, start)) : 120000;
    // the side: one for this game, also in a connection made again - the relay never glues two connections of one
    // side, so a connection of this game it still holds as waiting (one that broke unseen) is not taken for the
    // other game. (The other game may still be glued to such a one: its proof then fails, and both come again.)
    static uint8_t side[8];
    static bool have_side = false;
    uint8_t token[32];
    lan_auth::mac(unsure && g_token_prev ? g_prev_key : g_key, RELAY_TOKEN, "", "", token);
    if (!have_side && !lan_auth::random(side, sizeof side)) fail("no random numbers from the system");
    have_side = true;
    const std::string line = "please relay " + lan_auth::hex(token, sizeof token) + " for side " + lan_auth::hex(side, sizeof side) + "\n";
    // the relay's own protocol on a TCP connection, or the same inside a WebSocket (ws://, wss://): bytes either way
    for (;;) {
        std::string why;
        bool reached = true;
        g_sock = static_cast<SOCKET>(wormhole::relay_socket(g_relay, g_again ? AGAIN_CONNECT_MS : 10000, why, &reached));
        if (g_sock != INVALID_SOCKET) break;
        g_unreached = !reached;
        patch::log("mp: the relay %s: %s", g_relay.c_str(), why.c_str());
        if (g_again) fail("the relay did not answer");   // a recovery waits before it comes again (RETRY_WAITS_S)
        if (GetTickCount() - start > 30000) fail("the relay did not answer within 30 s");
        Sleep(500);
    }
    BOOL nodelay = TRUE;
    setsockopt(g_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
    patch::log("mp: at the relay, waiting for the other player");
    if (!send_all(line.data(), static_cast<int>(line.size()))) fail("the relay closed the connection");
    // the answer: "ok\n" once the other game is there; a line that is not it ("bad handshake", "impatient") ends the match
    const DWORD spent = GetTickCount() - start;
    const lan_auth::Deadline by(spent < WAIT_MS ? WAIT_MS - spent : 1);
    std::string answer;
    for (;;) {
        char ch;
        if (!by.readable(g_sock)) {
            if (unsure) {   // not a try that failed: the joiner may wait under the other key's token
                g_token_prev = !g_token_prev;
                g_other_token = true;
                fail("the other player is not at the relay under this key's token");
            }
            fail(g_again ? "the other player did not come back to the relay" : "the other player did not come to the relay within 120 s");
        }
        if (net_recv(&ch, 1) != 1) fail("the relay closed the connection");
        if (ch == '\n') break;
        if (answer.size() >= 64 || ch < 0x20 || ch > 0x7e) fail("the relay did not answer as one");
        answer += ch;
    }
    if (answer != "ok") fail("the relay refused the connection");
}

void connect_peer() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    const DWORD start = GetTickCount();
    if (!g_key_error.empty()) fail(g_key_error.c_str());
    if (g_relayed) {
        relay_connect(start);
    } else if (g_hosting) {
        // the port ours alone, as the menu's (SO_REUSEADDR let another program bind it too); the menu's game that had
        // it a moment ago may still be ending, so a port in use is tried again for 10 s (lan_auth::listen_exclusive)
        int tries = 0;
        const SOCKET ls = lan_auth::listen_exclusive(static_cast<unsigned short>(g_port), 8, g_again ? 1000 : 10000, &tries);
        if (ls == INVALID_SOCKET) fail("the port could not be opened");
        // closed however this is left: a recovery's try that fails leaves by fail()'s throw, and the next one binds again
        struct Listening { SOCKET s; ~Listening() { closesocket(s); } } listening{ls};
        struct Proving {
            std::list<Joiner> list;   // in place: a private key is never copied
            ~Proving() { for (Joiner& j : list) forget(j); }   // the others who were still proving
        } proving;
        std::list<Joiner>& pending = proving.list;
        patch::log("mp: waiting for the other player on port %d (bound at try %d)", g_port, tries);
        // With --mp-key: until one who proves the key comes, all of it within COME_MS - up to MAX_JOINERS connections
        // in their proofs at once, MAX_FROM_ONE from one address (more are closed at once).
        const DWORD COME_MS = g_again ? ms_until(g_again_by, start) : 120000;   // made again: until the recovery's end
        constexpr size_t MAX_JOINERS = 8, MAX_FROM_ONE = 2;
        DWORD refused_said = start - 10000;
        while (g_sock == INVALID_SOCKET) {
            DWORD now = GetTickCount();
            if (now - start >= COME_MS) fail(g_again ? "the other player did not come back" : "no other player came within 120 s");
            DWORD wait = COME_MS - (now - start);
            fd_set set;
            FD_ZERO(&set);
            FD_SET(ls, &set);
            for (const Joiner& j : pending) {
                FD_SET(j.s, &set);
                const DWORD left = now - j.at >= lan_auth::FIRST_MS ? 0 : lan_auth::FIRST_MS - (now - j.at);
                if (left < wait) wait = left;
            }
            timeval tv = {static_cast<long>(wait / 1000), static_cast<long>(wait % 1000) * 1000};
            if (select(0, &set, nullptr, nullptr, &tv) < 0) fail("no connection");
            now = GetTickCount();
            for (auto it = pending.begin(); it != pending.end();) {   // the answers as they come
                Joiner& j = *it;
                const char* why = nullptr;
                if (FD_ISSET(j.s, &set)) {
                    const int k = recv(j.s, reinterpret_cast<char*>(j.in) + j.got, static_cast<int>(sizeof j.in - j.got), 0);
                    if (k <= 0) why = "closed the connection";
                    else if ((j.got += k) == sizeof j.in) {
                        if (host_proof(j)) {
                            g_sock = j.s;
                            j.s = INVALID_SOCKET;
                            forget(j);
                            pending.erase(it);
                            break;
                        }
                        why = "did not prove the match key";
                    }
                }
                if (!why && now - j.at >= lan_auth::FIRST_MS) why = "did not prove the match key within the time";
                if (why) {
                    g_stranger_log.say(patch::log, "mp: %s %s - dropped", j.ip.c_str(), why);
                    forget(j);
                    it = pending.erase(it);
                } else {
                    ++it;
                }
            }
            if (g_sock != INVALID_SOCKET || !FD_ISSET(ls, &set)) continue;
            sockaddr_in from = {};
            int n = sizeof from;
            const SOCKET c = accept(ls, reinterpret_cast<sockaddr*>(&from), &n);
            if (c == INVALID_SOCKET) continue;
            if (!g_keyed) { g_sock = c; break; }   // the tests' match: the connection as it comes
            char ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
            size_t same = 0;
            for (const Joiner& j : pending) same += j.ip == ip;
            // the joiner the menu matched (its address, LOCOFIX_MP_PEER) is not refused for strangers of other
            // addresses: the oldest proof of another address makes room for it. Its own address keeps the limit of
            // MAX_FROM_ONE as any other's - so it never holds every place, and one of another address is always there
            // to go - and a connection from it pushes out none of its own address.
            if (!g_peer_ip.empty() && g_peer_ip == ip && same < MAX_FROM_ONE && pending.size() >= MAX_JOINERS) {
                for (auto it = pending.begin(); it != pending.end(); ++it)
                    if (it->ip != ip) {
                        patch::log("mp: %s dropped - its place is the joiner's from the menu", it->ip.c_str());
                        forget(*it);
                        pending.erase(it);
                        break;
                    }
            }
            if (pending.size() >= MAX_JOINERS || same >= MAX_FROM_ONE) {
                if (now - refused_said >= 10000) {   // said once in a while: a flood does not fill the log
                    patch::log("mp: %s refused - %u proofs at once at most, %u from one address", ip, static_cast<unsigned>(MAX_JOINERS),
                               static_cast<unsigned>(MAX_FROM_ONE));
                    refused_said = now;
                }
                closesocket(c);
                continue;
            }
            pending.emplace_back();
            Joiner& j = pending.back();
            j.s = c, j.ip = ip, j.at = now;
            if (!host_hello(j)) { forget(j); pending.pop_back(); }
        }
    } else {
        addrinfo hints = {}, *res = nullptr;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(g_host.c_str(), std::to_string(g_port).c_str(), &hints, &res) != 0 || !res) {
            g_unreached = true;
            fail("the host's address is not known");
        }
        sockaddr_storage to = {};
        const int to_size = static_cast<int>((std::min)(res->ai_addrlen, sizeof to));
        std::memcpy(&to, res->ai_addr, static_cast<size_t>(to_size));
        freeaddrinfo(res);
        for (;;) {
            g_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            int error = 0;
            if (!g_again) {
                if (connect(g_sock, reinterpret_cast<const sockaddr*>(&to), to_size) == 0) break;
                error = WSAGetLastError();
            } else {   // made again: within AGAIN_CONNECT_MS
                u_long nonblocking = 1;
                ioctlsocket(g_sock, FIONBIO, &nonblocking);
                bool ok = connect(g_sock, reinterpret_cast<const sockaddr*>(&to), to_size) == 0;
                error = ok ? 0 : WSAGetLastError();
                if (!ok && error == WSAEWOULDBLOCK) {
                    fd_set w, e;
                    FD_ZERO(&w);
                    FD_ZERO(&e);
                    FD_SET(g_sock, &w);
                    FD_SET(g_sock, &e);
                    timeval tv = {static_cast<long>(AGAIN_CONNECT_MS / 1000), static_cast<long>(AGAIN_CONNECT_MS % 1000) * 1000};
                    ok = select(0, nullptr, &w, &e, &tv) > 0 && FD_ISSET(g_sock, &w);
                    int size = sizeof error;
                    error = WSAETIMEDOUT;
                    if (!ok) getsockopt(g_sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size);
                    if (!ok && error == 0) error = WSAETIMEDOUT;
                }
                nonblocking = 0;
                ioctlsocket(g_sock, FIONBIO, &nonblocking);
                if (ok) break;
            }
            g_unreached = error != WSAECONNREFUSED;   // refused: the host's machine answered
            closesocket(g_sock);
            g_sock = INVALID_SOCKET;
            if (g_again) fail("the host did not answer");   // a recovery waits before it comes again (RETRY_WAITS_S)
            if (GetTickCount() - start > 120000) fail("the host did not answer within 120 s");
            Sleep(200);
        }
    }
    if (g_sock == INVALID_SOCKET) fail("no connection");
    BOOL nodelay = TRUE;
    setsockopt(g_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
    // a packet begun and not finished (a few bytes, then nothing) must not hold the game for ever: a receive waits 60 s at
    // most, then recv_all fails and the match ends (the select before a packet waits as long)
    DWORD wait_ms = 60000;
    setsockopt(g_sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&wait_ms), sizeof wait_ms);
    if (g_relayed && g_hosting && !relay_host_proof()) fail("the one who came to the relay did not prove it is the game that joined");
    if (g_keyed && !g_hosting) join_proof();
    // this connection's key has done its work - the relay's token, the proofs, the keys of the records (g_ch holds
    // those) - and the proofs have put the next connection's in its place (MATCH_RECOVERY), should this one break
    if (!g_keyed) SecureZeroMemory(g_key, sizeof g_key);
    patch::log("mp: connected (%s%s%s), %u ms", g_hosting ? "host" : "joined", g_relayed ? ", through the relay" : "",
               g_keyed ? ", the match key proved, AES-GCM" : "", GetTickCount() - start);
}

// ---- the handshake: both machines must run the same game (docs/dev/lockstep-design.md, section 3) ----
uint32_t fnv_bytes(const void* p, size_t n, uint32_t h = 2166136261u) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 16777619u; }
    return h;
}
uint32_t file_hash(const std::string& path) {   // 0: no such file
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return 0;
    uint32_t h = 2166136261u;
    char buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) h = fnv_bytes(buf, n, h);
    std::fclose(f);
    return h ? h : 1;
}
uint32_t files_hash(const std::string& folder, const char* pattern) {   // the names and contents, by name
    std::vector<std::string> names;
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((folder + pattern).c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) names.push_back(fd.cFileName);
        while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
    uint32_t h = 2166136261u;
    for (const std::string& n : names) {
        std::string lower = n;
        for (char& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        h = fnv_bytes(lower.data(), lower.size(), h);
        const uint32_t fh = file_hash(folder + n);
        h = fnv_bytes(&fh, 4, h);
    }
    return h;
}
// A folder and its subfolders, names and contents: mods\.merged\scripts\, the mods' scripts joined into the level's
// (mods_scripts.cpp: level.lgc, and each mod's renamed files in a folder of its own).
uint32_t tree_hash(const std::string& folder, const std::string& under = "") {
    uint32_t h = files_hash(folder + under, "*");
    h = fnv_bytes(under.data(), under.size(), h);
    std::vector<std::string> subs;
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((folder + under + "*").c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') subs.push_back(fd.cFileName);
        while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    std::sort(subs.begin(), subs.end(), [](const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) < 0; });
    for (const std::string& s : subs) {
        const uint32_t sh = tree_hash(folder, under + s + "\\");
        h = fnv_bytes(&sh, 4, h);
    }
    return h;
}
// A file as the game opens it: through the exe's import of CreateFileA, where the language pack's and the mods'
// copies take the place of the game's own (language.cpp, mods.cpp). 0: no such file.
constexpr uintptr_t IAT_CREATE_FILE = 0x4750f8;
uint32_t opened_hash(const std::string& path, uint32_t* size = nullptr) {
    using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    if (size) *size = 0;
    const HANDLE f = (*reinterpret_cast<CreateFileA_t*>(IAT_CREATE_FILE))(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                                                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    uint32_t h = 2166136261u;
    static char buf[1 << 18];
    for (DWORD n = 0; ReadFile(f, buf, sizeof buf, &n, nullptr) && n > 0;) {
        h = fnv_bytes(buf, n, h);
        if (size) *size += n;
    }
    CloseHandle(f);
    return h ? h : 1;
}
// The pictures of the world's types: each type's image file (VID +0x29c - `vid\005.vid`, a map's ground
// `maps\l17\l17.vid`, a mod's own), its name and its bytes as the game opens them, by name. A picture is not only
// drawn: the ground's carries the heights of the map, and an object's own are written into the world's grid where it
// stands (SpriteVid_MarkGroundHeight), which the scripts and the units read - two games with different pictures part.
// The interface's types are left out (det_is_ui_vid: nothing of the simulation, and a language pack may have its own).
constexpr size_t WORLD_VIDS = 0x294, VID_IMAGE_FILE = 0x29c;
constexpr int WORLD_VID_SLOTS = 0x800;
uint32_t pictures_hash(unsigned* count, mp_files::Group* list = nullptr) {
    std::vector<std::string> names;
    if (uint8_t* w = world())
        for (int n = 0; n < WORLD_VID_SLOTS; ++n) {
            void* vid = at<void*>(w, WORLD_VIDS + 4 * n);
            if (!vid || det_is_ui_vid(vid)) continue;
            const char* file = at<const char*>(vid, VID_IMAGE_FILE);
            if (!file || !*file) continue;
            std::string name(file, strnlen(file, MAX_PATH));
            for (char& c : name) c = c == '/' ? '\\' : static_cast<char>(tolower(static_cast<unsigned char>(c)));
            names.push_back(name);
        }
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    uint32_t h = 2166136261u;
    if (list) list->id = "pictures";
    for (const std::string& name : names) {
        h = fnv_bytes(name.data(), name.size(), h);
        uint32_t size = 0;
        const uint32_t fh = opened_hash(name, &size);
        h = fnv_bytes(&fh, 4, h);
        if (list && list->files.size() < mp_files::MAX_ENTRIES) {   // the list the other game gets when the pictures differ
            mp_files::Entry e;
            e.name = name;
            e.size = size;
            e.hash = fh;
            list->files.push_back(e);
        }
    }
    if (list) list->total = list->files.size();
    if (count) *count = static_cast<unsigned>(names.size());
    return h;
}
std::string module_path(HMODULE m) { char p[MAX_PATH] = {}; GetModuleFileNameA(m, p, MAX_PATH); return p; }
std::string g_seed_text;

struct Hello {
    uint32_t magic, protocol, army;
    uint32_t locofix, exe, objects, mods, map, script, scripts, logic, seed;   // logic: the compiled script without its texts
    char language[8];
    char map_name[96];
    float speed;         // the game speed this machine was given (--mp-speed); the host's is the match's
    uint32_t hosting;    // 1: the host
    int32_t money;       // each army's money at the start (--mp-money, -1 the map's): both the same
    uint32_t delay;      // the host's: the match's turn delay (1..MAX_DELAY); the joiner's 0
    uint32_t pictures;   // the image files of the world's types, as the game opens them (pictures_hash)
};
static_assert(sizeof(Hello) == 172 && offsetof(Hello, language) == 48 && offsetof(Hello, speed) == 152 &&
              offsetof(Hello, money) == 160 && offsetof(Hello, delay) == 164 && offsetof(Hello, pictures) == 168, "a Hello's bytes");
// Protocol 10's more, a message of its own after the Hello: the Hello keeps protocol 9's bytes, so a game of 9 reads
// a Hello of 10 as its own and says the protocols differ ("protocol 00000009 vs 0000000a"), not "no handshake".
struct HelloMore {
    uint32_t magic;          // HELLO_MORE
    uint32_t mods_scripts;   // the mods' scripts joined for the level (mods\.merged\scripts\), 0 without mods
    char edition[16];        // only told: the edition the build recognised (logs\edition.txt, "en-steam"), for the log
};
static_assert(sizeof(HelloMore) == 24 && offsetof(HelloMore, edition) == 8, "a HelloMore's bytes");
static_assert(sizeof(Hello) <= MAX_RECORD && sizeof(PacketHead) + (MAX_TURN_COMMANDS + 1) * sizeof(Command) <= MAX_RECORD,
              "a message longer than a record");
constexpr uint32_t HELLO_MORE = 0x524f4d48;   // "HMOR"
constexpr uint32_t HELLO = 0x4f4c4c48, PROTOCOL = 11;   // 3: the chat (CHAT packets); 4: the money at the start; 5: records;
                                                      // 6: the script's logic in place of the language's script files;
                                                      // 7: the echoes before the Hellos, the host's turn delay in its Hello;
                                                      // 8: recovery messages and pictures of the world's types;
                                                      // 9: both sides' 8 together, per-connection recovery keys,
                                                      //    and a Hello that says which side sent it;
                                                      // 10: the scripts the level includes in place of every file of
                                                      //    maps\script, the mods without their help pages and their
                                                      //    scripts apart, the edition told (both in HelloMore, after
                                                      //    the Hello), the lists of the files that differ
                                                      //    (FILES_LIST) after Hellos that disagree
                                                      // 11: the pause's command (C_PAUSE, lockstep-design.md section 14)
constexpr uint32_t FILES_LIST = 0x4c46504d, FILES_PART = 0x5046504d;   // "MPFL" the count of parts, "MPFP" a part
constexpr size_t FILES_PART_BYTES = 3500;   // a part's text: a record holds 4096
constexpr unsigned FILES_MAX_PARTS = 64;

Hello make_hello(HelloMore& more) {
    Hello h = {};
    more = {};
    more.magic = HELLO_MORE;
    h.magic = HELLO;
    h.protocol = PROTOCOL;
    h.army = static_cast<uint32_t>(g_army);
    const std::string game = patch::game_folder();
    h.locofix = file_hash(module_path(reinterpret_cast<HMODULE>(&__ImageBase)));
    h.exe = file_hash(module_path(nullptr));
    h.objects = file_hash(game + "objects.res");
    // The merged mods only when the game opened their objects.res in place of its own (mods.cpp): the folder stays
    // on the disk when the launcher's Mods box is off, and two games with the same folder, one using it and one not,
    // would agree here and play with different types. 0: this game plays without mods. The files the game reads of
    // it (mp_mods_group: not the developer list's pages, which are written in the player's language), and apart the
    // mods' scripts joined for this level (the menu, before the level, can compare the first and not the second).
    if (mods_opened_merged()) {
        h.mods = mp_group_hash(mp_mods_group());
        more.mods_scripts = tree_hash(game + "mods\\.merged\\scripts\\");
        if (!h.mods) h.mods = 1;
        if (!more.mods_scripts) more.mods_scripts = 1;
    }
    const char* level = world() ? at<const char*>(world(), 0x14) : nullptr;
    std::string map = level ? level : "";
    std::snprintf(h.map_name, sizeof h.map_name, "%s", map.c_str());
    h.map = file_hash(game + map);
    if (map.size() > 4) h.script = file_hash(game + map.substr(0, map.size() - 4) + ".lgc");
    // the scripts the level includes (mp_script_group), as the menu compared them: not every file of maps\script
    h.scripts = mp_group_hash(mp_script_group(map));
    std::snprintf(more.edition, sizeof more.edition, "%s", mp_edition_code().c_str());
    // The language is only told: two games in different languages play together. Their packs' copies of the scripts
    // differ only in texts (comments, debug lines, the end screen's score line), which the logic leaves out; any other
    // difference in the script as the game compiled it refuses the match (docs/dev/lockstep-design.md, "Languages").
    std::snprintf(h.language, sizeof h.language, "%s", language_code().c_str());
    bool readable = false;
    h.logic = det_script_logic(world(), &readable);
    if (!readable && g_log) std::fprintf(g_log, "SCRIPT not read into its instructions: its bytes compared as they are\n");
    h.seed = static_cast<uint32_t>(std::strtoul(g_seed_text.c_str(), nullptr, 10));
    h.speed = g_match_speed;
    h.hosting = g_hosting ? 1 : 0;
    h.money = g_match_money;
    unsigned pictures = 0;
    const DWORD t = GetTickCount();
    h.pictures = pictures_hash(&pictures);
    if (g_log) std::fprintf(g_log, "MODS %s\nPICTURES %u files %08x, %lu ms\n", mods_opened_merged() ? "in use" : "not in use", pictures,
                            h.pictures, GetTickCount() - t);
    return h;
}

// This build of the game for the menu's HELLO (lan.cpp): a game is joined only by the same LocoFix.dll and
// Locoland.exe - the handshake above checks the rest once the match starts.
// Read once (the files do not change while the game runs): the MULTIPLAYER page's host compares it with every HELLO,
// and a stranger sending HELLOs from many connections at once must not make every one of them read both files.
std::string game_version() {
    static std::once_flag once;
    static std::string version;
    std::call_once(once, [] {
        char t[48];
        std::snprintf(t, sizeof t, "lf-%08x:exe-%08x", file_hash(module_path(reinterpret_cast<HMODULE>(&__ImageBase))),
                      file_hash(module_path(nullptr)));
        version = t;
    });
    return version;
}

// The match's turn delay (docs/dev/lockstep-design.md section 5). A turn's packet goes at its start and is needed
// DELAY turns (64 ms each) later, when the commands it carries run: the other machine waits only when the network
// takes longer. The host times ECHOES echoes before the Hellos; the delay is the fewest turns that hold half the
// median echo (one way) with a margin of 30 ms and the echoes' spread - 1 on a home network, 2 at 60 ms one way.
// The joiner takes the host's from its Hello; both log it before step 0, and it never changes in the match.
constexpr uint32_t PING = 0x474e4950, PONG = 0x474e4f50;   // "PING", "PONG"
constexpr unsigned ECHOES = 5;
unsigned g_echo_ms = 0, g_echo_spread_ms = 0;
// The ends the MULTIPLAYER page says in the pack's words (lan.cpp result_text): another version of the game; the
// files differ (the page's words are in logs\mp-last-refusal.txt, mp_record_refusal - the command line that brings
// the game back takes ASCII only).
constexpr const char* OTHER_VERSION = "The other player has another version of OpenLocoland.";
constexpr const char* NOT_SAME = "The two games are not the same.";
// A Hello where an echo was due: a game of protocol 6 or before, which sends its Hello first - said as the Hellos'
// check says it, not as no handshake
void older_game(const std::string& in) {
    uint32_t head[2] = {};
    if (in.size() < sizeof head) return;
    std::memcpy(head, in.data(), sizeof head);
    if (head[0] != HELLO) return;
    char t[96];
    std::snprintf(t, sizeof t, "protocol %08x vs %08x", PROTOCOL, head[1]);
    if (g_log) std::fprintf(g_log, "HANDSHAKE FAILED: %s\n", t);
    patch::log("mp: the handshake: %s", t);
    fail(OTHER_VERSION);
}
// The handshake's records (the echoes, the Hellos) all within HANDSHAKE_WAIT_MS of its start: both games are in the
// level by then, so they come at once; a record sent a byte at a time holds the game no longer.
constexpr DWORD HANDSHAKE_WAIT_MS = 60000;
lan_auth::Deadline g_handshake_by(HANDSHAKE_WAIT_MS);
std::string handshake_message() {
    return recv_message("no handshake from the other player", &g_handshake_by, "no handshake from the other player");
}
unsigned pick_delay() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    std::vector<double> ms;
    for (uint32_t i = 0; i < ECHOES; ++i) {
        const uint32_t ping[2] = {PING, i};
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        if (!send_message(ping, sizeof ping)) fail("no handshake from the other player");
        const std::string in = handshake_message();
        QueryPerformanceCounter(&b);
        older_game(in);
        uint32_t pong[2] = {};
        if (in.size() != sizeof pong) fail("no handshake from the other player");
        std::memcpy(pong, in.data(), sizeof pong);
        if (pong[0] != PONG || pong[1] != i) fail("no handshake from the other player");
        ms.push_back(static_cast<double>(b.QuadPart - a.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart));
    }
    std::sort(ms.begin(), ms.end());
    const double median = ms[ECHOES / 2], spread = ms.back() - ms.front();
    g_echo_ms = static_cast<unsigned>(median + 0.5), g_echo_spread_ms = static_cast<unsigned>(spread + 0.5);
    const double need = median / 2 + 30 + spread;
    const unsigned d = static_cast<unsigned>(std::ceil(need / (TURN_STEPS * 16.0)));
    return (std::min)(MAX_DELAY, (std::max)(1u, d));
}
void answer_echoes() {
    for (uint32_t i = 0; i < ECHOES; ++i) {
        const std::string in = handshake_message();
        older_game(in);
        uint32_t ping[2] = {};
        if (in.size() != sizeof ping) fail("no handshake from the other player");
        std::memcpy(ping, in.data(), sizeof ping);
        if (ping[0] != PING || ping[1] != i) fail("no handshake from the other player");
        const uint32_t pong[2] = {PONG, i};
        if (!send_message(pong, sizeof pong)) fail("no handshake from the other player");
    }
}

// Hellos of the same game (protocol, LocoFix.dll, Locoland.exe) whose files differ: each machine sends the other the
// lists of the groups that differ - each file, its size, hash and state against the build's own list (mp_files.h) -,
// reads the other's, and names the files: the page the game comes back to says which, whose copy and what to do,
// logs\mp-refusals.txt keeps the detail for a problem report (mp_record_refusal). Both machines see the same groups
// differ, so both send and both read. The text is a few KB (FILES_ROOM): the two machines send before they read, and
// the connection holds that much on its way. A list that does not come or is not one (mp_files::parse) leaves the
// words without the other's names; the match ends either way.
constexpr size_t FILES_ROOM = 40000;
void files_differ(const std::vector<std::string>& ids, const Hello& mine, const Hello& theirs, const char* my_edition,
                  const char* their_edition, const std::string& diff) {
    const std::string map = mine.map_name;
    std::vector<mp_files::Group> lists;
    for (const std::string& id : ids) {
        if (id == "map") lists.push_back(mp_map_group(map));
        else if (id == "objects") lists.push_back(mp_objects_group());
        else if (id == "scripts") lists.push_back(mp_script_group(map));
        else if (id == "langscripts") lists.push_back(mp_langscripts_group());
        else if (id == "pictures") {
            mp_files::Group g;
            unsigned n = 0;
            pictures_hash(&n, &g);
            lists.push_back(g);
        } else if (id == "mods") {
            mp_files::Group g = mp_mods_group();
            if (mods_opened_merged()) mp_mods_scripts_add(g);
            lists.push_back(g);
            lists.push_back(mp_modlist_group());
        }
    }
    for (mp_files::Group& g : lists)
        if (g.id != "modlist") mp_group_states(g);
    const std::vector<std::string> parts = mp_files::pieces(mp_files::encode(lists, FILES_ROOM), FILES_PART_BYTES);
    const uint32_t head[2] = {FILES_LIST, static_cast<uint32_t>(parts.size())};
    bool sent = send_message(head, sizeof head);
    for (const std::string& p : parts) {
        const uint32_t magic = FILES_PART;
        sent = sent && send_message(&magic, sizeof magic, p.data(), static_cast<int>(p.size()));
    }
    std::string text, why;
    bool came = false;
    if (sent) {   // the other's lists: untrusted - the count and every part checked, then all of it parsed
        const std::string in = handshake_message();
        uint32_t h[2] = {};
        if (in.size() == sizeof h) std::memcpy(h, in.data(), sizeof h);
        came = h[0] == FILES_LIST && h[1] <= FILES_MAX_PARTS;
        for (uint32_t i = 0; came && i < h[1]; ++i) {
            const std::string part = handshake_message();
            uint32_t magic = 0;
            if (part.size() >= sizeof magic) std::memcpy(&magic, part.data(), sizeof magic);
            came = magic == FILES_PART && part.size() > sizeof magic && part.size() - sizeof magic <= FILES_PART_BYTES &&
                   text.size() + part.size() <= mp_files::MAX_TEXT;
            text += (text.empty() ? "" : " ") + part.substr(sizeof magic);
        }
    }
    std::vector<mp_files::Group> other;
    if (came && !mp_files::parse(text, other, &why)) {
        patch::log("mp: the other player's lists of files are not ones (%s) - left out", why.c_str());
        other.clear();
    } else if (!came) {
        patch::log("mp: the other player's lists of files did not come");
    }
    std::string page, detail;
    mp_refusal_words(lists, other, mp_files::PAGE_WIDTH, mp_files::PAGE_LINES, page, detail);
    char head_line[400];
    std::snprintf(head_line, sizeof head_line,
                  "the match's handshake: this game %s the match on %s\r\n  this game: edition %s, language %s; the other: edition %s, "
                  "language %s\r\n  the hashes: %s\r\n",
                  g_hosting ? "hosted" : "joined", map.c_str(), my_edition, mine.language, their_edition, theirs.language,
                  diff.substr(0, 250).c_str());
    mp_record_refusal("the match", head_line + detail, page);
    if (g_log) std::fprintf(g_log, "FILES DIFFER\n%s", detail.c_str());
    patch::log("mp: the files that differ:\n%s", detail.c_str());
    fail(NOT_SAME);
}

void handshake() {
    g_handshake_by = lan_auth::Deadline(HANDSHAKE_WAIT_MS);
    unsigned picked = 0;
    if (g_hosting) picked = pick_delay();
    else answer_echoes();
    HelloMore mine_more, theirs_more = {};
    Hello mine = make_hello(mine_more);
    mine.delay = g_hosting ? (g_delay_forced ? DELAY : picked) : 0;
    if (evil_test() == 3) {   // LOCOFIX_MP_EVILTEST=3: texts without an end
        std::memset(mine.language, 'e', sizeof mine.language);
        std::memset(mine.map_name, 'm', sizeof mine.map_name);
        std::memset(mine_more.edition, 'd', sizeof mine_more.edition);
    }
    Hello theirs = {};
    if (!send_message(&mine, sizeof mine) || !send_message(&mine_more, sizeof mine_more)) fail("no handshake from the other player");
    const std::string in = handshake_message();
    uint32_t head[2] = {};
    if (in.size() >= sizeof head) std::memcpy(head, in.data(), sizeof head);
    // a Hello of another protocol (one of another size, or 9's of the same, before its more): another version
    if (head[0] == HELLO && head[1] != PROTOCOL) {
        if (g_log) std::fprintf(g_log, "HANDSHAKE FAILED: protocol %08x vs %08x\n", PROTOCOL, head[1]);
        patch::log("mp: the handshake: protocol %08x vs %08x", PROTOCOL, head[1]);
        fail(OTHER_VERSION);
    }
    if (in.size() != sizeof theirs) fail("no handshake from the other player");
    std::memcpy(&theirs, in.data(), sizeof theirs);
    if (theirs.magic != HELLO) fail("no handshake from the other player");
    const std::string more = handshake_message();
    if (more.size() != sizeof theirs_more) fail("no handshake from the other player");
    std::memcpy(&theirs_more, more.data(), sizeof theirs_more);
    if (theirs_more.magic != HELLO_MORE) fail("no handshake from the other player");
    theirs.language[sizeof theirs.language - 1] = 0;   // the other machine's texts end within their fields, whatever it sent
    theirs.map_name[sizeof theirs.map_name - 1] = 0;
    theirs_more.edition[sizeof theirs_more.edition - 1] = 0;
    for (char& c : theirs_more.edition)   // only told, and only into the log: a name of letters, digits and '-'
        if (c && !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) c = '?';
    std::string diff;
    std::vector<std::string> groups;   // the groups whose files differ, for their lists (files_differ)
    auto check = [&](const char* what, uint32_t a, uint32_t b, const char* group = nullptr) {
        if (a == b) return;
        char t[96];
        std::snprintf(t, sizeof t, "%s%s %08x vs %08x", diff.empty() ? "" : ", ", what, a, b);
        diff += t;
        if (group && std::find(groups.begin(), groups.end(), group) == groups.end()) groups.push_back(group);
    };
    check("protocol", mine.protocol, theirs.protocol);
    check("LocoFix.dll", mine.locofix, theirs.locofix);
    check("Locoland.exe", mine.exe, theirs.exe);
    check("the map", mine.map, theirs.map, "map");
    check("the map's script", mine.script, theirs.script, "map");
    check("objects.res", mine.objects, theirs.objects, "objects");
    check("the scripts the level includes", mine.scripts, theirs.scripts, "scripts");
    check("mods (in use on one side only, or not the same)", mine.mods, theirs.mods, "mods");
    check("the mods' scripts", mine_more.mods_scripts, theirs_more.mods_scripts, "mods");
    check("the pictures (.vid)", mine.pictures, theirs.pictures, "pictures");
    check("the script's logic", mine.logic, theirs.logic, "langscripts");
    check("--mp-seed", mine.seed, theirs.seed);
    check("--mp-money", static_cast<uint32_t>(mine.money), static_cast<uint32_t>(theirs.money));
    if (_stricmp(mine.map_name, theirs.map_name) != 0) diff += std::string(diff.empty() ? "" : ", ") + "map " + mine.map_name + " vs " + theirs.map_name;
    if (mine.army == theirs.army) diff += std::string(diff.empty() ? "" : ", ") + "both play the same army";
    if (g_log) std::fprintf(g_log, "HELLO mine LocoFix %08x exe %08x objects %08x map %s %08x/%08x scripts %08x logic %08x lang %s (theirs %s) "
                            "edition %s (theirs %s) seed %u\n",
                            mine.locofix, mine.exe, mine.objects, mine.map_name, mine.map, mine.script, mine.scripts,
                            mine.logic, mine.language, theirs.language, mine_more.edition, theirs_more.edition, mine.seed);
    if (!diff.empty()) {
        if (g_log) std::fprintf(g_log, "HANDSHAKE FAILED: %s\n", diff.c_str());
        patch::log("mp: the handshake: the two games are not the same: %s", diff.c_str());
        if (theirs.protocol != PROTOCOL || theirs.locofix != mine.locofix || theirs.exe != mine.exe) fail(OTHER_VERSION);
        // the same game, other files: both have the same groups to list (the same comparisons on both sides)
        if (!groups.empty()) files_differ(groups, mine, theirs, mine_more.edition, theirs_more.edition, diff);
        fail(("The two games are not the same: " + diff).c_str());
    }
    // one hosts, the other joined: a joiner that says it hosts would set the match's speed and delay, a host that says
    // it joined leaves them unset
    if (theirs.hosting > 1 || (theirs.hosting == 1) == g_hosting) fail("the other player's handshake is not of its side (the host's or the joiner's)");
    if (!g_hosting && theirs.speed >= 0.5f && theirs.speed <= 2.0f) g_match_speed = theirs.speed;   // the host sets the pace
    if (g_hosting) {
        DELAY = mine.delay;
        if (g_log) std::fprintf(g_log, "DELAY %u turns (%s; echo median %u ms, spread %u ms)\n", DELAY,
                                g_delay_forced ? "LOCOFIX_MP_DELAY" : "picked", g_echo_ms, g_echo_spread_ms);
    } else {
        if (theirs.delay < 1 || theirs.delay > MAX_DELAY) fail("the other player sent a turn delay that is not one");
        DELAY = theirs.delay;
        if (g_log) std::fprintf(g_log, "DELAY %u turns (the host's)\n", DELAY);
    }
    g_speed = g_match_speed;
    if (g_log) std::fprintf(g_log, "SPEED %.2f (the host's)\n", g_match_speed);
    patch::log("mp: the handshake agrees (LocoFix %08x, map %s, language %s); the game speed %.2f, the host's; the turn delay %u",
               mine.locofix, mine.map_name, mine.language, g_match_speed, DELAY);
}

// A packet of the other machine only for a turn it can be at: from the one this machine waits for (DELAY turns back)
// to DELAY turns ahead and one more (the other machine waits for this one's packets too), once. Anything else is not
// this protocol: the match ends (a packet for any turn would also make g_received grow without end).
void accept_packet(const PacketHead& h, unsigned turn_now, std::vector<Command>&& cmds) {
    if (h.turn + DELAY < turn_now || h.turn > turn_now + DELAY + 1 || g_received.count(h.turn))
        fail("the other player sent a packet out of turn");
    g_received[h.turn] = {h.hash, std::move(cmds)};
    if (h.turn >= g_recv_next) g_recv_next = h.turn + 1;
}

// ---- the chat (Tab in a network match) ----
// Text the two players write each other: not a command - nothing of the simulation, no turn -, so it goes in a packet
// of its own between the turns' packets: a PacketHead with CHAT_MAGIC and count = the text's bytes (1..CHAT_MAX),
// then the text. Printable ASCII only, on both sides (the other machine's bytes are checked like any of its packet:
// a longer one ends the match; other bytes are dropped). Shown on this screen (mp_draw_chat, frame_limit.cpp's
// drawing of the FPS counter), the last CHAT_LINES lines for CHAT_SHOW_MS each; at most CHAT_PER_SECOND of the other
// player's in a second are shown (a flood is read and let go). System lines (CHAT_SYSTEM) are this game's own - the
// hint at the match's start - and never go to the other game.
constexpr uint32_t CHAT_MAGIC = 0x5448434d;   // "MCHT"
constexpr size_t CHAT_MAX = 100;
constexpr size_t CHAT_LINES = 6;
constexpr DWORD CHAT_SHOW_MS = 15000;
constexpr int CHAT_PER_SECOND = 3;
// A line's class: the player's own, the other player's, or this game's own word to the player (a system line: no
// name before it, its own colour, never sent).
enum ChatKind { CHAT_MINE, CHAT_THEIRS, CHAT_SYSTEM };
struct ChatLine { std::string text; ChatKind kind; DWORD at; std::wstring shown; };   // shown: a system line in the pack's language
std::vector<ChatLine> g_chat;          // the last lines, oldest first
std::vector<std::string> g_chat_out;   // written here, to go with the next turn's packet
bool g_typing = false;
std::string g_chat_input;

std::string chat_clean(const char* p, size_t n) {
    std::string t;
    for (size_t i = 0; i < n && t.size() < CHAT_MAX; ++i)
        if (p[i] >= 0x20 && p[i] <= 0x7e) t += p[i];
    return t;
}

void chat_add(const std::string& text, ChatKind kind) {
    if (kind == CHAT_THEIRS) {   // the other player's: CHAT_PER_SECOND a second at most
        static DWORD second = 0;
        static int count = 0;
        const DWORD now = GetTickCount();
        if (now - second >= 1000) { second = now; count = 0; }
        if (++count > CHAT_PER_SECOND) return;
    }
    g_chat.push_back({text, kind, GetTickCount(), {}});
    if (g_chat.size() > CHAT_LINES) g_chat.erase(g_chat.begin());
    // The log says only that a side wrote a line - never what, nor how long it was: what the players tell each
    // other is theirs, and the logs are sent around (a report, a test's zip). The game's own lines stay as text.
    if (g_log) {
        if (kind == CHAT_SYSTEM) std::fprintf(g_log, "CHAT system %s\n", text.c_str());
        else std::fprintf(g_log, "CHAT %s\n", kind == CHAT_MINE ? "mine" : "theirs");
        std::fflush(g_log);
    }
}

// The other machine's packet a turn waits for must come within TURN_WAIT_MS of the turn's first look for it: chat
// lines in between, or a record sent a byte at a time, make that no longer (only a turn's packet moves the match on).
constexpr DWORD TURN_WAIT_MS = 60000;
unsigned g_waiting_turn = ~0u;
DWORD g_waiting_since = 0;
// While a lost connection can be made again (recoverable) the wait is LOST_MS: a packet goes every turn (64 ms), so
// one that long overdue means a connection that broke unseen - a cable, a network that changed - and the recovery
// starts. A wrong guess costs a connection made again, not the match.
lan_auth::Deadline turn_deadline(unsigned turn) {
    if (turn != g_waiting_turn) { g_waiting_turn = turn; g_waiting_since = GetTickCount(); }
    const DWORD spent = GetTickCount() - g_waiting_since, most = recoverable() ? LOST_MS : TURN_WAIT_MS;
    return lan_auth::Deadline(spent >= most ? 0 : most - spent);
}

// One packet of the other machine: a turn's (accept_packet) or a chat line, all of it by the turn's deadline. False:
// the connection broke or was late, and it can be made again (g_lost says why); when it cannot, the match ends here.
bool read_packet(unsigned turn_now, const lan_auth::Deadline& by) {
    bool lost = false;
    const std::string m = recv_message("the other player is gone (receive)", &by, "nothing from the other player for 60 s",
                                       recoverable() ? &lost : nullptr);
    if (lost) { g_lost = by.over() ? "nothing from the other player" : "the connection closed (receive)"; return false; }
    PacketHead h;
    if (m.size() < sizeof h) fail("the other player is gone (receive)");
    std::memcpy(&h, m.data(), sizeof h);
    const size_t rest = m.size() - sizeof h;
    if (h.magic == CHAT_MAGIC) {
        if (h.count == 0 || h.count > CHAT_MAX || rest != h.count) fail("the other player sent a chat line that is not one");
        const std::string t = chat_clean(m.data() + sizeof h, h.count);
        if (!t.empty()) chat_add(t, CHAT_THEIRS);
        return true;
    }
    if (h.magic == BYE_MAGIC && rest == 0) {   // it left: nothing to wait for (said to it as "left", so no BYE back)
        g_bye_sent = true;
        fail("the other player is gone (left the match)");
    }
    if (h.magic != MAGIC || h.count > MAX_TURN_COMMANDS || rest != h.count * sizeof(Command)) fail("the other player is gone (receive)");
    std::vector<Command> cmds(h.count);
    if (h.count) std::memcpy(cmds.data(), m.data() + sizeof h, rest);
    accept_packet(h, turn_now, std::move(cmds));
    return true;
}

// ---- the recovery: the match's connection made again (docs/dev/lockstep-design.md section 12) ----
// On a connection made again each game first says where it stands: the first turn of the other's it has not got
// (need) and the turn after the last it sent (next). Then each sends the other's missing packets again, as they were
// (g_sent), and the match goes on from the turn it stood at. Chat lines on their way when the connection broke are
// not sent again.
struct Resume { uint32_t magic, need, next; };
static_assert(sizeof(Resume) == 12 && std::has_unique_object_representations_v<Resume>, "a Resume's bytes");
void resume() {
    const lan_auth::Deadline by(lan_auth::HANDSHAKE_MS);
    const Resume mine = {RESUME_MAGIC, g_recv_next, g_sent.empty() ? 0 : g_sent.rbegin()->first + 1};
    if (!send_message(&mine, sizeof mine)) fail("the connection broke again");
    const std::string in = recv_message("the connection broke again", &by, "the other player did not say where its match stands");
    Resume theirs = {};
    if (in.size() != sizeof theirs) throw Fatal{"the other player did not resume the match as this game does"};
    std::memcpy(&theirs, in.data(), sizeof theirs);
    if (theirs.magic != RESUME_MAGIC) throw Fatal{"the other player did not resume the match as this game does"};
    // each has every packet the other sent before the ones it asks for, and none it did not send
    if (theirs.need > mine.next || mine.need > theirs.next || (theirs.need < mine.next && !g_sent.count(theirs.need)))
        throw Fatal{"the two games cannot go on from where they stand"};
    unsigned again = 0;
    for (unsigned t = theirs.need; t < mine.next; ++t, ++again) {
        const std::string& packet = g_sent[t];
        if (!send_message(packet.data(), static_cast<int>(packet.size()))) fail("the connection broke again");
    }
    if (g_log) std::fprintf(g_log, "RESUME mine need %u next %u, theirs need %u next %u: %u packets sent again\n", mine.need,
                            mine.next, theirs.need, theirs.next, again);
}

struct Recovery {
    std::atomic<unsigned> attempt{1};   // the try under way, or the one waited for
    std::atomic<DWORD> next_at{0};      // waiting before that try: its time (GetTickCount); 0 while one is under way
    std::atomic<bool> done{false}, cancel{false};
    bool ok = false, fatal = false;     // read once done
    std::string why;
};
// The recovery's thread: the game's own keeps its window answering meanwhile (recover). A try is connect_peer - the
// same way as the match's first connection, with the recovery key - and resume; one that fails leaves by fail()'s
// throw, and the next comes after RETRY_WAITS_S.
void recover_thread(Recovery* r) {
    g_recover_thread = GetCurrentThreadId();
    const DWORD start = GetTickCount();
    g_again = true;
    g_again_by = start + RECOVER_MS;
    for (unsigned n = 0;;) {   // n: the tries that reached the other end and failed
        r->attempt = n + 1;
        r->next_at = 0;
        g_unreached = g_other_token = false;
        std::string why;
        try {
            connect_peer();
            resume();
            r->ok = true;
            break;
        } catch (const Retry& e) {
            why = e.why;
        } catch (const Fatal& e) {
            r->why = e.why;
            r->fatal = true;
            break;
        }
        if (g_sock != INVALID_SOCKET) closesocket(g_sock);
        g_sock = INVALID_SOCKET;
        const DWORD now = GetTickCount();
        const bool out = !g_unreached && !g_other_token;   // it got out and failed: one of the RETRIES
        const char* const not_counted = out ? "" : g_other_token ? " (the other key's token next, not counted)" : " (did not get out, not counted)";
        const bool last = (out && n >= RETRIES) || now - start >= RECOVER_MS;
        // the wait after a try that got out is the next longer one; after one that did not, the last wait again
        const DWORD wait_s = RETRY_WAITS_S[(std::min)(out || n == 0 ? n : n - 1, RETRIES - 1)];
        patch::log("mp: connecting again, try %u%s: %s%s", n + 1, not_counted, why.c_str(),
                   last ? " - no more tries" : "");
        if (g_log) {
            std::fprintf(g_log, "RECOVER try %u at %u ms%s: %s", n + 1, now - start, not_counted, why.c_str());
            if (last) std::fprintf(g_log, "\n");
            else std::fprintf(g_log, " - the next in %u s\n", wait_s);
            std::fflush(g_log);
        }
        if (last) { r->why = why; break; }
        if (out) ++n;
        const DWORD at = now + wait_s * 1000;
        r->attempt = n + 1;
        r->next_at = at ? at : 1;
        while (static_cast<int32_t>(at - GetTickCount()) > 0 && !r->cancel) Sleep(50);
        if (r->cancel) break;
    }
    if (!r->ok && g_sock != INVALID_SOCKET) { closesocket(g_sock); g_sock = INVALID_SOCKET; }
    g_again = false;
    g_recover_thread = 0;
    r->done = true;
}

// The word to the player while the connection is made again: a small window over the game's, with the way out of the
// match. The game's own picture stands meanwhile (the step waits inside exchange, as it does for a late packet).
struct WaitBox {
    HWND box = nullptr, text = nullptr, button = nullptr;
    bool leave = false;
    std::wstring said;
    static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
        if ((m == WM_COMMAND && LOWORD(wp) == 1) || m == WM_CLOSE) {
            if (WaitBox* b = reinterpret_cast<WaitBox*>(GetWindowLongPtrW(w, GWLP_USERDATA))) b->leave = true;
            return 0;
        }
        return DefWindowProcW(w, m, wp, lp);
    }
    void open(HWND owner) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSW c = {};
            c.lpfnWndProc = &proc;
            c.hInstance = GetModuleHandleW(nullptr);
            c.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
            c.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
            c.lpszClassName = L"LocoFixMpWait";
            registered = RegisterClassW(&c) != 0;
        }
        const int w = 460, h = 150;
        RECT r = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        if (owner) GetWindowRect(owner, &r);
        box = CreateWindowExW(WS_EX_TOPMOST | WS_EX_DLGMODALFRAME, L"LocoFixMpWait", L"OpenLocoland", WS_POPUP | WS_CAPTION,
                              (r.left + r.right - w) / 2, (r.top + r.bottom - h) / 2, w, h, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!box) return;
        SetWindowLongPtrW(box, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        RECT c;
        GetClientRect(box, &c);
        text = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTER, 12, 14, c.right - 24, c.bottom - 64, box, nullptr,
                               GetModuleHandleW(nullptr), nullptr);
        button = CreateWindowExW(0, L"BUTTON", ui_wtext("MpLostLeave", "Leave the match").c_str(), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 (c.right - 170) / 2, c.bottom - 40, 170, 28, box, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
        const HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        SendMessageW(text, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        ShowWindow(box, SW_SHOWNOACTIVATE);
    }
    void say(const std::wstring& t) {
        if (!text || t == said) return;
        said = t;
        SetWindowTextW(text, t.c_str());
    }
    // The thread's messages while the game's loop stands: the box's own are handled; the game's keys and clicks are let
    // go (an order given into a standing match would only pile up), the rest goes to its window. True: the player
    // leaves the match (the box's button, or the game's window closed).
    bool pump() {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) { PostQuitMessage(static_cast<int>(m.wParam)); leave = true; break; }
            const bool ours = box && (m.hwnd == box || IsChild(box, m.hwnd));
            const bool input = (m.message >= WM_KEYFIRST && m.message <= WM_KEYLAST) || (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST);
            if (!ours && input && !g_dragging) continue;
            DispatchMessageA(&m);
        }
        return leave;
    }
    void close() {
        if (box) DestroyWindow(box);
        box = text = button = nullptr;
    }
};
std::wstring filled(std::wstring t, std::initializer_list<unsigned> numbers) {   // %1, %2 ... in a text of the language pack
    unsigned i = 1;
    for (unsigned n : numbers) {
        const std::wstring mark = L"%" + std::to_wstring(i++);
        const size_t at = t.find(mark);
        if (at != std::wstring::npos) t.replace(at, mark.size(), std::to_wstring(n));
    }
    return t;
}

// The connection is lost (g_lost): made again here, on the game's thread, which stands in the step that needs the
// other machine's packet. Back from here the connection stands and both games have each other's packets up to
// where they were; when it could not be made, or the player leaves, the match ends.
void recover() {
    const DWORD start = GetTickCount();
    ++g_recoveries;
    patch::log("mp: the connection is lost (%s) - connecting again (%u of %u in a match)", g_lost, g_recoveries, MAX_RECOVERIES);
    if (g_log) { std::fprintf(g_log, "LOST step %u: %s\n", det_step(), g_lost); std::fflush(g_log); }
    if (g_sock != INVALID_SOCKET) closesocket(g_sock);
    g_sock = INVALID_SOCKET;
    {   // LOCOFIX_MP_LAG (tests): the records still held were the old connection's
        std::lock_guard<std::mutex> l(g_lag_mu);
        g_lag_q.clear();
        g_lag_failed = false;
    }
    Recovery r;
    std::thread thread(recover_thread, &r);
    WaitBox box;
    box.open(world() ? at<HWND>(world(), 0x214) : nullptr);   // World.hwnd
    const std::wstring lost = ui_wtext("MpLost", "The connection to the other player was lost."),
                       trying = ui_wtext("MpLostTry", "Connecting again (try %1 of %2)..."),
                       waiting = ui_wtext("MpLostWait", "The next try (%1 of %2) in %3 s.");
    while (!r.done) {
        const DWORD next = r.next_at;
        const unsigned left = next ? (ms_until(next, GetTickCount()) + 999) / 1000 : 0;
        box.say(lost + L"\n\n" + (next ? filled(waiting, {r.attempt.load(), RETRIES + 1, left}) : filled(trying, {r.attempt.load(), RETRIES + 1})));
        if (box.pump()) {   // the player leaves: the other game finds nobody and ends after its own tries
            r.cancel = true;
            thread.detach();
            patch::log("mp: the match is left while connecting again");
            if (g_log) { std::fprintf(g_log, "END You left the match.\n"); std::fflush(g_log); }
            if (g_keyed) restart_args(lan_back_args("You left the match."));
            ExitProcess(3);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
    }
    thread.join();
    box.close();
    if (!r.ok) fail(r.fatal ? r.why.c_str() : "the connection to the other player was lost.");
    patch::log("mp: connected again after %u ms", GetTickCount() - start);
    if (g_log) { std::fprintf(g_log, "RESUMED step %u after %u ms\n", det_step(), GetTickCount() - start); std::fflush(g_log); }
    g_lost = nullptr;
    g_waiting_turn = ~0u;   // the turn's wait begins anew
}

// The match's first connection: connect_peer and the handshake on a thread of their own, while the game's thread -
// which stands in the level's first step - keeps its window answering and shows a small window with the way out.
// Waiting for the other player at the relay or on the port takes up to 120 s, and a game that does not take its
// messages that long is "not responding" to Windows, which offers to close it. A failure on the thread leaves by
// fail()'s Retry (as a try of the recovery does) and ends the match here, on the game's thread, as before.
void first_connection() {
    struct First {
        std::atomic<bool> done{false};
        bool ok = false;
        std::string why;
    } f;
    std::thread thread([&f] {
        g_recover_thread = GetCurrentThreadId();
        try {
            connect_peer();
            handshake();
            f.ok = true;
        } catch (const Retry& e) {
            f.why = e.why;
        } catch (const Fatal& e) {
            f.why = e.why;
        }
        g_recover_thread = 0;
        f.done = true;
    });
    WaitBox box;
    box.open(world() ? at<HWND>(world(), 0x214) : nullptr);   // World.hwnd
    box.say(ui_wtext("MpConnecting", "Connecting to the other player..."));
    while (!f.done) {
        if (box.pump()) {   // the player leaves before the match began
            thread.detach();
            patch::log("mp: the match is left while connecting");
            if (g_log) { std::fprintf(g_log, "END You left the match.\n"); std::fflush(g_log); }
            if (g_keyed) restart_args(lan_back_args("You left the match."));
            ExitProcess(3);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
    }
    thread.join();
    box.close();
    if (!f.ok) fail(f.why.c_str());
}

bool g_key_log = false;   // LOCOFIX_MP_KEYLOG=1 (tests): the key presses and characters that reach the game, in mp.txt
// LOCOFIX_MP_DROPTEST=<step>[+<step>...][,<mode>] (tests): the connection lost at each of those steps
std::vector<unsigned> g_drop_steps;
int g_drop_mode = 0;
void drop_test(unsigned step) {
    if (std::find(g_drop_steps.begin(), g_drop_steps.end(), step) == g_drop_steps.end() || g_sock == INVALID_SOCKET) return;
    if (g_log) std::fprintf(g_log, "DROPTEST step %u mode %d\n", step, g_drop_mode);
    if (g_drop_mode == 1) { send_bye(); return; }   // 1: this game says it leaves (and stays): the other ends at once
    closesocket(g_sock);                             // 0: the connection closed under the match, on this side
    g_sock = INVALID_SOCKET;
    g_lost = "LOCOFIX_MP_DROPTEST";
}

void exchange(unsigned turn, unsigned step, uint32_t hash, std::vector<Command>& mine) {
    if (g_sock == INVALID_SOCKET && !g_lost) {
        first_connection();
        g_resumable = true;   // from here a lost connection is made again
        // the match begins: how to write to the other player
        // (the log keeps the English line; the screen the pack's, MpChatHint)
        chat_add("Hint: You can communicate with your opponent by pressing TAB, writing the message and then pressing ENTER.",
                 CHAT_SYSTEM);
        g_chat.back().shown = ui_wtext("MpChatHint", "Hint: You can communicate with your opponent by pressing TAB, "
                                       "writing the message and then pressing ENTER.");
        controls_card_match_start();   // the keys, at the top centre for a while (controls_card.cpp)
    }
    drop_test(step);
    if (evil_test() == 2 && turn == 50) {   // LOCOFIX_MP_EVILTEST=2: a packet for a turn far ahead
        const PacketHead bad = {MAGIC, turn + 1000, step, hash, 0};
        send_message(&bad, sizeof bad);
    }
    if (evil_test() == 4 && turn == 50) {   // LOCOFIX_MP_EVILTEST=4: a packet with more commands than a turn takes
        const std::vector<Command> many(MAX_TURN_COMMANDS + 1);
        const PacketHead bad = {MAGIC, turn, step, hash, static_cast<uint32_t>(many.size())};
        send_message(&bad, sizeof bad, many.data(), static_cast<int>(many.size() * sizeof(Command)));
    }
    if (evil_test() == 5 && turn == 50) g_ch.spoil_next = true;   // LOCOFIX_MP_EVILTEST=5: a record changed on the way
    if ((evil_test() == 7 || evil_test() == 8) && turn == 50) {   // LOCOFIX_MP_EVILTEST=7 / 8: only chat lines, no turn
        const bool flood = evil_test() == 8;
        patch::log(flood ? "mp: EVILTEST 8 - chat lines only, as fast as they go, no more turns"
                         : "mp: EVILTEST 7 - chat lines only, one a second, no more turns");
        const std::string line = flood ? "EVILTEST 8" : "EVILTEST 7";
        const PacketHead ch = {CHAT_MAGIC, 0, 0, 0, static_cast<uint32_t>(line.size())};
        for (;;) {
            if (flood) {   // a thousand records in one send: the other side's socket never runs dry
                std::string m(reinterpret_cast<const char*>(&ch), sizeof ch);
                m += line;
                std::string batch;
                for (int i = 0; i < 1000; ++i) batch += g_ch.seal(m.data(), m.size(), MAX_RECORD);
                if (!send_all(batch.data(), static_cast<int>(batch.size()))) fail("the other player is gone (send)");
                continue;
            }
            if (!send_message(&ch, sizeof ch, line.data(), static_cast<int>(line.size()))) fail("the other player is gone (send)");
            Sleep(1000);
        }
    }
    // the turn's packet is kept as it goes: a connection made again sends the other machine what it has not got
    const PacketHead head = {MAGIC, turn, step, hash, static_cast<uint32_t>(mine.size())};
    std::string packet(reinterpret_cast<const char*>(&head), sizeof head);
    if (!mine.empty()) packet.append(reinterpret_cast<const char*>(mine.data()), mine.size() * sizeof(Command));
    g_sent[turn] = packet;
    while (!g_sent.empty() && g_sent.begin()->first + KEEP_TURNS < turn) g_sent.erase(g_sent.begin());
    if (!g_lost) {
        while (!g_chat_out.empty()) {   // the chat lines written since the last turn, before its packet
            const std::string& line = g_chat_out.front();
            const PacketHead ch = {CHAT_MAGIC, 0, 0, 0, static_cast<uint32_t>(line.size())};
            if (!send_message(&ch, sizeof ch, line.data(), static_cast<int>(line.size()))) { g_lost = "the connection closed (send)"; break; }
            g_chat_out.erase(g_chat_out.begin());
        }
        if (!g_lost && !send_message(packet.data(), static_cast<int>(packet.size()))) g_lost = "the connection closed (send)";
    }
    if (g_lost && !recoverable()) fail("the other player is gone (send)");
    g_hash_of[turn] = hash;
    LARGE_INTEGER from, to;
    QueryPerformanceCounter(&from);
    // the packet with the other machine's commands for this turn (the first turns run none: nothing to wait for);
    // a lost connection is made again first, whatever the turn - its packet is sent then
    for (;;) {
        if (g_lost) recover();
        if (turn < DELAY || g_received.find(turn - DELAY) != g_received.end()) break;
        const lan_auth::Deadline by = turn_deadline(turn);
        // by.over() first: past the time readable() still says yes while a record waits, and a game that keeps the
        // socket full of chat lines would hold this loop for ever (the window not answering); chat keeps no match alive
        if (by.over() || !by.readable(g_sock)) {
            if (!recoverable()) fail("nothing from the other player for 60 s");
            g_lost = "nothing from the other player";
            continue;
        }
        read_packet(turn, by);
    }
    QueryPerformanceCounter(&to);
    const int64_t waited = to.QuadPart - from.QuadPart;
    g_waited += waited;   // run_steps: waiting for the other machine is not time this one owes
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_wait_sum += waited;
    if (waited > g_wait_max) g_wait_max = waited;
    if (waited * 1000 > f.QuadPart) ++g_wait_turns;
}

// LOCOFIX_MP_RAWFUZZ=<seed>[,<most a turn>] (tests): commands as a hostile game could put into its packets, made of
// random fields: any type, army, argument count, tag and value (edge numbers, NaN, raw addresses of live objects,
// numbers of objects, rail points and players in and out of range), and the queue's own commands with bytes
// changed. Each must be left out (REJECT / SKIP) or run alike on both machines; nothing may crash. In a network
// match also chat packets of random bytes.
unsigned g_raw = 0, g_raw_most = 8;
unsigned raw_rand() { g_raw = g_raw * 1103515245u + 12345u; return (g_raw >> 8) & 0xffffff; }
uint32_t raw_value() {
    static const uint32_t edge[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0x18, 0x19, 0x1a, 0x1c, 32, 35, 37, 150, 151, 154, 156,
                                    0x7f, 0x80, 0xff, 0x100, 0xffff, 0x10000, 0x7fffffff, 0x80000000u, 0xfffffffeu, 0xffffffffu,
                                    0x7fc00000u, 0x7f800000u, 0xff800000u, 0xffc00000u, 0x00000001u, 0x4f000000u, 0xcf000000u,
                                    0x00400000u, 0x00475000u, 0x0047a000u, 0x00010000u};
    switch (raw_rand() % 7) {
    case 0: case 1: return edge[raw_rand() % (sizeof edge / sizeof *edge)];
    case 2: return raw_rand() % 64;
    case 3: { const float f = static_cast<float>(static_cast<int>(raw_rand() % 40000) - 10000) + (raw_rand() % 4) * 0.25f;
              uint32_t u; std::memcpy(&u, &f, 4); return u; }
    case 4: return raw_rand() << 8 ^ raw_rand();
    case 5: if (!g_obj_of.empty()) { auto it = g_obj_of.begin(); std::advance(it, raw_rand() % g_obj_of.size());
                                      return reinterpret_cast<uint32_t>(it->second); }
            return 0;
    default: return g_next_id + raw_rand() % 8 - 4;   // around the newest object numbers (some not yet made)
    }
}
Arg raw_arg(unsigned army) {
    Arg a;
    switch (raw_rand() % 10) {
    case 0: case 1: case 2: case 3:
        a.tag = OBJ;
        if (!g_obj_of.empty() && raw_rand() % 5) { auto it = g_obj_of.begin(); std::advance(it, raw_rand() % g_obj_of.size()); a.v = it->first; }
        else a.v = raw_value();
        break;
    case 4: case 5: case 6: a.tag = RAW; a.v = raw_value(); break;
    case 7: { a.tag = DOT; const int dots = at<int>(reinterpret_cast<uint8_t*>(G_RAIL_MAP), 0x10 + 0x04);
              a.v = raw_rand() % 3 ? raw_rand() % static_cast<unsigned>(dots + 4 > 0 ? dots + 4 : 4) : raw_value(); break; }
    case 8: a.tag = PLAYER; a.v = raw_rand() % 3 ? (raw_rand() % 2 ? army : raw_rand() % 4) : raw_value(); break;
    default: a.tag = static_cast<uint8_t>(raw_rand()); a.v = raw_value(); break;
    }
    if (raw_rand() % 16 == 0) for (uint8_t& b : a.pad) b = static_cast<uint8_t>(raw_rand());
    return a;
}
void rawfuzz(std::vector<Command>& mine) {
    if (!g_raw) return;
    static const uint8_t NARGS[] = {0, 4, 5, 4, 1, 0, 1, 2, 1, 1, 1, 1, 0, 0, 0, 2, 1, 0, 0};
    const unsigned n = raw_rand() % (g_raw_most + 1);
    const std::vector<Command> before = mine;
    for (unsigned i = 0; i < n && mine.size() < MAX_TURN_COMMANDS; ++i) {
        Command c = {};
        if (!before.empty() && raw_rand() % 3 == 0) {   // one of the queue's own with a few bytes changed
            c = before[raw_rand() % before.size()];
            uint8_t* b = reinterpret_cast<uint8_t*>(&c);
            for (unsigned k = 1 + raw_rand() % 4; k--;) {
                const unsigned at_byte = raw_rand() % sizeof c;
                b[at_byte] = raw_rand() % 2 ? static_cast<uint8_t>(raw_rand()) : static_cast<uint8_t>(b[at_byte] ^ (1u << (raw_rand() % 8)));
            }
        } else {
            c.type = raw_rand() % 5 ? static_cast<uint8_t>(1 + raw_rand() % C_KILL) : static_cast<uint8_t>(raw_rand());
            c.army = raw_rand() % 4 ? static_cast<uint8_t>(g_army) : static_cast<uint8_t>(raw_rand() % 3);
            c.nargs = c.type <= C_KILL && raw_rand() % 4 ? NARGS[c.type] : raw_rand() % 20 ? raw_rand() % 9 : static_cast<uint8_t>(raw_rand());
            c.pad = raw_rand() % 8 ? 0 : static_cast<uint8_t>(raw_rand());
            c.self = (c.type == C_FLAGMAN || c.type == C_BARSLOT) && raw_rand() % 2 ? Arg{PLAYER, c.army} : raw_arg(c.army);
            for (Arg& a : c.args) a = raw_arg(c.army);
        }
        mine.push_back(c);
    }
    if (g_net && raw_rand() % 40 == 0) {   // a chat line of any bytes (the other machine keeps the printable ones)
        std::string t(1 + raw_rand() % CHAT_MAX, '\0');
        for (char& ch : t) ch = static_cast<char>(raw_rand());
        g_chat_out.push_back(t);
    }
}

// ---- the test commands (LOCOFIX_MP_FUZZ) ----
unsigned g_fuzz = 0, g_fuzz_next = 0, g_fuzz_period = 120;
unsigned fuzz_rand() { g_fuzz = g_fuzz * 1103515245u + 12345u; return (g_fuzz >> 8) & 0xffffff; }
// LOCOFIX_MP_CHEATTEST=1 (tests): the fuzzer orders the other side's trains, factories and selection, as a changed game
// could - owned() must leave every such command out, on both machines alike.
// LOCOFIX_MP_EVILTEST=1 (tests): besides the fuzzer's orders, a command a hostile game could send - put into the packet
// as it is, past enqueue: raw addresses, indices out of their arrays (negative too), NaN, an engine's command on a
// factory, unknown types and acts, too many arguments, a car of another train, the other side's unit selected. Every
// one must be left out (REJECT) or not decode (SKIP), alike on both machines, and nothing may crash.
// =2: one packet for a turn far ahead (the match must end: "out of turn"); =3: a Hello whose texts have no end;
// =4: one packet with more commands than a turn takes (the match must end); =7: from turn 50 on only chat lines, one
// a second, and no turn's packet (the other side must end after 60 s: chat does not keep a match alive); =8: the
// same with the lines sent as fast as they go, so the other side's socket always has one waiting (it must still end
// after 60 s).
int evil_test() {
    static int mode = -1;
    if (mode < 0) { char v[16] = {}; mode = GetEnvironmentVariableA("LOCOFIX_MP_EVILTEST", v, sizeof v) && v[0] ? v[0] - '0' : 0; }
    return mode;
}
// LOCOFIX_MP_EVILTEST=6[,<step>]: the step of its desync (200 when not given)
unsigned evil_step() {
    static unsigned at_step = 0;
    if (!at_step) {
        char v[16] = {};
        GetEnvironmentVariableA("LOCOFIX_MP_EVILTEST", v, sizeof v);
        const char* c = std::strchr(v, ',');
        at_step = c && std::atoi(c + 1) > 0 ? static_cast<unsigned>(std::atoi(c + 1)) : 200;
    }
    return at_step;
}
unsigned g_evil_sent = 0;
void evil_command(const std::vector<void*>& engines, const std::vector<void*>& depots, const std::vector<void*>& targets,
                  void* own_other) {
    if (evil_test() != 1) return;
    Command c = {};
    c.army = static_cast<uint8_t>(g_army);
    auto id = [](void* o) -> Arg { auto it = g_id_of.find(o); return it != g_id_of.end() ? Arg{OBJ, it->second} : Arg{RAW, 0}; };
    void* e = engines.empty() ? nullptr : engines[fuzz_rand() % engines.size()];
    void* d = depots.empty() ? nullptr : depots[fuzz_rand() % depots.size()];
    void* any = targets.empty() ? nullptr : targets[fuzz_rand() % targets.size()];
    const float nan = std::numeric_limits<float>::quiet_NaN();
    uint32_t nanbits; std::memcpy(&nanbits, &nan, 4);
    switch (fuzz_rand() % 20) {
    case 0: c.type = static_cast<uint8_t>(20 + fuzz_rand() % 200); c.self = id(e); break;                 // unknown type
    case 1: c.type = C_MOVE; c.self = {RAW, 0x00400000u + (fuzz_rand() & 0xfff0)}; c.nargs = 5; break;   // a raw address as the object
    case 2: c.type = C_DEPO_PAUSE; c.self = id(d); c.nargs = 1; c.args[0] = {RAW, 0xffffffffu}; break;    // index -1
    case 3: c.type = C_DEPO_DOWN; c.self = id(d); c.nargs = 1; c.args[0] = {RAW, 0x80000000u}; break;     // index far below
    case 4: c.type = C_MOVE; c.self = id(e); c.nargs = 5; c.args[0] = {RAW, nanbits}; c.args[1] = {RAW, nanbits}; break;   // NaN
    case 5: c.type = C_MOVE; c.self = id(d); c.nargs = 5; break;                                           // an engine's method on a factory
    case 6: c.type = C_ACTION; c.self = id(e); c.nargs = 4; c.args[0] = {RAW, 85}; c.args[1] = {RAW, 1000000}; break;   // an act the input never gives
    case 7: c.type = C_ACTION; c.self = id(e); c.nargs = 4; c.args[0] = {RAW, 32}; c.args[1] = {RAW, 0x00475000}; break;   // a raw target
    case 8: c.type = C_SETCMD; c.self = id(e); c.nargs = 4; c.args[1] = {RAW, 0x0047a000}; break;          // a raw goal
    case 9: c.type = C_CLEAR; c.self = id(e); c.nargs = 7; break;                                          // too many arguments
    case 10: c.type = C_MOVE; c.self = id(e); c.nargs = 5; c.args[0] = {DOT, 0xfffffff0u}; break;         // a rail point far out
    case 11: c.type = C_DETACH; c.self = id(e); c.nargs = 1; c.args[0] = id(any); break;                    // a car of any train
    case 12: c.type = C_FLAGMAN; c.self = {PLAYER, static_cast<uint32_t>(g_army)}; c.nargs = 1; c.args[0] = id(any); break;   // any unit selected
    case 14: c.type = C_SPEED; c.self = {OBJ, 0}; break;                                                   // C_SPEED with an object that is none
    case 15: c.type = C_SPEED; c.self = id(e); c.nargs = 1; c.args[0] = {RAW, 0x41200000}; break;          // C_SPEED (10.0)
    case 16: c.type = C_SETCMD; c.self = id(e); c.nargs = 4; c.args[0] = {RAW, 0x1a}; c.args[1] = id(d); break;   // link with a factory as the goal
    case 17: c.type = C_SETCMD; c.self = id(e); c.nargs = 4; c.args[0] = {RAW, 0x11c}; c.args[1] = id(any); break;   // a command the input never gives
    case 18: c.type = fuzz_rand() % 2 ? C_KILL : C_CLEAR; c.self = id(own_other); break;                   // the end of an own object that is no unit
    case 19: c.type = C_DEPO_PAUSE; c.self = id(e); c.nargs = 1; c.args[0] = {RAW, 0}; break;              // a factory's method on an engine
    case 13: c.type = C_DEPO_REPLACE; c.self = id(d); c.nargs = 2; c.args[0] = {RAW, 0}; c.args[1] = {RAW, 9999}; break;   // a vehicle not on the list
    }
    g_pending.push_back(c);
    ++g_evil_sent;
}

int fuzz_army() {
    static int cheat = -1;
    if (cheat < 0) { char v[4] = {}; cheat = GetEnvironmentVariableA("LOCOFIX_MP_CHEATTEST", v, sizeof v) && v[0] == '1'; }
    return cheat ? 1 - g_army : g_army;
}
void fuzz(unsigned step) {
    if (!g_fuzz || step < g_fuzz_next) return;
    g_fuzz_next = step + 1 + fuzz_rand() % (2 * g_fuzz_period);
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    uint8_t* w = world();
    if (!map || !w) return;
    std::vector<void*> engines, depots, targets;
    void* own_other = nullptr;   // an object of this army that is neither a train nor a factory (EVILTEST)
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
        void* u = units[i];
        void* vid = u ? at<void*>(u, O_VID) : nullptr;
        if (!vid || !g_id_of.count(u)) continue;
        const int cls = at<int>(vid, 0x10);
        const int army = static_cast<int>((at<uint32_t>(u, O_FLAGS) >> 10) & 3);
        if (army == fuzz_army() && cls == 21) engines.push_back(u);
        if (army == fuzz_army() && cls == 24) depots.push_back(u);
        if (cls == 2 || cls == 3 || cls == 21 || cls == 24) targets.push_back(u);
        if (army == g_army && cls != 21 && cls != 24 && !own_other) own_other = u;
    }
    if (evil_test()) evil_command(engines, depots, targets, own_other);
    const unsigned action = fuzz_rand() % 7;
    const bool before = g_executing;
    g_executing = true;   // enqueue only (encode needs the world)
    if (action <= 2 && !engines.empty()) {
        void* e = engines[fuzz_rand() % engines.size()];
        if (action == 0) {
            const float x = static_cast<float>(fuzz_rand() % static_cast<unsigned>(at<float>(w, 0x28) > 1 ? at<float>(w, 0x28) : 1));
            const float y = static_cast<float>(fuzz_rand() % static_cast<unsigned>(at<float>(w, 0x2c) > 1 ? at<float>(w, 0x2c) : 1));
            const float z = 0.0f;
            uint32_t xi, yi, zi;
            std::memcpy(&xi, &x, 4); std::memcpy(&yi, &y, 4); std::memcpy(&zi, &z, 4);
            enqueue(C_CLEAR, e, {});
            enqueue(C_MOVE, e, {xi, yi, zi, 0, 1});
        } else if (action == 1 && !targets.empty()) {
            void* t = targets[fuzz_rand() % targets.size()];
            const uint32_t acts[3] = {32, 150, 151};
            uint32_t act = acts[fuzz_rand() % 3];
            if (class_of(t) != CLASS_TRAIN) act = 32;   // as the input: the link and the clash only with a train
            if (t != e) enqueue(C_ACTION, e, {act, reinterpret_cast<uint32_t>(t), 0, 0});
        } else {
            enqueue(C_SETCMD, e, {0, 0, 0, 0});
        }
    } else if (action == 3 && !depots.empty()) {
        void* d = depots[fuzz_rand() % depots.size()];
        const int n = at<int>(d, 0x90 + 0x04);
        const short* items = at<short*>(d, 0x90 + 0x0c);
        if (n > 0 && items) enqueue(C_ACTION, d, {35, static_cast<uint32_t>(items[fuzz_rand() % static_cast<unsigned>(n)]), 0, 0});
    } else if (action == 6 && !engines.empty()) {   // R: to the nearest repair point of the train's own army
        enqueue(C_REPAIR, engines[fuzz_rand() % engines.size()], {});
    } else if (action == 4 && !depots.empty()) {
        void* d = depots[fuzz_rand() % depots.size()];
        if (at<int>(d, 0x494) > 0) enqueue(C_DEPO_PAUSE, d, {fuzz_rand() % static_cast<unsigned>(at<int>(d, 0x494))});
    } else if (!targets.empty()) {
        std::vector<void*> own;
        for (void* t : targets)   // as the input (Player_CanSelect): a train or a factory
            if (static_cast<int>(army_of(t)) == fuzz_army() && (class_of(t) == CLASS_TRAIN || nvid_of(t) == VID_FACTORY)) own.push_back(t);
        void* player = at<void*>(w, WORLD_PLAYERS + 4 * g_army);
        if (!own.empty() && player) enqueue(C_FLAGMAN, player, {reinterpret_cast<uint32_t>(own[fuzz_rand() % own.size()])});
    }
    g_executing = before;
}

// LOCOFIX_MP_STRESS=<seed>[,<most a turn>] (tests): the engine behind the checks. Every turn up to MAX_TURN_COMMANDS
// commands (the second number, 64 when not given) of every type, each of the shape owned() lets through - as a changed
// game that keeps to the protocol would send, far faster than a hand gives them: moves to the map's edges and
// beyond (the margin, any height), mines and patrols at any rail point, attacks on any numbered object, links and
// clashes with any train, cars detached, every queue function of the factories, selections, bar slots, fire,
// behaviour, repair and, seldom, the end of a unit or a train. A part of the objects is taken by number (some are
// gone: SKIP). The commands go into the packet as they are, past the input's hooks. Without a network (--mp-army
// alone) one game gives both armies' commands. What is looked for: an exception (LocoFix.log), the engine's own
// error log, a hang, and in a pair a desync.
unsigned g_stress = 0, g_stress_most = MAX_TURN_COMMANDS;
unsigned stress_rand() { g_stress = g_stress * 1103515245u + 12345u; return (g_stress >> 8) & 0xffffff; }
uint32_t float_bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
float stress_coord(float size, float margin) {
    switch (stress_rand() % 8) {
    case 0: return -margin;
    case 1: return size + margin;
    case 2: return 0.0f;
    case 3: return size;
    case 4: return -margin + static_cast<float>(stress_rand() % static_cast<unsigned>(size + 2 * margin + 1));
    case 5: return static_cast<float>(stress_rand() % 1000) / 7.0f - 3.0f;   // near an edge, not whole
    default: return static_cast<float>(stress_rand() % static_cast<unsigned>(size > 1 ? size : 1));
    }
}
void stress(unsigned step) {
    if (!g_stress || step % TURN_STEPS != 0) return;
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    uint8_t* w = world();
    if (!map || !w) return;
    const unsigned mode = stress_rand() % 8;   // a full turn half of the time, a quiet one sometimes
    unsigned count = mode < 4 ? g_stress_most : mode < 7 ? stress_rand() % (g_stress_most + 1) : 0;
    if (g_pending.size() >= MAX_TURN_COMMANDS) return;
    if (count > MAX_TURN_COMMANDS - g_pending.size()) count = MAX_TURN_COMMANDS - static_cast<unsigned>(g_pending.size());
    if (!count) return;
    std::vector<void*> engines[2], depots[2], trains, units;
    void* const* list = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; list && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
        void* u = list[i];
        if (!u || !at<void*>(u, O_VID) || !g_id_of.count(u)) continue;
        units.push_back(u);
        const uint32_t army = army_of(u);
        if (is_train(u)) { trains.push_back(u); if (army < 2) engines[army].push_back(u); }
        if (is_factory(u) && army < 2) depots[army].push_back(u);
    }
    const float map_w = at<float>(w, 0x28), map_h = at<float>(w, 0x2c), margin = 2000.0f;
    const int dots = at<int>(reinterpret_cast<uint8_t*>(G_RAIL_MAP), 0x10 + 0x04);
    auto id = [](void* o) -> Arg { auto it = g_id_of.find(o); return it != g_id_of.end() ? Arg{OBJ, it->second} : Arg{RAW, 0}; };
    auto pick = [](const std::vector<void*>& v) -> void* { return v.empty() ? nullptr : v[stress_rand() % v.size()]; };
    auto any_object = [&]() -> Arg {   // a unit of the map, or any number given so far (a shell, a wreck, one long gone)
        if (stress_rand() % 3 == 0 && g_next_id > 1) return {OBJ, 1 + stress_rand() % (g_next_id - 1)};
        return id(pick(units));
    };
    auto dot = [&]() -> Arg { return dots > 0 && stress_rand() % 8 ? Arg{DOT, stress_rand() % static_cast<unsigned>(dots)} : Arg{RAW, 0}; };
    auto raw = [](uint32_t v) -> Arg { return {RAW, v}; };
    for (unsigned k = 0; k < count; ++k) {
        const int army = g_net ? g_army : static_cast<int>(stress_rand() & 1);
        void* e = pick(engines[army]);
        void* d = pick(depots[army]);
        Command c = {};
        c.army = static_cast<uint8_t>(army);
        const unsigned r = stress_rand() % 1000;
        if (r < 170 && e) {   // a move, with the commands cleared first as the input does (not always)
            if (stress_rand() % 4) { Command clear = {}; clear.type = C_CLEAR; clear.army = c.army; clear.self = id(e); g_pending.push_back(clear); }
            const float z = stress_rand() % 4 == 0 ? (stress_rand() % 2 ? 10000.0f : -10000.0f) : stress_rand() % 4 == 1 ? static_cast<float>(stress_rand() % 20000) - 10000.0f : 0.0f;
            c.type = C_MOVE; c.self = id(e); c.nargs = 5;
            c.args[0] = raw(float_bits(stress_coord(map_w, margin))); c.args[1] = raw(float_bits(stress_coord(map_h, margin)));
            c.args[2] = raw(float_bits(z)); c.args[3] = raw(0); c.args[4] = raw(stress_rand() & 1);
        } else if (r < 270 && e) {   // stop, mine, patrol
            const uint32_t cmds[3] = {0, 0x18, 0x19};
            c.type = C_SETCMD; c.self = id(e); c.nargs = 4; c.args[0] = raw(cmds[stress_rand() % 3]); c.args[1] = raw(0);
            if (c.args[0].v) { c.args[2] = dot(); c.args[3] = dot(); } else { c.args[2] = raw(0); c.args[3] = raw(0); }
        } else if (r < 400 && e) {   // attack anything
            c.type = C_ACTION; c.self = id(e); c.nargs = 4; c.args[0] = raw(32); c.args[1] = any_object(); c.args[2] = raw(0); c.args[3] = raw(0);
        } else if (r < 470 && e) {   // link / clash with any train (its own cars too)
            c.type = C_ACTION; c.self = id(e); c.nargs = 4; c.args[0] = raw(stress_rand() & 1 ? 150 : 151); c.args[1] = id(pick(trains));
            c.args[2] = raw(0); c.args[3] = raw(0);
        } else if (r < 530 && e) {   // attack a place
            c.type = C_ACTION; c.self = id(e); c.nargs = 4; c.args[0] = raw(37);
            c.args[1] = raw(stress_rand() % static_cast<unsigned>(map_w + margin)); c.args[2] = raw(stress_rand() % static_cast<unsigned>(map_h + margin));
            c.args[3] = raw(0);
        } else if (r < 560) {   // the salute of anything
            c.type = C_ACTION; c.self = any_object(); c.nargs = 4; c.args[0] = raw(9);
        } else if (r < 620 && e) {   // a car of this train detached
            std::vector<void*> cars;
            for (size_t link : {size_t(0xa4), size_t(0xa8)})
                for (void* p = e; p && cars.size() < 64; p = at<void*>(p, link)) cars.push_back(p);
            c.type = C_DETACH; c.self = id(e); c.nargs = 1; c.args[0] = id(cars[stress_rand() % cars.size()]);
        } else if (r < 720 && d) {   // build
            const int n = at<int>(d, 0x94);
            const short* items = at<short*>(d, 0x9c);
            if (n <= 0 || !items) continue;
            c.type = C_ACTION; c.self = id(d); c.nargs = 4; c.args[0] = raw(35);
            c.args[1] = raw(static_cast<uint16_t>(items[stress_rand() % static_cast<unsigned>(n)]));
        } else if (r < 820 && d) {   // the queue: remove, pause, up, down, replace (an index of now; the queue may be shorter by then)
            const int queue = at<int>(d, 0x494);
            if (queue <= 0) continue;
            const Type types[5] = {C_DEPO_REMOVE, C_DEPO_PAUSE, C_DEPO_UP, C_DEPO_DOWN, C_DEPO_REPLACE};
            c.type = types[stress_rand() % 5]; c.self = id(d); c.nargs = 1; c.args[0] = raw(stress_rand() % static_cast<unsigned>(queue));
            if (c.type == C_DEPO_REPLACE) {
                const int n = at<int>(d, 0x94);
                const short* items = at<short*>(d, 0x9c);
                if (n <= 0 || !items) continue;
                c.nargs = 2; c.args[1] = raw(static_cast<uint16_t>(items[stress_rand() % static_cast<unsigned>(n)]));
            }
        } else if (r < 870) {   // a selection, or none
            void* u = stress_rand() % 3 ? e : d;
            c.type = C_FLAGMAN; c.self = {PLAYER, static_cast<uint32_t>(army)}; c.nargs = 1; c.args[0] = u && stress_rand() % 8 ? id(u) : raw(0);
        } else if (r < 900 && e) {
            c.type = C_BARSLOT; c.self = {PLAYER, static_cast<uint32_t>(army)}; c.nargs = 2; c.args[0] = id(e); c.args[1] = raw(stress_rand() % 10);
        } else if (r < 990 && (e || d)) {   // fire, behaviour, repair, the commands cleared
            const Type types[4] = {C_FIRE, C_REPAIR, C_BEHAVE, C_CLEAR};
            c.type = types[stress_rand() % 4];
            c.self = id(c.type == C_FIRE || c.type == C_REPAIR || !d || stress_rand() % 2 ? e : d);
            if (c.self.tag != OBJ) continue;
        } else if (r >= 997 && stress_rand() % 100 == 0 && (e || d)) {   // seldom (3 in 100000): the end of a unit or of a train
            c.type = stress_rand() % 2 && e ? C_TRAIN_DEATH : C_KILL;
            c.self = id(c.type == C_TRAIN_DEATH || !d || stress_rand() % 4 ? e : d);
            if (c.self.tag != OBJ) continue;
        } else {
            continue;
        }
        if (g_pending.size() < 2 * MAX_TURN_COMMANDS) g_pending.push_back(c);
    }
}

// LOCOFIX_MP_SELFTEST=1 (tests): at step 100 the local player's Player_CanSelect (0x432360) on a train of each army
// is written to the log - the interface's "the player is army 0" made the local army's.
bool g_selftest = false;
void selftest(unsigned step) {
    if (!g_selftest || step != 100) return;
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    uint8_t* w = world();
    if (!map || !w) return;
    void* player = at<void*>(w, WORLD_PLAYERS + 4 * g_army);
    void* trains[2] = {};
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
        void* u = units[i];
        void* vid = u ? at<void*>(u, O_VID) : nullptr;
        const int army = u ? static_cast<int>((at<uint32_t>(u, O_FLAGS) >> 10) & 3) : -1;
        if (vid && at<int>(vid, 0x10) == 21 && army < 2 && !trains[army]) trains[army] = u;
    }
    using CanSelect_t = int(__fastcall*)(void*, void*, void*);
    for (int a = 0; a < 2; ++a)
        if (g_log && player && trains[a])
            std::fprintf(g_log, "SELFTEST local army %d: CanSelect(train of army %d) = %d\n", g_army, a,
                         reinterpret_cast<CanSelect_t>(0x432360)(player, nullptr, trains[a]));
}

// LOCOFIX_MP_KILL=<army>,<step> (tests, on both machines): every unit, building and factory of the army is damaged
// beyond its hit points (ACT_DAMAGE) at the start of that step and every 50 steps after it (cars coupled to
// others outlive the first time) - the end of a match without playing one out.
int g_kill_army = -1;
unsigned g_kill_step = 0;
void kill_army(unsigned step) {
    if (g_kill_army < 0 || step < g_kill_step || (step - g_kill_step) % 50 != 0) return;   // again every 50 steps
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return;
    std::vector<void*> victims;
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i)
        if (units[i] && static_cast<int>((at<uint32_t>(units[i], O_FLAGS) >> 10) & 3) == g_kill_army) victims.push_back(units[i]);
    g_executing = true;
    for (void* u : victims)   // ACT_DAMAGE (85: amount, attacker, 0) beyond any hit points
        if (F4 f = action_of(u)) f(u, nullptr, 85, 1000000, 0, 0);
    g_executing = false;
    if (g_log) std::fprintf(g_log, "KILL step %u army %d: %zu objects\n", step, g_kill_army, victims.size());
}

// The factories' build lists the same for both armies: a map's enemy factory has none of its own (army 1's AI builds
// from the script's queue, ACT_ADD_ITEM is never needed), so in PvP every factory (VID 102) of army 0 or 1 gets the
// units of every such factory's list it lacks, in the order they are first met (the objects' order, the same on both
// machines). At step 0, after its hash, through the factory's Action (ACT_ADD_ITEM 54), as a script would.
void share_build_lists() {
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return;
    std::vector<void*> factories;
    std::vector<short> all;
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i) {
        void* u = units[i];
        void* vid = u ? at<void*>(u, O_VID) : nullptr;
        if (!vid || at<int>(vid, 0x04) != 102 || ((at<uint32_t>(u, O_FLAGS) >> 10) & 3) > 1) continue;
        factories.push_back(u);
        const int n = at<int>(u, 0x94);
        const short* items = at<short*>(u, 0x9c);
        for (int k = 0; items && k < n; ++k)
            if (std::find(all.begin(), all.end(), items[k]) == all.end()) all.push_back(items[k]);
    }
    int added = 0;
    g_executing = true;
    for (void* f : factories)
        for (short item : all) {
            const int n = at<int>(f, 0x94);
            const short* items = at<short*>(f, 0x9c);
            if (items && std::find(items, items + n, item) != items + n) continue;
            if (F4 act = action_of(f)) { act(f, nullptr, 54, static_cast<uint32_t>(item), 0, 0); ++added; }
        }
    g_executing = false;
    if (g_log) std::fprintf(g_log, "BUILD LISTS %zu factories, %zu units, %d added\n", factories.size(), all.size(), added);
    patch::log("mp: the factories' build lists shared - %zu factories of armies 0 and 1, %zu units, %d added",
               factories.size(), all.size(), added);
}

// LOCOFIX_MP_DEPOTEST=<step>@<x>,<y>:<what>[;...] (test mode, LOCOFIX_TEST=1; the same on both machines): at that
// step the factory (VID 102) nearest the point, within 64 px: k destroyed (ACT_DAMAGE beyond its hit points), a<n>
// made army n's (ACT_SET_ARMY: the engine's capture, its event and message), l<nvid> that unit added to its build
// list (ACT_ADD_ITEM). Every factory's place, army and build list goes to mp.txt (DEPOS) at those steps and every 512
// steps while it is set - so a rig run shows that a factory reborn from its ruin has its own list again
// (docs/dev/lockstep-design.md section 8).
struct DepoAct { unsigned step; int x, y; char what; int value; };
std::vector<DepoAct> g_depo_acts;
constexpr int DEPO_NEAR = 64, ACT_ADD_ITEM = 54, ACT_SET_ARMY = 97, ACT_DAMAGE = 85;

void depo_test_parse(const char* text) {
    for (const char* p = text; *p;) {
        DepoAct a = {};
        char what = 0;
        int used = 0;
        if (std::sscanf(p, "%u@%d,%d:%c%d%n", &a.step, &a.x, &a.y, &what, &a.value, &used) >= 4 && used > 0 &&
            (what == 'k' || what == 'a' || what == 'l')) {
            a.what = what;
            g_depo_acts.push_back(a);
        } else if (std::sscanf(p, "%u@%d,%d:k%n", &a.step, &a.x, &a.y, &used) == 3 && used > 0) {
            a.what = 'k';
            g_depo_acts.push_back(a);
        }
        const char* next = std::strchr(p, ';');
        if (!next) break;
        p = next + 1;
    }
}

void depo_test(unsigned step) {
    if (g_depo_acts.empty()) return;
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return;
    std::vector<void*> factories;
    void* const* units = *reinterpret_cast<void* const* const*>(map + 0x40);
    for (int i = 0; units && i < *reinterpret_cast<const int*>(map + 0x38); ++i)
        if (units[i] && is_factory(units[i])) factories.push_back(units[i]);
    bool list = step % 512 == 0;
    for (const DepoAct& a : g_depo_acts) {
        if (a.step != step) continue;
        list = true;
        void* best = nullptr;
        float best_d = static_cast<float>(DEPO_NEAR * DEPO_NEAR) + 1.0f;
        for (void* f : factories) {
            const float dx = at<float>(f, 0x30) - static_cast<float>(a.x), dy = at<float>(f, 0x34) - static_cast<float>(a.y);
            if (dx * dx + dy * dy < best_d) { best_d = dx * dx + dy * dy; best = f; }
        }
        F4 act = best ? action_of(best) : nullptr;
        if (g_log) std::fprintf(g_log, "DEPOTEST step %u at %d,%d: %c%d %s\n", step, a.x, a.y, a.what, a.value,
                                act ? "done" : "no factory there");
        if (!act) continue;
        g_executing = true;
        if (a.what == 'k') act(best, nullptr, ACT_DAMAGE, 1000000, 0, 0);
        else if (a.what == 'a') act(best, nullptr, ACT_SET_ARMY, static_cast<uint32_t>(a.value & 3), 0, 0);
        else act(best, nullptr, ACT_ADD_ITEM, static_cast<uint32_t>(a.value), 0, 0);
        g_executing = false;
    }
    if (!list || !g_log) return;
    for (void* f : factories) {
        std::fprintf(g_log, "DEPOS step %u: %d,%d a%u alive %d list", step, static_cast<int>(at<float>(f, 0x30)),
                     static_cast<int>(at<float>(f, 0x34)), army_of(f), at<int>(f, O_ANIMATION) >= ANI_DEATH ? 0 : 1);
        const int n = at<int>(f, 0x94);
        const short* items = at<short*>(f, 0x9c);
        for (int k = 0; items && k < n && k < 64; ++k) std::fprintf(g_log, " %d", items[k]);
        std::fprintf(g_log, "\n");
    }
}

// ---- the pause (docs/dev/lockstep-design.md section 14) ----
// The rules are mp_pause.h's; here the commands go to them in their turns, and what they decide is done: the match
// held (g_mp_held: the objects' updates and the map's logic left out, World_Pause's clock) or let go on, at the same
// step on both machines.
mp_pause::State g_pause;
std::vector<Command> g_kept;    // commands sent before the hold began, which came to their turn in it: run at its end
bool g_menu_said = false;       // this machine's Esc menu as last told the other (C_PAUSE MENU_OPEN / MENU_CLOSED)
unsigned g_held_turn = 0;       // the turn the hold began (the log)
int g_note = 0;                 // the line of a moment (NOTE_*) and since when
DWORD g_note_at = 0;
constexpr DWORD NOTE_MS = 3000;
constexpr uintptr_t WORLD_PAUSE = 0x41fc20, WORLD_RESUME = 0x41fc40, G_SOUND = 0x5d3a54, STOP_SFX = 0x444740;
constexpr uint32_t WORLD_PAUSED = 0x10;

void pause_note(int which) {
    g_note = which;
    g_note_at = GetTickCount();
}

// A C_PAUSE of this machine's into the next turn's packet: P, or its menu opened or closed.
void pause_command(uint32_t value) {
    Command c = {};
    c.type = C_PAUSE;
    c.army = static_cast<uint8_t>(g_army);
    c.nargs = 1;
    c.args[0] = Arg(RAW, value);
    g_pending.push_back(c);
    if (g_log) std::fprintf(g_log, "I %u a%d pause\n", det_step(), g_army);   // the value: its Q line
}

bool in_level() {
    uint8_t* w = world();
    return w && !(at<uint32_t>(w, WORLD_FLAGS) & 0x20);
}

// mp_wndproc's P. What it will mean is decided in its turn; only an ask of this army that would not be taken yet
// (after a lapse or a withdrawal) is said here at once, and P during the count to go on does nothing.
void pause_key() {
    if (!g_on || !g_net || g_match_over || !in_level()) return;
    const unsigned turn = det_step() / TURN_STEPS;
    if (g_pause.consent == mp_pause::COUNTING) return;
    const int me = g_army;   // the player's index in the pause's rules: its army
    if (g_pause.consent == mp_pause::NONE && g_pause.player(me) && !g_pause.asking[me] && !g_pause.other_asks(me) &&
        turn < g_pause.cool_until[me]) {
        pause_note(NOTE_TOO_SOON);
        return;
    }
    pause_command(mp_pause::PRESS);
}

// mp_step, each step: this machine's Esc menu opened or closed - a command for the pause's rules. (The menu does not
// darken the map in a match: menutact.lgc leaves the light alone, lockstep-design.md section 8.)
void watch_menu() {
    const bool open = menu_open();
    if (!g_net || g_match_over || open == g_menu_said) return;
    pause_command(open ? mp_pause::MENU_OPEN : mp_pause::MENU_CLOSED);
    g_menu_said = open;
}

void hold(bool on, unsigned turn, unsigned step) {
    uint8_t* w = world();
    if (!w) return;
    uint32_t& flags = at<uint32_t>(w, WORLD_FLAGS);
    using World_t = void(__fastcall*)(void* world, void* edx);
    if (on) {
        // World_Pause keeps the clock's time (g_pauseTime) and sets the flag, which goes again at once: the clock runs
        // on for the menu's delays and is put back by World_Resume at the end
        if (!(flags & WORLD_PAUSED)) {
            reinterpret_cast<World_t>(WORLD_PAUSE)(w, nullptr);
            flags &= ~WORLD_PAUSED;
        }
        g_mp_held = 1;
        g_held_turn = turn;
        if (void* sound = *reinterpret_cast<void**>(G_SOUND))   // the world's sounds stop (view: this machine's own)
            reinterpret_cast<void(__fastcall*)(void*, void*, int)>(STOP_SFX)(sound, nullptr, -1);
        if (g_log) std::fprintf(g_log, "PAUSE held turn %u step %u (%s)\n", turn, step,
                                g_pause.consent != mp_pause::NONE ? "consent" : "menus");
        patch::log("mp: the match is paused at step %u", step);
        return;
    }
    flags |= WORLD_PAUSED;
    reinterpret_cast<World_t>(WORLD_RESUME)(w, nullptr);   // the clock and every object's time back, the flag off
    g_mp_held = 0;
    if (g_log) std::fprintf(g_log, "PAUSE go on turn %u step %u after %u turns, %zu commands kept\n", turn, step,
                            turn - g_held_turn, g_kept.size());
    patch::log("mp: the match goes on at step %u", step);
    std::vector<Command> kept;
    kept.swap(g_kept);
    for (const Command& c : kept) execute(c, step);
}

// One C_PAUSE of a turn: checked as any command (untrusted: the other machine's), then the rules.
void pause_run(const Command& c, unsigned turn, unsigned step) {
    const bool ok = g_pause.player(c.army) && c.self.tag == RAW && c.self.v == 0 && c.nargs == 1 && c.args[0].tag == RAW &&
                    mp_pause::valid(c.args[0].v);
    if (!ok || g_match_over) {
        if (log_left_out()) log_command("REJECT", step, c, ok ? "the match is decided" : nullptr);
        return;
    }
    static const char* const EVENTS[] = {"ask", "agreed", "withdrawn", "too soon", "count", "ignored", "menu"};
    log_command("X", step, c);   // run by the rules on every machine, as any command (its X line: mp-test's summary)
    const mp_pause::Event e = g_pause.command(c.army, c.args[0].v, turn);
    if (g_log) std::fprintf(g_log, "PAUSE %s a%u value %u turn %u step %u\n", EVENTS[e], c.army, c.args[0].v, turn, step);
}

// A turn's commands with the pause's rules (mp_step): the asks' lapse, the commands in their order, then the hold
// begun or ended. Run for every turn, with commands or not.
void run_turn(unsigned turn, unsigned step, std::vector<Command>* cmds) {
    if (!g_match_over) {
        const unsigned lapsed = g_pause.tick(turn);
        for (int p = 0; p < g_pause.players && p < mp_pause::MAX_PLAYERS; ++p)
            if ((lapsed >> p) & 1u) {
                if (g_log) std::fprintf(g_log, "PAUSE lapsed a%d turn %u\n", p, turn);
                if (p == g_army) pause_note(NOTE_LAPSED);
            }
    }
    if (cmds)
        for (const Command& c : *cmds) {
            if (c.type == C_PAUSE) { pause_run(c, turn, step); continue; }
            const unsigned sent = turn >= DELAY ? turn - DELAY : 0;
            const mp_pause::Fate f = g_pause.fate(sent, c.type == C_FLAGMAN || c.type == C_BARSLOT);
            if (f == mp_pause::RUN) execute(c, step);
            else if (f == mp_pause::KEEP) { g_kept.push_back(c); if (log_left_out()) log_command("KEEP", step, c, "sent before the pause: runs at its end"); }
            else if (log_left_out()) log_command("REJECT", step, c, "the match is paused");
        }
    if (!g_match_over)
        if (const int s = g_pause.settle(turn)) hold(s > 0, turn, step);
}

}  // namespace

// ---- the match held: the script's main and the objects' updates (section 14) ----
// GameWorld_Run's call of the script's main (0x4236fb, World_CallScript(-1)): while the match is held only MenuEnd()
// and MenuTact() run - the end screen and the Esc menu, this machine's own -, not the map's logic. Script functions
// are called by their symbol's index (Script_CallFunction), looked up once a level.
using CallScript_t = int(__fastcall*)(void* world, void* edx, int function, void* object, int arg);
constexpr uintptr_t WORLD_CALL_SCRIPT = 0x41f590, MAIN_SCRIPT_CALL = 0x4236fb, OBJECTS_BRANCH = 0x423afb;
int g_fn_menu_end = -2, g_fn_menu_tact = -2;   // -2: not looked up in this level yet

int script_function(uint8_t* w, const char* name) {
    const int count = at<int>(w, 0x14c + 0x14);
    uint8_t* symbols = at<uint8_t*>(w, 0x14c + 0x1c);
    for (int i = 0; symbols && i < count; ++i) {
        uint8_t* s = symbols + i * 0x18;
        const char* n = at<const char*>(s, 0x00);
        if (at<uint8_t>(s, 0x04) == 3 && n && std::strcmp(n, name) == 0) return i;
    }
    return -1;
}

int __fastcall mp_main_script(void* w, void* edx, int function, void* object, int arg) {
    const auto call = reinterpret_cast<CallScript_t>(WORLD_CALL_SCRIPT);
    if (!g_mp_held || function != -1) return call(w, edx, function, object, arg);
    uint8_t* world_ = static_cast<uint8_t*>(w);
    if (g_fn_menu_end == -2) {
        g_fn_menu_end = script_function(world_, "MenuEnd");
        g_fn_menu_tact = script_function(world_, "MenuTact");
        if (g_fn_menu_end < 0 || g_fn_menu_tact < 0)
            patch::log("mp: the level's script has no MenuEnd or MenuTact - nothing of it runs while the match is paused");
    }
    if (g_fn_menu_end >= 0) call(w, nullptr, g_fn_menu_end, nullptr, 0);
    if (g_fn_menu_tact >= 0) call(w, nullptr, g_fn_menu_tact, nullptr, 0);
    return 0;
}

bool mp_world_held() { return g_mp_held != 0; }   // logic_side.cpp (the squall), rain.cpp (the drops)

// ---- the simulation's pace apart from the pictures (docs/dev/lockstep-design.md section 5) ----
// A step is 16 ms of game time and GameWorld_Run does one step and one picture, so the match went as fast as the
// slower machine drew (25-30 pictures a second here: the match at 40-50%). Here GameWorld_Run (GameWorld vtable
// slot 3, called by WinMain) is called as often as the wall clock asks for steps: the first call of a frame draws, up
// to MAX_STEPS - 1 more run without drawing (g_mp_skipdraw: the gate above makes them g_mp_nodraw - no scene, no
// minimap, no present, no wait). A step that starts a turn whose packet from the other machine is not here yet is
// left for the next frame, so the picture does not stand while the other machine catches up. The wall clock's debt
// is capped (MAX_STEPS steps): after a long stall the game goes on from there instead of rushing.
constexpr int MAX_STEPS = 4;
int g_turbo = 0;   // LOCOFIX_MP_TURBO=<n> (tests): n steps a picture, as fast as the machine runs them
int g_frame_add = 0;      // LOCOFIX_MP_FRAMEADD=<ms> (tests): each picture that much longer
bool g_old_pace = false;  // LOCOFIX_MP_OLDPACE=1 (tests): the wait counted as owed, as before
using Run_t = int(__fastcall*)(void* world, void* edx);
Run_t g_run_orig = nullptr;
int64_t g_qpf = 0, g_step_ticks = 0, g_last_frame = 0, g_debt = 0;
unsigned g_frames_drawn = 0, g_steps_run = 0;   // for the log: pictures and steps since the last line

// Without waiting: the packet of the turn the next step starts is here (or the next step starts no turn).
bool turn_ready() {
    if (g_lost) return false;   // the turn's own step makes the connection again (exchange)
    if (!g_net || g_sock == INVALID_SOCKET) return true;
    const unsigned step = det_next_step();
    if (step % TURN_STEPS != 0) return true;
    const unsigned turn = step / TURN_STEPS;
    if (turn < DELAY) return true;
    const lan_auth::Deadline by = turn_deadline(turn);
    while (g_received.find(turn - DELAY) == g_received.end()) {
        if (by.over() || !net_wait(0)) return false;   // a flood of chat lines does not hold the picture either
        if (!read_packet(turn, by)) return false;       // lost: the turn's own step makes the connection again (exchange)
    }
    return true;
}

int __fastcall run_steps(void* w, void* edx) {
    uint8_t* world = static_cast<uint8_t*>(w);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const int64_t now = t.QuadPart;
    if (!g_last_frame || (at<uint32_t>(world, WORLD_FLAGS) & 0x60) || g_match_over) {   // a level loads, or none runs
        g_last_frame = now;
        g_debt = 0;
        g_waited = 0;
        return g_run_orig(w, edx);
    }
    // the time since the last frame, less what this machine stood waiting for the other's turn packet: counted as
    // owed, that wait made the next picture run 2 steps, reach the next turn's edge early, wait again - and stay at
    // 2 steps a picture for the rest of the match. A stall of this machine itself still counts and is caught up.
    g_debt += now - g_last_frame - (g_old_pace ? 0 : g_waited);
    g_waited = 0;
    g_last_frame = now;
    int steps = static_cast<int>(g_debt / g_step_ticks);
    if (steps < 1) steps = 1;   // the frame limit (16 ms a picture) keeps a fast machine at one step a picture
    if (steps > MAX_STEPS) steps = MAX_STEPS;
    if (g_turbo) { steps = g_turbo; g_debt = 0; }   // LOCOFIX_MP_TURBO (tests): that many steps a picture, whatever the clock
    g_debt -= steps * g_step_ticks;
    if (g_debt > MAX_STEPS * g_step_ticks) g_debt = MAX_STEPS * g_step_ticks;
    if (g_debt < -g_step_ticks) g_debt = -g_step_ticks;
    int result = g_run_orig(w, edx);   // the picture, and its step
    int done = 1;
    for (; done < steps && result == 0; ++done) {
        if (at<uint32_t>(world, WORLD_FLAGS) & 0x60) break;   // a level to load: its own frames
        if (!turn_ready()) { ++g_frames_held; break; }        // the other machine is behind: the step waits for it
        g_mp_skipdraw = 1;
        result = g_run_orig(w, edx);
        g_mp_skipdraw = 0;
    }
    g_debt += (steps - done) * g_step_ticks;   // the steps left out are still owed
    if (g_debt > MAX_STEPS * g_step_ticks) g_debt = MAX_STEPS * g_step_ticks;
    ++g_frames_drawn;
    g_steps_run += done;
    if (g_frame_add > 0) Sleep(static_cast<DWORD>(g_frame_add));
    return result;
}

// The local player's HandleInput while this machine's Esc menu is open: left out (see install_mp).
using HandleInput_t = int(__fastcall*)(void* player, void* edx, void* mouse);
HandleInput_t g_handle_input = nullptr;
constexpr uintptr_t G_CURSOR = 0x4a9d44;     // g_cursor: the cursor sprite
constexpr uintptr_t CURSOR_SET = 0x4256b0;   // void __thiscall Cursor_SetCursor(Cursor*, int type): 0 the arrow
bool menu_open() { return det_script_int("MENU_STATE") != 0; }   // MENU_DISABLE (constants.lgc) is 0
int __fastcall HandleInput_mp(void* player, void* edx, void* mouse) {
    uint8_t* w = world();
    static bool menu_was_open = false;
    if (w && player == at<void*>(w, WORLD_PLAYERS + 4 * g_army)) {
        const bool open = menu_open();
        // The Esc menu opened: the cursor the map gave it (attack, move ...) back to the arrow - a single game does it
        // with the pause (script Pause: Cursor_SetCursor(g_cursor, 0)), which PvP has not; the map's input is left out
        // while the menu is open, so nothing sets it again until it closes.
        if (open && !menu_was_open)
            if (void* cursor = *reinterpret_cast<void**>(G_CURSOR))
                reinterpret_cast<void(__fastcall*)(void*, void*, int)>(CURSOR_SET)(cursor, nullptr, 0);
        menu_was_open = open;
        if (open) return 0;
    }
    return g_handle_input(player, edx, mouse);
}

// LOCOFIX_MP_NODRAWTEST=<step>,<count>,<mode> (tests): from that step for count steps the frame cannot be drawn on this
// machine - mode 1 the GDI mode (g_graphics flag 0x1), 2 the window not active (World flags 0x8 off), 3 the surfaces
// lost and not restored (lost_surfaces.cpp) - to see that the games stay the same.
void nodraw_test(unsigned step) {
    static int from = -2, count = 0, mode = 0;
    if (from == -2) {
        char v[64] = {};
        from = -1;
        if (GetEnvironmentVariableA("LOCOFIX_MP_NODRAWTEST", v, sizeof v)) std::sscanf(v, "%d,%d,%d", &from, &count, &mode);
    }
    if (from < 0) return;
    const bool in = step >= static_cast<unsigned>(from) && step < static_cast<unsigned>(from + count);
    uint8_t* g = *reinterpret_cast<uint8_t**>(0x4a9a14);
    uint8_t* w = world();
    if (mode == 1 && g) *g = static_cast<uint8_t>(in ? (*g | 1) : (*g & ~1));
    if (mode == 2 && w) at<uint32_t>(w, WORLD_FLAGS) = in ? (at<uint32_t>(w, WORLD_FLAGS) & ~8u) : (at<uint32_t>(w, WORLD_FLAGS) | 8u);
    if (mode == 3) g_mp_test_lost = in;
    if (step == static_cast<unsigned>(from) && g_log) std::fprintf(g_log, "NODRAWTEST mode %d from step %u for %d\n", mode, step, count);
}

// determinism.cpp's Level_Load start: the numbers and the turns begin again with the level.
void set_player_types() {   // the local player reads this machine's mouse; the other one is a "computer" (no input)
    uint8_t* w = world();
    if (!w) return;
    at<int>(w, WORLD_ARMY) = g_army;   // World.army: the local army the interface reads (mp_info_player, LocalArmy) - nothing set it before
    patch::log("mp: World.army set to %d at the level start (the local army)", g_army);
    for (int a = 0; a < 2; ++a)
        if (void* p = at<void*>(w, WORLD_PLAYERS + 4 * a)) at<int>(p, 0x08) = a == g_army ? 1 : 2;
}

void mp_level_start() {
    if (!g_on) return;
    set_player_types();
    g_id_of.clear();
    g_obj_of.clear();
    g_next_id = 1;
    g_pending.clear();
    g_turns.clear();
    // a level's turns count from 0: nothing of an earlier level's may stand for one of this level's (a level that
    // loads while the connection lives - the match then ends out of turn - must not take an old packet or hash)
    g_received.clear();
    g_mine_for.clear();
    g_hash_of.clear();
    g_sent.clear();
    g_recv_next = 0;
    g_speed = g_match_speed;
    g_match_over = false;
    g_over_turn = 0;
    g_left_out = 0;
    g_salutes.clear();   // an earlier level's units are gone (an address and a time may come again)
    // the pause's rules from the start
    g_pause = mp_pause::State();
    g_pause.players = 2;   // a match of two (the rules count per player)
    g_kept.clear();
    g_menu_said = false;
    g_mp_held = 0;
    g_note = 0;
    g_fn_menu_end = g_fn_menu_tact = -2;
}

void mp_dep_test(unsigned step);   // LOCOFIX_MP_DEPTEST, below

// A desync in a match of the menu: the two games no longer play the same match, and nothing can bring them together
// again (docs/dev/lockstep-design.md section 9). Each machine sees it at the same turn; once the step after it is in
// mp_det.txt, each writes the report and offers it the way the launcher's "Report a problem" does (report.cpp: a zip
// on the desktop, the question about GitHub's page for a new issue, its text filled in with the facts below), and the
// game ends - no way back to the menu, the player reads the message first.
void end_on_desync() {
    if (g_log) {
        std::fprintf(g_log, "END a desync at step %u: the report written\n", g_desync_end - 1);
        std::fflush(g_log);
    }
    det_flush();
    patch::log("mp: a desync at step %u - the report, then the game ends", g_desync_end - 1);
    const char* level = world() ? at<const char*>(world(), 0x14) : nullptr;
    char facts[400];
    std::snprintf(facts, sizeof facts,
                  "Multiplayer desync: this player %s\nMap: %s\nFirst desync: turn %u, step %u\n"
                  "Step hashes: this game %08x, the other player's %08x\n",
                  g_hosting ? "hosted (HOST GAME)" : "joined (JOIN GAME)", level ? level : "?", g_desync_turn, g_desync_step,
                  g_desync_mine, g_desync_theirs);
    const std::wstring ended = ui_wtext("MpDesync", "The two games of the match parted (a desync): they no longer show the "
                                        "same match, so it ends here, for both players.");
    char quiet[8] = {};   // LOCOFIX_MP_NOBOX=1: no message box (the tests run unattended)
    const bool ask = !GetEnvironmentVariableA("LOCOFIX_MP_NOBOX", quiet, sizeof quiet) || quiet[0] != '1';
    desync_report(g_hosting, facts, ended, ask);
    patch::log("mp: the game ends after the desync's message");
    ExitProcess(3);
}

// determinism.cpp's Game_Step wrapper, at the start of each step of a level (not while one loads), after the hash.
void mp_step(uint8_t* w) {
    if (!g_on || !w) return;
    const unsigned step = det_step();
    if (g_desync_end && step >= g_desync_end) end_on_desync();
    if (step == 400) {   // LOCOFIX_MP_HOLD=<ms> (tests): this side stands still once
        char hold[12] = {};
        if (GetEnvironmentVariableA("LOCOFIX_MP_HOLD", hold, sizeof hold) && std::atoi(hold) > 0) {
            if (g_log) { std::fprintf(g_log, "HOLD step %u: %d ms\n", step, std::atoi(hold)); std::fflush(g_log); }
            Sleep(static_cast<DWORD>(std::atoi(hold)));
        }
    }
    if (step == 100 && g_net) {   // LOCOFIX_MP_CHATTEST=1 (tests): a chat line as if typed, to see it kept out of a report
        char chat[8] = {};
        if (GetEnvironmentVariableA("LOCOFIX_MP_CHATTEST", chat, sizeof chat) && chat[0] == '1') {
            const std::string line = "zebra pineapple of army " + std::to_string(g_army);
            g_chat_out.push_back(line);
            chat_add(line, CHAT_MINE);
        }
    }
    if (evil_test() == 6 && step == evil_step())   // LOCOFIX_MP_EVILTEST=6[,<step>]: this side's money +1 - a desync
        if (void* player = at<void*>(w, WORLD_PLAYERS + 4 * g_army)) ++at<uint32_t>(player, 0x04);
    if (step == 0) { set_player_types(); share_build_lists(); }
    // the game speed stays the match's (the host's --mp-speed, 0.5-2.0, 1.0 when not
    // given): a change made by the keys (GameWorld_Run, after the input) is taken back - in PvP neither player changes
    // the pace of both during the match. (C_SPEED stays in the protocol, unused.)
    at<float>(w, WORLD_SPEED) = g_speed;
    if (g_log && step % 1024 == 0 && step) {
        LARGE_INTEGER f, t;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&t);
        static int64_t last = 0;   // the wall clock's time of these 1024 steps (none for the first line)
        const long long took = last ? (t.QuadPart - last) * 1000 / f.QuadPart : 0;
        last = t.QuadPart;
        std::fprintf(g_log, "PACE step %u: %u pictures, %u steps, %lld ms, waited %lld ms in %u turns (longest %lld ms), %u pictures held\n",
                     step, g_frames_drawn, g_steps_run, took, g_wait_sum * 1000 / f.QuadPart, g_wait_turns, g_wait_max * 1000 / f.QuadPart,
                     g_frames_held);
        g_frames_drawn = g_steps_run = g_wait_turns = g_frames_held = 0;
        g_wait_sum = g_wait_max = 0;
    }
    fuzz(step);
    stress(step);
    kill_army(step);
    depo_test(step);
    nodraw_test(step);
    selftest(step);
    mp_dep_test(step);
    watch_menu();   // this machine's Esc menu: a command when it opened or closed
    if (step % TURN_STEPS != 0) { at<float>(w, WORLD_SPEED) = g_speed; return; }
    const unsigned turn = step / TURN_STEPS;
    std::vector<Command> mine;   // this turn's: the first MAX_TURN_COMMANDS, the rest stays for the next turn
    if (g_pending.size() > MAX_TURN_COMMANDS) {
        mine.assign(g_pending.begin(), g_pending.begin() + MAX_TURN_COMMANDS);
        g_pending.erase(g_pending.begin(), g_pending.begin() + MAX_TURN_COMMANDS);
    } else {
        mine.swap(g_pending);
    }
    for (Command& c : mine) c.pad = 0;
    rawfuzz(mine);
    if (g_net) {
        // this turn's packet goes now with the commands for turn + DELAY; the one this turn waits for is the other
        // machine's of DELAY turns back, with its commands for this turn and its hash of that turn's first step
        exchange(turn, step, det_last_hash(), mine);
        g_mine_for[turn + DELAY] = mine;
        if (!g_match_over && det_script_int("pvp_result")) {
            g_match_over = true;
            g_over_turn = turn;
            if (g_log) std::fprintf(g_log, "OVER turn %u step %u result %d\n", turn, step, det_script_int("pvp_result"));
            patch::log("mp: the match is over at step %u (pvp_result %d)", step, det_script_int("pvp_result"));
        }
        if (turn >= DELAY) {
            const unsigned from = turn - DELAY, from_step = from * TURN_STEPS;
            auto& got = g_received[from];
            const uint32_t theirs = got.first, ours = g_hash_of[from];
            if (g_match_over && from >= g_over_turn) {
                // the end screens (Win / Loose, menuend.lgc) differ by design: nothing more to compare from the turn
                // that saw the end on (a turn's hash is of the step before it); the DELAY turns before it were played
                // before the end and are compared as any other
            } else if (theirs != ours) {
                ++g_desyncs;
                if (g_log) std::fprintf(g_log, "DESYNC turn %u step %u mine %08x theirs %08x\n", from, from_step, ours, theirs);
                patch::log("mp: DESYNC at step %u (mine %08x, theirs %08x)", from_step, ours, theirs);
                if (g_desyncs == 1) {   // the first one: every object and script variable of the next step, on both machines
                    g_desync_turn = from, g_desync_step = from_step, g_desync_mine = ours, g_desync_theirs = theirs;
                    det_request_dump(step + 1);
                    if (g_log) std::fprintf(g_log, "DUMP of step %u in logs\\mp_det.txt (compare it with the other machine's)\n", step + 1);
                }
                if (g_strict) fail("the two games parted");
                if (g_keyed && !g_desync_end) g_desync_end = step + 1;   // a match of the menu ends once that step is dumped
            } else if (g_log && from % 64 == 0) {
                std::fprintf(g_log, "T %u step %u hash %08x same\n", from, from_step, ours);
            }
            // both armies' commands for this turn, army 0's first
            const std::vector<Command> own = std::move(g_mine_for[turn]);
            g_mine_for.erase(turn);
            std::vector<Command> merged;
            const std::vector<Command>& a0 = g_army == 0 ? own : got.second;
            const std::vector<Command>& a1 = g_army == 0 ? got.second : own;
            merged.insert(merged.end(), a0.begin(), a0.end());
            merged.insert(merged.end(), a1.begin(), a1.end());
            // the army of a command is the machine it came from, whatever its packet says (owned() checks it)
            for (size_t i = 0; i < merged.size(); ++i) merged[i].army = static_cast<uint8_t>(i < a0.size() ? 0 : 1);
            std::vector<Command>& now_cmds = g_turns[turn];
            now_cmds.insert(now_cmds.end(), merged.begin(), merged.end());
            g_received.erase(from);
            g_hash_of.erase(from);
        }
    } else {
        std::vector<Command>& later = g_turns[turn + DELAY];
        later.insert(later.end(), mine.begin(), mine.end());
    }
    for (const Command& c : mine) log_command("Q", step, c);
    // the turn's commands, with the pause's rules (section 14) - every turn, with commands or not
    auto now = g_turns.find(turn);
    run_turn(turn, step, now != g_turns.end() ? &now->second : nullptr);
    if (now != g_turns.end()) g_turns.erase(now);
    drop_lost_flagmen(w, step);
    at<float>(w, WORLD_SPEED) = g_speed;
    if (g_log && step % 256 == 0) std::fflush(g_log);
}

bool mp_on() { return g_on; }
bool mp_net() { return g_on && g_net; }
bool mp_chat_typing() { return g_on && g_net && g_typing; }   // controls_card.cpp: K goes into the chat's line
int mp_match_money() { return g_on ? g_match_money : -1; }
// The match's players (army_roles.cpp): a player's number -> the army it plays, -1 for no such player. The host is
// player 0 with army 0, the joiner player 1 with army 1 (the handshake: g_army).
int mp_player_army(int player) {
    constexpr int MATCH_ARMIES[] = {0, 1};
    if (!g_on || player < 0 || player >= static_cast<int>(sizeof MATCH_ARMIES / sizeof MATCH_ARMIES[0])) return -1;
    return MATCH_ARMIES[player];
}
// Tests (money_test.cpp): this machine's player clicks the unit - its salute goes as a click's does. False when the
// match is off or the army is another machine's.
bool mp_test_salute(void* unit, int army) {
    if (!g_on || !unit || army != g_army) return false;
    enqueue(C_ACTION, unit, {9, 0, 0, 0});
    return true;
}
// The army whose command made the unit salute last, -1 when none did (army_roles.cpp, SaluteArmy).
int mp_salute_army(void* unit) {
    if (!g_on || !unit) return -1;
    for (const Salute& s : g_salutes)
        if (s.unit == unit && s.created == at<uint32_t>(unit, O_CREATE_TIME)) return static_cast<int>(s.army);
    return -1;
}

void ui_dark_box(HDC dc, int x, int y, int w, int h);   // controls_card.cpp: black at 150 of 255 over the picture

// frame_limit.cpp, on the picture just before it is presented: the chat's lines and the line being written, bottom
// left above the bar. True when there is something to draw (the caller makes the device context then).
bool mp_chat_visible() {
    if (!g_on || !g_net) return false;
    if (g_typing) return true;
    const DWORD now = GetTickCount();
    for (const ChatLine& c : g_chat)
        if (now - c.at < CHAT_SHOW_MS) return true;
    return false;
}
// The top of the state bar, whose pictures grow with the interface's size (about 52 px a size at the window's zoom 1),
// less a small gap: the chat's lowest box ends there, and the pause's when the chat shows nothing. The chat's top as
// drawn last (mp_draw_chat): the pause's words go above it.
int ui_size() { return interface_scale() > 1 ? interface_scale() : 1; }
int bar_top(const RECT& picture, double scale) {
    return picture.bottom - static_cast<int>((52 * ui_size() + 6) * scale + 0.5);
}
int g_chat_top = 0;
bool mp_pause_visible();
int pause_height(HDC dc, const RECT& picture, double scale);
int pause_bottom_gap(double scale);

// A text cut into pieces at its spaces, each at most `width` pixels wide in the dc's font (a word longer than that
// stands alone on its piece).
std::vector<std::wstring> wrapped(HDC dc, const std::wstring& text, int width) {
    std::vector<std::wstring> out;
    std::wstring piece;
    size_t at = 0;
    while (at <= text.size()) {
        size_t space = text.find(L' ', at);
        if (space == std::wstring::npos) space = text.size();
        const std::wstring word = text.substr(at, space - at);
        const std::wstring longer = piece.empty() ? word : piece + L" " + word;
        SIZE size = {};
        GetTextExtentPoint32W(dc, longer.c_str(), static_cast<int>(longer.size()), &size);
        if (size.cx > width && !piece.empty()) {
            out.push_back(piece);
            piece = word;
        } else {
            piece = longer;
        }
        at = space + 1;
    }
    if (!piece.empty() || out.empty()) out.push_back(piece);
    return out;
}

// The chat, at the interface's size as the rest of the interface (the window's zoom times the interface's size), its
// lowest box above the state bar, a line too wide for the picture wrapped at its spaces onto more rows.
void mp_draw_chat(HDC dc, const RECT& picture, double scale) {
    const double s = scale * ui_size();
    static HFONT font = nullptr;
    static int font_height = 0;
    const int height = static_cast<int>(14 * s + 0.5);
    if (!font || font_height != height) {
        if (font) DeleteObject(font);
        font = CreateFontW(-height, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Tahoma");
        font_height = height;
    }
    const HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    const int x = picture.left + static_cast<int>(12 * s + 0.5);
    // a line's cell is taller than the font's 14 px (its descenders): the rows go by the cell and a margin above and below
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    const int cell = metrics.tmHeight > height ? metrics.tmHeight : height;
    const int margin = static_cast<int>(3 * s + 0.5);
    const int step = cell + 2 * margin;
    const int pad = static_cast<int>(8 * s + 0.5);
    // row 0's top: its box (the line being written) ends at the bar's top
    int y = bar_top(picture, scale) - cell - margin - pad;
    // this machine's Esc menu open: the pause stands at the picture's bottom (mp_draw_pause) - the chat's lowest row
    // (the line being written, row 0) ends above it
    if (menu_open() && mp_pause_visible()) {
        const int above = picture.bottom - pause_bottom_gap(scale) - pause_height(dc, picture, scale) - cell - margin - pad -
                          static_cast<int>(4 * scale + 0.5);
        if (above < y) y = above;
    }
    const int room = picture.right - picture.left - 2 * (x - picture.left) - 2 * pad;   // a row's widest text
    // what is shown, from the bottom up: the line being written, then the chat's lines, the newest first; each row
    // one piece of a wrapped line (the first piece the highest)
    struct Shown { std::wstring text; COLORREF colour; int row; };
    std::vector<Shown> shown;
    int row = 0;
    auto add = [&](const std::wstring& text, COLORREF colour) {
        const std::vector<std::wstring> pieces = wrapped(dc, text, room);
        for (size_t i = pieces.size(); i-- > 0;) shown.push_back({pieces[i], colour, row++});
    };
    // the lines' own words are printable ASCII (chat_clean); the names before them are the pack's
    auto ascii = [](const std::string& t) { return std::wstring(t.begin(), t.end()); };
    static const std::wstring say = ui_wtext("MpChatSay", "Say") + L": ", you = ui_wtext("MpChatYou", "You") + L": ",
                              opponent = ui_wtext("MpChatOpponent", "Opponent") + L": ";
    if (g_typing) add(say + ascii(g_chat_input) + L"_", RGB(255, 255, 255));
    else row = 1;   // the lines stand where they stand with the line open
    const DWORD now = GetTickCount();
    for (size_t i = g_chat.size(); i-- > 0;) {
        const ChatLine& c = g_chat[i];
        if (!g_typing && now - c.at >= CHAT_SHOW_MS) continue;
        if (c.kind == CHAT_SYSTEM) add(c.shown.empty() ? ascii(c.text) : c.shown, RGB(128, 208, 255));
        else add((c.kind == CHAT_MINE ? you : opponent) + ascii(c.text), c.kind == CHAT_MINE ? RGB(96, 255, 64) : RGB(255, 176, 64));
    }
    // A black translucent ground under the text (the maps have every colour, no colour of text shows on all of them):
    // while the chat is open (TAB) one box under the whole chat, always across the picture (the left margin on the
    // right too); otherwise one under each row shown, as wide as it.
    std::vector<int> widths;
    int widest = picture.right - 2 * x + picture.left;
    for (const Shown& sh : shown) {
        SIZE size = {};
        GetTextExtentPoint32W(dc, sh.text.c_str(), static_cast<int>(sh.text.size()), &size);
        widths.push_back(size.cx);
        if (size.cx > widest) widest = size.cx;
    }
    // the topmost pixel drawn (row 0 the line being written; without it the newest line is row 1)
    const int top_row = shown.empty() ? 0 : shown.back().row;
    g_chat_top = g_typing ? y - top_row * step - margin - pad : shown.empty() ? y : y - top_row * step - margin;
    if (g_typing) {
        ui_dark_box(dc, x - pad, y - top_row * step - margin - pad, widest + 2 * pad, (top_row + 1) * step + 2 * pad);
    } else {
        for (size_t i = 0; i < shown.size(); ++i)
            ui_dark_box(dc, x - pad, y - shown[i].row * step - margin, widths[i] + 2 * pad, step);
    }
    for (const Shown& sh : shown) {
        const int ty = y - sh.row * step;
        SetTextColor(dc, RGB(0, 0, 0));   // a shadow
        TextOutW(dc, x + 1, ty + 1, sh.text.c_str(), static_cast<int>(sh.text.size()));
        SetTextColor(dc, sh.colour);
        TextOutW(dc, x, ty, sh.text.c_str(), static_cast<int>(sh.text.size()));
    }
    SelectObject(dc, old);
}

// frame_limit.cpp, with the chat: the pause's words (lockstep-design.md section 14) - in a hold PAUSE in large letters
// at the bottom centre above the state bar and a line under it, otherwise the asks, the other player's menu and the
// line of a moment. Drawn over the picture and over the Esc menu; sized with the window's zoom and the interface's size.
bool mp_pause_visible() {
    if (!g_on || !g_net || !in_level()) return false;
    if (g_mp_held || g_pause.asking[g_army] || g_pause.other_asks(g_army) || g_pause.other_in_menu(g_army)) return true;
    return g_note && GetTickCount() - g_note_at < NOTE_MS;
}

// The pause's words now: a title (in a hold) and the lines under it, top to bottom.
struct PauseText {
    std::wstring title;
    std::vector<std::pair<std::wstring, COLORREF>> lines;
};
PauseText pause_text() {
    PauseText p;
    const unsigned turn = det_step() / TURN_STEPS;
    const int me = g_army;
    const COLORREF white = RGB(255, 255, 255), orange = RGB(255, 176, 64);
    if (g_mp_held) {
        p.title = ui_wtext("MpPause", "PAUSE");
        if (g_pause.consent == mp_pause::COUNTING) {
            const unsigned left_ms = g_pause.count_left(turn) * TURN_STEPS * 16;
            p.lines.push_back({filled(ui_wtext("MpPauseCount", "Going on in %1"), {(left_ms + 999) / 1000}), white});
        } else if (g_pause.consent == mp_pause::HELD) {
            p.lines.push_back({ui_wtext("MpPauseGoOn", "P: go on"), white});
        } else {
            p.lines.push_back({ui_wtext("MpPauseMenus", "Both players are in the menu"), white});
        }
    } else {
        if (g_pause.other_asks(me))
            p.lines.push_back({ui_wtext("MpPauseTheyAsk", "The other player asks for a pause - P: agree"), orange});
        else if (g_pause.asking[me])
            p.lines.push_back({ui_wtext("MpPauseYouAsk", "You asked for a pause - P: withdraw"), white});
        if (g_pause.other_in_menu(me)) p.lines.push_back({ui_wtext("MpPauseOtherMenu", "The other player is in the menu"), white});
    }
    if (g_note && GetTickCount() - g_note_at < NOTE_MS) {
        if (g_note == NOTE_NO_ORDERS) p.lines.push_back({ui_wtext("MpPauseNoOrders", "No orders during the pause"), orange});
        else if (g_note == NOTE_TOO_SOON)
            p.lines.push_back({ui_wtext("MpPauseTooSoon", "Wait a moment before asking for a pause again"), orange});
        else if (g_note == NOTE_LAPSED)
            p.lines.push_back({ui_wtext("MpPauseLapsed", "No pause: the other player did not agree"), orange});
    }
    return p;
}

// Its fonts at the window's zoom and the interface's size: the title's (big) and the lines'.
double pause_size(double scale) { return scale * (interface_scale() > 1 ? interface_scale() : 1); }
void pause_fonts(double s, HFONT& big, HFONT& line) {
    static HFONT b = nullptr, l = nullptr;
    static int b_h = 0, l_h = 0;
    const int bh = static_cast<int>(36 * s + 0.5), sh = static_cast<int>(15 * s + 0.5);
    if (!b || b_h != bh) {
        if (b) DeleteObject(b);
        b = CreateFontW(-bh, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Tahoma");
        b_h = bh;
    }
    if (!l || l_h != sh) {
        if (l) DeleteObject(l);
        l = CreateFontW(-sh, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Tahoma");
        l_h = sh;
    }
    big = b;
    line = l;
}

// The pause's rows as drawn: the title (in a hold) and the lines, each wrapped at its spaces to the room it has - the
// picture's width less a margin, and with this machine's Esc menu open less the minimap's corner on each side (it
// stays at the bottom right while the menu hides the state bar), so a row never runs under it. Top to bottom.
struct PauseRow { std::wstring text; COLORREF colour; bool big; SIZE size; };
std::vector<PauseRow> pause_rows(HDC dc, const RECT& picture, double scale) {
    const double s = pause_size(scale);
    const PauseText p = pause_text();
    HFONT big, line;
    pause_fonts(s, big, line);
    const int side = menu_open() ? static_cast<int>(180 * ui_size() * scale + 0.5) : static_cast<int>(12 * s + 0.5);
    const int room = (std::max)(static_cast<int>(120 * s), static_cast<int>(picture.right - picture.left) - 2 * side -
                                                               static_cast<int>(24 * s + 0.5));
    std::vector<PauseRow> rows;
    const HGDIOBJ old = SelectObject(dc, big);
    auto add = [&](const std::wstring& text, COLORREF colour, bool is_big) {
        SelectObject(dc, is_big ? big : line);
        for (const std::wstring& piece : wrapped(dc, text, room)) {
            SIZE size = {};
            GetTextExtentPoint32W(dc, piece.c_str(), static_cast<int>(piece.size()), &size);
            rows.push_back({piece, colour, is_big, size});
        }
    };
    if (!p.title.empty()) add(p.title, RGB(255, 224, 96), true);
    for (const auto& l : p.lines) add(l.first, l.second, false);
    SelectObject(dc, old);
    return rows;
}

// The pause's whole height in the picture's pixels (its boxes one on another).
int pause_height(HDC dc, const RECT& picture, double scale) {
    const int pad = static_cast<int>(6 * pause_size(scale) + 0.5);
    int h = 0;
    for (const PauseRow& r : pause_rows(dc, picture, scale)) h += r.size.cy + 2 * pad;
    return h;
}

// While this machine's Esc menu is open (it hides the state bar) the pause stands at the very bottom of the picture,
// below the menu's panel and its CONTINUE button: the panel is centred, and at 800x600 and above about 90 px of the
// picture's height (190 at 1366x768, size 2) stay free under it. Otherwise above the chat. The chat's lines go above
// the pause while the menu is open (mp_draw_chat).
int pause_bottom_gap(double scale) { return static_cast<int>(4 * scale + 0.5); }

void mp_draw_pause(HDC dc, const RECT& picture, double scale) {
    const double s = pause_size(scale);
    HFONT big, line_font;
    pause_fonts(s, big, line_font);
    const std::vector<PauseRow> rows = pause_rows(dc, picture, scale);
    const HGDIOBJ old = SelectObject(dc, line_font);
    SetBkMode(dc, TRANSPARENT);
    const int cx = (picture.left + picture.right) / 2, pad = static_cast<int>(6 * s + 0.5);
    // from the bottom up: at the picture's bottom with the menu open; else above the chat's lines, however many and
    // with its line being written (mp_draw_chat ran just before, the same frame), or above the state bar
    int y = menu_open()          ? picture.bottom - pause_bottom_gap(scale)
            : mp_chat_visible() ? g_chat_top - static_cast<int>(4 * scale + 0.5)
                                : bar_top(picture, scale);
    for (size_t i = rows.size(); i-- > 0;) {
        const PauseRow& r = rows[i];
        SelectObject(dc, r.big ? big : line_font);
        y -= r.size.cy + 2 * pad;
        const int x = cx - r.size.cx / 2;
        ui_dark_box(dc, x - 2 * pad, y, r.size.cx + 4 * pad, r.size.cy + 2 * pad);
        SetTextColor(dc, RGB(0, 0, 0));
        TextOutW(dc, x + 1, y + pad + 1, r.text.c_str(), static_cast<int>(r.text.size()));
        SetTextColor(dc, r.colour);
        TextOutW(dc, x, y + pad, r.text.c_str(), static_cast<int>(r.text.size()));
    }
    SelectObject(dc, old);
}

// For lan.cpp: this build and a map as the menu's handshake compares them (the match handshake's hashes).
std::string mp_game_version() { return game_version(); }
std::string mp_map_hash(const std::string& map) {
    const std::string game = patch::game_folder();
    char t[24];
    std::snprintf(t, sizeof t, "%08x%08x", file_hash(game + map),
                  map.size() > 4 ? file_hash(game + map.substr(0, map.size() - 4) + ".lgc") : 0u);
    return t;
}

// pvp_tact.lgc's pvp_result (1 army 0 won, 2 army 1 won, 3 a draw) for this side; "" while the match goes on.
std::string match_result_text() {
    const int result = g_on ? det_script_int("pvp_result") : 0;
    if (result == 0) return "";
    if (result == 3) return "The match ended in a draw.";
    return result == 1 + g_army ? "You won the match." : "You lost the match.";
}

// restart.cpp's Level_Load wrapper: a match of the menu left for the main menu (its result shown, or the Esc menu's
// way out) - the game starts again at the menu's MULTIPLAYER page, with how the match ended. True when it does (the
// menu of this game is not loaded then).
bool mp_leaving_match(const char* map) {
    if (!g_on || !g_keyed || !map) return false;
    const size_t n = std::strlen(map);
    if (n < 8 || lstrcmpiA(map + n - 8, "menu.map") != 0) return false;
    std::string text = match_result_text();
    if (text.empty()) text = "You left the match.";
    send_bye();   // the other game ends at once: no connection to wait for
    patch::log("mp: the match is over (%s) - back to the MULTIPLAYER page", text.c_str());
    if (g_log) { std::fprintf(g_log, "END %s\n", text.c_str()); std::fflush(g_log); }
    return restart_args(lan_back_args(text));
}

// The game window keeps running behind other windows (as in test mode, test.cpp): WM_ACTIVATEAPP with FALSE is not
// passed on. On it World_HandleMessage clears World flags 0x8, after which GameWorld_Run sleeps and the simulation
// stands while the turns go on - the other machine runs ahead and the hashes differ from the next turn (seen with
// two windows on one desktop: the one without focus). The other player cannot wait for a window in the background.
namespace {
constexpr uintptr_t IAT_REGISTER_CLASS = 0x4751b8;
WNDPROC g_mp_game_wndproc = nullptr;
ATOM(WINAPI* g_mp_register_class)(const WNDCLASSA*) = nullptr;
// Moving the window by its title bar: Windows runs a modal loop of its own (DefWindowProc, WM_ENTERSIZEMOVE) until the
// button is let go, and the game's loop stands all that time - no steps, no turns, and the other machine waits: a drag
// paused the match for both (seen with a Windows player). Here the window is moved without that loop: the
// button on the title bar takes the mouse (SetCapture) and every move places the window (SetWindowPos), while the game
// runs on. The window's system menu (its icon, Alt+Space) has such a loop too, so it does not open in a match.
POINT g_drag_grab = {};   // the cursor's place in the window when the drag began
bool drag_message(HWND window, UINT m, WPARAM w, LPARAM) {
    if (m == WM_NCLBUTTONDOWN && w == HTCAPTION) {
        RECT r;
        POINT p;
        GetWindowRect(window, &r);
        GetCursorPos(&p);
        g_drag_grab = {p.x - r.left, p.y - r.top};
        g_dragging = true;
        SetCapture(window);
        return true;
    }
    if (m == WM_NCLBUTTONDOWN && w == HTSYSMENU) return true;
    if (m == WM_NCRBUTTONUP && w == HTCAPTION) return true;   // the system menu by the right button on the title bar
    if (m == WM_SYSCOMMAND && ((w & 0xfff0) == SC_KEYMENU || (w & 0xfff0) == SC_MOUSEMENU || (w & 0xfff0) == SC_MOVE)) return true;
    if (!g_dragging) return false;
    if (m == WM_MOUSEMOVE) {
        POINT p;
        GetCursorPos(&p);
        SetWindowPos(window, nullptr, p.x - g_drag_grab.x, p.y - g_drag_grab.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        return true;
    }
    if (m == WM_LBUTTONUP) {
        g_dragging = false;
        ReleaseCapture();
        return true;
    }
    if (m == WM_CAPTURECHANGED) g_dragging = false;
    return false;
}

// The chat's line: Tab opens it (not while the Esc menu is open); while it is open every key press is the line's -
// printable characters (ToAscii), Backspace, Ctrl+V -, Enter sends it, Esc or Tab closes it; none reaches the game.
bool chat_key(WPARAM w, LPARAM l) {
    if (!g_typing) {
        if (w != VK_TAB || (l & 0x40000000) || menu_open()) return false;
        g_typing = true;
        g_chat_input.clear();
        return true;
    }
    const bool ctrl = GetKeyState(VK_CONTROL) < 0;
    if (w == VK_RETURN) {
        if (!g_chat_input.empty()) {
            g_chat_out.push_back(g_chat_input);
            chat_add(g_chat_input, CHAT_MINE);
        }
        g_typing = false;
    } else if (w == VK_ESCAPE || w == VK_TAB) {
        g_typing = false;
    } else if (w == VK_BACK) {
        if (!g_chat_input.empty()) g_chat_input.pop_back();
    } else if (ctrl && w == 'V') {
        if (OpenClipboard(nullptr)) {
            if (HANDLE h = GetClipboardData(CF_TEXT))
                if (const char* p = static_cast<const char*>(GlobalLock(h))) {
                    const std::string t = chat_clean(p, strnlen(p, CHAT_MAX));
                    g_chat_input = (g_chat_input + t).substr(0, CHAT_MAX);
                    GlobalUnlock(h);
                }
            CloseClipboard();
        }
    } else if (!ctrl) {
        BYTE keys[256];
        WORD ch[2] = {};
        if (GetKeyboardState(keys) && ToAscii(static_cast<UINT>(w), (l >> 16) & 0xff, keys, ch, 0) == 1 && ch[0] >= 0x20 &&
            ch[0] <= 0x7e && g_chat_input.size() < CHAT_MAX)
            g_chat_input += static_cast<char>(ch[0]);
    }
    return true;
}

LRESULT CALLBACK mp_wndproc(HWND window, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ACTIVATEAPP && !w) return 0;
    if (m == WM_CLOSE && g_on && g_net) send_bye();   // the game's window closed: the other game need not wait
    if (g_on && drag_message(window, m, w, l)) return 0;
    // The chat (Tab). The game's loop translates its messages (TranslateMessage, IAT 0x4751a0), so a key press the
    // chat took has a WM_CHAR on its way too - and the game's hotkeys are mostly characters (Player_HandleHotkey
    // 0x430c70 reads the last WM_CHAR: space stops the train, A, R, the digits ...): what was written in the chat
    // gave the train orders (reported 2026-12-12). The characters of a key the chat took are the chat's as well,
    // also those of the key that closed the line (Enter, Esc, Tab).
    static bool chat_took = false;
    if (g_on && g_net && m == WM_KEYDOWN) {
        chat_took = chat_key(w, l);
        if (chat_took) return 0;
    }
    if (g_on && g_net && (m == WM_CHAR || m == WM_DEADCHAR) && (chat_took || g_typing)) return 0;
    // P: the pause (lockstep-design.md section 14) - in the chat's line it is a letter (above). Its press and its
    // character are taken here, before the game (no P of the game's own in a match; a held key's repeats do nothing).
    static bool pause_took = false;
    if (g_on && g_net && m == WM_KEYDOWN && w == 'P') {
        if (!(l & 0x40000000)) pause_key();
        pause_took = true;
        return 0;
    }
    if (g_on && g_net && m == WM_CHAR && pause_took && (w == 'p' || w == 'P')) {
        pause_took = false;
        return 0;
    }
    // The end screen of a network match goes on only by a click on CONTINUE: its keys (menuend.lgc - space, Enter
    // and Esc, read with GetKey from the WM_CHAR) are left out. Going on ends the match's connection for both, and
    // a player who meant to write "gg" and pressed Enter without the chat's line open was gone.
    if (g_on && g_net && g_match_over && m == WM_CHAR && (w == VK_RETURN || w == VK_SPACE || w == VK_ESCAPE)) return 0;
    if (g_key_log && g_log && (m == WM_KEYDOWN || m == WM_CHAR) && !(l & 0x40000000))
        std::fprintf(g_log, "KEY %s %u to the game\n", m == WM_CHAR ? "char" : "down", static_cast<unsigned>(w));
    // dokeys.lgc's D (the flagman dies) and Ctrl+D (its train's engines): DoKeys runs in the simulation on
    // both machines and reads this machine's keys, so in PvP it returns at once; here the key becomes a command of the
    // local army for its own flagman (players[local] + 0x10, the unit its player selected). The script's act_death (15,
    // obsolete.lgc) goes to Object_OldAction as the script's Action sends it (kill_unit) - the unit dies for good at once.
    // (WM_KEYDOWN: the game translates no message, so there is no WM_CHAR; a held key's repeats left out)
    if (m == WM_KEYDOWN && !(l & 0x40000000) && w == 'D' && g_on && !g_match_over && !menu_open())
        if (uint8_t* wr = world())
            if (void* player = at<void*>(wr, WORLD_PLAYERS + 4 * g_army))
                if (void* flagman = at<void*>(player, 0x10))
                    if (alive(flagman) && static_cast<int>((at<uint32_t>(flagman, O_FLAGS) >> 10) & 3) == g_army) {
                        const bool before = g_executing;
                        g_executing = false;
                        if (GetKeyState(VK_CONTROL) < 0) enqueue(C_TRAIN_DEATH, flagman, {});
                        else enqueue(C_KILL, flagman, {});
                        g_executing = before;
                    }
    return CallWindowProcA(g_mp_game_wndproc, window, m, w, l);
}
ATOM WINAPI mp_register_class(const WNDCLASSA* cls) {
    // every fix is in by now: a chain of the game's loop that something else took over afterwards stops the match too
    std::string why;
    if (!game_loop_intact(&why)) mp_hook_missing(why.c_str());
    if (!g_hook_error.empty()) fail(("a part of the network game could not be installed (" + g_hook_error + ")").c_str());
    WNDCLASSA copy = *cls;
    g_mp_game_wndproc = copy.lpfnWndProc;
    copy.lpfnWndProc = &mp_wndproc;
    return g_mp_register_class(&copy);
}

// DEP for a network game. Locoland.exe (2003) has no NX_COMPAT in its header, so Windows lets a 32-bit process run
// code from its heap, stack and data - with the exe's fixed base that makes any memory error a packet could reach
// (mp.cpp checks every command; the engine behind them is not proven) simple to use. SetProcessDEPPolicy turns DEP on
// for this process for good (it cannot be taken back): after it only pages made executable run. LocoFix's own code
// outside its image is on such pages (patch.h's trampolines, the stubs of depth_blits / script_random / script_log /
// shadow_leak: VirtualAlloc with PAGE_EXECUTE_READWRITE), and dgVoodoo's DDraw.dll / D3DImm.dll are NX_COMPAT.
// ATL thunk emulation stays on (flag 2 not given): an old display driver's or overlay's thunks keep working.
// LOCOFIX_MP_NODEP=1 leaves the process as it was. The joined exe does not use ASLR either way (no relocations).
void enable_dep() {
    char v[4] = {};
    if (GetEnvironmentVariableA("LOCOFIX_MP_NODEP", v, sizeof v) && v[0] == '1') { patch::log("mp: DEP left as it is (LOCOFIX_MP_NODEP)"); return; }
    const HMODULE k = GetModuleHandleA("kernel32.dll");
    using Set_t = BOOL(WINAPI*)(DWORD);
    using Get_t = BOOL(WINAPI*)(HANDLE, DWORD*, BOOL*);
    const Set_t set = k ? reinterpret_cast<Set_t>(GetProcAddress(k, "SetProcessDEPPolicy")) : nullptr;
    const Get_t get = k ? reinterpret_cast<Get_t>(GetProcAddress(k, "GetProcessDEPPolicy")) : nullptr;
    if (!set) { patch::log("mp: DEP not turned on - this Windows has no SetProcessDEPPolicy"); return; }
    const BOOL done = set(1);   // PROCESS_DEP_ENABLE
    const DWORD error = done ? 0 : GetLastError();
    DWORD flags = 0;
    BOOL permanent = FALSE;
    const BOOL read = get ? get(GetCurrentProcess(), &flags, &permanent) : FALSE;
    if (done || (read && (flags & 1)))
        patch::log("mp: DEP on for this process (flags %lu, %s)", flags, permanent ? "for good" : "not permanent");
    else
        patch::log("mp: DEP could not be turned on (error %lu, flags %lu) - the system's DEP setting may be AlwaysOff", error, flags);
}

// LOCOFIX_MP_DEPTEST=<step> (tests): at that step a function made of one byte on the heap (ret) is called. With DEP the
// process ends there with an access violation (crash_log.cpp writes it to LocoFix.log); without, the log says it ran.
void dep_test(unsigned step) {
    static int at_step = -2;
    if (at_step == -2) {
        char v[16] = {};
        at_step = GetEnvironmentVariableA("LOCOFIX_MP_DEPTEST", v, sizeof v) ? std::atoi(v) : -1;
    }
    if (at_step < 0 || step != static_cast<unsigned>(at_step)) return;
    uint8_t* code = static_cast<uint8_t*>(std::malloc(16));
    if (!code) return;
    code[0] = 0xC3;
    if (g_log) { std::fprintf(g_log, "DEPTEST step %u: calling a byte of the heap at %p\n", step, static_cast<void*>(code)); std::fflush(g_log); }
    patch::log("mp: DEPTEST - calling a byte of the heap");
    reinterpret_cast<void (*)()>(code)();
    if (g_log) { std::fprintf(g_log, "DEPTEST: the heap's byte ran - DEP is OFF\n"); std::fflush(g_log); }
    patch::log("mp: DEPTEST - the heap's byte ran: DEP is OFF");
    std::free(code);
}


// LOCOFIX_MP_HEAPGUARD=1 (tests): heap_guard.cpp's checking heap under the game's blocks, walked every
// LOCOFIX_MP_HEAPCHECK steps (64 when not given): a write past a block's end, before its start or into a released
// block ends the run with the step in the logs (which block: LocoFix.log).
// LOCOFIX_MP_HEAPTEST=<step>[,<kind>] (tests): the mistakes the guard must find, made on purpose at that step with
// the game's own operator new / delete - kind 1 (default) a word written 0xa8 bytes into a block of 0x78 (a larger
// class's method on a smaller object), 2 a word written into a released block, 3 a byte just past a block's end.
void heap_test(unsigned step) {
    static int at_step = -2, kind = 1;
    if (at_step == -2) {
        char v[16] = {};
        at_step = GetEnvironmentVariableA("LOCOFIX_MP_HEAPTEST", v, sizeof v) ? std::atoi(v) : -1;
        if (const char* c = std::strchr(v, ',')) kind = std::atoi(c + 1);
    }
    if (at_step < 0 || step != static_cast<unsigned>(at_step)) return;
    volatile uint8_t* block = static_cast<uint8_t*>(reinterpret_cast<void*(__cdecl*)(size_t)>(0x456b11)(0x78));
    if (!block) return;
    if (kind == 2) reinterpret_cast<void(__cdecl*)(void*)>(0x456a00)(const_cast<uint8_t*>(block));
    const size_t at = kind == 1 ? 0xa8 : kind == 2 ? 0x30 : 0x78;
    block[at] = 0x41;
    patch::log("mp: HEAPTEST kind %d - a byte written at +0x%x of a block of 0x78 at %p", kind, static_cast<unsigned>(at), const_cast<uint8_t*>(block));
}
void heap_check(unsigned step) {
    static int every = -2;
    if (every == -2) {
        char v[16] = {};
        every = GetEnvironmentVariableA("LOCOFIX_MP_HEAPCHECK", v, sizeof v) ? std::atoi(v) : 64;
    }
    if (!heap_guard_on() || every <= 0 || step % static_cast<unsigned>(every) != 0) return;
    if (step % 4096 == 0 && g_log) {
        size_t blocks, bytes, kept;
        heap_guard_stats(&blocks, &bytes, &kept);
        std::fprintf(g_log, "HEAPGUARD step %u: %zu blocks, %zu KB, %zu KB released and kept\n", step, blocks, bytes >> 10, kept >> 10);
    }
    if (heap_guard_check()) return;
    if (g_log) { std::fprintf(g_log, "HEAP DAMAGED, found at step %u (the block: LocoFix.log)\n", step); std::fflush(g_log); }
    fail("the game wrote outside a heap block (heap guard)");
}

}  // namespace

void mp_dep_test(unsigned step) { dep_test(step); heap_test(step); heap_check(step); }

// DEP for this process, once: the match's (install_mp) and the menu's before HOST GAME / JOIN GAME open their first
// socket (lan.cpp) - the lobby's parser reads a stranger's bytes before any password is proved.
void mp_enable_dep() {
    static bool done = false;
    if (!done) { done = true; enable_dep(); }
}

void install_mp() {
    std::string army, host, join, seed, logname;
    // Test mode, LOCOFIX_TEST=1 and LOCOFIX_TEST_DEP=1: DEP for this process from its start, as a menu's game has it
    // after HOST GAME or JOIN GAME was cancelled - to run the menu, the intro, a mission or the editor under it
    char dep_test[4] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST_DEP", dep_test, sizeof dep_test) && dep_test[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST", dep_test, sizeof dep_test) && dep_test[0] == '1')
        mp_enable_dep();
    if (!patch::take_switch("--mp-army", nullptr, &army)) return;
    g_mp_installing = true;
    g_army = std::atoi(army.c_str()) & 1;
    if (patch::take_switch("--mp-host", nullptr, &host)) { g_hosting = true; g_net = true; g_port = std::atoi(host.c_str()); }
    if (patch::take_switch("--mp-join", nullptr, &join)) {
        g_net = true;
        const size_t colon = join.rfind(':');
        g_host = join.substr(0, colon);
        g_port = colon == std::string::npos ? lan_auth::PORT : std::atoi(join.c_str() + colon + 1);
    }
    std::string relay;
    const bool relay_host = patch::take_switch("--mp-relay-host", nullptr, &relay);
    if (relay_host || patch::take_switch("--mp-relay-join", nullptr, &relay)) {
        g_net = g_relayed = true;
        g_hosting = relay_host;
        g_relay = wormhole::relay_url(relay);   // tcp://host:port, ws:// or wss://; "host:port" is tcp
        if (g_relay.empty()) {   // the game still starts in the network mode and ends at the connection with the reason
            g_key_error = "the game was started for a match through a relay without a relay's address";
            patch::log("mp: %s (%s)", g_key_error.c_str(), relay.c_str());
        }
    }
    // The menu's match key (lan.cpp), 64 hex: LOCOFIX_MP_KEY, inherited from the menu's game and cleared here at once
    // (so in no command line, nor in a game this one starts); --mp-key <key> by hand or from a tool.
    std::string key;
    char env_key[96] = {};
    const DWORD env_n = GetEnvironmentVariableA("LOCOFIX_MP_KEY", env_key, sizeof env_key);
    if (env_n) SetEnvironmentVariableA("LOCOFIX_MP_KEY", nullptr);
    bool keyed = patch::take_switch("--mp-key", nullptr, &key);
    if (!keyed && env_n) {
        keyed = true;
        if (env_n < sizeof env_key) key = env_key;   // longer: no key, said below
    }
    SecureZeroMemory(env_key, sizeof env_key);
    char peer[INET_ADDRSTRLEN] = {};
    if (GetEnvironmentVariableA("LOCOFIX_MP_PEER", peer, sizeof peer) && g_hosting) g_peer_ip = peer;
    SetEnvironmentVariableA("LOCOFIX_MP_PEER", nullptr);
    if (keyed) {
        // given wrong, the game still starts in the network mode and ends at the connection with the reason: a
        // network match must never become a single game without a word
        g_keyed = true;
        if (!lan_auth::unhex(key, g_key, sizeof g_key)) g_key_error = "the game was started for a match without a valid key (--mp-key)";
        if (!key.empty()) SecureZeroMemory(&key[0], key.size());
        if (!g_net) g_key_error = "the game was started with --mp-key but neither --mp-host nor --mp-join";
        if (!g_key_error.empty()) patch::log("mp: %s", g_key_error.c_str());
        g_net = true;
    }
    if (g_relayed && !g_keyed) {   // the relay's token is the key's: no key, no match (and never a single game instead)
        g_keyed = true;
        g_key_error = "the game was started for a match through a relay without its key (--mp-key)";
        patch::log("mp: %s", g_key_error.c_str());
    }
    if (g_net && !g_keyed) {   // a match without the key takes whoever connects first, unencrypted: the tests' only
        char v[4] = {};
        if (GetEnvironmentVariableA("LOCOFIX_MP_NOKEY", v, sizeof v) && v[0] == '1') {
            patch::log("mp: a network game without the match key (LOCOFIX_MP_NOKEY=1, tests)");
        } else {
            g_key_error = "a network game without the match key is for tests only (LOCOFIX_MP_NOKEY=1) - start it from the MULTIPLAYER page";
            patch::log("mp: %s", g_key_error.c_str());
        }
    }
    if (!patch::take_switch("--mp-seed", nullptr, &seed)) seed = "4242";
    std::string speed;
    if (patch::take_switch("--mp-speed", nullptr, &speed)) {   // the host's game speed for the match, 0.5-2.0
        const float v = static_cast<float>(std::atof(speed.c_str()));
        g_match_speed = v < 0.5f ? 0.5f : v > 2.0f ? 2.0f : v;
        g_match_speed = static_cast<float>(static_cast<int>(g_match_speed * 10.0f + 0.5f)) / 10.0f;   // in tenths
    }
    g_speed = g_match_speed;
    std::string money;
    if (patch::take_switch("--mp-money", nullptr, &money)) {   // the session's money at the start, 0-20000
        const int v = std::atoi(money.c_str());
        g_match_money = v < 0 ? 0 : v > 20000 ? 20000 : v;
    }
    g_seed_text = seed;
    if (g_net) mp_enable_dep();   // before the first byte from the other machine
    g_mp_register_class = *reinterpret_cast<decltype(g_mp_register_class)*>(IAT_REGISTER_CLASS);
    void* register_class = reinterpret_cast<void*>(&mp_register_class);
    patch::write(IAT_REGISTER_CLASS, &register_class, sizeof register_class);   // the game runs without focus too
    if (!patch::take_switch("--mp-log", nullptr, &logname)) logname = "logs\\mp.txt";
    char value[64] = {};
    g_strict = GetEnvironmentVariableA("LOCOFIX_MP_STRICT", value, sizeof value) && value[0] == '1';
    g_selftest = GetEnvironmentVariableA("LOCOFIX_MP_SELFTEST", value, sizeof value) && value[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_MP_KILL", value, sizeof value) && value[0]) {
        g_kill_army = std::atoi(value);
        if (const char* c = std::strchr(value, ',')) g_kill_step = static_cast<unsigned>(std::atoi(c + 1));
    }
    {   // LOCOFIX_MP_DEPOTEST (test mode only): the factories destroyed, captured, given units at given steps
        static char depo[1024] = {};
        char test[4] = {};
        if (GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1' &&
            GetEnvironmentVariableA("LOCOFIX_MP_DEPOTEST", depo, sizeof depo) && depo[0]) {
            depo_test_parse(depo);
            patch::log("mp: LOCOFIX_MP_DEPOTEST - %zu factory acts", g_depo_acts.size());
        }
    }
    if (GetEnvironmentVariableA("LOCOFIX_MP_STRESS", value, sizeof value) && value[0]) {
        g_stress = static_cast<unsigned>(std::strtoul(value, nullptr, 10)) * 2654435761u + static_cast<unsigned>(g_army) * 131u + 7u;
        if (const char* c = std::strchr(value, ',')) g_stress_most = (std::min)(static_cast<unsigned>(std::atoi(c + 1)), MAX_TURN_COMMANDS);
    }
    if (GetEnvironmentVariableA("LOCOFIX_MP_HEAPGUARD", value, sizeof value) && value[0] == '1') install_heap_guard();
    if (GetEnvironmentVariableA("LOCOFIX_MP_RAWFUZZ", value, sizeof value) && value[0]) {
        g_raw = static_cast<unsigned>(std::strtoul(value, nullptr, 10)) * 2654435761u + static_cast<unsigned>(g_army) * 61u + 3u;
        if (const char* c = std::strchr(value, ',')) g_raw_most = (std::min)(static_cast<unsigned>(std::atoi(c + 1)), MAX_TURN_COMMANDS);
    }
    if (GetEnvironmentVariableA("LOCOFIX_MP_TURBO", value, sizeof value) && value[0]) g_turbo = (std::max)(1, std::atoi(value));
    if (GetEnvironmentVariableA("LOCOFIX_MP_FRAMEADD", value, sizeof value) && value[0]) g_frame_add = (std::min)(200, std::atoi(value));
    if (GetEnvironmentVariableA("LOCOFIX_MP_LAG", value, sizeof value) && value[0]) g_lag_ms = (std::min)(1000, (std::max)(0, std::atoi(value)));
    if (GetEnvironmentVariableA("LOCOFIX_MP_DELAY", value, sizeof value) && value[0]) {
        DELAY = static_cast<unsigned>((std::min)(static_cast<int>(MAX_DELAY), (std::max)(1, std::atoi(value))));
        g_delay_forced = true;
    }
    g_old_pace = GetEnvironmentVariableA("LOCOFIX_MP_OLDPACE", value, sizeof value) && value[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_MP_KEYLOG", value, sizeof value)) g_key_log = value[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_MP_DROPTEST", value, sizeof value)) {
        for (const char* p = value; *p && *p != ',';) {
            g_drop_steps.push_back(static_cast<unsigned>(std::atoi(p)));
            while (*p >= '0' && *p <= '9') ++p;
            if (*p == '+') ++p;
            else break;
        }
        if (const char* c = std::strchr(value, ',')) g_drop_mode = std::atoi(c + 1);
    }
    g_drop_proof = GetEnvironmentVariableA("LOCOFIX_MP_DROPPROOF", value, sizeof value) && value[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_MP_FUZZ", value, sizeof value) && value[0]) {
        g_fuzz = static_cast<unsigned>(std::strtoul(value, nullptr, 10)) * 2654435761u + static_cast<unsigned>(g_army) * 97u + 1u;
        if (const char* c = std::strchr(value, ',')) g_fuzz_period = static_cast<unsigned>(std::atoi(c + 1)) | 1u;
    }
    // the probe's fixes as the mode's engine (docs/dev/lockstep-design.md section 4). What every game already has is
    // not switched on again here: the x87 word 0x007f (fpu_word.cpp; the probe's fldcw before every step only holds it
    // there), the squall after the scene (logic_side.cpp), the drawing's and the sound's own random numbers
    // (draw_random.cpp), operator new's blocks cleared and with them CivRobot +0xb4 (logic_side.cpp), an object's
    // flags from 0 (logic_side.cpp) - the whole flags hashed, so a difference there would show as a DESYNC. The match
    // adds the rest: malloc's other blocks cleared too, the interface's types without a random draw and outside the
    // hash, the hidden flag outside the hash.
    struct { const char* name; const char* value; } env[] = {
        {"LOCOFIX_DET", "16,logs\\mp_det.txt"}, {"LOCOFIX_RECORD_SEED", seed.c_str()},
        {"LOCOFIX_DET_UIFIX", "1"}, {"LOCOFIX_DET_ZEROALLOC", "1"}, {"LOCOFIX_DET_FULLFLAGS", "1"},
        {"LOCOFIX_DET_MASKHIDE", "1"}, {"LOCOFIX_DET_FPU", "7f"}, {"LOCOFIX_DET_CODEHASH", "1"}, {"LOCOFIX_DET_SVSKIP", "MusicFileNumber,music_turn,mvid,mdir,mclick,curr_page,menu_temp_gamma,end,we_are_win,"
                               "MENU_STATE_END,FinalScores,TotalScores,GivenRang,MenuEndGameTimeMSec,End_gamma,"
                               "alpha_appear,pvp_shown,MenuEndTime,menu_time_sec,time_pause,time_pause2,menu_loading_time,keypressed,defpl,defle,"
                               // menutact.lgc / constants.lgc: the Esc menu's and the end screen's own (audit of the scripts)
                               "MENU_STATE,menu_state,start,mouse_over_vid,music_volume,sound_volume,SCRX,SCRY,active_map,reading,"
                               "readX,readY,readNUM,curr_player,usermenu_created,levelmenu_created,creditsmenu_created,"
                               "helpmenu_created,exitmenu_created,optionsmenu_created,h_pl_name,h_pl_diff,menu_prev,menu_next,"
                               "menu_start,menu_start_text,load_list,mouse_swap,menu_editor_lamp,menu_editor_text,menu_editor_how,"
                               "menu_editor_hold,menu_editor_x,menu_editor_y,menu_editor_w,menu_brief_pages,pause_mx,pause_my,"
                               "menu_brief_text,menu_brief_head,back_pict,menu_pict,X,Y,"
                               // the Esc menu's OPTIONS page (menutact.lgc, optfields.lgc): its bars, texts and fields hold
                               // interface objects of this machine; without them the page opened made a
                               // DESYNC of the script variables alone ("sv")
                               "mbars,mtext,users,user_text,user_play,user_delete,user_exists,user_diff,xmaps,ymaps,readnametext,"
                               "opt_editor,opt_editor_max,opt_editor_name,opt_editor_value,opt_interface,opt_interface_max,"
                               "opt_interface_name,opt_interface_value,opt_minimap,opt_minimap_name,opt_minimap_value,opt_shadows,"
                               "opt_shadows_name,opt_shadows_value,opt_text,opt_text_z,opt_x,opt_y,opt_z,"
                               // the OPTIONS page's cores row and the briefing's darkening (changes.md 358): missing here,
                               // every match whose player opened the settings ended in a DESYNC. tools\test_script_view_vars.py
                               // keeps this list whole
                               "opt_cores,opt_cores_name,opt_cores_value,menu_editor_dark1,menu_editor_dark2,menu_editor_dark3,"
                               "menu_editor_dark4,menu_editor_plate"}};   // this machine's own: the music, the menus, the end screen
    for (const auto& e : env)
        if (!GetEnvironmentVariableA(e.name, value, sizeof value)) SetEnvironmentVariableA(e.name, e.value);
    char army_text[8];
    std::snprintf(army_text, sizeof army_text, "%d", g_army);
    SetEnvironmentVariableA("LOCOFIX_DET_ARMY", army_text);
    install_recorder();
    install_determinism();
    // the matches before this one stay for a problem report (report.cpp): logs\mp-1.txt the last, mp-2.txt the one before
    if (logname == "logs\\mp.txt") {
        const std::string logs = patch::log_folder();
        MoveFileExA((logs + "mp-1.txt").c_str(), (logs + "mp-2.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
        MoveFileExA((logs + "mp.txt").c_str(), (logs + "mp-1.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
    }
    g_log = std::fopen(logname.c_str(), "w");

    // the Esc menu of this machine is open (MENU_STATE of menutact.lgc, this machine's own): the local player's
    // HandleInput is left out, as the single game's pause leaves out every player's (GameWorld_Run 0x423b99, World flags
    // 0x10) - in a match the menu does not pause, and the map under it took the clicks, the selection and the cursor
    const uintptr_t input_slot = 0x4758c4 + 6 * 4;   // Player vtable: HandleInput (determinism.cpp's wrapper in it)
    g_handle_input = *reinterpret_cast<HandleInput_t*>(input_slot);
    void* input = reinterpret_cast<void*>(&HandleInput_mp);
    patch::write(input_slot, &input, 4);

    // object numbers: GameWorld vtable slot 8 (CreateObject)
    const uintptr_t create_slot = 0x4756f4 + 8 * 4;
    g_game_thread = GetCurrentThreadId();
    g_heap_free = *reinterpret_cast<decltype(g_heap_free)*>(IAT_HEAP_FREE);   // heap_guard.cpp's, when that is on
    void* heap_free = reinterpret_cast<void*>(&HeapFree_mp);
    patch::write(IAT_HEAP_FREE, &heap_free, 4);
    g_create_object = *reinterpret_cast<CreateObject_t*>(create_slot);
    void* create = reinterpret_cast<void*>(&CreateObject_mp);
    patch::write(create_slot, &create, 4);

    // the world-changing functions of the input phase
    struct Hook { uintptr_t address; std::vector<uint8_t> start; void* stub; void** original; const char* name; };
    const Hook hooks[] = {
        {0x4089b0, {0x8B, 0x44, 0x24, 0x14, 0x56}, reinterpret_cast<void*>(&s_move), reinterpret_cast<void**>(&o_move), "Engine_MoveToPoint (mp)"},
        {0x4078f0, {0x6A, 0xFF, 0x68, 0x9B, 0x25, 0x47, 0x00}, reinterpret_cast<void*>(&s_setcmd), reinterpret_cast<void**>(&o_setcmd), "Engine_SetTrainCommand (mp)"},
        {0x409120, {0x53, 0x55, 0x56, 0x57, 0x8B, 0xF1}, reinterpret_cast<void*>(&s_detach), reinterpret_cast<void**>(&o_detach), "Train_Detach (mp)"},
        {0x44b020, {0x53, 0x55, 0x56, 0x8B, 0xF1}, reinterpret_cast<void*>(&s_clear), reinterpret_cast<void**>(&o_clear), "Object_ClearCommands (mp)"},
        {0x4308e0, {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x7C, 0x24, 0x0C}, reinterpret_cast<void*>(&s_flagman), reinterpret_cast<void**>(&o_flagman), "Player_SetFlagman (mp)"},
        {0x404ce0, {0x56, 0x8B, 0xF1, 0x8B, 0x86, 0x94, 0x04, 0x00, 0x00}, reinterpret_cast<void*>(&s_depo_remove), reinterpret_cast<void**>(&o_depo_remove), "Depo_RemoveFromQueue (mp)"},
        {0x4050e0, {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x7C, 0x24, 0x0C}, reinterpret_cast<void*>(&s_depo_pause), reinterpret_cast<void**>(&o_depo_pause), "Depo_TogglePause (mp)"},
        {0x405270, {0x8B, 0x44, 0x24, 0x04, 0x8B, 0x91, 0x94, 0x04, 0x00, 0x00}, reinterpret_cast<void*>(&s_depo_up), reinterpret_cast<void**>(&o_depo_up), "Depo_MoveUp (mp)"},
        {0x405250, {0x8B, 0x54, 0x24, 0x04, 0x56}, reinterpret_cast<void*>(&s_depo_down), reinterpret_cast<void**>(&o_depo_down), "Depo_MoveDown (mp)"},
        {0x407d70, {0x8B, 0x41, 0x1C, 0x8B, 0x80, 0x04, 0x04, 0x00, 0x00}, reinterpret_cast<void*>(&s_fire), reinterpret_cast<void**>(&o_fire), "Train_ToggleFire (mp)"},
        {0x44cb60, {0x8B, 0x41, 0x1C, 0x8B, 0x50, 0x10}, reinterpret_cast<void*>(&s_behave), reinterpret_cast<void**>(&o_behave), "Unit_ToggleBehave (mp)"},
        {0x430a10, {0x55, 0x8B, 0x6C, 0x24, 0x0C}, reinterpret_cast<void*>(&s_barslot), reinterpret_cast<void**>(&o_barslot), "Player_SetBarSlot (mp)"},
    };
    int hooked = 0;
    for (const Hook& h : hooks) {
        *h.original = patch::hook(h.address, h.start.data(), h.start.size(), h.stub, h.name);
        if (*h.original) ++hooked;
        else mp_hook_missing((std::string(h.name) + " is not as expected - not a command").c_str());
    }
    // Depo_ReplaceInQueue: factory_log.cpp hooks its start, so its two calls in Player_HandlePanelAction instead
    o_depo_replace = reinterpret_cast<F2>(0x404fd0);
    for (uintptr_t site : {uintptr_t(0x4312f8), uintptr_t(0x431312)}) {
        uint8_t call[5] = {0xE8};
        const int32_t rel = static_cast<int32_t>(0x404fd0 - (site + 5));
        std::memcpy(call + 1, &rel, 4);
        if (patch::check(site, call, sizeof call)) { patch::write_call(site, nullptr, 0, reinterpret_cast<void*>(&s_depo_replace), 5); ++hooked; }
        else mp_hook_missing("a call of Depo_ReplaceInQueue is not as expected");
    }
    // Train_GoToNearestRepair is repair_choice.cpp's hook, not in the list above: without it the key R would run the
    // original in the input phase on this machine alone, never as C_REPAIR
    if (repair_choice_hooked()) ++hooked;
    else mp_hook_missing("Train_GoToNearestRepair (repair_choice.cpp) is not as expected - not a command");
    // Action: vtable slot 1 of the world's classes (not the interface's Frame, Text, Cursor)
    const uintptr_t action_slots[] = {0x475224, 0x475278, 0x4752c0, 0x47531c, 0x475340, 0x475370, 0x4754c4, 0x47553c,
                                      0x47555c, 0x4755a4, 0x475858, 0x475954, 0x475990, 0x4759b4, 0x475a40, 0x475a78, 0x475a98};
    void* stub = reinterpret_cast<void*>(&s_action);
    for (uintptr_t slot : action_slots) {
        g_action_orig[slot - 4] = *reinterpret_cast<F4*>(slot);
        patch::write(slot, &stub, 4);
    }
    // the interface's "the player is army 0" (docs/dev/lockstep-design.md, section 7); for army 0 as before
    g_mp_army = g_army;
    int fixes = 0;
    const uint8_t can_select[] = {0x8B, 0x50, 0x28, 0xF6, 0xC6, 0x0C};
    if (patch::check(0x432364, can_select, sizeof can_select)) { patch::write_call(0x432364, nullptr, 0, reinterpret_cast<void*>(&mp_can_select_army), 6); ++fixes; }
    else mp_hook_missing("Player's test of a selectable army is not as expected");
    const uint8_t own_target[] = {0x8B, 0x47, 0x28, 0xF6, 0xC4, 0x0C};
    if (patch::check(0x431503, own_target, sizeof own_target)) { patch::write_call(0x431503, nullptr, 0, reinterpret_cast<void*>(&mp_target_own_army), 6); ++fixes; }
    else mp_hook_missing("Player's test of an own target is not as expected");
    const uint8_t money_army0[] = {0x75, 0x10};   // Player_CanBuild: the money only for army 0 -> for every army
    if (patch::check(0x4323b7, money_army0, sizeof money_army0)) { const uint8_t nops[] = {0x90, 0x90}; patch::write(0x4323b7, nops, 2); ++fixes; }
    else mp_hook_missing("Player_CanBuild's money of army 0 is not as expected");
    // the simulation's rules of army 0 for both armies (docs/dev/lockstep-design.md, section 7): a car of one's own
    // army spares its train, and no one fires at the neutrals' trains on its own (factions.cpp's may_target; here also
    // the engine's own test, in case factions.cpp did not take it over: je -> jmp, the neutral is not a target)
    int sim = 0;
    const uint8_t own_cars[] = {0x8B, 0x47, 0x28, 0xF6, 0xC4, 0x0C, 0x75, 0x16, 0x8B, 0x46, 0x1C, 0x83, 0x78, 0x10, 0x15,
                                0x75, 0x0D, 0x6A, 0x00, 0x8B, 0xCE, 0xE8, 0xA6, 0xDE, 0xFB, 0xFF, 0x85, 0xC0, 0x75, 0x25};
    if (patch::check(0x44a120, own_cars, sizeof own_cars)) { patch::write_call(0x44a120, nullptr, 0, reinterpret_cast<void*>(&mp_own_cars), 5, true); ++sim; }
    else mp_hook_missing("Object_FindTarget's test of army 0's cars is not as expected");
    const uint8_t neutral_trains[] = {0x0F, 0x84, 0x8C, 0x01, 0x00, 0x00};   // je 0x44a163 (World flag 2 off)
    if (patch::check(0x449fd1, neutral_trains, sizeof neutral_trains)) {
        const uint8_t never[] = {0xE9, 0x8D, 0x01, 0x00, 0x00, 0x90};          // jmp 0x44a163
        patch::write(0x449fd1, never, sizeof never);
        ++sim;
    } else mp_hook_missing("Object_FindTarget's test of the neutrals' trains is not as expected");
    const uint8_t coupling[] = {0x8B, 0x43, 0x28, 0xF6, 0xC4, 0x0C, 0x74, 0x07};   // ... / je 0x40ad0b
    if (patch::check(0x40acfc, coupling, sizeof coupling)) { patch::write_call(0x40acfc, nullptr, 0, reinterpret_cast<void*>(&mp_coupling_army), 6); ++sim; }
    else mp_hook_missing("Engine_HandleContact's test of army 0's cars is not as expected");
    const uint8_t coupled[] = {0xE8, 0x1B, 0xCC, 0xFF, 0xFF};   // call Engine_SetTrainCommand
    if (patch::check(0x40acd0, coupled, sizeof coupled)) { patch::write_call(0x40acd0, nullptr, 0, reinterpret_cast<void*>(&mp_coupled), 5); ++sim; }
    else mp_hook_missing("Engine_HandleContact's stop after a coupling is not as expected");
    const uint8_t couple_own_call[] = {0xE8, 0xA2, 0x67, 0xFD, 0xFF};   // call Train_HasArmy
    if (patch::check(0x431839, couple_own_call, sizeof couple_own_call)) { patch::write_call(0x431839, nullptr, 0, reinterpret_cast<void*>(&couple_own), 5); ++sim; }
    else mp_hook_missing("Player_HandleMouse's test of one's own car in the train to couple is not as expected");
    // the frame's gate: the simulation always runs, a frame that cannot be drawn is not drawn (g_mp_nodraw)
    const uint8_t gate[] = {0x8B, 0x47, 0x04, 0xA8, 0x08, 0x75, 0x09, 0xF6, 0x87, 0x9C, 0x22, 0x00, 0x00, 0x02, 0x74, 0x0B,
                            0x8B, 0x0D, 0x14, 0x9A, 0x4A, 0x00, 0xF6, 0x01, 0x01, 0x74, 0x19};
    if (patch::check(0x42367a, gate, sizeof gate)) { patch::write_call(0x42367a, nullptr, 0, reinterpret_cast<void*>(&mp_gate), sizeof gate, true); ++fixes; }
    else mp_hook_missing("GameWorld_Run's gate is not as expected - a frame held back would part the games");
    // the match held (lockstep-design.md section 14): the script's main (its call, or determinism.cpp's wrapper's
    // target when the probe wraps it) and the choice of the objects to update
    {
        bool main_ok = false;
        const uint8_t* site = reinterpret_cast<const uint8_t*>(MAIN_SCRIPT_CALL);
        if (site[0] == 0xE8) {
            const uintptr_t target = MAIN_SCRIPT_CALL + 5 + *reinterpret_cast<const int32_t*>(site + 1);
            if (target == WORLD_CALL_SCRIPT) {
                patch::write_call(MAIN_SCRIPT_CALL, nullptr, 0, reinterpret_cast<void*>(&mp_main_script), 5);
                main_ok = true;
            } else if (target == reinterpret_cast<uintptr_t>(&det_wrap_0) && g_det_target[0] == WORLD_CALL_SCRIPT) {
                g_det_target[0] = reinterpret_cast<uintptr_t>(&mp_main_script);
                main_ok = true;
            }
        }
        if (main_ok) ++fixes;
        else mp_hook_missing("GameWorld_Run's call of the script's main is not as expected - the pause could not hold the logic");
        const uint8_t objects[] = {0xF6, 0x47, 0x04, 0x10, 0x74, 0x1C};   // test byte [edi+4],0x10 / je 0x423b1d
        if (patch::check(OBJECTS_BRANCH, objects, sizeof objects)) {
            patch::write_call(OBJECTS_BRANCH, nullptr, 0, reinterpret_cast<void*>(&mp_objects_or_menu), sizeof objects, true);
            ++fixes;
        } else mp_hook_missing("GameWorld_Run's choice of the objects to update is not as expected - the pause could not hold the world");
    }
    // the drawing's "army 0": the highlight of the selected unit, the route markers, the units' numbers
    const uint8_t info_player[] = {0x8B, 0x81, 0x20, 0x02, 0x00, 0x00};
    if (patch::check(0x41e8c2, info_player, sizeof info_player)) { patch::write_call(0x41e8c2, nullptr, 0, reinterpret_cast<void*>(&mp_info_player), 6); ++fixes; }
    else mp_hook_missing("the drawing's player of the selection is not as expected");
    const uint8_t flagman_army0[] = {0x8B, 0x48, 0x28, 0xF6, 0xC5, 0x0C};
    for (uintptr_t site : {uintptr_t(0x408b2a), uintptr_t(0x40bb41)})
        if (patch::check(site, flagman_army0, sizeof flagman_army0)) { patch::write_call(site, nullptr, 0, reinterpret_cast<void*>(&mp_flagman_army), 6); ++fixes; }
        else mp_hook_missing("a test of the flagman's army 0 is not as expected");
    const uint8_t route1[] = {0x85, 0x70, 0x28, 0x0F, 0x85, 0xB0, 0x01, 0x00, 0x00};   // test [eax+0x28],esi / jne 0x4238e2
    if (patch::check(0x423729, route1, sizeof route1)) { patch::write_call(0x423729, nullptr, 0, reinterpret_cast<void*>(&mp_route1), 9, true); ++fixes; }
    else mp_hook_missing("the first route markers' test is not as expected");
    const uint8_t route2[] = {0x85, 0x70, 0x28, 0x75, 0x65};                           // test [eax+0x28],esi / jne 0x423a9e
    if (patch::check(0x423a34, route2, sizeof route2)) { patch::write_call(0x423a34, nullptr, 0, reinterpret_cast<void*>(&mp_route2), 5, true); ++fixes; }
    else mp_hook_missing("the second route markers' test is not as expected");
    const uint8_t info_army0[] = {0x8B, 0x46, 0x28, 0xF6, 0xC4, 0x0C};
    for (uintptr_t site : {uintptr_t(0x44c46c), uintptr_t(0x44c561)})
        if (patch::check(site, info_army0, sizeof info_army0)) { patch::write_call(site, nullptr, 0, reinterpret_cast<void*>(&mp_info_army), 6); ++fixes; }
        else mp_hook_missing("a test of the units' info of army 0 is not as expected");
    const uint8_t info_hidden_army1[] = {0x81, 0xF9, 0x00, 0x04, 0x00, 0x00};   // cmp ecx,0x400: a mine (VID 0x20000) of army 1 shows no info
    if (patch::check(0x44c282, info_hidden_army1, sizeof info_hidden_army1)) {
        const uint32_t enemy = static_cast<uint32_t>(1 - g_army) << 10;
        patch::write(0x44c284, &enemy, 4);
        ++fixes;
    } else mp_hook_missing("the hidden mines' test of army 1 is not as expected");
    // the steps' own pace (run_steps; LOCOFIX_MP_STEPLOCK=1: one step a picture, as before)
    if (!(GetEnvironmentVariableA("LOCOFIX_MP_STEPLOCK", value, sizeof value) && value[0] == '1')) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_qpf = f.QuadPart;
        g_step_ticks = g_qpf * 16 / 1000;
        // GameWorld_Run's slot: run_steps first, the x87 word's guard (fpu_word.cpp) under it before every step
        if (game_run_hook(RUN_MATCH_STEPS, reinterpret_cast<void*>(&run_steps), reinterpret_cast<uintptr_t*>(&g_run_orig),
                          "the match's steps (mp)"))
            ++fixes;
        else mp_hook_missing("GameWorld_Run's vtable slot is not as expected - one step a picture");
    }
    g_factions_enemy_bits = static_cast<uint32_t>(1 - g_army) << 10;   // the four tests factions.cpp took over
    const uint8_t enemy_army1[] = {0x3D, 0x00, 0x04, 0x00, 0x00};   // cmp eax,0x400: "the enemy is army 1" -> the other army
    for (uintptr_t site : {uintptr_t(0x431919), uintptr_t(0x431a1c), uintptr_t(0x4320be), uintptr_t(0x432125)})
        if (patch::check(site, enemy_army1, sizeof enemy_army1)) {
            const uint32_t enemy = static_cast<uint32_t>(1 - g_army) << 10;
            patch::write(site + 1, &enemy, 4);
            ++fixes;
        } else if (!factions_enemy_tests())   // factions.cpp takes the four over in every game, from g_factions_enemy_bits
            mp_hook_missing("a test of the enemy army 1 is not as expected");
    g_mp_installing = false;
    g_on = true;
    patch::log("mp: %d interface checks of army 0 made the local army's here, the enemy tests through factions.cpp (%s); "
               "%d of 5 rules of army 0 for both armies (targeting, coupling)", fixes, g_factions_enemy_bits ? "army 1" : "army 0", sim);
    patch::log("mp: army %d, %s, seed %s, turn %u steps, delay %s; %d of %zu functions and %zu Action slots as commands",
               g_army, g_net ? (g_hosting ? "hosting" : "joining") : "loopback", seed.c_str(), TURN_STEPS,
               g_net ? "at the handshake" : (std::to_string(DELAY) + " turns").c_str(), hooked,
               sizeof hooks / sizeof hooks[0] + 2, sizeof action_slots / sizeof action_slots[0]);
}
