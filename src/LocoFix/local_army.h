// The army of this machine's player: World.army (+0x21c), "who is looking at this screen".
//
// VIEW ONLY. What this machine shows and what its mouse and keys may command ask it: the panel, the messages, the
// cursor, the highlights. It differs between the machines of a network match, so a rule of the game - who shoots,
// who earns, who wins - must never read it: a rule asks the roles of the object's own army (army_roles.h;
// docs/dev/determinism-rules.md rule 5).
#pragma once

#include <cstdint>

#include "army_roles.h"

inline int local_army() {
    void* const world = *reinterpret_cast<void**>(0x4a9d38);   // g_world
    if (!world) return player_army(0);                          // before a level: the first player's
    return *reinterpret_cast<const int*>(static_cast<const uint8_t*>(world) + 0x21c) & (ARMY_COUNT - 1);
}
