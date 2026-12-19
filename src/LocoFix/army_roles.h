// What each army is in the running level: who controls it and how it stands to each other army (docs/dev/armies.md).
// The one place that says it - for any army, in the single game, the editor's test play and a network match alike,
// the same on every machine of a match: a rule (who shoots, who earns, who wins) asks this; the interface of one
// machine (its panels, its messages, what it may click) asks it about the local player's army (local_army.h).
//
// An army's number is its colour on the map and nothing else - that is the aim: code outside this module and its
// table of defaults asks the role and does not test an army's number. It is not reached yet: the engine, the
// scripts, the editor and parts of LocoFix still do, and tools/test_army_numbers.py counts every such place
// (tools/army_numbers.txt, in CI: a file may lose places, never gain one).
//
// The roles are a small table, computed when a level loads and when the match's players change, and read from then
// on: a question is an array read.
#pragma once

#include <cstdint>
#include <iosfwd>
#include <string>

constexpr int ARMY_COUNT = 4;   // the engine's: two bits of an object's flags (bits 10-11)

enum class ArmyControl : int {
    Nobody = 0,     // no one gives it orders (the original's neutrals)
    Player = 1,     // a player of the level - ArmyRole::player says which
    Computer = 2,   // the computer - ArmyRole::ai says how it plays
};

// How the computer plays an army it controls - by what it does, not by a colour.
enum class ArmyAI : int {
    None = 0,
    Full = 1,     // builds, attacks and guards on its own: the missions' enemy (trainstact.lgc's TrainsTact,
                  // ai_events.lgc)
    Orders = 2,   // only what the map's author wrote: arrivals, orders, the factories' plans (the original's pirates)
};

// How an army treats another: the map author's choice for each ordered pair, A toward B (B toward A is a choice of
// its own). What its units do while no one has ordered them anything, and what its player's click may do.
enum class ArmyStance : uint8_t {
    Never = 0,     // NEVER: they do not take B's as targets, and A's player's right click does not attack them
    Fires = 1,     // FIGHTS: they take B's units as targets on their own (Object_FindTarget's rule)
    Answers = 2,   // ANSWERS: they fire only at those of B that attacked them - the grudge, per object (factions.cpp)
    Counters = 3,  // only on a map without a table of its own, where B only answers: they fire at those of B that
                   // hold a grudge against A - the units A has provoked (the editor's FACTIONS rules as they were)
};

struct ArmyRole {
    ArmyControl control = ArmyControl::Nobody;
    int player = -1;           // a player's number (0 the first; in a match the host 0, the joiner 1), else -1
    ArmyAI ai = ArmyAI::None;  // how the computer plays it, when the computer controls it
    unsigned fires = 0;        // bit b: its units fire on their own at army b's (ArmyStance::Fires)
    unsigned answers = 0;      // bit b: its units fire back at army b's that hit them (ArmyStance::Answers)
    unsigned trains = 0;       // bit b: its units take army b's trains as targets whatever the stance - while the
                               // level's script lets them (SetEnemyCanAttackNeutralTrains: the computer that builds
                               // and attacks, at nobody's trains)
    unsigned attacks = 0;      // bit b: its player's right click attacks army b's objects (the attack cursor). 0
                               // for an army without a player
    unsigned neutral_trains = 0;  // bit b: army b's trains are its "neutral trains" - the editor's NEUTRAL TRAINS (the
                               // map's, a train's own) says how it treats them: the computer that builds and attacks
                               // toward nobody's army (the original's army 1 toward army 2), as `trains`
    unsigned train_clicks = 0; // bit b: its player's right click attacks army b's trains though no other object
                               // of b's (the original: the neutrals' trains). Only on a map without a table of its
                               // own: with one the click follows the stance - NEVER stops it, anything else is
                               // in `attacks`
    unsigned allies = 0;       // bit b: army b is on its side
    unsigned foes = 0;         // bit b: army b is its enemy in the goals and the score (beat the enemy, a target
                               // the enemy took, the points for what is destroyed) - a thing apart from the
                               // stance: with a table of its own every army it FIGHTS (one it only answers or never
                               // fires at is no enemy to beat); without one only the original's - the other side
                               // of the war (the player's: the computer's enemy), as those maps were made
    bool captures = false;     // the computer's army takes buildings that can be captured (a map's setting; a
                               // player's army always may, the original's computer never does)
    bool endless_money = false;   // the computer builds without paying (the original's enemy); else from an account
    int start_money = -1;      // the account's sum at the level's start, -1: not set by the roles (a player's army
                               // has the map's MONEY, a match's money)
    int income = 0;            // what the account gets a minute on top of what the army earns
};

// The role of an army (any other number: nobody's, no relations) and a pair's stance: reads of the table.
const ArmyRole& army_role(int army);
ArmyStance army_stance(int from, int to);
bool army_is_player(int army);
int player_army(int player);              // the army of a player's number, -1 when there is no such player (a player
                                          // keeps its number whoever else is there: there may be a 1 without a 0)
int first_player_army();                  // the army of the lowest player's number there is, -1 without a player
int army_players();                       // how many players the level has
bool army_fires_at(int army, int other);  // army's units fire on their own at other's
bool army_attacks(int army, int other);   // army's player's click attacks other's objects
bool army_attacks_trains(int army, int other);   // ... or other's trains at least (attacks, or train_clicks)
// Whether the army pays for what its depots build (Player_CanBuild's money test, local_view.cpp): a player's army,
// and the computer's that has an account; the computer with endless money, the pirates and nobody's do not.
bool army_pays(int army);
// A train of several armies' cars: whose it is (unit_commander.cpp - whose orders it takes, which of its cars a
// player's guns spare, which keep their pursuers after a coupling, whether one's own car in it is enough to couple
// to it). With the original game's roles - a map without a table of its own, outside a match - each car is its own
// army's and the engine's rules stand as they are: the original lets the player drive off the enemy's train that
// took a car of his, and the levels against the computer were made with that. Where somebody chose the roles - the
// map's author in a table, a match in its players - the whole train is its locomotive's army's (docs/dev/changes.md
// 329, 332, 333: what two players cannot share). The one place where two rules of the game stand side by side; the
// table is the switch, not the kind of game. Decided when the table is computed.
bool army_train_by_locomotive();
bool armies_allied(int army, int other);
bool army_foe_of(int army, int other);    // other is army's enemy in the goals and the score
// What a player of army `viewer` is shown of army's hidden objects (a mine on the rails, VID flag 0x20000; the
// interface only, unit_info.cpp): its own side's - its own army's and its allies' -, never an enemy's or a third's.
bool army_sees_hidden(int viewer, int army);
unsigned armies_of(ArmyControl control);  // the armies with that controller, bit a: army a
bool army_roles_editor_rules();           // the level's map has the editor's fight rules (FACTIONS); a look asks it

// Whether a unit of army `from` may take one of army `to` as its target on its own (Object_FindTarget's army test,
// factions.cpp's may_target), from the table and what the two objects are:
//   any_army       the shooter's weapon takes every army (its flag 0x80, P_AttackAnyArmy: the game's only one is
//                  the money crate's way of being picked up)
//   crate          the shooter is the money crate: no side in a fight, it keeps the engine's test
//   train          the target is a train's car (the table's `trains`; whether the level's script lets the
//                  computer's guns take nobody's trains - SetEnemyCanAttackNeutralTrains - this module asks itself)
//   own            for a pair of `neutral_trains`: the train's own NEUTRAL TRAINS (an ArmyStance; -1 none: the map's)
//   rides          the target is a train's car or rides on one (a combat car's turret)
// A pair of `neutral_trains`, its target a train's (rides): the train's own value, else the map's NEUTRAL TRAINS -
// NEVER no (whatever was hit, a weapon for every army too), FIRES yes for the car itself (the turret as the pair's
// stance), ONLY WHEN HIT the pair's stance without the script's switch; the map's FIRES is that switch.
// ShooterGrudge / TargetGrudge: yes when the shooter holds a grudge against the target's army (ANSWERS) / the target
// against the shooter's (Counters) - the caller keeps the grudges. NEVER is no, whatever was hit.
enum class ArmyTarget : int { No = 0, Yes = 1, ShooterGrudge = 2, TargetGrudge = 3 };
ArmyTarget army_target_rule(int from, int to, bool any_army, bool crate, bool train, int own = -1, bool rides = false);

// What a map's script says about its armies: the lines this module reads as the level loads. The scripts themselves
// never read them (the game's compiler ends a skipped #ifdef at the first #endif inside it): they ask ArmyRole.
//
//   #define ROLE_ARMY<n> <r>       0 nobody, 1 a player, 2 the computer that builds and attacks (Full), 3 the
//                                  computer that follows only the author's orders (Orders). A map with one such line
//                                  has a table of its own; an army without a line keeps its original role
//   #define ARMY_STANCE<n> "-FAN"  how army n treats armies 0, 1, 2 and 3: exactly four signs, each one of F
//                                  fights, A answers, N never, - not said (its own place: any of them). Each way
//                                  is said apart: army 1's line says how 1 treats 0, army 0's how 0 treats 1. Not
//                                  said: two armies that both have a controller fight, any other pair answers
//   #define ARMY_ALLIES "02 13"    the sides: each group of digits is one side ("012": three armies on one) -
//                                  never, both ways, whatever their lines say, their trains too
//   #define ROLE_CAPTURES<n> 1     the computer's army n takes buildings that can be captured
//   #define ROLE_MONEY<n> <sum>    the computer's army n pays from an account that starts with the sum (no line:
//                                  the full AI builds on endless money)
//   #define ROLE_INCOME<n> <sum>   and gets that much a minute
//
// Only these signs. The game's own compiler reads the lines too and ends the game at a ? between a script's words
// ("? not supported in this version"); inside a line's quotes it does not look, so "F?AN" is this reader's to
// refuse - but in an #ifdef it skips it does, and such a line there stops the map from loading. A line with anything else - another sign, a role's
// number that is none, a list that names an army twice - is not read at all (ArmyMapRules::refused, said in the
// log); the first line of a name counts, refused or not. A line in a comment is not read; one inside an #ifdef is.
//
// A map without a table has the original roles, with the editor's FACTIONS / FACTIONS_PEACEFUL where it has them:
//   #define FACTIONS 1             the editor's fight rules (every map the editor saves)
//   #define FACTIONS_PEACEFUL <m>  bit n: army n answers only whoever attacks it (4 without the line)
//   #define NEUTRAL_TRAINS_NEVER 1 the editor's NEUTRAL TRAINS at NEVER: the pairs of `neutral_trains` never take
//                                  those trains (FIRES is the script's switch, `#define NEUTRAL_TRAINS 1`; ONLY WHEN
//                                  HIT no line), with or without a table
struct ArmyMapRules {
    bool factions = false;
    unsigned peaceful = 4;
    bool trains_never = false;                   // NEUTRAL_TRAINS_NEVER
    bool table = false;                          // the map has ROLE_ARMY lines
    int role[ARMY_COUNT] = {-1, -1, -1, -1};     // ROLE_ARMY<n>, -1 without a line
    int stance[ARMY_COUNT][ARMY_COUNT] = {{-1, -1, -1, -1}, {-1, -1, -1, -1}, {-1, -1, -1, -1}, {-1, -1, -1, -1}};
                                                 // ARMY_STANCE<n>: [n][b] an ArmyStance, -1 not said
    unsigned allies[ARMY_COUNT] = {};            // ARMY_ALLIES, bit b: on one side
    int captures[ARMY_COUNT] = {-1, -1, -1, -1};
    int money[ARMY_COUNT] = {-1, -1, -1, -1};
    int income[ARMY_COUNT] = {-1, -1, -1, -1};
    std::string refused;                         // the table's lines that were not read: "line 12: #define ..."
};
ArmyMapRules army_rules_read(std::istream& script);

// What decides the roles; each of these computes the table again.
void army_roles_set(const ArmyMapRules& rules);   // the map's rules (the tests; army_roles_level_loading)
void army_roles_level_loading(const char* map);   // frame_limit.cpp's Level_Load wrapper, before a level loads
void army_roles_players_changed();                // mp.cpp: the match's players are known, or changed

// The scripts' functions (restart.cpp's hook of Script_CallExtern; maps\script\armies.lgc declares them):
//   ArmyRole(army, what) 193 - what 0 the control (0 nobody, 1 a player, 2 the computer), 1 the player's number
//     (-1), 2 how the computer plays (0 none, 1 full, 2 orders), 3 the fires bits, 4 the attacks bits, 5 the allies
//     bits, 6 the answers bits, 7 whether it captures, 8 its account's start (-1 endless money for the computer's
//     full AI, -1 not set by the roles for any other), 9 its income a minute, 10 the foes bits, 11 the trains
//     bits, 12 the train clicks' bits; -1 for any other what
//   PlayerArmy(player) 194 - the army of a player's number, -1
//   SaluteArmy(unit) 195 - the army whose player made the unit salute (a click: a creature's coin,
//     ai_default_event.lgc's AddDenguOf), -1 for no one's
bool army_roles_extern(unsigned char* world, int function);
