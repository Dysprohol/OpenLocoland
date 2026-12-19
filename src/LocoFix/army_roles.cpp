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
    int seat[ARMY_COUNT] = {};   // a player's number -> the army, -1: no such player
    int players = 0;
    int first = -1;              // the army of the lowest player's number
    bool editor_rules = false;
    bool own_roles = false;      // the roles are not the original game's own: the map's table, or a match's players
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
    // (a player keeps its number whoever else is there: player 1 without a player 0 is still player 1)
    for (int p = 0; p < ARMY_COUNT; ++p) {
        const int a = mp_player_army(p);
        if (a < 0 || a >= ARMY_COUNT) continue;
        t.seat[p] = a;
        ++t.players;
    }
    // the original game's one player against the computer, or a level whose roles somebody chose: the map's author
    // in its table, a match in its list of players (the engine's rules made for the first stand only there -
    // army_train_by_locomotive)
    t.own_roles = rules.table || t.players > 0;
    if (!t.players)
        for (int a = 0; a < ARMY_COUNT && !t.players; ++a)
            if (base[a].control == ArmyControl::Player) {
                t.seat[0] = a;
                t.players = 1;
            }
    for (int a = 0; a < ARMY_COUNT; ++a) {
        ArmyRole& r = t.role[a];
        Original o = base[a];
        for (int p = ARMY_COUNT - 1; p >= 0; --p)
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
            // original's army 1 at army 2's) - never those of an army the map's own table says NEVER about (an
            // ally's, the author's choice)
            if (t.role[a].ai == ArmyAI::Full && t.role[b].control == ArmyControl::Nobody) {
                t.role[a].neutral_trains |= bit(b);   // the editor's NEUTRAL TRAINS: the map's NEVER takes the switch away
                if (!(rules.table && s == ArmyStance::Never) && !rules.trains_never) t.role[a].trains |= bit(b);
            }
        }
    for (int a = 0; a < ARMY_COUNT; ++a) {
        ArmyRole& r = t.role[a];
        if (rules.table) r.allies = rules.allies[a] & ALL_ARMIES & ~bit(a);
        // a player's click: with a table whatever its army fights or answers (NEVER: no attack); else the original's,
        // which takes nobody's trains as well (the engine's own test of the neutrals' army)
        if (r.control == ArmyControl::Player) {
            r.attacks = rules.table ? (r.fires | r.answers) : legacy_attacks(rules, a);
            if (!rules.table)
                for (int b = 0; b < ARMY_COUNT; ++b)
                    if (b != a && t.role[b].control == ArmyControl::Nobody) r.train_clicks |= bit(b);
        }
        r.foes = rules.table ? r.fires : legacy_foes(a);
    }
    for (int p = ARMY_COUNT - 1; p >= 0; --p)
        if (t.seat[p] >= 0) t.first = t.seat[p];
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

// A line of the table: "#define <NAME>[<n>] <value>" at the line's start (after blanks), a blank after the name.
// One pass over the line's start: which name, which army, where the value begins.
enum class Line { None, Role, Captures, Money, Income, Stance, Allies };
struct TableLine {
    Line kind = Line::None;
    int army = -1;
    const char* value = nullptr;
};
TableLine table_line(const std::string& line) {
    static const struct {
        const char* name;
        Line kind;
        bool army;
    } NAMES[] = {{"ROLE_ARMY", Line::Role, true},     {"ROLE_CAPTURES", Line::Captures, true}, {"ROLE_MONEY", Line::Money, true},
                 {"ROLE_INCOME", Line::Income, true}, {"ARMY_STANCE", Line::Stance, true},     {"ARMY_ALLIES", Line::Allies, false}};
    static const std::string KEY = "#define";
    const size_t start = line.find_first_not_of(" \t");
    if (start == std::string::npos || line.compare(start, KEY.size(), KEY) != 0) return {};
    const size_t n = line.find_first_not_of(" \t", start + KEY.size());
    if (n == std::string::npos || n == start + KEY.size()) return {};
    for (const auto& k : NAMES) {
        const size_t length = std::strlen(k.name);
        if (line.compare(n, length, k.name) != 0) continue;
        size_t after = n + length;
        int army = -1;
        if (k.army) {
            if (after >= line.size() || line[after] < '0' || line[after] >= '0' + ARMY_COUNT) continue;
            army = line[after++] - '0';
        }
        if (after >= line.size() || (line[after] != ' ' && line[after] != '\t')) continue;
        return {k.kind, army, line.c_str() + after};
    }
    return {};
}

const char* blanks(const char* c) {
    while (*c == ' ' || *c == '\t') ++c;
    return c;
}
// The end of a value: the line's end, or a // comment after blanks.
bool value_ends(const char* c) {
    c = blanks(c);
    return !*c || *c == '\r' || (c[0] == '/' && c[1] == '/');
}

// A whole number at the value's start, nothing but a comment after it: false for anything else.
bool read_number(const char* text, int& out) {
    const char* c = blanks(text);
    if (*c < '0' || *c > '9') return false;
    char* end = nullptr;
    const long value = std::strtol(c, &end, 10);
    if (!value_ends(end)) return false;
    out = value > 100000000 ? 100000000 : static_cast<int>(value);
    return true;
}

// "-FAN" (in quotes or not): how an army treats armies 0 ... 3, a sign each - F fights, A answers, N never, - not
// said (the army's own place takes any of the four). Exactly ARMY_COUNT signs of those four: false for anything
// else, and nothing is read then.
bool read_stances(const char* text, int (&out)[ARMY_COUNT]) {
    const char* c = blanks(text);
    const bool quoted = *c == '"';
    if (quoted) ++c;
    int read[ARMY_COUNT];
    for (int b = 0; b < ARMY_COUNT; ++b, ++c) {
        if (*c == 'F') read[b] = static_cast<int>(ArmyStance::Fires);
        else if (*c == 'A') read[b] = static_cast<int>(ArmyStance::Answers);
        else if (*c == 'N') read[b] = static_cast<int>(ArmyStance::Never);
        else if (*c == '-') read[b] = -1;
        else return false;
    }
    if (quoted && *c++ != '"') return false;
    if (!value_ends(c)) return false;
    for (int b = 0; b < ARMY_COUNT; ++b) out[b] = read[b];
    return true;
}

// The sides of a list such as "02" or "01 23" (in quotes or not): each group of digits is one side - every two
// armies of it are allies, both ways; "012" is three armies on one side. False for a sign that is no army's number
// or a blank, an army named twice in its group, or a group of one.
bool read_sides(const char* text, unsigned (&out)[ARMY_COUNT]) {
    const char* c = blanks(text);
    const bool quoted = *c == '"';
    if (quoted) ++c;
    unsigned sides[ARMY_COUNT] = {};
    unsigned group = 0;
    int count = 0;
    for (;; ++c) {
        const bool digit = *c >= '0' && *c < '0' + ARMY_COUNT;
        if (digit) {
            if (group & bit(*c - '0')) return false;
            group |= bit(*c - '0');
            ++count;
            continue;
        }
        if (count == 1) return false;
        for (int a = 0; a < ARMY_COUNT; ++a)
            if (group & bit(a)) sides[a] |= group & ~bit(a);
        group = 0;
        count = 0;
        if (*c == ' ' || *c == '\t') continue;
        break;
    }
    if (quoted && *c++ != '"') return false;
    if (!value_ends(c)) return false;
    for (int a = 0; a < ARMY_COUNT; ++a) out[a] |= sides[a];
    return true;
}

// The line without what stands in a /* */ comment (`open`: one was open at the line's start, and at its end).
std::string outside_comments(const std::string& line, bool& open) {
    if (!open && line.find("/*") == std::string::npos) return line;
    std::string out;
    for (size_t i = 0; i < line.size(); ++i) {
        if (open) {
            if (line[i] == '*' && i + 1 < line.size() && line[i + 1] == '/') {
                open = false;
                ++i;
            }
        } else if (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '*') {
            open = true;
            ++i;
        } else if (line[i] == '/' && i + 1 < line.size() && line[i + 1] == '/') {
            out.append(line, i, std::string::npos);   // a // comment: the rest of the line as it is
            break;
        } else {
            out += line[i];
        }
    }
    return out;
}

}  // namespace

ArmyMapRules army_rules_read(std::istream& script) {
    ArmyMapRules rules;
    bool peaceful_read = false, allies_read = false, block_comment = false;
    bool read[static_cast<int>(Line::Allies) + 1][ARMY_COUNT] = {};   // the first line of each name counts
    std::string line;
    for (int number = 1; std::getline(script, line); ++number) {
        // FACTIONS and FACTIONS_PEACEFUL exactly as factions.cpp read them before the table: the first takes the
        // whole line (blanks at its end apart) with one blank between its words, the second its first line
        {
            std::string trimmed = line;
            while (!trimmed.empty() && (trimmed.back() == '\r' || trimmed.back() == ' ' || trimmed.back() == '\t')) trimmed.pop_back();
            const size_t start = trimmed.find_first_not_of(" \t");
            if (start != std::string::npos && trimmed.compare(start, std::string::npos, "#define FACTIONS 1") == 0) rules.factions = true;
            if (start != std::string::npos && trimmed.compare(start, std::string::npos, "#define NEUTRAL_TRAINS_NEVER 1") == 0) rules.trains_never = true;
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
        // the table. The first line of each name counts, as the editor writes each once - also when it is refused:
        // a later line never stands in for it. A line in a /* */ comment or after // is not read; one inside an
        // #ifdef is (this reader does not follow the conditions, and neither did FACTIONS: the editor writes its
        // lines outside every condition).
        const std::string code = outside_comments(line, block_comment);
        const TableLine l = table_line(code);
        if (l.kind == Line::None) continue;
        bool& seen = l.kind == Line::Allies ? allies_read : read[static_cast<int>(l.kind)][l.army];
        if (seen) continue;
        seen = true;
        int value = 0;
        bool ok = true;
        switch (l.kind) {
        case Line::Role:
            ok = read_number(l.value, value) && value < ROLE_VALUE_COUNT;
            if (ok) {
                rules.role[l.army] = value;
                rules.table = true;
            }
            break;
        case Line::Captures:
            ok = read_number(l.value, value);
            if (ok) rules.captures[l.army] = value > 0 ? 1 : 0;
            break;
        case Line::Money:
            ok = read_number(l.value, value);
            if (ok) rules.money[l.army] = value;
            break;
        case Line::Income:
            ok = read_number(l.value, value);
            if (ok) rules.income[l.army] = value;
            break;
        case Line::Stance:
            ok = read_stances(l.value, rules.stance[l.army]);
            rules.stance[l.army][l.army] = -1;
            break;
        case Line::Allies: ok = read_sides(l.value, rules.allies); break;
        default: break;
        }
        if (!ok) {
            std::string text = code.substr(code.find_first_not_of(" \t"));
            while (!text.empty() && (text.back() == '\r' || text.back() == ' ' || text.back() == '\t')) text.pop_back();
            rules.refused += (rules.refused.empty() ? "line " : "; line ") + std::to_string(number) + ": " + text;
        }
    }
    if (!rules.factions) rules.peaceful = 4;   // read only beside FACTIONS
    // a table gives at least one army to a player (an army without a line keeps the original's role): one that gives
    // none is no table - the level would have no one at its mouse - and the map plays with the original roles
    if (rules.table) {
        bool player = false;
        for (int a = 0; a < ARMY_COUNT; ++a)
            player = player || (rules.role[a] >= 0 ? ROLE_VALUES[rules.role[a]] : ORIGINAL[a]).control == ArmyControl::Player;
        if (!player) {
            rules.table = false;
            rules.refused += (rules.refused.empty() ? "" : "; ") + std::string("the whole table: no army is a player's");
        }
    }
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
        patch::log("factions: %s %s, peaceful armies mask %u%s", map ? map : "?",
                   rules.factions ? "- the editor's rules (FACTIONS)" : "- the engine's rules", rules.peaceful,
                   rules.trains_never ? ", the enemy never fires at the neutrals' trains" : "");
    // a line of the table that says something this reader does not know is left out and said here: the level
    // plays as if the line were not there (docs/dev/armies.md "A map's own table")
    if (!rules.refused.empty())
        patch::log("armies: %s - not read, a value outside what the table takes: %s", map ? map : "?", rules.refused.c_str());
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
    return player >= 0 && player < ARMY_COUNT ? t.seat[player] : -1;
}

int first_player_army() { return table().first; }

int army_players() { return table().players; }

bool army_train_by_locomotive() { return table().own_roles; }

bool army_pays(int army) {
    const ArmyRole& r = army_role(army);
    return r.control == ArmyControl::Player || (r.control == ArmyControl::Computer && r.ai == ArmyAI::Full && !r.endless_money);
}

bool army_fires_at(int army, int other) { return has(army_role(army).fires, other); }
bool army_attacks(int army, int other) { return has(army_role(army).attacks, other); }
bool army_attacks_trains(int army, int other) { return has(army_role(army).attacks | army_role(army).train_clicks, other); }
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

ArmyTarget army_target_rule(int from, int to, bool any_army, bool crate, bool train, int own, bool rides) {
    if (!in_range(from) || !in_range(to)) return ArmyTarget::No;
    if (from == to && !any_army) return ArmyTarget::No;
    const Table& t = table();
    // the trains of an army it does not fire at, while the level's script lets it (asked only for such a pair)
    bool trains = train && has(t.role[from].trains, to) && engine_neutral_trains();
    // the editor's NEUTRAL TRAINS: the train's own value, else the map's NEVER; the map's FIRES is `trains` above
    if (rides && !crate && has(t.role[from].neutral_trains, to)) {
        const int stance = own >= 0 ? own : g_rules.trains_never ? static_cast<int>(ArmyStance::Never) : -1;
        if (stance == static_cast<int>(ArmyStance::Never)) return ArmyTarget::No;
        if (stance == static_cast<int>(ArmyStance::Fires) && train) return ArmyTarget::Yes;
        if (stance >= 0) trains = false;   // its own ONLY WHEN HIT (or FIRES, for a turret): the pair's stance
    }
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
    case 12: return static_cast<int>(r.train_clicks);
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
        push(world, army_players() == 1 ? first_player_army() : mp_salute_army(unit));
        return true;
    }
    return false;
}
