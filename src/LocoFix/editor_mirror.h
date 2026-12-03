// The arithmetic of the editor's mirror (editor_edit.cpp "mirror"): what a rail and a turned object become when
// a piece of the map is mirrored left-right or top-bottom, or turned by quarter turns (below). Plain C++ without the game.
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

// ---- turning a piece of the map by quarter turns (R / E on a selection) ----
//
// The rails' points lie on a lattice of HALF_X (35.5 px) by HALF_Y (25 px), and a rail's two end vectors are
// steps of it: the four straight ones (0, 1), (1, 0) and the four diagonal ones (1, 1). A quarter turn of the
// lattice - (u, v) to (-v, u) in its steps, clockwise on the screen (y down) - takes every one of those to
// another, and every one of the 12 shapes to another of them (the engine's own table: shape 0 <-> 1, 2 <-> 3,
// the curves 4 -> 8 -> 7 -> 10 -> 4 and 5 -> 9 -> 6 -> 11 -> 5 for a turn right), so a block of track turned so
// is the same track, joined where it was joined. Its steps are not the same length across and down the screen
// (the map is seen at a slant), so a turned piece is drawn longer one way and shorter the other, as the lattice
// is. An eighth of a turn takes no such lattice onto itself: a straight step would become a diagonal one, which
// is longer, so the rails would no longer meet; there is no turn by an eighth.
//
// A change of a piece of the map: a mirror over one of the axes, or a turn by quarter turns.
struct Change {
    Axis axis = Axis::LeftRight;
    int quarters = 0;   // not 0 (mod 4): a turn by that many quarter turns clockwise (negative: anticlockwise)
    bool turn() const { return (quarters & 3) != 0; }
    static Change mirror(Axis a) { return {a, 0}; }
    static Change turning(int q) { return {Axis::LeftRight, q}; }
};

// A lattice step turned clockwise `quarters` times.
inline rail::Vec turned(rail::Vec v, int quarters) {
    for (int q = quarters & 3; q > 0; --q) v = {-v.y, v.x};
    return v;
}

inline rail::Vec changed(rail::Vec v, const Change& c) { return c.turn() ? turned(v, c.quarters) : turned(v, c.axis); }

// A place `dx`, `dy` (map px) from the middle of a turn, turned: in the lattice's steps, so a rail end on the
// lattice of the middle lands on a lattice point again (exactly: a whole number of steps stays one).
inline void turn_offset(double& dx, double& dy, int quarters) {
    for (int q = quarters & 3; q > 0; --q) {
        const double u = dx / rail::HALF_X, v = dy / rail::HALF_Y;
        dx = -v * rail::HALF_X;
        dy = u * rail::HALF_Y;
    }
}

// The shape a rail of `shape` is after the change.
inline RailLook rail_shape(int shape, const Change& c) {
    const rail::Vec e0 = changed(rail::ENDS[shape][0], c), e1 = changed(rail::ENDS[shape][1], c);
    for (int s = 0; s < rail::SHAPES; ++s) {
        if (rail::ENDS[s][0] == e0 && rail::ENDS[s][1] == e1) return {s, false};
        if (rail::ENDS[s][0] == e1 && rail::ENDS[s][1] == e0) return {s, true};
    }
    return {shape, false};
}

inline int rail_end(int shape, int end, const Change& c) { return rail_shape(shape, c).swapped ? 1 - end : end; }

// The direction of a rail (or of what has its 37 frames) after the change: a ramp still raised at the same point.
inline int rail_direction(int direction, const Change& c) {
    const int frame = rail_frame(direction);
    if (frame >= 3 * rail::SHAPES) return direction;
    const int group = frame / rail::SHAPES;
    const RailLook look = rail_shape(frame % rail::SHAPES, c);
    const int changed_group = group == 0 ? 0 : look.swapped ? 3 - group : group;
    return rail_direction_of_frame(look.shape + rail::SHAPES * changed_group);
}

// An angle (256 to the circle, 0 up the screen, clockwise) turned with the lattice: the way it points, as a
// place one step out, turned as a place is (Math_DirectionOfVector's angle of the map's px). A quarter turn
// adds 64 to the four straight ways and takes a diagonal of the lattice to the other one.
inline int turned_direction(int d, int quarters) {
    const double pi = 3.14159265358979323846, a = d * 2 * pi / 256;
    double x = std::sin(a), y = -std::cos(a);
    turn_offset(x, y, quarters);
    return static_cast<int>(std::lround(std::atan2(x, -y) * 256 / (2 * pi))) & 255;
}

inline int direction(int d, const Change& c) { return c.turn() ? turned_direction(d, c.quarters) : direction(d, c.axis); }

}  // namespace mirror
