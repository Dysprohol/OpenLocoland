// Objects' shadows baked into the ground's picture (shadow_bake.cpp; the editor's Bake, editor_ground.cpp).
#pragma once
#include <cstdint>
#include <vector>

namespace shadow_bake {

// The command that marks an object whose shadow is baked into the ground's picture, kept in its command stack as
// the map saves it: {ACT_SHADOW_BAKED, 0, 0, MAGIC} - an act the engine does not have, as mirrored.h's. Such an
// object casts no shadow of its own (it is in the picture already).
constexpr int ACT_SHADOW_BAKED = 172;
constexpr int MAGIC = 0x646b6142;   // "Bakd"

// Whether the engine draws a shadow for the object: a software sprite whose frame has the shadow's points.
bool casts(uint8_t* o);
// The box of the picture (its top left corner at left, top in the map's screen coordinates) the object's shadow can
// fall in, in pixels (both ends in); with `place` (x, y, z) as if it stood there. False for an object that casts none.
bool box(uint8_t* o, float left, float top, int& x0, int& y0, int& x1, int& y1, const float* place = nullptr);
// The ground of a picture (w x h px, its top left corner at left, top, `depth` its depth a pixel as the z-buffer takes
// it) the object's shadow falls on, as SpriteVid_DrawShadow draws it: the same volume against the same depth. Each such
// pixel within the clip cx0..cx1, cy0..cy1 sets its pixel of `mask` (the clip's size) to 1; returns how many it set (of
// those that were 0). Nothing for an object that casts none.
int add(uint8_t* o, const uint16_t* depth, int w, int h, float left, float top, int cx0, int cy0, int cx1, int cy1, uint8_t* mask);

// add() in two steps, for the worker pool (thread_pool.h): the strip of the object's shadow on the picture - read from the
// object and its VID, so on the game thread only - and the strip laid onto the mask, which reads nothing but the strip,
// the depth and the mask and writes only the mask's rows rows_from..rows_to (of the picture), so parts of the pool may
// lay the rows of one mask apart. A pixel gets the same whichever rows are laid with it.
struct Point {
    float x, y, depth;
};
std::vector<Point> strip_of(uint8_t* o, float left, float top);
bool strip_box(const std::vector<Point>& v, int& x0, int& y0, int& x1, int& y1);   // false for an empty strip
int lay(const std::vector<Point>& strip, const uint16_t* depth, int w, int h, int cx0, int cy0, int cx1, int cy1, int rows_from,
        int rows_to, uint8_t* mask);

// Whether the object's shadow is baked (its mark); the mark put on or taken away.
bool is(uint8_t* o);
void set(uint8_t* o, bool on);

}  // namespace shadow_bake

// After a level is loaded (frame_limit.cpp's Level_Load wrapper, as mirrored_level_loaded): in play the marks go
// out of the stacks into a list of this file's own.
void shadow_bake_level_loaded(void* world, bool held);
