// A mod's car as the ammunition car or the repair car (car_roles.cpp; docs/dev/mods.md "A car's role").
#pragma once
#include <cstdint>
#include <map>

constexpr int VID_AMMO_CAR = 45, VID_REPAIR_CAR = 85;   // the game's two, which the engine knows by these numbers

// The types with a role: type -> the game's car it works as (45 or 85). Before the level's objects are made; none
// puts every type back to its own number.
void car_roles_use(const std::map<int, int>& roles);
// 45 or 85 when the type is that car or works as it, else 0.
int car_role(int nvid);
// The new types and the game's type each counts as (countsAs, 0 none); none: every type counts as itself.
void car_bases_use(const std::map<int, int>& bases);
// GetVid(nvid, VID_BASE): the game's type `nvid` counts as in the scripts' lists - a game's type itself, a car with a
// role that role (45, 85), a new type its countsAs except 45 / 85 (a copy of one without carRole is a plain car), else 0;
// -1 for a number of the new types' room (1300 and up) that no type has.
int car_base(int nvid);
// GetVid(nvid, VID_ROLE) and GetVid(nvid, VID_BASE) of a script.
bool car_roles_extern(uint8_t* world, int function);
