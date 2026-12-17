// Two places of the game's loop that more than one fix wraps: the GameWorld vtable's Run slot and the call of
// Graphics_DrawScene in GameWorld_Run. Each fix gives its wrapper and its place in the order below; game_loop.cpp
// keeps the chain - every wrapper calls what `next` holds - so no fix depends on which of them was installed first.
//
// The order, outermost first (a lower rank is called first and calls the next one):
//
// GameWorld_Run (GameWorld vtable slot 3, 0x4756f4 + 12), called by WinMain once a picture:
//   RUN_LAN_SECRETS   lan.cpp: after the picture, one less of the pictures in which what the game releases is
//                     cleared (the menu's password and code)
//   RUN_MATCH_STEPS   mp.cpp run_steps: in a match the whole turn 1-4 times a picture at a fixed 16 ms step
//   RUN_FPU_WORD      fpu_word.cpp: the x87 control word 0x007f put back before each turn - so before every step
//                     of a match too
//   -> GameWorld_Run 0x423550
//
// The call of Graphics_DrawScene in GameWorld_Run (0x423a0f):
//   SCENE_RECORDER    recorder.cpp: the scene's rand() calls counted (test mode, LOCOFIX_RECORD_TICKS)
//   SCENE_PROFILE     profile.cpp: the scene's time
//   SCENE_LOGIC_SIDE  logic_side.cpp: the squall's wind after the scene - logic, so it runs on every step, drawn or not
//   SCENE_MATCH       determinism.cpp: the scene marked for the probe; in a match a step without a picture skips
//                     the drawing here, inside the logic's side
//   -> Graphics_DrawScene 0x40f0c0
#pragma once
#include <cstdint>
#include <string>

enum RunRank { RUN_LAN_SECRETS = 5, RUN_MATCH_STEPS = 10, RUN_FPU_WORD = 20 };
enum SceneRank { SCENE_RECORDER = 10, SCENE_PROFILE = 20, SCENE_LOGIC_SIDE = 30, SCENE_MATCH = 40 };

// Puts `wrapper` into the chain at `rank`; `next` gets what the wrapper must call (and is kept up to date when another
// wrapper comes in after it). False, with a line in LocoFix.log naming `who`, when the slot or the call holds
// something that is neither the game's own nor this chain's - then nothing is written.
bool game_run_hook(int rank, void* wrapper, uintptr_t* next, const char* who);
bool game_scene_hook(int rank, void* wrapper, uintptr_t* next, const char* who);

// True when the slot and the call still hold the chain's first wrapper (or the game's own, with none); otherwise
// false and `why` says which one something else took after the chain was made.
bool game_loop_intact(std::string* why);
