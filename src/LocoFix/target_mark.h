// The targets of WIN CONDITIONS' DESTROY THE TARGETS and DEFEND THE TARGETS (target_mark.cpp; editor-mission.md
// "The targets").
#pragma once
#include <cstdint>
#include <vector>

namespace target_mark {

// The command that marks an object as a target, kept in its command stack as the map saves it:
// {ACT_TARGET, kind, 0, MAGIC} - an act the engine does not have, as mirrored.h's.
constexpr int ACT_TARGET = 173;
constexpr int MAGIC = 0x67726154;   // "Targ"
constexpr int DESTROY = 1, DEFEND = 2;
constexpr int MAX = 16;             // targets of a kind

// Whether an object can be a target: one the game can destroy - its type has hit points (Vid.maxHp, the field the
// engine's guns look at for a target, Object_FindTarget) - and no decal.
bool can(uint8_t* o);
// Its mark: DESTROY, DEFEND, 0 none.
int kind(uint8_t* o);
// Marks it (kept in its command stack) or takes the mark away (0).
void set(uint8_t* o, int kind);

struct Target {
    uint8_t* o;
    int nvid;
    float x, y, z;   // the map's x, y and the height (GameObject +0x30..0x38)
};
// The map's targets of a kind as they stand, in the world's order (the removed ones - the editor's delete keeps them
// for an undo - left out).
std::vector<Target> list(int kind);
// The lists' sizes taken as they are now: a change of the window's own (DROP, CLEAR) is said by the window, not as a
// target gone from the map.
void counted_now();
// CAPTURE BUILDINGS: the map's factories, repair points, forts and mines (VID 102, 104, 162, 165) that are not the
// player's (army 0) - the most the condition's HOW MANY can ask for.
int buildings_not_players();

}  // namespace target_mark

// frame_limit.cpp's Level_Load wrapper, after the level is loaded: in play the marks go out of the stacks (the
// script finds its targets by their type and place, editor_mission.cpp); in the editor they stay.
void target_mark_level_loaded(void* world, bool held);
// frame_limit.cpp's Level_Load wrapper, before the level loads: which conditions its script has (shown in play).
void target_mark_level_loading(const char* map);
// A crosshair at each target - in the held editor the map's marks (editor_edit.cpp's DrawScene_editor calls it), in
// play the targets of the map's conditions while they stand (after the scene's layer 9: install_target_mark, called
// by locofix.cpp). Only drawn: the simulation reads none of it.
void target_mark_draw();
void install_target_mark();
