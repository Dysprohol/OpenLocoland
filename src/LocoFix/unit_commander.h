// Whose orders a unit takes (docs/dev/armies.md "The player of any army"): the army whose player may select it,
// drive it and end it. One rule for the click (own_army.cpp), for a match's check of a command and for what a
// match's guns spare (mp.cpp) - a rule of the game, the same on every machine.
//
// A unit is its own army's. A train with cars of several armies is the one case to decide, and the roles decide it
// (army_roles.h, army_train_by_locomotive): with one player in the level every car is its own army's, as the
// original game had it; with several the whole train is its locomotive's army's - the first car that pulls
// (Engine_FindLocomotive 0x407fa0) -, and one without a locomotive is each car's own again.
#pragma once

#include <cstdint>

uint32_t unit_commander(void* unit);
// 1 when the unit takes the orders of `army`'s player (for the stubs that stand in for the engine's "army 0" tests).
extern "C" int __cdecl unit_takes_orders(void* unit, uint32_t army);
