// An object drawn turned over left to right (mirrored.cpp; the editor's mirror, editor_edit.cpp).
#pragma once
#include <cstdint>

namespace mirrored {

// The command that marks an object as drawn turned over, kept in its command stack as the map saves it:
// {ACT_MIRRORED, 0, 0, MAGIC} - an act the engine does not have, as frozen.h's.
constexpr int ACT_MIRRORED = 171;
constexpr int MAGIC = 0x7272694d;   // "Mirr"

// Whether an object of this VID can be drawn turned over: a software sprite whose frames read whole.
bool can(uint8_t* vid);
// Whether the object is drawn turned over.
bool is(uint8_t* o);
// Marks it (kept in its command stack, drawn so at once) or takes the mark away. Nothing for a VID that cannot be.
void set(uint8_t* o, bool on);
// The frame the object shows as it is drawn - its mirrored frame when it is marked: the frame's data (the count
// of its shadow's points first) and where the data it lies in ends. nullptr when the VID is no software sprite.
const uint8_t* frame(uint8_t* o, const uint8_t** end);

}  // namespace mirrored

void install_mirrored();
// The function it puts in SpriteVid's draw slot, which calls the engine's: mod_looks.cpp chains after it.
uintptr_t mirrored_draw_function();
// frame_limit.cpp's Level_Load wrapper, after the level is loaded (`held`: in the editor, where no object is
// updated): the VIDs are new ones; in play the marks go out of the stacks into a list of this file's own.
void mirrored_level_loaded(void* world, bool held);
