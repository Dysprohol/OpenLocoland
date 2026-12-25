// The armies' roles (src/LocoFix/army_roles.cpp) without the game. tools/test_army_roles.py builds and runs it.
//
// 1. A map without a table of its own plays exactly as before there was a table: the rules as LocoFix had them by
//    army number (factions.cpp's may_target, note_hit and enemy_test, repair_choice.cpp's classes, the first
//    army_roles.cpp - copied below as they were, the OLD_ functions) against the table's answers, for every pair of
//    armies, every FACTIONS_PEACEFUL mask, the single game and a match, every kind of shooter and target.
// 2. A map's own table: ROLE_ARMY, ARMY_STANCE, ARMY_ALLIES and the computer's settings, as the script says them.
// 3. The reader of a map's script.
// 4. Whether a unit's bars are drawn (unit_bars.h): without a mod's field `bars` as before, with it as it says.
#include "../src/LocoFix/army_roles.h"

#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <string>

// what army_roles.cpp asks of the rest of LocoFix, set by each case
static bool g_mp = false;
static unsigned g_mp_here = 3;   // bit p: the match's player p is there
int mp_player_army(int player) { return g_mp && player >= 0 && player < 2 && ((g_mp_here >> player) & 1) ? player : -1; }
int mp_salute_army(void*) { return -1; }
static bool g_flag2 = false;   // the script's SetEnemyCanAttackNeutralTrains
bool engine_neutral_trains() { return g_flag2; }
namespace patch {
void log(const char*, ...) {}
std::string game_folder() { return std::string(); }
}  // namespace patch

#include "../src/LocoFix/army_roles.cpp"
#include "../src/LocoFix/unit_bars.h"

static int g_checks = 0, g_failed = 0;

static void check(bool ok, const char* format, ...) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    if (g_failed > 40) return;
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    std::printf("FAIL %s\n", text);
}

// ---- the rules as they were, by army number (december-fixes da1f2666) ----

static bool old_peaceful(unsigned mask, int a) { return ((mask >> a) & 1) != 0 && a > 1; }

// factions.cpp may_target (after its tests of the own army and of a hidden VID)
static int old_may_target(bool on, unsigned mask, bool mp, int from, int to, bool any_army, bool flag2, bool train, bool crate,
                          bool shooter_grudge, bool target_grudge) {
    constexpr int NEUTRAL = 2;
    if (from == to && !any_army) return 0;
    const bool neutral_trains = !mp && flag2 && from == 1 && train;
    if (on && !crate) {
        if (old_peaceful(mask, from)) return shooter_grudge;
        if (old_peaceful(mask, to)) return from > 1 || any_army || (to == NEUTRAL && neutral_trains) || target_grudge;
        return 1;
    }
    return to != NEUTRAL || any_army || neutral_trains;
}

// factions.cpp note_hit: whether the object hit takes a grudge
static bool old_grudge_taken(bool on, unsigned mask, int side, int by) { return on && old_peaceful(mask, side) && by != side; }

// factions.cpp enemy_test with mp.cpp's g_factions_enemy_bits: whether the local player's click attacks the army
static bool old_click_attacks(bool on, bool mp, int local, int army) {
    const int enemy = mp ? 1 - local : 1;
    if (army == 3 && on) return true;
    return army == enemy;
}

// repair_choice.cpp's classes
static unsigned old_not_captured(int army) { return army == 2 ? 0u : 1u << 2; }
static unsigned old_ruin(int army) { return (1u << army) | (1u << 2); }

struct OldRole {
    ArmyControl control;
    int player;
    ArmyAI ai;
    unsigned attacks;
};
// the first army_roles.cpp: control, player, ai and attacks (its fires were not yet used and are replaced by the
// stances, checked against may_target above)
static OldRole old_role(bool on, bool mp, int army) {
    OldRole r = {ArmyControl::Nobody, -1, ArmyAI::None, 0};
    const unsigned pirates = on ? 1u << 3 : 0;
    if (mp) {
        if (army < 2) {
            r.control = ArmyControl::Player;
            r.player = army;
            r.attacks = (1u << (1 - army)) | (pirates & ~(1u << army));
        } else if (army == 3) {
            r.control = ArmyControl::Computer;
            r.ai = ArmyAI::Orders;
        }
        return r;
    }
    if (army == 0) {
        r.control = ArmyControl::Player;
        r.player = 0;
        r.attacks = (1u << 1) | pirates;
    } else if (army == 1) {
        r.control = ArmyControl::Computer;
        r.ai = ArmyAI::Full;
    } else if (army == 3) {
        r.control = ArmyControl::Computer;
        r.ai = ArmyAI::Orders;
    }
    return r;
}

static int new_may_target(int from, int to, bool any_army, bool flag2, bool train, bool crate, bool shooter_grudge, bool target_grudge) {
    g_flag2 = flag2;
    switch (army_target_rule(from, to, any_army, crate, train)) {
    case ArmyTarget::Yes: return 1;
    case ArmyTarget::ShooterGrudge: return shooter_grudge;
    case ArmyTarget::TargetGrudge: return target_grudge;
    default: return 0;
    }
}

static void old_maps() {
    for (int mp = 0; mp < 2; ++mp)
        for (int on = 0; on < 2; ++on)
            for (unsigned mask = 0; mask < 16; ++mask) {
                if (!on && mask != 4) continue;   // FACTIONS_PEACEFUL is read only beside FACTIONS
                g_mp = mp != 0;
                ArmyMapRules rules;
                rules.factions = on != 0;
                rules.peaceful = mask;
                army_roles_set(rules);
                char name[64];
                std::snprintf(name, sizeof name, "%s, %s mask %u", mp ? "match" : "single", on ? "FACTIONS" : "no FACTIONS", mask);
                for (int from = 0; from < ARMY_COUNT; ++from)
                    for (int to = 0; to < ARMY_COUNT; ++to) {
                        for (int bits = 0; bits < 64; ++bits) {
                            const bool any_army = bits & 1, flag2 = (bits & 2) != 0, train = (bits & 4) != 0, crate = (bits & 8) != 0,
                                       sg = (bits & 16) != 0, tg = (bits & 32) != 0;
                            // a grudge exists only where one is taken: the shooter's when its army took one against
                            // `to`, the target's when its army took one against `from`
                            if (sg && !old_grudge_taken(on != 0, mask, from, to)) continue;
                            if (tg && !old_grudge_taken(on != 0, mask, to, from)) continue;
                            const int was = old_may_target(on != 0, mask, mp != 0, from, to, any_army, flag2, train, crate, sg, tg) ? 1 : 0;
                            const int now = new_may_target(from, to, any_army, flag2, train, crate, sg, tg) ? 1 : 0;
                            check(was == now, "%s: %d at %d (any army %d, trains' flag %d, a train %d, crate %d, grudges %d %d): was %d, now %d",
                                  name, from, to, any_army, flag2, train, crate, sg, tg, was, now);
                        }
                        check(old_grudge_taken(on != 0, mask, from, to) == (from != to && army_stance(from, to) == ArmyStance::Answers),
                              "%s: the grudge of %d hit by %d", name, from, to);
                    }
                for (int a = 0; a < ARMY_COUNT; ++a) {
                    const OldRole was = old_role(on != 0, mp != 0, a);
                    const ArmyRole& now = army_role(a);
                    check(was.control == now.control && was.player == now.player && was.ai == now.ai && was.attacks == now.attacks,
                          "%s: army %d was control %d player %d ai %d attacks %x, now %d %d %d %x", name, a, static_cast<int>(was.control),
                          was.player, static_cast<int>(was.ai), was.attacks, static_cast<int>(now.control), now.player,
                          static_cast<int>(now.ai), now.attacks);
                    check(now.allies == 0 && !now.captures && now.endless_money == (now.ai == ArmyAI::Full) && now.start_money == -1 &&
                              now.income == 0,
                          "%s: army %d has no settings of a table", name, a);
                    // nobody's trains: for the computer that builds and attacks (none in a match)
                    check(now.trains == (!mp && a == 1 ? 4u : 0u), "%s: the trains of %d are %x", name, a, now.trains);
                    const unsigned nobodys = armies_of(ArmyControl::Nobody);
                    check(old_not_captured(a) == (nobodys & ~(1u << a)) && old_ruin(a) == ((1u << a) | nobodys),
                          "%s: the repair classes of army %d", name, a);
                    // the click: the local player's army is a player's - the single game's 0, a match's 0 or 1
                    for (int local = 0; local < (mp ? 2 : 1); ++local)
                        check(old_click_attacks(on != 0, mp != 0, local, a) == army_attacks(local, a),
                              "%s: the click of %d on %d", name, local, a);
                    // the click on nobody's trains (the engine's own test of army 2 after each enemy test): every
                    // player's; who pays for a build (Player_CanBuild: army 0, a match's two players); whose orders a
                    // mixed train takes (a match: the locomotive's army's)
                    check(now.train_clicks == (a < (mp ? 2 : 1) ? 4u : 0u), "%s: the train clicks of %d are %x", name, a, now.train_clicks);
                    check(army_attacks_trains(a, 2) == (a < (mp ? 2 : 1)), "%s: %d attacks the neutrals' trains", name, a);
                    check(army_pays(a) == (a < (mp ? 2 : 1)), "%s: whether %d pays", name, a);
                    // the goals' enemy: the other side of the war, as the runner and the marks had army 1 (and 0)
                    check(now.foes == (a == 0 ? 2u : a == 1 ? 1u : 0u), "%s: the foes of %d are %x", name, a, now.foes);
                }
                check(player_army(0) == 0 && player_army(1) == (mp ? 1 : -1) && player_army(2) == -1 && army_players() == (mp ? 2 : 1),
                      "%s: the players", name);
                check(army_roles_editor_rules() == (on != 0), "%s: the editor's rules", name);
                check(first_player_army() == 0 && army_train_by_locomotive() == (mp != 0), "%s: the first player, the trains' rule", name);
            }
    // the own army under the click: the old test took the army bits of an own object as "not the enemy" in the
    // single game (army 0 is not army 1); in a match the other army's alone
    g_mp = true;
    army_roles_set(ArmyMapRules());
    check(!army_attacks(0, 0) && !army_attacks(1, 1) && army_attacks(0, 1) && army_attacks(1, 0), "match: the click on one's own");
    g_mp = false;
}

static ArmyMapRules read(const char* text) {
    std::istringstream in(text);
    return army_rules_read(in);
}

static void reader() {
    check(read("#define FACTIONS 1\n").factions && read("  #define FACTIONS 1 \t\r\n").factions, "FACTIONS read");
    check(!read("#define FACTIONS 0\n").factions && !read("#define FACTIONS 1 // on\n").factions &&
              !read("#define  FACTIONS 1\n").factions && !read("//#define FACTIONS 1\n").factions,
          "FACTIONS only as it was read before");
    check(read("#define FACTIONS 1\n#define FACTIONS_PEACEFUL 12\n").peaceful == 12 &&
              read("#define FACTIONS 1\n#define FACTIONS_PEACEFUL 0x8 // the pirates\n#define FACTIONS_PEACEFUL 4\n").peaceful == 8 &&
              read("#define FACTIONS 1\n").peaceful == 4 && read("#define FACTIONS_PEACEFUL 12\n").peaceful == 4 &&
              read("#define FACTIONS 1\n#define FACTIONS_PEACEFULL 12\n").peaceful == 4,
          "FACTIONS_PEACEFUL: its first line, only beside FACTIONS");
    const ArmyMapRules r = read("#define FACTIONS 1\r\n"
                                "#define ROLE_ARMY0 2\r\n"
                                "  #define ROLE_ARMY1 1   // the player is red\r\n"
                                "#define ROLE_ARMY1 3\r\n"
                                "#define ROLE_ARMY3 2\r\n"
                                "#define ROLE_ARMY7 1\r\n"
                                "#define ROLE_ARMY2 9\r\n"
                                "#define ARMY_STANCE0 \"-FNA\"\r\n"
                                "  #define ARMY_STANCE1 FA-N // red\r\n"
                                "#define ARMY_STANCE1 \"NNNN\"\r\n"
                                "#define ARMY_STANCE3 F---\r\n"
                                "#define ARMY_STANCE7 \"FFFF\"\r\n"
                                "#define ARMY_ALLIES \"03\"\r\n"
                                "#define ROLE_CAPTURES3 1\r\n"
                                "#define ROLE_MONEY0 500\r\n"
                                "#define ROLE_INCOME0 20\r\n");
    check(r.table && r.role[0] == 2 && r.role[1] == 1 && r.role[2] == -1 && r.role[3] == 2, "ROLE_ARMY read");
    const int F = static_cast<int>(ArmyStance::Fires), A = static_cast<int>(ArmyStance::Answers), N = static_cast<int>(ArmyStance::Never);
    const int said[ARMY_COUNT][ARMY_COUNT] = {{-1, F, N, A}, {F, -1, -1, N}, {-1, -1, -1, -1}, {F, -1, -1, -1}};
    for (int a = 0; a < ARMY_COUNT; ++a)
        for (int b = 0; b < ARMY_COUNT; ++b)
            check(r.stance[a][b] == said[a][b], "ARMY_STANCE read: %d toward %d is %d", a, b, r.stance[a][b]);
    check(r.allies[0] == 0x8 && r.allies[3] == 0x1 && r.allies[1] == 0, "ARMY_ALLIES read");
    check(r.refused == "line 7: #define ROLE_ARMY2 9", "the refused lines named: %s", r.refused.c_str());
    // only the signs - F A N, exactly one for each army: anything else and the line is not read at all - a ? (the
    // game's own compiler ends the game at one), small letters, too few, too many, a comment in the value's place
    for (const char* bad : {"\"F?AN\"", "\"fa-n\"", "\"FAN\"", "\"-FANF\"", "//FAN-", "\"-FA", "\"-FAN\" x", "-F AN", ""}) {
        const ArmyMapRules b = read((std::string("#define ROLE_ARMY0 1\n#define ARMY_STANCE1 ") + bad + "\n#define ARMY_STANCE1 \"FFFF\"\n").c_str());
        bool none = !b.refused.empty();
        for (int k = 0; k < ARMY_COUNT; ++k) none = none && b.stance[1][k] == -1;
        check(none, "a stance line with other signs is refused, and no later line stands in: %s", bad);
    }
    {
        const ArmyMapRules b = read("#define ROLE_ARMY1 x\n#define ROLE_ARMY1 2\n#define ROLE_ARMY0 1 // green\n#define ROLE_MONEY1 -5\n"
                                    "#define ROLE_MONEY1 700\n#define ROLE_INCOME1 30 a minute\n");
        check(b.table && b.role[1] == -1 && b.role[0] == 1 && b.money[1] == -1 && b.income[1] == -1 &&
                  b.refused == "line 1: #define ROLE_ARMY1 x; line 4: #define ROLE_MONEY1 -5; line 6: #define ROLE_INCOME1 30 a minute",
              "a refused first line counts as the first: %s", b.refused.c_str());
    }
    {
        // in a comment: not read; inside an #ifdef: read (the reader follows no conditions)
        const ArmyMapRules b = read("/* #define ROLE_ARMY0 2\n#define ROLE_ARMY1 1\n*/ #define ROLE_ARMY2 1\n// #define ROLE_ARMY3 1\n"
                                    "#ifdef NEVER_SAID\n#define ROLE_ARMY3 2\n#endif\n#define ARMY_STANCE2 \"FF-F\" /* all */\n");
        check(b.table && b.role[0] == -1 && b.role[1] == -1 && b.role[2] == 1 && b.role[3] == 2 && b.stance[2][0] == F && b.refused.empty(),
              "comments are not read, an #ifdef is: %s", b.refused.c_str());
    }
    {
        // a table gives at least one army to a player: one that gives none is refused whole
        const ArmyMapRules b = read("#define ROLE_ARMY0 2\n#define ARMY_STANCE0 \"-FFF\"\n");
        check(!b.table && b.refused == "the whole table: no army is a player's", "a table without a player is refused: %s", b.refused.c_str());
        const ArmyMapRules c = read("#define ROLE_ARMY0 2\n#define ROLE_ARMY2 1\n");
        check(c.table && c.refused.empty(), "a table with a player of another army is read");
        // a computer with an account pays; NEVER stops the click on a nobody's trains too
        army_roles_set(read("#define ROLE_ARMY0 2\n#define ROLE_ARMY2 1\n#define ROLE_ARMY1 0\n#define ROLE_MONEY0 500\n#define ARMY_STANCE2 \"FN-F\"\n"));
        check(army_pays(0) && army_pays(2) && !army_pays(1) && first_player_army() == 2, "a computer with an account pays");
        check(!army_attacks(2, 1) && !army_attacks_trains(2, 1) && army_attacks(2, 0), "NEVER stops the click, on a train too");
        army_roles_set(ArmyMapRules());
    }
    {
        // the sides: a group of digits is one side, of any size
        const ArmyMapRules b = read("#define ROLE_ARMY0 1\n#define ARMY_ALLIES \"012\"\n");
        check(b.allies[0] == 0x6 && b.allies[1] == 0x5 && b.allies[2] == 0x3 && b.allies[3] == 0 && b.refused.empty(), "three armies on one side");
        const ArmyMapRules c = read("#define ROLE_ARMY0 1\n#define ARMY_ALLIES 01 23 // two sides\n");
        check(c.allies[0] == 0x2 && c.allies[1] == 0x1 && c.allies[2] == 0x8 && c.allies[3] == 0x4 && c.refused.empty(), "two sides");
        for (const char* bad : {"\"00\"", "\"0\"", "\"05\"", "\"0,1\"", "\"01", "\"01 2\"", "0 1"}) {
            const ArmyMapRules d = read((std::string("#define ROLE_ARMY0 1\n#define ARMY_ALLIES ") + bad + "\n").c_str());
            check(!d.refused.empty() && !d.allies[0] && !d.allies[1] && !d.allies[2], "a side that cannot be read is refused: %s", bad);
        }
    }
    check(r.captures[3] == 1 && r.captures[0] == -1 && r.money[0] == 500 && r.income[0] == 20 && r.money[3] == -1, "the settings read");
    check(!read("#define ROLE_CAPTURES1 1\n#define ARMY_STANCE0 \"-FFF\"\n").table, "no table without a ROLE_ARMY line");
}

static void own_table() {
    g_mp = false;
    // the player is red, green the computer that builds and attacks, black fights both, yellow nobody's
    army_roles_set(read("#define FACTIONS 1\n#define ROLE_ARMY0 2\n#define ROLE_ARMY1 1\n#define ROLE_ARMY2 0\n#define ROLE_ARMY3 3\n"
                        "#define ARMY_STANCE0 \"-FAF\"\n#define ARMY_STANCE1 \"F-AF\"\n#define ARMY_STANCE3 \"FFA-\"\n#define ARMY_ALLIES \"\"\n"));
    check(player_army(0) == 1 && army_players() == 1 && army_is_player(1) && !army_is_player(0), "red player: the player's army");
    check(first_player_army() == 1 && army_pays(1) && !army_pays(0) && !army_pays(2) && !army_pays(3),
          "red player: the player pays, the computer on endless money does not");
    // a train of several armies' cars: with a table of the map's own it is its locomotive's army's, one player or
    // more (the table is the switch, not the kind of game); the original's rule stands only with the original's roles
    check(army_train_by_locomotive(), "red player: a mixed train is its locomotive's army's on a map with a table");
    // with a table the click follows the stance alone: yellow answers, so red's click attacks all of yellow's
    check(army_role(1).train_clicks == 0 && army_attacks_trains(1, 2) && army_attacks(1, 2), "red player: no click on trains apart");
    check(army_role(0).control == ArmyControl::Computer && army_role(0).ai == ArmyAI::Full && army_role(0).endless_money &&
              !army_role(0).captures && army_role(0).start_money == -1,
          "red player: green is the computer's, on endless money, capturing nothing");
    // the click attacks what the army fights or answers; only what it fights is an enemy to beat
    check(army_role(1).fires == 0x9 && army_role(1).attacks == 0xd && army_role(1).answers == 0x4 && army_role(1).foes == 0x9,
          "red player: fires %x attacks %x answers %x foes %x", army_role(1).fires, army_role(1).attacks, army_role(1).answers,
          army_role(1).foes);
    check(army_role(2).control == ArmyControl::Nobody && army_role(2).fires == 0 && army_role(2).answers == 0xb,
          "red player: nobody's army answers each of the others");
    check(army_role(3).ai == ArmyAI::Orders && army_role(3).fires == 0x3 && army_role(3).answers == 0x4, "red player: black fights both");
    check(armies_of(ArmyControl::Nobody) == 0x4 && armies_of(ArmyControl::Player) == 0x2 && armies_of(ArmyControl::Computer) == 0x9,
          "red player: the armies of a controller");
    // who fires: enemies always; neutrals only with a grudge - the unit's own; the computer's guns nobody's trains
    check(army_target_rule(0, 1, false, false, false) == ArmyTarget::Yes && army_target_rule(1, 0, false, false, false) == ArmyTarget::Yes &&
              army_target_rule(1, 2, false, false, false) == ArmyTarget::ShooterGrudge &&
              army_target_rule(2, 1, false, false, false) == ArmyTarget::ShooterGrudge &&
              army_target_rule(1, 1, false, false, false) == ArmyTarget::No,
          "red player: the targets");
    g_flag2 = true;
    check(army_role(0).trains == 0x4 && army_role(1).trains == 0 && army_role(3).trains == 0 &&   // green the computer's here
              army_target_rule(0, 2, false, false, true) == ArmyTarget::Yes &&
              army_target_rule(0, 2, false, false, false) == ArmyTarget::ShooterGrudge &&
              army_target_rule(1, 2, false, false, true) == ArmyTarget::ShooterGrudge &&
              army_target_rule(3, 2, false, false, true) == ArmyTarget::ShooterGrudge,
          "red player: nobody's trains are taken by the computer that builds and attacks, where the level lets it");
    g_flag2 = false;
    check(army_target_rule(0, 2, false, false, true) == ArmyTarget::ShooterGrudge, "red player: and not where it does not");
    check(army_target_rule(3, 0, false, true, false) == ArmyTarget::Yes && army_target_rule(3, 2, false, true, false) == ArmyTarget::No,
          "red player: a crate is taken by an army with a controller");

    // allies, an army with no enemy, the settings
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 3\n#define ROLE_ARMY3 2\n"
                        "#define ARMY_STANCE0 \"-FFF\"\n#define ARMY_STANCE1 \"F-FN\"\n#define ARMY_STANCE2 \"NF-F\"\n"
                        "#define ARMY_STANCE3 \"FNF-\"\n#define ARMY_ALLIES \"02 13\"\n"
                        "#define ROLE_CAPTURES1 1\n#define ROLE_MONEY3 300\n#define ROLE_INCOME3 25\n#define ROLE_CAPTURES0 1\n"));
    check(army_role(0).allies == 0x4 && army_role(2).allies == 0x1 && army_role(1).allies == 0x8 && armies_allied(3, 1) &&
              !armies_allied(0, 1),
          "allies: the pairs");
    check(army_stance(0, 2) == ArmyStance::Never && army_stance(2, 0) == ArmyStance::Never && army_role(0).fires == 0xa &&
              army_role(0).answers == 0 && army_target_rule(0, 2, false, false, false) == ArmyTarget::No && !army_attacks(0, 2),
          "allies: no fire between them, whatever their lines say and whoever was hit");
    check(army_role(1).captures && !army_role(3).captures && !army_role(0).captures, "settings: who captures (the computer's only)");
    check(army_role(1).endless_money && !army_role(3).endless_money && army_role(3).start_money == 300 && army_role(3).income == 25 &&
              !army_role(0).endless_money && army_role(0).start_money == -1,
          "settings: the computer's money");
    army_roles_set(read("#define ROLE_ARMY0 0\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 1\n#define ROLE_ARMY3 3\n"));
    check(player_army(0) == 2 && army_role(2).fires == 0xa && army_role(1).fires == 0xc && army_role(0).fires == 0 &&
              army_role(0).answers == 0xe,
          "no ARMY_STANCE: the armies with a controller fight, nobody's answer");
    // each way apart, three values: a standing decoration - yellow, which red never fires at (also after a shot
    // landed on it) and the player neither fires at nor can click to attack; black answers red, red fights black
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 0\n#define ROLE_ARMY3 3\n"
                        "#define ARMY_STANCE0 \"-FNA\"\n#define ARMY_STANCE1 \"F-NF\"\n#define ARMY_STANCE3 \"FA--\"\n"));
    check(army_stance(1, 2) == ArmyStance::Never && army_stance(2, 1) == ArmyStance::Answers &&
              army_stance(1, 3) == ArmyStance::Fires && army_stance(3, 1) == ArmyStance::Answers &&
              army_stance(0, 3) == ArmyStance::Answers && army_stance(3, 0) == ArmyStance::Fires,
          "each way apart: the stances");
    check(army_target_rule(1, 2, false, false, false) == ArmyTarget::No && army_target_rule(0, 2, false, false, false) == ArmyTarget::No &&
              army_target_rule(3, 1, false, false, false) == ArmyTarget::ShooterGrudge &&
              army_target_rule(3, 2, false, false, false) == ArmyTarget::ShooterGrudge,
          "each way apart: never is never, an answer needs the shooter's grudge");
    check(army_role(0).attacks == 0xa && !army_attacks(0, 2) && army_role(0).foes == 0x2 && army_role(1).foes == 0x9 &&
              army_role(3).foes == 0x1,
          "each way apart: the click attacks what is fought or answered; the enemy to beat is who is fought");
    g_flag2 = true;   // the script's call is the author's too: the computer's guns at nobody's trains
    check(army_role(1).trains == 0 && army_target_rule(1, 2, false, false, true) == ArmyTarget::No &&
              army_target_rule(1, 2, false, false, false) == ArmyTarget::No,
          "each way apart: the author's NEVER holds for the trains too, whatever SetEnemyCanAttackNeutralTrains says");
    g_flag2 = false;
    // an army without a line keeps its original role; a seat nobody sits on is the computer's
    army_roles_set(read("#define ROLE_ARMY3 2\n"));
    check(player_army(0) == 0 && army_role(1).ai == ArmyAI::Full && army_role(2).control == ArmyControl::Nobody &&
              army_role(3).ai == ArmyAI::Full,
          "one line: the others as the original");
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 1\n#define ROLE_ARMY2 0\n#define ROLE_ARMY3 1\n"));
    check(army_players() == 1 && player_army(0) == 0 && army_role(1).control == ArmyControl::Computer && army_role(1).ai == ArmyAI::Full &&
              army_role(3).ai == ArmyAI::Full && army_role(1).attacks == 0,
          "three seats, one player: the first, the computer on the others");
    g_mp = true;
    army_roles_players_changed();
    check(army_players() == 2 && player_army(1) == 1 && army_role(1).control == ArmyControl::Player && army_role(1).attacks == 0xd &&
              army_role(3).ai == ArmyAI::Full,
          "three seats, a match of two: the third the computer's");
    // a player keeps its number: with player 0 gone, player 1 is still player 1 (and there is no player 0)
    g_mp_here = 2;
    army_roles_players_changed();
    check(army_players() == 1 && player_army(0) == -1 && player_army(1) == 1 && army_role(1).player == 1 && first_player_army() == 1 &&
              army_role(0).control == ArmyControl::Computer,
          "a match without its first player: the second keeps its number");
    g_mp_here = 3;
    g_mp = false;
    // an ally that nobody controls: its trains are not the computer's targets either
    g_flag2 = true;
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 0\n#define ROLE_ARMY3 2\n#define ARMY_ALLIES \"12\"\n"));
    check(army_role(1).trains == 0 && army_role(3).trains == 0x4 && army_target_rule(1, 2, false, false, true) == ArmyTarget::No &&
              army_target_rule(3, 2, false, false, true) == ArmyTarget::Yes,
          "an allied nobody's trains are left alone, another computer's guns take them");
    g_flag2 = false;
    army_roles_set(ArmyMapRules());
    check(army_role(-1).control == ArmyControl::Nobody && army_role(ARMY_COUNT).control == ArmyControl::Nobody &&
              army_stance(-1, 0) == ArmyStance::Never && !army_fires_at(0, ARMY_COUNT) && player_army(-1) == -1,
          "out of the range");
}

// The hidden objects (unit_info.cpp, changes.md 403): a player is shown its own army's and its allies', never
// another's - in a match the other player's, alone the enemy's, the neutrals' and the pirates'.
void hidden_objects() {
    g_mp = true;
    army_roles_set(ArmyMapRules());
    check(army_sees_hidden(0, 0) && !army_sees_hidden(0, 1) && army_sees_hidden(1, 1) && !army_sees_hidden(1, 0) &&
              !army_sees_hidden(0, 2) && !army_sees_hidden(1, 3) && !army_sees_hidden(0, 4) && !army_sees_hidden(0, -1),
          "match: the hidden objects");
    g_mp = false;
    army_roles_set(ArmyMapRules());
    check(army_sees_hidden(0, 0) && !army_sees_hidden(0, 1) && !army_sees_hidden(0, 2) && !army_sees_hidden(0, 3),
          "single game: the hidden objects (army 1's unseen as the original's test; 2 and 3 had no info at all)");
    // a map's own table: allies are one side, whoever plays them and whichever way the question goes
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 2\n#define ROLE_ARMY3 0\n#define ARMY_ALLIES \"02\"\n"));
    check(army_sees_hidden(0, 2) && army_sees_hidden(2, 0) && !army_sees_hidden(0, 1) && !army_sees_hidden(0, 3) &&
              !army_sees_hidden(1, 2) && army_sees_hidden(3, 3),
          "a table: an ally's hidden objects are seen, both ways");
    army_roles_set(ArmyMapRules());
}
// unit_info.cpp's decision before a mod's type could say when its bars are drawn (changes.md 403, 676), copied as it was:
// the tests in their order, the cursor asked only for a civil robot, the side only for a hidden object.
static int OLD_unit_info_drawn(int nvid, int c, bool hidden, bool under_cursor, bool sees_hidden, int& asked_cursor, int& asked_side) {
    constexpr int NO_BAR[] = {169, 268, 416, 418, 421, 422, 511, 512, 513, 514, 545};
    for (int n : NO_BAR)
        if (nvid == n) return 0;
    if (c == 25 && nvid != 409) return 0;
    if (c == 20) {
        ++asked_cursor;
        return under_cursor ? 1 : 0;
    }
    if (!hidden) return 1;
    ++asked_side;
    return sees_hidden ? 1 : 0;
}

// The bars (unit_bars.h, 676): without the field every unit is answered as before, with the same questions asked; with it
// always, cursor and never as they say, a creature's and a civil robot's too, and an enemy's hidden thing never shown.
void bars_drawn() {
    const int types[] = {169, 268, 409, 416, 418, 421, 422, 511, 512, 513, 514, 545, 0, 5, 26, 45, 85, 151, 258, 410, 1300, 2047};
    int cases = 0, same = 0;
    for (int nvid : types)
        for (int c = 0; c <= 30; ++c)
            for (int bits = 0; bits < 8; ++bits) {
                const bool hidden = bits & 1, cursor = (bits & 2) != 0, side = (bits & 4) != 0;
                int old_cursor = 0, old_side = 0, new_cursor = 0, new_side = 0;
                const int before = OLD_unit_info_drawn(nvid, c, hidden, cursor, side, old_cursor, old_side);
                const int now = unit_bars_drawn(nvid, c, hidden, 0, [&] { ++new_cursor; return cursor; }, [&] { ++new_side; return side; });
                ++cases;
                same += before == now && old_cursor == new_cursor && old_side == new_side;
            }
    check(same == cases, "no field: %d of %d units answered as before, with the same questions", same, cases);
    // a fighting robot (class B_Unit 2), a creature (25) and a civil robot (20), each made a mod's type (1300 ...)
    const int classes[] = {2, 25, 20, 21};
    for (int c : classes)
        for (int bits = 0; bits < 4; ++bits) {
            const bool cursor = bits & 1, key = (bits & 2) != 0;   // asked only with the key I held or under the cursor
            if (!cursor && !key) continue;
            const auto under = [&] { return cursor; };
            const auto side = [] { return true; };
            check(unit_bars_drawn(1300, c, false, BARS_ALWAYS, under, side) == 1, "class %d always: drawn (cursor %d)", c, cursor);
            check(unit_bars_drawn(1300, c, false, BARS_CURSOR, under, side) == (cursor ? 1 : 0), "class %d cursor: under the cursor only (cursor %d)",
                  c, cursor);
            check(unit_bars_drawn(1300, c, false, BARS_NEVER, under, side) == 0, "class %d never: not drawn (cursor %d)", c, cursor);
        }
    // a game's type with no bar of its own (the bird 416, the money crate 169) a mod gives always
    check(unit_bars_drawn(416, 25, false, BARS_ALWAYS, [] { return false; }, [] { return true; }) == 1 &&
              unit_bars_drawn(169, 1, false, BARS_ALWAYS, [] { return false; }, [] { return true; }) == 1,
          "always on a game's type without a bar: drawn");
    // the hidden rule stays above the field: an enemy's mine is never shown, the own side's and an ally's are
    army_roles_set(ArmyMapRules());
    const int values[] = {BARS_ALWAYS, BARS_CURSOR, BARS_NEVER, 0};
    for (int bars : values)
        for (int army = 0; army < 4; ++army) {
            const int shown = unit_bars_drawn(1300, 2, true, bars, [] { return true; }, [army] { return army_sees_hidden(0, army); });
            check(shown == (bars != BARS_NEVER && army == 0 ? 1 : 0), "a hidden thing of army %d, bars %d, seen by army 0: %d", army, bars, shown);
        }
    army_roles_set(read("#define ROLE_ARMY0 1\n#define ROLE_ARMY1 2\n#define ROLE_ARMY2 2\n#define ROLE_ARMY3 0\n#define ARMY_ALLIES \"02\"\n"));
    check(unit_bars_drawn(1300, 2, true, BARS_ALWAYS, [] { return false; }, [] { return army_sees_hidden(0, 2); }) == 1 &&
              unit_bars_drawn(1300, 2, true, BARS_ALWAYS, [] { return false; }, [] { return army_sees_hidden(0, 1); }) == 0,
          "a table: always shows an ally's hidden thing, not an enemy's");
    army_roles_set(ArmyMapRules());
    // a value the merge refuses (3, 8) is never kept; were it, the game's rule answers
    check(unit_bars_drawn(416, 25, false, 3, [] { return true; }, [] { return true; }) == 0 &&
              unit_bars_drawn(1300, 2, false, 8, [] { return false; }, [] { return true; }) == 1,
          "another value: the game's rule");
}

int main() {
    old_maps();
    reader();
    own_table();
    hidden_objects();
    bars_drawn();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
