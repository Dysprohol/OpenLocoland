// The armies' roles (src/LocoFix/army_roles.cpp) without the game: the single game's defaults, a map with FACTIONS
// and FACTIONS_PEACEFUL, a network match. tools/test_army_roles.py builds and runs it.
#include "../src/LocoFix/army_roles.h"

#include <cstdio>

// what army_roles.cpp asks of the rest of LocoFix, set by each case
static bool g_mp = false;
static unsigned g_factions = 0;   // 0 no FACTIONS, else 1 | the peaceful bits << 4
bool mp_on() { return g_mp; }
int mp_player_army(int player) { return g_mp && player >= 0 && player < 2 ? player : -1; }
int mp_salute_army(void*) { return -1; }
bool factions_pirates() { return g_factions != 0; }
unsigned factions_peaceful() { return g_factions >> 4; }

#include "../src/LocoFix/army_roles.cpp"

static int g_checks = 0, g_failed = 0;

static void check(bool ok, const char* what, int army) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("FAIL %s (army %d)\n", what, army);
    }
}

struct Want {
    ArmyControl control;
    int player;
    ArmyAI ai;
    unsigned fires, attacks;
};

static void expect(const char* name, const Want (&want)[ARMY_COUNT]) {
    for (int a = 0; a < ARMY_COUNT; ++a) {
        const ArmyRole r = army_role(a);
        char what[160];
        std::snprintf(what, sizeof what, "%s: control %d player %d ai %d fires %x attacks %x", name,
                      static_cast<int>(r.control), r.player, static_cast<int>(r.ai), r.fires, r.attacks);
        check(r.control == want[a].control && r.player == want[a].player && r.ai == want[a].ai &&
                  r.fires == want[a].fires && r.attacks == want[a].attacks && r.allies == 0,
              what, a);
    }
    check(army_role(-1).control == ArmyControl::Nobody && army_role(4).control == ArmyControl::Nobody, name, -1);
}

int main() {
    using C = ArmyControl;
    using A = ArmyAI;
    // the original game: 0 the player, 1 the enemy (full), 2 the neutrals, 3 the pirates (orders); fire as
    // Object_FindTarget (never at army 2), a click attacks army 1
    g_mp = false;
    g_factions = 0;
    expect("single game", {{C::Player, 0, A::None, 0xa, 0x2},
                           {C::Computer, -1, A::Full, 0x9, 0},
                           {C::Nobody, -1, A::None, 0xb, 0},
                           {C::Computer, -1, A::Orders, 0x3, 0}});
    check(player_army(0) == 0 && player_army(1) == -1 && army_players() == 1, "single game: one player, army 0", 0);
    // FACTIONS: the neutrals (peaceful by default, 4) answer only a grudge, the pirates fire at every side and a click
    // attacks them
    g_factions = 1 | (4 << 4);
    expect("FACTIONS", {{C::Player, 0, A::None, 0xa, 0xa},
                        {C::Computer, -1, A::Full, 0x9, 0},
                        {C::Nobody, -1, A::None, 0, 0},
                        {C::Computer, -1, A::Orders, 0x7, 0}});
    // FACTIONS_PEACEFUL 8: the pirates answer only a grudge, the neutrals fire as the engine's rule
    g_factions = 1 | (8 << 4);
    expect("FACTIONS_PEACEFUL 8", {{C::Player, 0, A::None, 0xa, 0xa},
                                   {C::Computer, -1, A::Full, 0x9, 0},
                                   {C::Nobody, -1, A::None, 0xb, 0},
                                   {C::Computer, -1, A::Orders, 0, 0}});
    // the bits of armies 0 and 1 never make them peaceful (ours and the enemy always fight)
    g_factions = 1 | (0xf << 4);
    check(army_role(0).fires == 0xa && army_role(1).fires == 0x9 && army_role(2).fires == 0 && army_role(3).fires == 0,
          "FACTIONS_PEACEFUL 15", -1);
    // a network match: armies 0 and 1 the players (the host 0, the joiner 1), each one's click attacks the other;
    // no computer's enemy; the pirates as before
    g_mp = true;
    g_factions = 0;
    expect("match", {{C::Player, 0, A::None, 0xa, 0x2},
                     {C::Player, 1, A::None, 0x9, 0x1},
                     {C::Nobody, -1, A::None, 0xb, 0},
                     {C::Computer, -1, A::Orders, 0x3, 0}});
    check(player_army(0) == 0 && player_army(1) == 1 && player_army(2) == -1 && army_players() == 2,
          "match: two players", -1);
    check(army_is_player(1) && !army_is_player(2) && !army_is_player(3) && !army_is_player(-1), "match: players", -1);
    g_factions = 1 | (4 << 4);
    check(army_role(0).attacks == 0xa && army_role(1).attacks == 0x9, "match with FACTIONS: a click attacks the pirates", -1);
    check(army_fires_at(0, 1) && army_fires_at(1, 0) && !army_fires_at(0, 2) && !armies_allied(0, 1) &&
              army_attacks(1, 0) && !army_attacks(1, 1),
          "match: the questions", -1);
    // the hidden objects (unit_info.cpp): each player sees its own army's, never another's - in a match the other
    // player's, alone the enemy's, the neutrals' and the pirates'
    check(army_sees_hidden(0, 0) && !army_sees_hidden(0, 1) && army_sees_hidden(1, 1) && !army_sees_hidden(1, 0) &&
              !army_sees_hidden(0, 2) && !army_sees_hidden(1, 3) && !army_sees_hidden(0, 4) && !army_sees_hidden(0, -1),
          "match: the hidden objects", -1);
    g_mp = false;
    g_factions = 0;
    check(army_sees_hidden(0, 0) && !army_sees_hidden(0, 1) && !army_sees_hidden(0, 2) && !army_sees_hidden(0, 3),
          "single game: the hidden objects (army 1's unseen as the original's test; 2 and 3 had no info at all)", -1);
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
