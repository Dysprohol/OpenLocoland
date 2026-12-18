// The army of this machine's player: World.army (+0x21c), "who is looking at this screen".
//
// VIEW ONLY. What this machine shows and what its mouse and keys may command ask it: the panel, the messages, the
// cursor, the highlights. It differs between the machines of a network match, so a rule of the game - who shoots,
// who earns, who wins - must never read it: a rule asks the roles of the object's own army (army_roles.h;
// docs/dev/determinism-rules.md rule 5).
#pragma once

#include <cstdint>

#include "army_roles.h"

// own_army.cpp: the army of this machine's player by the roles - what World.army is set to at every level's start
// (in a match the army of this machine's player's number, else the level's first player's).
int local_seat_army();

inline int local_army() {
    void* const world = *reinterpret_cast<void**>(0x4a9d38);   // g_world
    if (!world) return local_seat_army();                       // before there is a world
    return *reinterpret_cast<const int*>(static_cast<const uint8_t*>(world) + 0x21c) & (ARMY_COUNT - 1);
}

// The local player's own Player object (World.players, +0x220, by army): its panel, its selected unit, its money.
// Null before there is a world.
inline uint8_t* local_player() {
    uint8_t* const world = *reinterpret_cast<uint8_t**>(0x4a9d38);
    return world ? *reinterpret_cast<uint8_t**>(world + 0x220 + 4 * local_army()) : nullptr;
}
