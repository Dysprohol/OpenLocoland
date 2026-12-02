// The arithmetic of the editor's mirror (editor_edit.cpp "mirror"): what a rail and a turned object become when
// a piece of the map is mirrored left-right or top-bottom. Plain C++ without the game.
//
// The map is seen from above at a slant: x runs to the right, y down the screen, and the height z lifts a thing
// up the screen (it is drawn at x, y - z). A mirror keeps every height and turns the map's plane over one of
// its two axes: left-right x becomes 2 * c - x, top-bottom y becomes 2 * c - y.
//
// A rail is one of 12 shapes (rail_rules.h ENDS), each the mirror image of another: the mirrored shape is the
// one whose two end vectors are the mirrored ones. Its frames 12-35 are the same shapes with one point raised
// (a ramp); the raised point stays the raised one, so where the mirrored shape lists its ends the other way
// round the ramp's group changes with it. The beds, the swamp's supports, the pipeline and the footbridge have
// the rails' 37 frames and are mirrored the same way.
//
// A turned object's direction is an angle, 0 up the screen and clockwise from there (64 to the right, 128 down:
// the fort's wall lies along x at 0 and 128), so left-right it becomes 256 - d and top-bottom 128 - d.
#pragma once
#include "rail_rules.h"

namespace mirror {

enum class Axis { LeftRight, TopBottom };

inline rail::Vec turned(rail::Vec v, Axis a) { return a == Axis::LeftRight ? rail::Vec{-v.x, v.y} : rail::Vec{v.x, -v.y}; }

struct RailLook {
    int shape;
    bool swapped;   // the mirrored shape lists the two ends the other way round
};

// The shape a rail of `shape` is in the mirror.
inline RailLook rail_shape(int shape, Axis a) {
    const rail::Vec e0 = turned(rail::ENDS[shape][0], a), e1 = turned(rail::ENDS[shape][1], a);
    for (int s = 0; s < rail::SHAPES; ++s) {
        if (rail::ENDS[s][0] == e0 && rail::ENDS[s][1] == e1) return {s, false};
        if (rail::ENDS[s][0] == e1 && rail::ENDS[s][1] == e0) return {s, true};
    }
    return {shape, false};
}

// The frame of a rail's direction (rail_rules.h rail_of) and the direction that shows a frame (the Track tool's).
inline int rail_frame(int direction) { return ((direction + rail::HALF_STEP) & 255) * rail::FRAMES >> 8; }
inline int rail_direction_of_frame(int frame) { return frame * 256 / rail::FRAMES; }

// The end of the mirrored rail that end `end` of a rail of `shape` becomes.
inline int rail_end(int shape, int end, Axis a) { return rail_shape(shape, a).swapped ? 1 - end : end; }

// The direction of a rail (or of a bed, the supports, a pipe, a footbridge piece) in the mirror: its shape's
// mirror image, a ramp still raised at the same point. The 37th frame is no shape: it stays.
inline int rail_direction(int direction, Axis a) {
    const int frame = rail_frame(direction);
    if (frame >= 3 * rail::SHAPES) return direction;
    const int group = frame / rail::SHAPES;
    const RailLook look = rail_shape(frame % rail::SHAPES, a);
    const int mirrored_group = group == 0 ? 0 : look.swapped ? 3 - group : group;
    return rail_direction_of_frame(look.shape + rail::SHAPES * mirrored_group);
}

// A turn in the mirror: an angle of 256 to the circle, 0 up the screen.
inline int direction(int d, Axis a) { return (a == Axis::LeftRight ? 256 - d : 128 - d) & 255; }

// A map point in the mirror whose axis is at c (c2 = 2 * c: the sum of the two edges mirrored onto each other).
inline double point(double v, double c2) { return c2 - v; }

}  // namespace mirror
