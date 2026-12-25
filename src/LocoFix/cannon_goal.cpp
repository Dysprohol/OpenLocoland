// The steered missiles: their turn no longer depends on the frame rate, and one whose target is taken from it flies on
// to the target's last place (BUGS.md F65 and F66, changes.md 446).
//
// A shell, missile or explosion is class Cannon. Cannon_Move (0x4024d0) steers the ones with P_SelfMoving - the big
// missile's second phase (VID 341), the rocket car's and the towers' missiles (318, 343) - toward their goal with
// Object_RotateTowards (0x449c70, the call at 0x4028c2), the turning of every object of the game. It turns by
// ftol(step * rate + 0.5) direction units a step, the rate 256 / the VID's rotation time: whole units, rounded on each
// step alone. The step is the real time since the previous frame in ms (Game_Step 0x41f3a0), so with short steps the
// turn rounds to 0 every time - the big missile (5000 ms a full turn, 0.0512 a ms) does not turn at all with steps of 9 ms
// or less, from about 110 frames a second (the frame limit 120, 144, 165, 240 or none), the 318 and 343 (2500 ms) with
// steps of 4 ms or less: launched at a moving target it flew straight on, over the target and off the map, and blew up
// 200 px past the map's edge. At the default limit of 60 (steps of 16-17 ms) it turns by 1 a step, as in a network match
// (a fixed step of 16 ms).
//   The steering's call now carries the fraction over in the game's own time: when the step's turn rounds to 0, the
// missile turns by floor(game time * rate) - floor(previous game time * rate) - the whole units the rate reaches between
// the two clocks, so the turns add up to the rate whatever the steps. A step that turns by 1 or more is the original's
// (the default 60 frames a second and a match take that path, the same path as before). Only the game clock decides, the
// same on both machines of a match.
//
// A Cannon without a goal is not steered and makes no hit test: it flies straight on until Cannon_Move ends it 220 / 200 px
// outside the map. A goal deleted in flight the engine handles itself: Cannon_OnObjectDeleted (0x402f10) puts an empty
// object at its last place and makes that the goal, so the missile flies there and explodes. A goal taken by a command -
// Object_SetCommand (0x449b10) and Object_SetOwnCommand (0x449ba0) with the goal 0; Object_CancelAttacksOn (0x40b050) does
// it to every unit attacking a car that changes its army, a coupling (Train_HandleContact) or a repair point
// (Building_UpdateWorkshop) - took it with nothing in its place, and the big missile (P_Map, so a unit the call-off
// reaches) flew off the map. Their calls of Object_SetGoal (0x449b36, 0x449bc5) now give a steered Cannon still flying
// (not in its death animation) Cannon_OnObjectDeleted with its goal instead of the goal 0: the same mark at the goal's
// place as for a deleted goal. Every other object, and a goal set to another object, as before; the Cannon's own death
// (Object_Destruct) does not come there.
#include "patch.h"

#include <cmath>
#include <cstdint>

namespace {

constexpr uintptr_t STEER_ROTATE = 0x4028c2;               // Cannon_Move: call Object_RotateTowards (steering)
constexpr uintptr_t OBJECT_ROTATE_TOWARDS = 0x449c70;      // int __thiscall (obj, direction, step ms): what is left
constexpr uintptr_t COMMAND_SET_GOAL = 0x449b36;           // Object_SetCommand: call Object_SetGoal
constexpr uintptr_t OWN_COMMAND_SET_GOAL = 0x449bc5;       // Object_SetOwnCommand: call Object_SetGoal
constexpr uintptr_t OBJECT_SET_GOAL = 0x449aa0;            // void __thiscall (obj, goal)
constexpr uintptr_t CANNON_ON_OBJECT_DELETED = 0x402f10;   // void __thiscall (obj, deleted)
constexpr uintptr_t CANNON_VTABLE = 0x4752bc;
constexpr uintptr_t G_GAME_TIME = 0x4a9d64, G_PREV_GAME_TIME = 0x4a9d60;   // ms
constexpr int O_VID = 0x1c, O_X = 0x30, O_Y = 0x34, O_GOAL = 0x3c, O_ANIM = 0x48;
constexpr int V_NVID = 0x04, V_FLAGS = 0x14, V_TURN_RATE = 0x3c;   // the rate: direction units a ms (256 / rotation time)
constexpr uint32_t P_SELF_MOVING = 0x8000000;
constexpr int ANI_DEATH = 15;
constexpr int LOG_LINES = 20;

using Rotate_t = int(__fastcall*)(uint8_t* object, void* edx, int direction, int step);
using SetGoal_t = void(__fastcall*)(uint8_t* object, void* edx, uint8_t* goal);
using OnDeleted_t = void(__fastcall*)(uint8_t* object, void* edx, uint8_t* deleted);
int g_logged = 0;

template <typename T> T at(const uint8_t* p, int offset) { return *reinterpret_cast<const T*>(p + offset); }
int nvid_of(const uint8_t* o) {
    const uint8_t* vid = o ? at<const uint8_t*>(o, O_VID) : nullptr;
    return vid ? at<int>(vid, V_NVID) : -1;
}

int __fastcall steer(uint8_t* missile, void* edx, int direction, int step) {
    const uint8_t* vid = at<const uint8_t*>(missile, O_VID);
    const double rate = vid ? at<float>(vid, V_TURN_RATE) : 0.0;
    if (step > 0 && rate > 0.0 && step * rate + 0.5 < 1.0) {   // the original's turn of this step rounds to 0
        const int now = *reinterpret_cast<const int*>(G_GAME_TIME), before = *reinterpret_cast<const int*>(G_PREV_GAME_TIME);
        const double turn = std::floor(now * rate) - std::floor(before * rate);
        if (turn >= 1.0) step = static_cast<int>(std::lround(turn / rate));   // a step that turns by exactly that much
    }
    return reinterpret_cast<Rotate_t>(OBJECT_ROTATE_TOWARDS)(missile, edx, direction, step);
}

void __fastcall command_goal(uint8_t* object, void* edx, uint8_t* goal) {
    uint8_t* target = at<uint8_t*>(object, O_GOAL);
    const uint8_t* vid = at<const uint8_t*>(object, O_VID);
    if (goal || !target || at<uintptr_t>(object, 0) != CANNON_VTABLE || !vid || !(at<uint32_t>(vid, V_FLAGS) & P_SELF_MOVING) ||
        at<int>(object, O_ANIM) >= ANI_DEATH) {
        reinterpret_cast<SetGoal_t>(OBJECT_SET_GOAL)(object, edx, goal);
        return;
    }
    reinterpret_cast<OnDeleted_t>(CANNON_ON_OBJECT_DELETED)(object, nullptr, target);
    if (g_logged < LOG_LINES && ++g_logged)
        patch::log("missile: VID %d at %.0f,%.0f lost its target VID %d by a command - flies on to its last place %.0f,%.0f",
                   nvid_of(object), at<float>(object, O_X), at<float>(object, O_Y), nvid_of(target), at<float>(target, O_X),
                   at<float>(target, O_Y));
}

}  // namespace

void install_cannon_goal() {
    const uint8_t rotate[] = {0xE8, 0xA9, 0x73, 0x04, 0x00};   // call Object_RotateTowards (0x449c70)
    if (patch::check(STEER_ROTATE, rotate, sizeof rotate)) {
        patch::write_call(STEER_ROTATE, nullptr, 0, reinterpret_cast<void*>(&steer), 5);
        patch::log("missiles: the steering's turn carried over from step to step @ 004028C2");
    } else {
        patch::log("missiles: the bytes at 004028C2 are not the expected ones - the steering turns as the original");
    }
    const uint8_t command[] = {0xE8, 0x65, 0xFF, 0xFF, 0xFF};   // call Object_SetGoal (0x449aa0) from 0x449b36
    const uint8_t own[] = {0xE8, 0xD6, 0xFE, 0xFF, 0xFF};       // call Object_SetGoal (0x449aa0) from 0x449bc5
    if (patch::check(COMMAND_SET_GOAL, command, sizeof command) && patch::check(OWN_COMMAND_SET_GOAL, own, sizeof own)) {
        patch::write_call(COMMAND_SET_GOAL, nullptr, 0, reinterpret_cast<void*>(&command_goal), 5);
        patch::write_call(OWN_COMMAND_SET_GOAL, nullptr, 0, reinterpret_cast<void*>(&command_goal), 5);
        patch::log("missiles: one whose target is taken by a command flies on to its last place @ 00449B36, 00449BC5");
    } else {
        patch::log("missiles: the bytes at 00449B36 / 00449BC5 are not the expected ones - a missile whose target is taken flies on");
    }
}
