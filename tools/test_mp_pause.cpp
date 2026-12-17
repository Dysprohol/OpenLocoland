// Tests of the network match's pause rules (src/LocoFix/mp_pause.h); built and run by tools/test_mp_pause.py.
#include "../src/LocoFix/mp_pause.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <vector>

using namespace mp_pause;

static int g_failed = 0, g_checks = 0;
#define CHECK(c)                                                                  \
    do {                                                                          \
        ++g_checks;                                                               \
        if (!(c)) {                                                               \
            ++g_failed;                                                           \
            std::printf("FAIL line %d: %s\n", __LINE__, #c);                      \
        }                                                                         \
    } while (0)

// A turn as mp.cpp runs it: tick, the commands in order, settle. Returns settle's answer.
struct Cmd { int army; uint32_t value; };
static int turn(State& s, unsigned t, std::initializer_list<Cmd> cmds) {
    s.tick(t);
    for (const Cmd& c : cmds) s.command(c.army, c.value, t);
    return s.settle(t);
}

static void ask_and_agree() {
    State s;
    CHECK(turn(s, 10, {{0, PRESS}}) == 0);
    CHECK(s.asking[0] && !s.held_now);
    CHECK(s.ask_left(0, 10) == ASK_TURNS);
    CHECK(turn(s, 20, {{1, PRESS}}) == 1);   // agreed: the hold begins at this turn
    CHECK(s.held_now && s.held_since == 20 && s.consent == HELD && !s.asking[0] && !s.asking[1]);
    for (unsigned t = 21; t < 500; ++t) CHECK(turn(s, t, {}) == 0);   // no limit
    CHECK(s.held_now);
    CHECK(turn(s, 500, {{1, PRESS}}) == 0);   // either side: the count to go on
    CHECK(s.consent == COUNTING && s.count_left(500) == COUNT_TURNS);
    CHECK(turn(s, 510, {{0, PRESS}}) == 0);   // P meanwhile does nothing
    CHECK(s.count_end == 500 + COUNT_TURNS);
    for (unsigned t = 511; t < 500 + COUNT_TURNS; ++t) CHECK(turn(s, t, {}) == 0);
    CHECK(turn(s, 500 + COUNT_TURNS, {}) == -1);
    CHECK(!s.held_now && s.consent == NONE);
}

static void both_in_one_turn() {
    State s;   // army 0's first, then army 1's: army 0 asks, army 1 agrees - held at once
    CHECK(turn(s, 10, {{0, PRESS}, {1, PRESS}}) == 1);
    CHECK(s.consent == HELD);
}

static void lapse_and_cool() {
    State s;
    turn(s, 10, {{0, PRESS}});
    for (unsigned t = 11; t < 10 + ASK_TURNS; ++t) turn(s, t, {});
    CHECK(s.asking[0]);
    CHECK(s.tick(10 + ASK_TURNS) == 1u);   // lapses at exactly ASK_TURNS
    CHECK(!s.asking[0] && s.cool_until[0] == 10 + ASK_TURNS + COOL_TURNS);
    const unsigned lapsed = 10 + ASK_TURNS;
    CHECK(s.command(0, PRESS, lapsed + 1) == TOO_SOON);
    CHECK(!s.asking[0]);
    CHECK(s.command(1, PRESS, lapsed + 1) == ASKED);   // the other army is not held back
    CHECK(s.command(0, PRESS, lapsed + 2) == AGREED);   // agreeing is never too soon
    State t;
    t.command(0, PRESS, 10);
    t.tick(10 + ASK_TURNS);
    CHECK(t.command(0, PRESS, 10 + ASK_TURNS + COOL_TURNS) == ASKED);   // after the cool, again
}

static void withdraw() {
    State s;
    CHECK(s.command(0, PRESS, 10) == ASKED);
    CHECK(s.command(0, PRESS, 12) == WITHDRAWN);
    CHECK(!s.asking[0] && s.cool_until[0] == 12 + COOL_TURNS);
    CHECK(s.command(0, PRESS, 13) == TOO_SOON);
    CHECK(s.command(1, PRESS, 14) == ASKED);   // the other one's ask then waits for an answer
    CHECK(s.settle(14) == 0);
}

static void menus() {
    State s;
    CHECK(turn(s, 10, {{0, MENU_OPEN}}) == 0);   // one menu: the match goes on
    CHECK(turn(s, 11, {{1, MENU_OPEN}}) == 1);   // both: held
    CHECK(s.held_since == 11);
    CHECK(turn(s, 12, {{1, MENU_OPEN}}) == 0);   // said twice: nothing
    CHECK(turn(s, 30, {{0, MENU_CLOSED}}) == -1);   // one closed: on at once
    CHECK(turn(s, 31, {{0, MENU_OPEN}}) == 1);
    // a pause by consent within: the hold lasts while either holds it
    CHECK(turn(s, 32, {{0, PRESS}, {1, PRESS}}) == 0);
    CHECK(s.consent == HELD);
    CHECK(turn(s, 33, {{0, MENU_CLOSED}, {1, MENU_CLOSED}}) == 0);   // still by consent
    CHECK(turn(s, 34, {{0, PRESS}}) == 0);
    CHECK(turn(s, 34 + COUNT_TURNS, {}) == -1);
    // the count ends with both menus open: still held, by the menus
    State m;
    turn(m, 10, {{0, PRESS}, {1, PRESS}});
    turn(m, 11, {{1, PRESS}, {0, MENU_OPEN}, {1, MENU_OPEN}});
    CHECK(turn(m, 11 + COUNT_TURNS, {}) == 0);
    CHECK(m.held_now && m.consent == NONE);
    CHECK(turn(m, 70, {{1, MENU_CLOSED}}) == -1);
}

static void fates() {
    State s;
    CHECK(s.fate(5, false) == RUN);
    turn(s, 20, {{0, PRESS}, {1, PRESS}});   // held since 20
    CHECK(s.fate(18, false) == KEEP);    // sent before: its player did not see the hold
    CHECK(s.fate(20, false) == KEEP);    // sent with turn 20: given before that turn's hold
    CHECK(s.fate(21, false) == LEAVE_OUT);
    CHECK(s.fate(21, true) == RUN);      // a selection
    turn(s, 30, {{0, PRESS}});
    turn(s, 30 + COUNT_TURNS, {});
    CHECK(s.fate(25, false) == RUN);     // on again
}

// Two machines that see the same commands in the same order decide the same at every turn, whatever comes.
static void same_on_both() {
    std::mt19937 r(7);
    for (int run = 0; run < 200; ++run) {
        State a, b;
        for (unsigned t = 2; t < 3000; ++t) {
            std::vector<Cmd> cmds;
            const int n = static_cast<int>(r() % 3);
            for (int i = 0; i < n; ++i)
                if (r() % 40 == 0) cmds.push_back({static_cast<int>(r() % 2), static_cast<uint32_t>(1 + r() % 3)});
            a.tick(t);
            b.tick(t);
            for (const Cmd& c : cmds) {
                const Event ea = a.command(c.army, c.value, t), eb = b.command(c.army, c.value, t);
                if (ea != eb) { CHECK(ea == eb); return; }
            }
            const int sa = a.settle(t), sb = b.settle(t);
            if (sa != sb || a.held_now != b.held_now) { CHECK(sa == sb); return; }
            // a hold always ends some time: a count never stands for ever
            if (a.consent == COUNTING) CHECK(a.count_end <= t + COUNT_TURNS);
            if (a.asking[0]) CHECK(a.ask_at[0] + ASK_TURNS > t);
        }
    }
    ++g_checks;
}

static void values() {
    CHECK(!valid(0) && valid(1) && valid(2) && valid(3) && !valid(4) && !valid(0xffffffffu));
    State s;
    CHECK(s.command(5, PRESS, 10) == IGNORED);   // no such player: nothing changes
    CHECK(s.command(-1, MENU_OPEN, 10) == IGNORED);
    CHECK(s.command(MAX_PLAYERS, PRESS, 10) == IGNORED);
    CHECK(s.command(0, 7, 10) == IGNORED);       // no such value
    CHECK(!s.asking[0] && !s.asking[1] && !s.menu[0] && s.settle(10) == 0);
}

// The rules kept per player: three players need every one's P, and every one's menu.
static void three_players() {
    State s;
    s.players = 3;
    CHECK(s.command(0, PRESS, 10) == ASKED);
    CHECK(s.command(2, PRESS, 11) == ASKED);   // joined, the third still to agree
    CHECK(s.settle(11) == 0);
    CHECK(s.command(1, PRESS, 12) == AGREED);
    CHECK(s.settle(12) == 1);
    State m;
    m.players = 3;
    m.command(0, MENU_OPEN, 10);
    m.command(1, MENU_OPEN, 10);
    CHECK(m.settle(10) == 0);
    m.command(2, MENU_OPEN, 11);
    CHECK(m.settle(11) == 1);
    // a lapsed asker may join another's ask at once, not start one of its own
    State c;
    c.players = 3;
    c.command(0, PRESS, 10);
    c.tick(10 + ASK_TURNS);
    CHECK(c.command(0, PRESS, 10 + ASK_TURNS + 1) == TOO_SOON);
    CHECK(c.command(1, PRESS, 10 + ASK_TURNS + 1) == ASKED);
    CHECK(c.command(0, PRESS, 10 + ASK_TURNS + 2) == ASKED);
}

int main() {
    ask_and_agree();
    both_in_one_turn();
    lapse_and_cool();
    withdraw();
    menus();
    fates();
    same_on_both();
    values();
    three_players();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
