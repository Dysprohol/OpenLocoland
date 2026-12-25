// What does not drown. The drowning rule of gametact.lgc (block #ifdef WATER_Z: missions 11, 16, 17, an editor map's
// water and its rising water) passes over:
//   - the VIDs of WATER_Z_ARRAY in maps\script\constants.lgc: what the originals place in water by design - the
//     underwater dragon 250 and fish 418 (the original's list), and since changes.md 452 / 488 the fly nest 265, the
//     mine 86, the detonator 87 (a hidden trap of l06's swamp) and the parts of Charybdis that have hit points: her
//     eye 256, mortars 258 and cannons 260;
//   - every mine (is_mine: 86 and a mod's type that takes 86's script events, events.tsv) - a mine is buried, under
//     the ground and not under the water (the maintainer, 2026-12-22); the script asks IsMine(unit), extern 67
//     (water_depth.cpp), as a mod's type has no fixed number.
// The editor's preview of the rising water (editor_edit.cpp each_flooded) reads spared_from_water. The scripts carry
// the list in game/maps/script/constants.lgc.patch and in the en and pl packs' own copies (lang/*/game/scripts),
// which the game reads first; tools/test_water_spared.py checks that all of them hold the same numbers as here.
#pragma once

#include "mods.h"

constexpr int WATER_SPARED[] = {250, 418, 265, 86, 87, 256, 258, 260};

constexpr bool water_spared(int nvid) {
    for (int v : WATER_SPARED)
        if (v == nvid) return true;
    return false;
}

// A mine and a mod's mine: a type that takes 86's script events, so F086_0 runs it (the editor tells it by that, not by
// its number).
inline bool is_mine(int nvid) { return nvid == 86 || (nvid > 0 && mods_events_of(nvid) == 86); }

inline bool spared_from_water(int nvid) { return water_spared(nvid) || is_mine(nvid); }

// The level of the highest water over a place of the map - light, dark and swamp water's tiles and the light water's 750
// regions -, 0 none: GetUnitWaterZ's answer (water_depth.cpp), for the editor's preview of the drowning; `refresh` reads
// the map's water again.
int water_surface_at(float x, float y, bool refresh);
