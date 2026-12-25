// How a mod's thing is drawn by the dark and by its damage (mod_looks.cpp; docs/dev/mods.md "Lamps at night" and "A
// damaged look").
#pragma once
#include <map>

// What a mod gave a type: `night` (nightLight) NIGHT_ONLY a light that gives the ground back what the night took, nothing
// by day, a picture seen only by night; DAY_TOO a light that is an ordinary one by day and gives back what the night took
// as it darkens, a picture seen always; 0 neither. `damaged` the type whose picture is drawn while the thing has half its
// life or less (0 none). `bars` (bars) when a unit's bars are drawn: BARS_ALWAYS, BARS_CURSOR, BARS_NEVER, 0 as the game
// decides (unit_bars.h).
enum : int { NIGHT_ONLY = 1, DAY_TOO = 2 };
struct ModLook {
    int night = 0;
    int damaged = 0;
    int bars = 0;
};

// The bars a mod gave a type (unit_info.cpp): 0 when none.
int mod_look_bars(int nvid);

// Whether a type belongs to the dark (nightLight): a lamp keeps its own colour when its car glows as the chosen one.
bool mod_look_night(int nvid);

// Whether an object's picture is left out now (nightLight 1, the light by which the street lamps are out): its shadow too
// (view_culling.cpp shadow_visible).
bool mod_look_hidden(const void* object);

// The types with any of it; none puts every type back.
void mod_looks_use(const std::map<int, ModLook>& looks);
