// An object's animation held on one frame (frozen.cpp; GitHub issue #21, idea 4).
#pragma once
#include <cstdint>

namespace frozen {

// The command that holds an object's animation, kept in its command stack as the map saves it:
// {ACT_HOLD_FRAME, frame within the animation, the animation, MAGIC}.
constexpr int ACT_HOLD_FRAME = 170;
constexpr int MAGIC = 0x7a6f7246;   // "Froz"

// Frames of the object's current animation in one direction (what can be held); 0 without one.
int frames(uint8_t* o);
// The frame of its animation it shows now (0 .. frames - 1).
int shown(uint8_t* o);
// The frame it is held on, -1 when it is not held.
int held(uint8_t* o);
// Holds it on `frame` of its current animation (kept in its command stack, shown at once), or lets it go
// (`frame` < 0): the frame it shows stays, the animation goes on from there in play.
void hold(uint8_t* o, int frame);
// After the object was turned: the held frame shown again in its new direction (Object_SetDirection keeps
// the frame's place in the range, which a held object's range no longer is).
void refresh(uint8_t* o);

}  // namespace frozen

void install_frozen();
void frozen_level_loaded(void* world);   // frame_limit.cpp's Level_Load wrapper: every held object shown so at once
