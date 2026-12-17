// The network match's pause: its rules alone (docs/dev/lockstep-design.md section 14), without the game, so that
// tools/test_mp_pause.cpp can try them. mp.cpp feeds them the turns and the C_PAUSE commands - the same on every
// machine, in the same order - and does what they decide: so all hold the match at the same step and let it go on at
// the same step.
//
// Kept per player (the player's index: today the army, 0 or 1; `players` the active ones), so that a match of more
// players needs no other rules: a pause by consent is "every active player asked", the menus hold the match when
// every active player's is open. Counted in turns (64 ms of wall time at the match's pace): an ask stands ASK_TURNS,
// a player whose ask lapsed or was withdrawn asks again only after COOL_TURNS (joining another's ask is never too
// soon), and the end of a pause by consent comes COUNT_TURNS after the P that asked for it.
#pragma once

#include <cstdint>

namespace mp_pause {

constexpr int MAX_PLAYERS = 8;
constexpr unsigned ASK_TURNS = 234;    // 15 s
constexpr unsigned COOL_TURNS = 156;   // 10 s
constexpr unsigned COUNT_TURNS = 47;   // 3 s

// C_PAUSE's number
enum Value : uint32_t { PRESS = 1, MENU_OPEN = 2, MENU_CLOSED = 3 };
inline bool valid(uint32_t v) { return v >= PRESS && v <= MENU_CLOSED; }

enum Consent { NONE, HELD, COUNTING };
enum Event { ASKED, AGREED, WITHDRAWN, TOO_SOON, COUNT, IGNORED, MENU };
enum Fate { RUN, KEEP, LEAVE_OUT };   // a command of a turn while the match is held

struct State {
    int players = 2;   // the active players: 0 .. players - 1
    bool asking[MAX_PLAYERS] = {};
    unsigned ask_at[MAX_PLAYERS] = {};
    unsigned cool_until[MAX_PLAYERS] = {};
    bool menu[MAX_PLAYERS] = {};
    Consent consent = NONE;
    unsigned count_end = 0;
    bool held_now = false;     // the world is held (settle said so)
    unsigned held_since = 0;   // the turn the hold began

    bool player(int p) const { return p >= 0 && p < players && p < MAX_PLAYERS; }
    bool all(const bool* v) const {
        if (players <= 0) return false;
        for (int p = 0; p < players && p < MAX_PLAYERS; ++p)
            if (!v[p]) return false;
        return true;
    }
    bool other_asks(int p) const {   // a player other than p asks
        for (int q = 0; q < players && q < MAX_PLAYERS; ++q)
            if (q != p && asking[q]) return true;
        return false;
    }
    bool other_in_menu(int p) const {
        for (int q = 0; q < players && q < MAX_PLAYERS; ++q)
            if (q != p && menu[q]) return true;
        return false;
    }
    bool held() const { return consent != NONE || all(menu); }

    // At a turn's start, before its commands: the asks that lapse (bit p: player p's), the end of the count to go on.
    unsigned tick(unsigned turn) {
        unsigned lapsed = 0;
        for (int p = 0; p < players && p < MAX_PLAYERS; ++p)
            if (asking[p] && turn >= ask_at[p] + ASK_TURNS) {
                asking[p] = false;
                cool_until[p] = turn + COOL_TURNS;
                lapsed |= 1u << p;
            }
        if (consent == COUNTING && turn >= count_end) consent = NONE;
        return lapsed;
    }

    // One C_PAUSE of player p in its turn.
    Event command(int p, uint32_t value, unsigned turn) {
        if (!player(p)) return IGNORED;
        if (value == MENU_OPEN || value == MENU_CLOSED) {
            menu[p] = value == MENU_OPEN;
            return MENU;
        }
        if (value != PRESS) return IGNORED;
        if (consent == HELD) {
            consent = COUNTING;
            count_end = turn + COUNT_TURNS;
            return COUNT;
        }
        if (consent == COUNTING) return IGNORED;
        if (asking[p]) {
            asking[p] = false;
            cool_until[p] = turn + COOL_TURNS;
            return WITHDRAWN;
        }
        if (turn < cool_until[p] && !other_asks(p)) return TOO_SOON;
        asking[p] = true;
        ask_at[p] = turn;
        if (all(asking)) {
            for (int q = 0; q < MAX_PLAYERS; ++q) asking[q] = false;
            consent = HELD;
            return AGREED;
        }
        return ASKED;
    }

    // After the turn's commands: 1 the hold begins with this turn, -1 it ends, 0 neither.
    int settle(unsigned turn) {
        const bool h = held();
        if (h && !held_now) {
            held_now = true;
            held_since = turn;
            return 1;
        }
        if (!h && held_now) {
            held_now = false;
            return -1;
        }
        return 0;
    }

    // A command of a turn (other than C_PAUSE), sent in `sent_turn`, while the turns run: a selection or a bar slot
    // runs in a hold; any other one sent before the hold began (its player did not see it yet) is kept for the
    // hold's end, one sent in it is left out.
    Fate fate(unsigned sent_turn, bool selection) const {
        if (!held_now || selection) return RUN;
        return sent_turn <= held_since ? KEEP : LEAVE_OUT;
    }

    // Turns left: of player p's ask (0 none), of the count to go on (0 none).
    unsigned ask_left(int p, unsigned turn) const {
        if (!player(p)) return 0;
        return asking[p] && ask_at[p] + ASK_TURNS > turn ? ask_at[p] + ASK_TURNS - turn : 0;
    }
    unsigned count_left(unsigned turn) const { return consent == COUNTING && count_end > turn ? count_end - turn : 0; }
};

}  // namespace mp_pause
