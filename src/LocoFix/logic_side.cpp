// The game's logic and the drawing kept apart (engine.md "What the game's logic may touch"; changes.md 203-206).
//
// The wind is simulation: Object_ComputeMove drifts the objects of VID flag 0x1000 by Graphics.wind and its direction,
// Object_Action turns objects to it. During a squall (ENV_SQUALL 0x80) Graphics_UpdateSquall
// (0x4102d0) raises the wind for 2 s of game time and lowers it back for 2 s - and the engine calls it from inside
// Graphics_DrawScene (0x40f6a7), after the world is drawn. Nothing between that call and the end of the scene reads the
// wind, and the next reader is the objects' update that follows the scene in GameWorld_Run, so here the call is taken
// out of the scene and made right after Graphics_DrawScene returns (the call of the scene in GameWorld_Run, 0x423a0f,
// goes through scene_then_logic): the same value at the same point of the step, the scripts before the scene and the
// rain and snow inside it still see the last step's wind, as before - but the drawing writes nothing of the logic, so
// a frame drawn otherwise, or not at all, cannot change it.
//
// Class7_Action (0x418b90), act 0x25 ACT_COOR_ATTACK - a single shot at a point: when the point is on the screen the
// height to aim at was read from the picture's depth buffer under it (0x418c86: Graphics_LockDepthBuffer, the 16-bit
// depth at that pixel >> 3, - 128, at most 70 -> 50), off the screen from the ground (GetGroundZ + 19, or + 80 for a
// weapon of kind 8). An object's action reading what was drawn would make it aim by the window, the camera and the
// layer. No VID of the game uses sprite class 7 (objects.res: no object of that class; Class7_Construct has no caller
// with game data), so no original mission reaches it - a mod's VID could. Here the action always takes the ground's
// branch, the one computed from the world (0x418c49: jne -> jmp).
//
// Object_Construct (0x4457e0) kept bits 16-31 of an object's flags from the memory the object was made in (it ORs
// the army into the flags it found, 0x445905, and later keeps flags & 0xffff0c00), so they held whatever the heap had
// there, different from run to run. No code of the exe or of LocoFix reads them (none tests object flags above 0x8000,
// no action returns the whole flags, a saved map stores only the army), so nothing followed from it; still, the game's
// state should hold nothing the heap decides: the constructor starts from 0 (mov edx,[esi+0x28] -> xor edx,edx).
//
// The engine's memory comes cleared (crt_new 0x456b11, the operator new every object, list and string of the exe is
// made with: _nh_malloc 0x459664, then the block filled with 0). The C runtime's small-block heap hands out reused
// memory as it was, and a constructor that leaves a field unset leaves what was there: CivRobot_Construct (0x437180)
// sets +0xa8, +0xac and +0xb0 but never +0xb4, the flag that makes CivRobot_Action look for the nearest object at once
// (CivRobot_Action 0x437860) - so a civil robot (mission 4's patrols) took its first decision at its first update or at
// the next 2048 ms of game time by what an earlier object had left in that memory, and two runs of one seed went
// different ways at frame 5. With the memory cleared every such field starts as on fresh pages, the same in every run.
//
// Test mode: LOCOFIX_TEST_LOGIC_OLD=squall,class7,flags,memory keeps those (any of them) the engine's way;
// LOCOFIX_TEST_FILL=<hex byte> fills new memory with that byte instead of 0 (two runs with 00 and ff show whether
// anything of the logic reads memory nobody wrote).
#include "game_loop.h"
#include "patch.h"

#include <cstdlib>
#include <cstring>

bool mp_world_held();   // mp.cpp: a network match is paused (its world held)

namespace {

constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t RUN_CALL_DRAW_SCENE = 0x423a0f;   // GameWorld_Run: call Graphics_DrawScene
constexpr uintptr_t SCENE_CALL_SQUALL = 0x40f6a7;     // Graphics_DrawScene: call Graphics_UpdateSquall
constexpr uintptr_t UPDATE_SQUALL = 0x4102d0;
constexpr uintptr_t CLASS7_ON_SCREEN_TEST = 0x418c49;   // jne 0x418ce6: the point left of the view -> the ground
constexpr uintptr_t CONSTRUCT_FLAGS_READ = 0x445905;    // mov edx,[esi+0x28]: the flags the new object's memory had
constexpr uintptr_t CRT_NEW = 0x456b11, NH_MALLOC = 0x459664;
int g_fill = 0;

void* __cdecl new_cleared(size_t size) {
    void* p = reinterpret_cast<void*(__cdecl*)(size_t, int)>(NH_MALLOC)(size, 1);
    if (p) std::memset(p, g_fill, size);
    return p;
}

using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);
using UpdateSquall_t = void(__fastcall*)(void* g, void* edx);
uintptr_t g_scene = 0;          // what the call of the scene called before
bool g_squall_moved = false;    // the squall's update after the scene, not in it

void __fastcall scene_then_logic(void* g, void* edx, int draw) {
    reinterpret_cast<DrawScene_t>(g_scene)(g, edx, draw);
    if (g_squall_moved && !mp_world_held()) {   // a network match held (mp.cpp, its pause): the wind stands too
        if (void* graphics = *reinterpret_cast<void**>(G_GRAPHICS))
            reinterpret_cast<UpdateSquall_t>(UPDATE_SQUALL)(graphics, nullptr);
    }
}

bool old_way(const char* name) {
    char value[128] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) || value[0] != '1') return false;
    if (!GetEnvironmentVariableA("LOCOFIX_TEST_LOGIC_OLD", value, sizeof value)) return false;
    return std::strstr(value, name) != nullptr;
}

}  // namespace

void install_logic_side() {
    const auto* scene_call = reinterpret_cast<const uint8_t*>(RUN_CALL_DRAW_SCENE);
    const auto* squall_call = reinterpret_cast<const uint8_t*>(SCENE_CALL_SQUALL);
    const bool squall_ok = squall_call[0] == 0xE8 &&
                           SCENE_CALL_SQUALL + 5 + *reinterpret_cast<const int32_t*>(squall_call + 1) == UPDATE_SQUALL;
    if (scene_call[0] != 0xE8 || !squall_ok) {
        patch::log("skipped the logic's side of the frame: unexpected bytes");
        return;
    }
    if (!game_scene_hook(SCENE_LOGIC_SIDE, reinterpret_cast<void*>(&scene_then_logic), &g_scene, "the logic's side of the frame")) {
        patch::log("skipped the logic's side of the frame: the scene's call is someone else's");
        return;
    }
    if (!old_way("squall")) {
        const uint8_t nops[] = {0x90, 0x90, 0x90, 0x90, 0x90};
        patch::write(SCENE_CALL_SQUALL, nops, sizeof nops);
        g_squall_moved = true;
    }
    patch::log("the logic's side of the frame: the squall's wind %s", g_squall_moved ? "after the scene, not in it"
                                                                                     : "in the scene (test: the engine's way)");
    // Class7_Action, act 0x25: the ground, never the depth buffer
    const uint8_t on_screen_test[] = {0x0F, 0x85, 0x97, 0x00, 0x00, 0x00};   // jne 0x418ce6
    const uint8_t to_ground[] = {0xE9, 0x98, 0x00, 0x00, 0x00, 0x90};        // jmp 0x418ce6
    if (old_way("class7")) {
        patch::log("test: Class7_Action's shot at a point as the engine's (the depth buffer on the screen)");
    } else if (patch::check(CLASS7_ON_SCREEN_TEST, on_screen_test, sizeof on_screen_test)) {
        patch::write(CLASS7_ON_SCREEN_TEST, to_ground, sizeof to_ground);
    } else {
        patch::log("skipped Class7_Action's shot from the ground: unexpected bytes");
    }
    // Object_Construct: the flags start from 0
    const uint8_t flags_read[] = {0x8B, 0x56, 0x28};   // mov edx,[esi+0x28]
    const uint8_t flags_zero[] = {0x33, 0xD2, 0x90};   // xor edx,edx / nop
    if (old_way("flags")) {
        patch::log("test: an object's flags keep bits 16-31 of its memory (the engine's way)");
    } else if (patch::check(CONSTRUCT_FLAGS_READ, flags_read, sizeof flags_read)) {
        patch::write(CONSTRUCT_FLAGS_READ, flags_zero, sizeof flags_zero);
    } else {
        patch::log("skipped an object's flags from 0: unexpected bytes");
    }
    // operator new: the memory cleared
    char fill[8] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", fill, sizeof fill) && fill[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST_FILL", fill, sizeof fill))
        g_fill = static_cast<int>(std::strtoul(fill, nullptr, 16)) & 0xff;
    const uint8_t new_start[] = {0x6A, 0x01, 0xFF, 0x74, 0x24, 0x08};   // push 1 / push [esp+8]
    if (old_way("memory")) {
        patch::log("test: the engine's new memory as the heap had it (the engine's way)");
    } else if (patch::redirect(CRT_NEW, new_start, sizeof new_start, reinterpret_cast<void*>(&new_cleared), "operator new")) {
        patch::log("the engine's new memory cleared%s", g_fill ? " - test: filled with another byte" : "");
    }
}
