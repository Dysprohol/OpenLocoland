// A region's fog strength (docs/dev/changes.md 572): the byte 0xff00 of the region's flags (+0x7c), which the exe never
// reads (it tests 1, 2 and 8 - no instruction of it touches the flags' second byte; ours: region_pulse.cpp 0x10, 0x20,
// 0x40, nothing else; no map of the game has any bit over 0x0f set) and Region_Action saves and loads with the whole
// dword. The editor's FOG STRENGTH goes 0 .. 100 (- / + by 10, Shift by 1, or typed; a number over 100 is taken as 100):
// 0 no fog, 100 the fog as the missions draw it (the range on the maintainer's word, 2026-12-23).
// 100 is always kept as no bits - every map made before has it, a map whose fog was never given a strength (or was set
// back to 100) saves byte for byte as before, and a game without this reads any code as 100. Codes 1..100 are 0..99;
// every other code (101..255 - 101..200 were 101..200 % in builds that were never released) reads as 100. Used by
// fog_buffer.cpp (the drawing), the editor's region and water panels and water_layers.h (a water's fog).
#pragma once
#include <cstdint>

namespace fog_strength {

constexpr uint32_t MASK = 0xff00, SHIFT = 8;
constexpr int MIN = 0, MAX = 100, STEP = 10, FINE = 1;   // the panel's range, its - / + and its Shift + click

// The drawing's own percent (fog_buffer.cpp: the fog's colour scaled by it) for the panel's 0, 10 .. 100 - measured on
// the same water and ground in 2026-12 (changes.md 572): the mean change of colour against no fog of three test fogs, their
// rectangles summed, in the editor's view in the game's 16-bit mode, goes up in about even steps. One thin fog on the
// screen still changes in a few stairs of its 16-bit colour, not at every step.
// A value between two tens is drawn on the straight line between their two percents.
constexpr int DRAWN[11] = {0, 11, 21, 31, 40, 50, 60, 71, 81, 91, 100};

inline int code_of(uint32_t flags) { return static_cast<int>((flags & MASK) >> SHIFT); }
inline int value_of_code(int code) { return code >= 1 && code <= 100 ? code - 1 : 100; }
inline int code_of_value(int value) {
    const int v = value < MIN ? MIN : value > MAX ? MAX : value;
    return v == 100 ? 0 : v + 1;
}
inline int value(uint32_t flags) { return value_of_code(code_of(flags)); }
inline double drawn_of_value(int value) {
    const int v = value < MIN ? MIN : value > MAX ? MAX : value, k = v / 10;
    return k >= 10 ? DRAWN[10] : DRAWN[k] + (DRAWN[k + 1] - DRAWN[k]) * (v % 10) / 10.0;
}
inline double drawn_percent(uint32_t flags) { return drawn_of_value(value(flags)); }
inline uint32_t with(uint32_t flags, int code) {
    return (flags & ~MASK) | (static_cast<uint32_t>(code & 0xff) << SHIFT);
}

}  // namespace fog_strength
