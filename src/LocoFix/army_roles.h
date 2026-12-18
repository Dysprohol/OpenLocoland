// What each army is in the running level: who controls it and how it stands to each other army (docs/dev/armies.md).
// The one place that says it - for any army 0-3, in the single game and in a network match alike, the same on every
// machine of a match: a rule (who shoots, who earns, who wins) asks this; the interface of one machine (its panels,
// its messages, what it may click) asks World.army, the local player's army, never this.
#pragma once

constexpr int ARMY_COUNT = 4;

enum class ArmyControl : int {
    Nobody = 0,     // no one gives it orders (the game's neutrals, army 2)
    Player = 1,     // a player of the level - ArmyRole::player says which
    Computer = 2,   // the computer - ArmyRole::ai says how it plays
};

// How the computer plays an army it controls - by what it does, not by a colour.
enum class ArmyAI : int {
    None = 0,
    Full = 1,     // builds, attacks and guards on its own: the missions' enemy (trainstact.lgc's TrainsTact,
                  // ai_events.lgc), on endless money
    Orders = 2,   // only what the map's author wrote: arrivals, orders, the factories' plans (the pirates' scripts)
};

struct ArmyRole {
    ArmyControl control = ArmyControl::Nobody;
    int player = -1;           // a player's number (0 the first; in a match the host 0, the joiner 1), else -1
    ArmyAI ai = ArmyAI::None;  // how the computer plays it, when the computer controls it
    unsigned fires = 0;        // bit b: its units fire on their own at army b's (Object_FindTarget's rule; a neutral
                               // also at whoever hit it, per object: factions.cpp's grudge)
    unsigned attacks = 0;      // bit b: its player's right click attacks army b's objects (the attack cursor; the
                               // neutrals' trains as well, per object). 0 for an army without a player
    unsigned allies = 0;       // bit b: army b is on its side (none yet: no level has allies)
};

// The role of an army (0-3; any other number: nobody's, no relations). Derived at each call from what the level has
// - a network match's players (mp.cpp), the map's FACTIONS and FACTIONS_PEACEFUL (factions.cpp), else the original
// game's rules as the default: 0 the player, 1 the computer's enemy (Full), 2 the neutrals (nobody), 3 the pirates
// (Orders). The default may be uneven, as the original is (army 0 fires at army 3 on its own, its click attacks only
// army 1). The player's side (PLAYER_SIDE, armyside.lgc) changes only the colours: the player is army 0 in the
// engine on every side.
ArmyRole army_role(int army);
bool army_is_player(int army);
int player_army(int player);              // the army of a player's number, -1 when there is no such player
int army_players();                       // how many players the level has
bool army_fires_at(int army, int other);  // army's units fire on their own at other's (army_role(army).fires)
bool army_attacks(int army, int other);   // army's player's click attacks other's objects
bool armies_allied(int army, int other);
// What a player of army `viewer` is shown of army's hidden objects (a mine on the rails, VID flag 0x20000; the
// interface only, unit_info.cpp): its own side's - its own army's and its allies' -, never an enemy's or a third's.
bool army_sees_hidden(int viewer, int army);

// The scripts' functions (restart.cpp's hook of Script_CallExtern; maps\script\armies.lgc declares them):
//   ArmyRole(army, what) 193 - what 0 the control (0 nobody, 1 a player, 2 the computer), 1 the player's number
//     (-1), 2 how the computer plays (0 none, 1 full, 2 orders), 3 the fires bits, 4 the attacks bits, 5 the allies
//     bits; -1 for any other what
//   PlayerArmy(player) 194 - the army of a player's number, -1
//   SaluteArmy(unit) 195 - the army whose player made the unit salute (a click: a creature's coin,
//     ai_default_event.lgc's AddDenguOf), -1 for no one's
bool army_roles_extern(unsigned char* world, int function);
