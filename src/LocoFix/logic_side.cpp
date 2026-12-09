// The game's logic and the drawing kept apart (engine.md "What the game's logic may touch"; changes.md 203).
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
// Test mode: LOCOFIX_TEST_LOGIC_OLD=squall keeps it the engine's way.
#include "patch.h"

#include <cstring>

namespace {

constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t RUN_CALL_DRAW_SCENE = 0x423a0f;   // GameWorld_Run: call Graphics_DrawScene
constexpr uintptr_t SCENE_CALL_SQUALL = 0x40f6a7;     // Graphics_DrawScene: call Graphics_UpdateSquall
constexpr uintptr_t UPDATE_SQUALL = 0x4102d0;

using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);
using UpdateSquall_t = void(__fastcall*)(void* g, void* edx);
uintptr_t g_scene = 0;          // what the call of the scene called before
bool g_squall_moved = false;    // the squall's update after the scene, not in it

void __fastcall scene_then_logic(void* g, void* edx, int draw) {
    reinterpret_cast<DrawScene_t>(g_scene)(g, edx, draw);
    if (g_squall_moved) {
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
    g_scene = RUN_CALL_DRAW_SCENE + 5 + *reinterpret_cast<const int32_t*>(scene_call + 1);
    patch::write_call(RUN_CALL_DRAW_SCENE, nullptr, 0, reinterpret_cast<void*>(&scene_then_logic), 5);
    if (!old_way("squall")) {
        const uint8_t nops[] = {0x90, 0x90, 0x90, 0x90, 0x90};
        patch::write(SCENE_CALL_SQUALL, nops, sizeof nops);
        g_squall_moved = true;
    }
    patch::log("the logic's side of the frame: the squall's wind %s", g_squall_moved ? "after the scene, not in it"
                                                                                     : "in the scene (test: the engine's way)");
}
