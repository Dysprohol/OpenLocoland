// More guns than one on a mod's car, and guns that leave the train they are to ram alone (car_guns.cpp;
// docs/dev/mods.md "More guns on a car").
#pragma once
#include <cstdint>
#include <map>

// What a mod gave a type: `next` the type of the next extra gun (0 none), where a gun sits on its car (ahead, to the
// car's right, up, px; from the car's own place), the way it faces when it has nothing to do (0-255, clockwise from the
// car's front), how far it turns to either side of that (0-128, 128 all round) and how many of its shots one shell of the
// car's store is (1-64), `free` one that takes none; `hold` a car whose train's guns leave the train it rams alone;
// `spread` a gun that leaves the targets of its train's other guns alone while it has another.
struct CarGun {
    int next = 0;
    float ahead = 0, right = 0, up = 0;
    int facing = 0, arc = 128, belt = 1;
    bool hold = false, free = false;
    bool spread = false;
    float min_height = 0;   // minTargetHeight: a target that is no flier only this many px or more above its ground; 0 any
};

// The types with any of it. Before the level's objects are made; none puts every type back.
void car_guns_use(const std::map<int, CarGun>& guns);
// A mod has a lamp (nightLight): it keeps its own light on the chosen train and the one under the pointer, whether or not
// a mod has extra guns (614). False when the hook could not be put in.
bool car_guns_lamps();
// Object_CreateLinked has run for the object (linked_phase.cpp's hook): a car's extra guns are made.
void car_guns_linked(uint8_t* object);
// Object_Destruct starts / has run for the object (script_refs.cpp's hook): a car's own gun does not take the others along.
void car_guns_dying(uint8_t* object);
void car_guns_dead(uint8_t* object);
// Whether the shooter's place on its car, its train's order and its train's other guns leave it the target
// (factions.cpp's may_target).
bool car_guns_may_target(void* shooter, void* target);
// Whether the shooter's type leaves it the target by its height (minTargetHeight; factions.cpp's may_target, and an
// extra gun's ordered target). True at once while no mod asks.
bool car_guns_high_enough(void* shooter, void* target);
// The longest reach (battleRange, whole px) of a car's extra guns that can fire now: a gun that shoots, with shells in the
// car's store or its own cartridges (free); 0 for none (view_walls.cpp: where a train attacking behind a wall drives).
int car_guns_reach(uint8_t* car);
