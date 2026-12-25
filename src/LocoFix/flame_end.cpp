// A flame that misses its target ends where it passes it, instead of flying on across the map (BUGS.md F70,
// changes.md 464).
//
// The flamethrower's turret (VID 91) fires flames (VID 570, class Cannon) at an empty marker the engine leaves at the
// target's place. A Cannon_Move (0x4024d0) shell ends when its box meets the marker's (24 x 16, 20 high) at the
// marker's height, on an obstacle (Object_FindObstacleOnMove) or 200 px past the map's edge. A shell that has gone
// past its goal turns back towards it (Object_RotateTowards at the type's rotateTime) and ends when that turn is over
// 100 of 256 in one step - the "passed it" end, which only a shell turning at once can reach. The flame starts at the
// turret's height (about 38 above a robot on the same ground), sinks towards the marker's height no faster than its
// speedZ allows (30 to its 80 forward), and cannot turn (rotateTime 999999 ms a full turn) nor fall (no gravity). At
// a target closer than about 100 px it is still above the marker when it passes over it: no hit, no turn back, and it
// flew on in a straight line, damaging nothing (a Cannon does its damage only where it ends, ANI_DEATH's act 0xf, in
// a box of its own size), until something stood in its way or it left the map - "the flame flies across the map"
// (players' reports of 2026-12-13, single game and network match; on DESERT HEAT, robots pressing on army 1's
// flamethrowers: flames of 11 s and 900 px at a living robot 25 px in front of the turret).
//
// Cannon_Move's slot in the Cannon vtable now runs the original and then ends such a shell - one that is not guided
// (no P_SelfMoving), has no gravity, moves of itself and turns less than one unit a second - the loader keeps a
// rotateTime of 999999 as a rotateSpeed of 0, "never" - as soon as its goal is behind it (more than a quarter turn from
// its way): Object_StopMoving and ANI_DEATH, the original's own end, right past the target. The test is one of
// directions, not of how far a step went, so the frame rate does not change it. Of the game's moving types only the flame is one. A flame that hits is ended by the original before this looks at
// it, so hits, damage and where the shell goes until it passes its goal are as before. From world state alone, the
// same on both machines of a match.
#include "patch.h"

#include <cstdint>
#include <cstdlib>

namespace {

constexpr uintptr_t CANNON_MOVE_SLOT = 0x4752c8;            // Cannon_vtbl (0x4752bc) + 0xc: Move
constexpr uintptr_t CANNON_MOVE = 0x4024d0;
constexpr uintptr_t OBJECT_STOP_MOVING = 0x449a20;          // void __thiscall Object_StopMoving(obj)
constexpr uintptr_t OBJECT_SET_ANIMATION = 0x4488c0;        // void __thiscall Object_SetAnimation(obj, anim)
constexpr uintptr_t MATH_DIRECTION_OF_VECTOR = 0x426350;    // int __cdecl Math_DirectionOfVector(dx, dy, int* length)
constexpr int O_VID = 0x1c, O_SPEED = 0x20, O_X = 0x30, O_Y = 0x34, O_GOAL = 0x3c, O_ANIMATION = 0x48, O_DIRECTION = 0x4c;
constexpr int V_NVID = 0x04, V_FLAGS = 0x14, V_SPEED = 0x2c, V_ROTATE_SPEED = 0x3c;
// rotateSpeed: units of 256 a ms (256 / the record's rotateTime); the record's 999999 is kept as 0 (never turns), its 0
// as 999999 (turns at once) - Vid_Read 0x44dd80, Object_RotateTowards 0x449c70
constexpr uint32_t P_GRAVITY = 0x2, P_GRAVITY2 = 0x4, P_SELF_MOVING = 0x8000000;
constexpr int ANI_DEATH = 15;
constexpr int LOG_LINES = 20;

using Move_t = void(__fastcall*)(uint8_t* object, void* edx);
using StopMoving_t = void(__fastcall*)(uint8_t* object, void* edx);
using SetAnimation_t = void(__fastcall*)(uint8_t* object, void* edx, int animation);
using DirectionOfVector_t = int(__cdecl*)(int dx, int dy, int* length);
int g_logged = 0;

template <typename T> T at(const uint8_t* p, int offset) { return *reinterpret_cast<const T*>(p + offset); }

// A shell that cannot come back to a goal it has passed.
bool straight_shell(const uint8_t* vid) {
    const uint32_t flags = at<uint32_t>(vid, V_FLAGS);
    const float turn = at<float>(vid, V_ROTATE_SPEED);
    return !(flags & (P_GRAVITY | P_GRAVITY2 | P_SELF_MOVING)) && at<float>(vid, V_SPEED) > 0.0f && turn >= 0.0f &&
           turn * 1000.0f < 1.0f;
}

void __fastcall cannon_move(uint8_t* shell, void* edx) {
    reinterpret_cast<Move_t>(CANNON_MOVE)(shell, edx);
    const uint8_t* vid = at<const uint8_t*>(shell, O_VID);
    const uint8_t* goal = at<const uint8_t*>(shell, O_GOAL);
    if (!vid || !goal || at<int>(shell, O_ANIMATION) >= ANI_DEATH || at<float>(shell, O_SPEED) == 0.0f || !straight_shell(vid))
        return;
    const int dx = static_cast<int>(at<float>(goal, O_X) - at<float>(shell, O_X));
    const int dy = static_cast<int>(at<float>(goal, O_Y) - at<float>(shell, O_Y));
    if (std::abs(dx) < 1 && std::abs(dy) < 1) return;
    int way = reinterpret_cast<DirectionOfVector_t>(MATH_DIRECTION_OF_VECTOR)(dx, dy, nullptr);
    if (at<float>(shell, O_SPEED) < 0.0f) way += 0x80;   // as Cannon_Move steers a shell going backwards
    const uint8_t off = static_cast<uint8_t>(way - at<int>(shell, O_DIRECTION));
    const int turn = off < 0x80 ? off : 0x100 - off;
    if (turn <= 0x40) return;
    if (g_logged < LOG_LINES && ++g_logged)
        patch::log("flame end: VID %d at %.0f,%.0f passed its goal at %.0f,%.0f (direction %d, the goal's %d) - ends there",
                   at<int>(vid, V_NVID), at<float>(shell, O_X), at<float>(shell, O_Y), at<float>(goal, O_X),
                   at<float>(goal, O_Y), at<int>(shell, O_DIRECTION), way & 0xff);
    reinterpret_cast<StopMoving_t>(OBJECT_STOP_MOVING)(shell, nullptr);
    reinterpret_cast<SetAnimation_t>(OBJECT_SET_ANIMATION)(shell, nullptr, ANI_DEATH);
}

}  // namespace

void install_flame_end() {
    const uintptr_t expected = CANNON_MOVE;
    if (!patch::check(CANNON_MOVE_SLOT, &expected, sizeof expected)) {
        patch::log("skipped flame end @ %08X: unexpected bytes", static_cast<unsigned>(CANNON_MOVE_SLOT));
        return;
    }
    const uintptr_t replacement = reinterpret_cast<uintptr_t>(&cannon_move);
    patch::write(CANNON_MOVE_SLOT, &replacement, sizeof replacement);
}
