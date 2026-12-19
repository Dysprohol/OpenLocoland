// Whose orders a unit takes (docs/dev/armies.md "The player of any army"): the army whose player may select it,
// drive it and end it. One rule for the click (own_army.cpp), for a match's check of a command (mp.cpp) and for the
// engine's rules of a train that holds several armies' cars - rules of the game, the same on every machine.
//
// A unit is its own army's. A train with cars of several armies is the one case to decide, and the roles decide it
// (army_roles.h, army_train_by_locomotive): with the original game's roles every car is its own army's, as the
// engine has it; in a level with a table of its own or with a match's players the whole train is its locomotive's
// army's - the first car that pulls (Engine_FindLocomotive 0x407fa0) -, and one without a locomotive is its first
// car's army's (unit_commander.cpp train_owner_car, the one place of it). The same switch decides the three engine rules about such a train (unit_commander.cpp says each):
// which cars a player's guns spare, which cars keep their pursuers after a coupling, and whether a car of one's own
// in a train is enough to couple to it.
#pragma once

#include <cstdint>

uint32_t unit_commander(void* unit);
// 1 when the unit takes the orders of `army`'s player (for the stubs that stand in for the engine's "army 0" tests).
extern "C" int __cdecl unit_takes_orders(void* unit, uint32_t army);
// Train_HasArmy's stand-in in the input's test of a train to couple to (0x431839), asked by a match's check too.
int __fastcall train_couples_own(void* other, void* edx, uint32_t army);
// The engine's three tests of army 0 about such a train ask the roles (locofix.cpp; a match needs all of them).
void install_train_sides();
bool train_sides_installed();
