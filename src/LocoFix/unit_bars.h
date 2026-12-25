// Whether a unit's bars are drawn (unit_info.cpp unit_info_drawn; docs/dev/armies.md "What a player sees", docs/dev/mods.md
// "When a unit's bars are drawn"). Apart from the game so that tools/test_army_roles.cpp asks it with made-up units.
#pragma once

// A mod type's `bars` (mod_fields.py BARS; mod_looks.h ModLook::bars): 0 none - the game's rule below decides.
enum : int { BARS_ALWAYS = 1, BARS_CURSOR = 2, BARS_NEVER = 4 };

namespace unit_bars {

// No bar, whatever the army: the money crate (169, army 3 in the campaign, a thing to pick up) and the creatures - the
// dragon-fly 268, the bird 416, the winter hornet 422, the fish shoal 418, the tornado 421, the pumpkin
// 545, the polar bears 511-514 (the maintainer: "the mobs' bars out, all of them", 2026-12-19)
constexpr int NO_BAR[] = {169, 268, 416, 418, 421, 422, 511, 512, 513, 514, 545};
// The golem (409, a creature that fights) keeps its bars like a unit (the maintainer: "the golem may have it, it will be seen")
constexpr int VID_GOLEM = 409;
// and by class, whatever the VID (a mod's too): the civil robots (20 - miners, engineers, the ones on parade: they do not
// fight; the maintainer: "the robots that do not attack have bars, though they do not matter", 2026-12-19) and the
// creatures (25)
constexpr int B_CIV_ROBOT = 20, B_CREATURE = 25;

}  // namespace unit_bars

// 1: the bars are drawn, 0: not. Asked only when the engine would draw them (the key I held, or the unit under the local
// player's cursor). `nvid` and `cls` the unit's type and class, `hidden` its type's flag 0x20000 (a mine on the rails),
// `bars` the mod's field; `under_cursor()` whether it is the local player's object under the cursor, `sees_hidden()`
// whether the viewing army sees a hidden object of the unit's army (army_sees_hidden) - each asked only where the answer
// needs it, as before the field.
// The field: always - drawn (a creature's, a civil robot's too); cursor - only under the cursor; never - not at all.
// The hidden rule stays above it: an enemy's hidden thing is never shown by always or cursor.
// Without it (0): the game's rule, the same tests in the same order as before the field (changes.md 403, 676).
template <class UnderCursor, class SeesHidden>
int unit_bars_drawn(int nvid, int cls, bool hidden, int bars, UnderCursor under_cursor, SeesHidden sees_hidden) {
    using namespace unit_bars;
    if (bars == BARS_NEVER) return 0;
    if (bars == BARS_ALWAYS || bars == BARS_CURSOR) {
        if (bars == BARS_CURSOR && !under_cursor()) return 0;
        if (!hidden) return 1;
        return sees_hidden() ? 1 : 0;
    }
    for (int n : NO_BAR)   // the money crate and the creatures: never a bar, not even under the cursor
        if (nvid == n) return 0;
    if (cls == B_CREATURE && nvid != VID_GOLEM) return 0;
    if (cls == B_CIV_ROBOT)   // a robot that does not fight: its bar under the cursor only, never by the key I
        return under_cursor() ? 1 : 0;
    if (!hidden) return 1;
    return sees_hidden() ? 1 : 0;
}
