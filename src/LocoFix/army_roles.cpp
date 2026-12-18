// What each army is in the running level: its controller and how it stands to the others (army_roles.h,
// docs/dev/armies.md).
//
// The defaults are the original game's rules, read from the engine and the scripts, kept here and not as tests of
// army numbers elsewhere: army 0 the player (Player type 1, World_Construct; the scripts' SetMoney(0, MONEY), the
// mines' income), army 1 the computer's enemy (TrainsTact, SetMoney(1, 999999)), army 2 the neutrals (no orders),
// army 3 the pirates (only their scripts' orders). Who fires on its own as Object_FindTarget's army test (0x449f7b ...
// 0x449ff3): at another army's units, never at army 2's - so the neutrals' aggressive guns fire at 0, 1 and 3 alike;
// with the editor's FACTIONS (factions.cpp) an army of FACTIONS_PEACEFUL answers only a grudge (per object) and the
// pirates otherwise fire at every side, the neutrals too. A click attacks as Player_HandleMouse's four tests of the
// enemy (factions.cpp's enemy_test): army 1, with FACTIONS army 3 as well.
//
// A network match (mp.cpp): its players' armies are players (the host's 0, the joiner's 1), neither the computer's
// (the scripts' PVP: no TrainsTact, no endless money); each one's click attacks the other players' armies (mp.cpp
// turns the engine's "army 1" into the other army's); the rest as by default. Every machine of the match derives the
// same - the local player is no part of it.
#include "army_roles.h"

#include <cstdint>
#include <cstdlib>

bool mp_on();                        // mp.cpp: the network mode
int mp_player_army(int player);      // mp.cpp: the army of a match player's number, -1 none
int mp_salute_army(void* unit);      // mp.cpp: the army of the last salute command run on the unit, -1 none
bool factions_pirates();             // factions.cpp: the map has FACTIONS
unsigned factions_peaceful();        // factions.cpp: the armies that answer only a grudge (FACTIONS_PEACEFUL)

namespace {

constexpr int EXTERN_ARMY_ROLE = 193;     // ArmyRole(int army, int what)
constexpr int EXTERN_PLAYER_ARMY = 194;   // PlayerArmy(int player)
constexpr int EXTERN_SALUTE_ARMY = 195;   // SaluteArmy(int unit)
// the original game's armies, for its default roles only
constexpr int PLAYER = 0, ENEMY = 1, NEUTRALS = 2, PIRATES = 3;

constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;   // void __thiscall Script_PushInt(Script*, int)
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
constexpr uintptr_t WORLD_POP_OBJECT = 0x442a40;   // int __thiscall World_PopObject(World*): a script's object argument
using PopObject_t = int(__fastcall*)(uint8_t* world, void* edx);

// A script value (script_value.h): flags (1 a text, 2 an int), the int at +4, the text at +8.
struct Value {
    uint8_t flags;
    uint8_t reserved[3];
    int32_t value;
    char* text;
};

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    const Value& v = values[--count];
    return (v.flags & 1) && v.text ? std::atoi(v.text) : v.value;
}

void push(uint8_t* world, int value) { reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, value); }

unsigned bit(int army) { return 1u << army; }

bool peaceful(int army) { return factions_pirates() && ((factions_peaceful() >> army) & 1) && army > ENEMY; }

// Object_FindTarget's rule, FACTIONS' where the map has them.
unsigned fires_of(int army) {
    if (peaceful(army)) return 0;   // only a grudge, per object
    unsigned bits = 0;
    for (int b = 0; b < ARMY_COUNT; ++b)
        if (b != army && b != NEUTRALS) bits |= bit(b);
    if (factions_pirates() && army == PIRATES) bits |= bit(NEUTRALS);   // every side
    return bits;
}

int match_player_of(int army) {
    for (int p = 0; p < ARMY_COUNT; ++p)
        if (mp_player_army(p) == army) return p;
    return -1;
}

}  // namespace

ArmyRole army_role(int army) {
    ArmyRole r;
    if (army < 0 || army >= ARMY_COUNT) return r;
    r.fires = fires_of(army);
    const unsigned pirates = factions_pirates() ? bit(PIRATES) : 0;
    if (mp_on()) {
        const int p = match_player_of(army);
        if (p >= 0) {
            r.control = ArmyControl::Player;
            r.player = p;
            for (int b = 0; b < ARMY_COUNT; ++b)
                if (b != army && match_player_of(b) >= 0) r.attacks |= bit(b);
            r.attacks |= pirates & ~bit(army);
        } else if (army == PIRATES) {
            r.control = ArmyControl::Computer;
            r.ai = ArmyAI::Orders;
        }
        return r;
    }
    if (army == PLAYER) {
        r.control = ArmyControl::Player;
        r.player = 0;
        r.attacks = bit(ENEMY) | pirates;
    } else if (army == ENEMY) {
        r.control = ArmyControl::Computer;
        r.ai = ArmyAI::Full;
    } else if (army == PIRATES) {
        r.control = ArmyControl::Computer;
        r.ai = ArmyAI::Orders;
    }
    return r;
}

bool army_is_player(int army) { return army_role(army).control == ArmyControl::Player; }

int player_army(int player) {
    if (player < 0) return -1;
    for (int a = 0; a < ARMY_COUNT; ++a)
        if (army_role(a).player == player) return a;
    return -1;
}

int army_players() {
    int n = 0;
    for (int a = 0; a < ARMY_COUNT; ++a)
        if (army_is_player(a)) ++n;
    return n;
}

namespace {
bool has(unsigned bits, int other) { return other >= 0 && other < ARMY_COUNT && ((bits >> other) & 1) != 0; }
}  // namespace

bool army_fires_at(int army, int other) { return has(army_role(army).fires, other); }
bool army_attacks(int army, int other) { return has(army_role(army).attacks, other); }
bool armies_allied(int army, int other) { return has(army_role(army).allies, other); }

bool army_sees_hidden(int viewer, int army) { return army >= 0 && army < ARMY_COUNT && (army == viewer || armies_allied(viewer, army)); }

bool army_roles_extern(unsigned char* world, int function) {
    if (function == EXTERN_ARMY_ROLE) {
        const int what = pop_int(world);   // the arguments: the last on top
        const ArmyRole r = army_role(pop_int(world));
        push(world, what == 0   ? static_cast<int>(r.control)
                    : what == 1 ? r.player
                    : what == 2 ? static_cast<int>(r.ai)
                    : what == 3 ? static_cast<int>(r.fires)
                    : what == 4 ? static_cast<int>(r.attacks)
                    : what == 5 ? static_cast<int>(r.allies)
                                : -1);
        return true;
    }
    if (function == EXTERN_PLAYER_ARMY) {
        push(world, player_army(pop_int(world)));
        return true;
    }
    if (function == EXTERN_SALUTE_ARMY) {
        // the single game: a unit salutes at a click of its one player (Player_HandleInput sends ACT 9) - as the game
        // gave the coin, whatever the unit; a match: the army whose command it was (mp.cpp records it as it runs the
        // command, at the same step on both machines)
        void* unit = reinterpret_cast<void*>(static_cast<uintptr_t>(reinterpret_cast<PopObject_t>(WORLD_POP_OBJECT)(world, nullptr)));
        push(world, mp_on() ? mp_salute_army(unit) : player_army(0));
        return true;
    }
    return false;
}
