// The armies' roles (src/LocoFix/army_roles.cpp) without the game. tools/test_army_roles.py builds and runs it.
//
// 1. A map without a table of its own plays exactly as before there was a table: the rules as LocoFix had them by
//    army number (factions.cpp's may_target, note_hit and enemy_test, repair_choice.cpp's classes, the first
//    army_roles.cpp - copied below as they were, the OLD_ functions) against the table's answers, for every pair of
//    armies, every FACTIONS_PEACEFUL mask, the single game and a match, every kind of shooter and target.
// 2. A map's own table: ROLE_ARMY, ARMY_STANCE, ARMY_ALLIES and the computer's settings, as the script says them.
// 3. The reader of a map's script.
#include "../src/LocoFix/army_roles.h"

#include <cstdarg>
#include <cstdio>
#include <sstream>
#include <string>

// what army_roles.cpp asks of the rest of LocoFix, set by each case
static bool g_mp = false;
int mp_player_army(int player) { return g_mp && player >= 0 && player < 2 ? player : -1; }
int mp_salute_army(void*) { return -1; }
static bool g_flag2 = false;   // the script's SetEnemyCanAttackNeutralTrains
bool engine_neutral_trains() { return g_flag2; }
namespace patch {
void log(const char*, ...) {}
std::string game_folder() { return std::string(); }
}  // namespace patch

#include "../src/LocoFix/army_roles.cpp"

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
                    // the goals' enemy: the other side of the war, as the runner and the marks had army 1 (and 0)
                    check(now.foes == (a == 0 ? 2u : a == 1 ? 1u : 0u), "%s: the foes of %d are %x", name, a, now.foes);
                }
                check(player_army(0) == 0 && player_army(1) == (mp ? 1 : -1) && player_army(2) == -1 && army_players() == (mp ? 2 : 1),
                      "%s: the players", name);
                check(army_roles_editor_rules() == (on != 0), "%s: the editor's rules", name);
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
                                "  #define ARMY_STANCE1 fa-n // red\r\n"
                                "#define ARMY_STANCE1 \"NNNN\"\r\n"
                                "#define ARMY_STANCE3 \"F\"\r\n"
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
    check(r.captures[3] == 1 && r.captures[0] == -1 && r.money[0] == 500 && r.income[0] == 20 && r.money[3] == -1, "the settings read");
    check(!read("#define ROLE_CAPTURES1 1\n#define ARMY_STANCE0 \"-FFF\"\n").table, "no table without a ROLE_ARMY line");
}

static void own_table() {
    g_mp = false;
    // the player is red, green the computer that builds and attacks, black fights both, yellow nobody's
    army_roles_set(read("#define FACTIONS 1\n#define ROLE_ARMY0 2\n#define ROLE_ARMY1 1\n#define ROLE_ARMY2 0\n#define ROLE_ARMY3 3\n"
                        "#define ARMY_STANCE0 \"-FAF\"\n#define ARMY_STANCE1 \"F-AF\"\n#define ARMY_STANCE3 \"FFA-\"\n#define ARMY_ALLIES \"\"\n"));
    check(player_army(0) == 1 && army_players() == 1 && army_is_player(1) && !army_is_player(0), "red player: the player's army");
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
    check(army_role(1).trains == 0x4 && army_target_rule(1, 2, false, false, true) == ArmyTarget::Yes &&
              army_target_rule(1, 2, false, false, false) == ArmyTarget::No,
          "each way apart: SetEnemyCanAttackNeutralTrains still gives the trains");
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
    g_mp = false;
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
int main() {
    old_maps();
    reader();
    own_table();
    hidden_objects();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
