// What each army is in the running level: its controller and how it stands to the others (army_roles.h,
// docs/dev/armies.md). The table is computed here, from three things, and read everywhere else:
//
//  1. the map's own table (ROLE_ARMY<n>, ARMY_STANCE<n>, ARMY_ALLIES and the computer's settings, army_roles.h), when
//     its script has one;
//  2. else the original game's roles (ORIGINAL below, the one table of defaults), with the editor's FACTIONS and
//     FACTIONS_PEACEFUL where the map has them - kept exactly as the game and the editor's maps played before there
//     was a table, their uneven parts too (legacy_stance, legacy_attacks);
//  3. who the players are: a network match's (mp.cpp's list, a player's number -> the army), else the one player of
//     the single game, who has the first army the table gives a player.
//
// The original's rules, read from the engine and the scripts. Army 0 the player (Player type 1, World_Construct; the
// scripts' SetMoney(0, MONEY), the mines' income), army 1 the computer's enemy (TrainsTact, SetMoney(1, 999999)),
// army 2 the neutrals (no orders), army 3 the pirates (only their scripts' orders). Who fires on its own is
// Object_FindTarget's army test (0x449f7b ... 0x449ff3): at another army's units, never at the neutrals' - so the
// neutrals' aggressive guns fire at the three others alike. A click attacks as Player_HandleMouse's tests of the
// enemy: the computer's enemy only. With the editor's FACTIONS an army of FACTIONS_PEACEFUL answers only whoever hit
// it and is fired at first only by an army against all sides (a neutral or pirate army that is not peaceful); every
// other pair fires; the click attacks the pirates too. A network match changes none of it: its two players' armies
// fire at each other as the player and the enemy did, and each one's click attacks the other.
#include "army_roles.h"

#include "patch.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <istream>
#include <string>

int mp_player_army(int player);      // mp.cpp: the army of a match player's number, -1 none (always, outside a match)
int mp_salute_army(void* unit);      // mp.cpp: the army of the last salute command run on the unit, -1 none
// factions.cpp: the engine's state of the script's SetEnemyCanAttackNeutralTrains (World flag 2), read for this
// module alone - the level's script may set it at any step
bool engine_neutral_trains();

namespace {

constexpr int EXTERN_ARMY_ROLE = 193;     // ArmyRole(int army, int what)
constexpr int EXTERN_PLAYER_ARMY = 194;   // PlayerArmy(int player)
constexpr int EXTERN_SALUTE_ARMY = 195;   // SaluteArmy(int unit)

// ---- the table of defaults: the original game's roles ----
struct Original {
    ArmyControl control;
    ArmyAI ai;
};
constexpr Original ORIGINAL[ARMY_COUNT] = {
    {ArmyControl::Player, ArmyAI::None},       // 0 green: the player
    {ArmyControl::Computer, ArmyAI::Full},     // 1 red: the computer's enemy
    {ArmyControl::Nobody, ArmyAI::None},       // 2 yellow: the neutrals
    {ArmyControl::Computer, ArmyAI::Orders},   // 3 black: the pirates
};
// A player's seat nobody sits on (a map's table gives more armies a player than the game has players): the
// computer plays it, the way it plays the missions' enemy.
constexpr Original OPEN_SEAT = {ArmyControl::Computer, ArmyAI::Full};
// The values of ROLE_ARMY<n>.
constexpr Original ROLE_VALUES[] = {
    {ArmyControl::Nobody, ArmyAI::None},
    {ArmyControl::Player, ArmyAI::None},
    {ArmyControl::Computer, ArmyAI::Full},
    {ArmyControl::Computer, ArmyAI::Orders},
};
constexpr int ROLE_VALUE_COUNT = static_cast<int>(sizeof ROLE_VALUES / sizeof ROLE_VALUES[0]);

constexpr unsigned bit(int army) { return 1u << army; }
constexpr unsigned ALL_ARMIES = bit(ARMY_COUNT) - 1;

struct Table {
    ArmyRole role[ARMY_COUNT];
    ArmyStance stance[ARMY_COUNT][ARMY_COUNT] = {};
    int seat[ARMY_COUNT] = {};   // a player's number -> the army
    int players = 0;
    bool editor_rules = false;
};

ArmyMapRules g_rules;   // the loaded level's
Table g_table;
bool g_built = false;
const ArmyRole NOBODYS;   // an army number out of the range

// ---- a map without a table: the original, with FACTIONS ----

// The two sides of the original's war - the player and the computer's enemy: FACTIONS_PEACEFUL never counts for
// them, they always fight each other.
bool at_war(int army) { return ORIGINAL[army].control == ArmyControl::Player || ORIGINAL[army].ai == ArmyAI::Full; }

bool legacy_peaceful(const ArmyMapRules& rules, int army) {
    return rules.factions && (rules.peaceful & bit(army)) != 0 && !at_war(army);
}

ArmyStance legacy_stance(const ArmyMapRules& rules, int from, int to) {
    if (!rules.factions)   // the engine: at every other army's units but the neutrals'
        return from != to && ORIGINAL[to].control != ArmyControl::Nobody ? ArmyStance::Fires : ArmyStance::Never;
    // a peaceful army answers only a grudge - whatever it is asked about, its own army too (a weapon for every
    // army in its hands fired at no one of its own)
    if (legacy_peaceful(rules, from)) return ArmyStance::Answers;
    if (from == to) return ArmyStance::Never;
    // a peaceful army is fired at first only by an army against all sides; the two sides of the war fire at those
    // of it that hold a grudge against them
    if (legacy_peaceful(rules, to)) return at_war(from) ? ArmyStance::Counters : ArmyStance::Fires;
    return ArmyStance::Fires;
}

// A player's click: the sides of the original's war, and with FACTIONS the pirates, whichever way they fight (a hit
// gives the peaceful ones their grudge) - not the neutrals (their trains per object, the engine's own test).
unsigned legacy_attacks(const ArmyMapRules& rules, int army) {
    unsigned bits = 0;
    for (int b = 0; b < ARMY_COUNT; ++b)
        if (b != army && (at_war(b) || (rules.factions && ORIGINAL[b].ai == ArmyAI::Orders))) bits |= bit(b);
    return bits;
}

// The enemy in the goals and the score: the other side of the original's war.
unsigned legacy_foes(int army) {
    unsigned bits = 0;
    if (at_war(army))
        for (int b = 0; b < ARMY_COUNT; ++b)
            if (b != army && at_war(b)) bits |= bit(b);
    return bits;
}

// ---- computing the table ----

void build() {
    const ArmyMapRules& rules = g_rules;
    Table t;
    t.editor_rules = rules.factions;
    // who controls each army, before the players sit down
    Original base[ARMY_COUNT];
    for (int a = 0; a < ARMY_COUNT; ++a)
        base[a] = rules.table && rules.role[a] >= 0 && rules.role[a] < ROLE_VALUE_COUNT ? ROLE_VALUES[rules.role[a]] : ORIGINAL[a];
    // the players: a match's, else the single game's one player on the first army that has a player
    for (int p = 0; p < ARMY_COUNT; ++p) t.seat[p] = -1;
    for (int p = 0; p < ARMY_COUNT; ++p) {
        const int a = mp_player_army(p);
        if (a >= 0 && a < ARMY_COUNT) t.seat[t.players++] = a;
    }
    if (!t.players)
        for (int a = 0; a < ARMY_COUNT && !t.players; ++a)
            if (base[a].control == ArmyControl::Player) t.seat[t.players++] = a;
    for (int a = 0; a < ARMY_COUNT; ++a) {
        ArmyRole& r = t.role[a];
        Original o = base[a];
        for (int p = 0; p < t.players; ++p)
            if (t.seat[p] == a) r.player = p;
        if (r.player >= 0) o = {ArmyControl::Player, ArmyAI::None};
        else if (o.control == ArmyControl::Player) o = OPEN_SEAT;
        r.control = o.control;
        r.ai = o.ai;
        if (r.control == ArmyControl::Computer) {
            r.captures = rules.table && rules.captures[a] > 0;
            if (r.ai == ArmyAI::Full) {
                r.endless_money = !(rules.table && rules.money[a] >= 0);
                if (!r.endless_money) {
                    r.start_money = rules.money[a];
                    r.income = rules.income[a] > 0 ? rules.income[a] : 0;
                }
            }
        }
    }
    // how each stands to each
    for (int a = 0; a < ARMY_COUNT; ++a)
        for (int b = 0; b < ARMY_COUNT; ++b) {
            ArmyStance s;
            if (!rules.table) s = legacy_stance(rules, a, b);
            else if (a == b) s = ArmyStance::Never;
            else if (rules.allies[a] & bit(b)) s = ArmyStance::Never;
            else if (rules.stance[a][b] >= 0) s = static_cast<ArmyStance>(rules.stance[a][b]);   // the author's choice
            else if (base[a].control != ArmyControl::Nobody && base[b].control != ArmyControl::Nobody) s = ArmyStance::Fires;
            else s = ArmyStance::Answers;
            t.stance[a][b] = s;
            if (a == b) continue;
            if (s == ArmyStance::Fires) t.role[a].fires |= bit(b);
            if (s == ArmyStance::Answers) t.role[a].answers |= bit(b);
            // nobody's trains, for the computer that builds and attacks, while the level's script lets it (the
            // original's army 1 at army 2's)
            if (t.role[a].ai == ArmyAI::Full && t.role[b].control == ArmyControl::Nobody) t.role[a].trains |= bit(b);
        }
    for (int a = 0; a < ARMY_COUNT; ++a) {
        ArmyRole& r = t.role[a];
        if (rules.table) r.allies = rules.allies[a] & ALL_ARMIES & ~bit(a);
        // a player's click: with a table whatever its army fights or answers (NEVER: no attack); else the original's
        if (r.control == ArmyControl::Player) r.attacks = rules.table ? (r.fires | r.answers) : legacy_attacks(rules, a);
        r.foes = rules.table ? r.fires : legacy_foes(a);
    }
    g_table = t;
    g_built = true;
}

const Table& table() {
    if (!g_built) build();
    return g_table;
}

bool in_range(int army) { return army >= 0 && army < ARMY_COUNT; }
bool has(unsigned bits, int other) { return in_range(other) && ((bits >> other) & 1) != 0; }

// ---- reading a map's script ----

// "#define <name>" at the line's start (after blanks), a blank after the name: the rest of the line, else null.
const char* define_value(const std::string& line, const char* name) {
    const size_t start = line.find_first_not_of(" \t");
    static const std::string KEY = "#define";
    if (start == std::string::npos || line.compare(start, KEY.size(), KEY) != 0) return nullptr;
    const size_t n = line.find_first_not_of(" \t", start + KEY.size());
    if (n == std::string::npos || n == start + KEY.size()) return nullptr;
    const size_t length = std::strlen(name);
    if (line.compare(n, length, name) != 0) return nullptr;
    const size_t after = n + length;
    if (after >= line.size() || (line[after] != ' ' && line[after] != '\t')) return nullptr;
    return line.c_str() + after;
}

// "FAN-": how an army treats armies 0 ... 3, a letter each (in quotes or not); any other sign says nothing.
void read_stances(const char* text, int (&out)[ARMY_COUNT]) {
    const char* c = text;
    while (*c == ' ' || *c == '\t' || *c == '"') ++c;
    for (int b = 0; b < ARMY_COUNT && *c && *c != '"' && *c != ' ' && *c != '\t' && *c != '\r'; ++b, ++c) {
        if (*c == 'F' || *c == 'f') out[b] = static_cast<int>(ArmyStance::Fires);
        else if (*c == 'A' || *c == 'a') out[b] = static_cast<int>(ArmyStance::Answers);
        else if (*c == 'N' || *c == 'n') out[b] = static_cast<int>(ArmyStance::Never);
    }
}

// The pairs of a list such as "01 03 13" into the masks, both ways.
void read_pairs(const char* text, unsigned (&out)[ARMY_COUNT]) {
    int first = -1;
    for (const char* c = text; *c && !(c[0] == '/' && c[1] == '/'); ++c) {
        if (*c < '0' || *c > '9') {
            first = -1;
            continue;
        }
        const int army = *c - '0';
        if (first < 0) {
            first = army;
            continue;
        }
        if (in_range(first) && in_range(army) && first != army) {
            out[first] |= bit(army);
            out[army] |= bit(first);
        }
        first = -1;
    }
}

// "<NAME><n> <value>": the army's number into `army`, the value's start returned.
const char* army_define(const std::string& line, const char* name, int& army) {
    for (int a = 0; a < ARMY_COUNT; ++a) {
        const std::string full = name + std::to_string(a);
        if (const char* value = define_value(line, full.c_str())) {
            army = a;
            return value;
        }
    }
    return nullptr;
}

}  // namespace

ArmyMapRules army_rules_read(std::istream& script) {
    ArmyMapRules rules;
    bool peaceful_read = false, allies_read = false, stance_read[ARMY_COUNT] = {};
    std::string line;
    while (std::getline(script, line)) {
        // FACTIONS and FACTIONS_PEACEFUL exactly as factions.cpp read them before the table: the first takes the
        // whole line (blanks at its end apart) with one blank between its words, the second its first line
        {
            std::string trimmed = line;
            while (!trimmed.empty() && (trimmed.back() == '\r' || trimmed.back() == ' ' || trimmed.back() == '\t')) trimmed.pop_back();
            const size_t start = trimmed.find_first_not_of(" \t");
            if (start != std::string::npos && trimmed.compare(start, std::string::npos, "#define FACTIONS 1") == 0) rules.factions = true;
        }
        if (!peaceful_read) {
            const size_t start = line.find_first_not_of(" \t");
            static const std::string KEY = "#define FACTIONS_PEACEFUL";
            if (start != std::string::npos && line.compare(start, KEY.size(), KEY) == 0) {
                const std::string rest = line.substr(start + KEY.size());
                if (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t')) {
                    rules.peaceful = static_cast<unsigned>(std::strtoul(rest.c_str(), nullptr, 0)) & 15u;
                    peaceful_read = true;
                }
            }
        }
        // the table: the first line of each name counts, as the editor writes each once
        int a = 0;
        if (const char* v = army_define(line, "ROLE_ARMY", a)) {
            if (rules.role[a] < 0) {
                const int value = std::atoi(v);
                if (value >= 0 && value < ROLE_VALUE_COUNT) {
                    rules.role[a] = value;
                    rules.table = true;
                }
            }
        } else if (const char* c = army_define(line, "ROLE_CAPTURES", a)) {
            if (rules.captures[a] < 0) rules.captures[a] = std::atoi(c) > 0 ? 1 : 0;
        } else if (const char* m = army_define(line, "ROLE_MONEY", a)) {
            if (rules.money[a] < 0) rules.money[a] = (std::max)(0, std::atoi(m));
        } else if (const char* i = army_define(line, "ROLE_INCOME", a)) {
            if (rules.income[a] < 0) rules.income[a] = (std::max)(0, std::atoi(i));
        } else if (const char* s = army_define(line, "ARMY_STANCE", a)) {
            if (!stance_read[a]) {
                stance_read[a] = true;
                read_stances(s, rules.stance[a]);
                rules.stance[a][a] = -1;
            }
        } else if (const char* l = define_value(line, "ARMY_ALLIES")) {
            if (!allies_read) {
                allies_read = true;
                read_pairs(l, rules.allies);
            }
        }
    }
    if (!rules.factions) rules.peaceful = 4;   // read only beside FACTIONS
    return rules;
}

void army_roles_set(const ArmyMapRules& rules) {
    g_rules = rules;
    build();
}

void army_roles_players_changed() { build(); }

void army_roles_level_loading(const char* map) {
    const bool was = g_built && g_table.editor_rules;
    std::string path = map ? map : "";
    const size_t dot = path.find_last_of('.');
    ArmyMapRules rules;
    if (dot != std::string::npos) {
        std::ifstream in(patch::game_folder() + path.substr(0, dot) + ".lgc");
        rules = army_rules_read(in);
    }
    army_roles_set(rules);
    if (rules.factions || was)
        patch::log("factions: %s %s, peaceful armies mask %u", map ? map : "?",
                   rules.factions ? "- the editor's rules (FACTIONS)" : "- the engine's rules", rules.peaceful);
    if (rules.table) {
        std::string text;
        for (int a = 0; a < ARMY_COUNT; ++a) {
            const ArmyRole& r = g_table.role[a];
            char one[96];
            std::snprintf(one, sizeof one, "%s%d %s fights %x answers %x allies %x", a ? "; " : "", a,
                          r.control == ArmyControl::Player     ? "player"
                          : r.control == ArmyControl::Nobody   ? "nobody"
                          : r.ai == ArmyAI::Full               ? "computer"
                                                               : "computer (orders)",
                          r.fires, r.answers, r.allies);
            text += one;
        }
        patch::log("armies: %s has its own roles - %s", map ? map : "?", text.c_str());
    }
}

const ArmyRole& army_role(int army) { return in_range(army) ? table().role[army] : NOBODYS; }

ArmyStance army_stance(int from, int to) {
    return in_range(from) && in_range(to) ? table().stance[from][to] : ArmyStance::Never;
}

bool army_is_player(int army) { return army_role(army).control == ArmyControl::Player; }

int player_army(int player) {
    const Table& t = table();
    return player >= 0 && player < t.players ? t.seat[player] : -1;
}

int army_players() { return table().players; }

bool army_fires_at(int army, int other) { return has(army_role(army).fires, other); }
bool army_attacks(int army, int other) { return has(army_role(army).attacks, other); }
bool armies_allied(int army, int other) { return has(army_role(army).allies, other); }
bool army_foe_of(int army, int other) { return has(army_role(army).foes, other); }
bool army_sees_hidden(int viewer, int army) { return army >= 0 && army < ARMY_COUNT && (army == viewer || armies_allied(viewer, army)); }

unsigned armies_of(ArmyControl control) {
    const Table& t = table();
    unsigned bits = 0;
    for (int a = 0; a < ARMY_COUNT; ++a)
        if (t.role[a].control == control) bits |= bit(a);
    return bits;
}

bool army_roles_editor_rules() { return table().editor_rules; }

ArmyTarget army_target_rule(int from, int to, bool any_army, bool crate, bool train) {
    if (!in_range(from) || !in_range(to)) return ArmyTarget::No;
    if (from == to && !any_army) return ArmyTarget::No;
    const Table& t = table();
    // the trains of an army it does not fire at, while the level's script lets it (asked only for such a pair)
    const bool trains = train && has(t.role[from].trains, to) && engine_neutral_trains();
    if (crate)   // no side in a fight: a train of an army that has a controller takes it
        return t.role[to].control != ArmyControl::Nobody || any_army || trains ? ArmyTarget::Yes : ArmyTarget::No;
    switch (t.stance[from][to]) {
    case ArmyStance::Fires: return ArmyTarget::Yes;
    case ArmyStance::Answers: return trains ? ArmyTarget::Yes : ArmyTarget::ShooterGrudge;
    case ArmyStance::Counters: return any_army || trains ? ArmyTarget::Yes : ArmyTarget::TargetGrudge;
    default: return any_army || trains ? ArmyTarget::Yes : ArmyTarget::No;   // NEVER
    }
}

// ---- the scripts' functions ----
namespace {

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

int answer(const ArmyRole& r, int what) {
    switch (what) {
    case 0: return static_cast<int>(r.control);
    case 1: return r.player;
    case 2: return static_cast<int>(r.ai);
    case 3: return static_cast<int>(r.fires);
    case 4: return static_cast<int>(r.attacks);
    case 5: return static_cast<int>(r.allies);
    case 6: return static_cast<int>(r.answers);
    case 7: return r.captures ? 1 : 0;
    case 8: return r.start_money;
    case 9: return r.income;
    case 10: return static_cast<int>(r.foes);
    case 11: return static_cast<int>(r.trains);
    default: return -1;
    }
}

}  // namespace

bool army_roles_extern(unsigned char* world, int function) {
    if (function == EXTERN_ARMY_ROLE) {
        const int what = pop_int(world);   // the arguments: the last on top
        push(world, answer(army_role(pop_int(world)), what));
        return true;
    }
    if (function == EXTERN_PLAYER_ARMY) {
        push(world, player_army(pop_int(world)));
        return true;
    }
    if (function == EXTERN_SALUTE_ARMY) {
        // a unit salutes at a player's click (Player_HandleInput sends ACT 9). With one player in the level that
        // player did, whatever the unit - as the game gave the coin; with several the army whose command it was
        // (mp.cpp notes it as it runs the command, at the same step on every machine)
        void* unit = reinterpret_cast<void*>(static_cast<uintptr_t>(reinterpret_cast<PopObject_t>(WORLD_POP_OBJECT)(world, nullptr)));
        push(world, army_players() == 1 ? player_army(0) : mp_salute_army(unit));
        return true;
    }
    return false;
}
