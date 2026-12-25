// The editor's weapons' ranges as shapes (the Select tool's RANGES, editor_edit.cpp draw_ranges; change 658): the
// rings of one army and one kind - the fire (battleRange) or the sight (detectRange) - made one union, its outline as
// arcs and, for the fire, its inside as horizontal bands. Only arithmetic: no game memory is read here.
#pragma once
#include <cstdint>
#include <vector>

namespace ranges {

constexpr float PI2 = 6.2831853f;
constexpr float BAND = 3;         // the fill's bands, map px
constexpr float MAX = 65536;      // a ring made no bigger: a mod's weapon of a range of millions (changes.md 527) is past
                                  // every map's corner all the same, and its square stays a float's
constexpr float MARGIN = 1024;    // the fill is made this far round the map, not further

struct Ring {
    float x, y, r;   // the drawn point (x, y - z) and the range, map px
    int army;
    bool sight;      // detectRange; else battleRange (the fire)
};
struct Arc {         // a ring's part on its union's outline: from angle a0 to a1 (radians, 0 to 2 pi, y down)
    float x, y, r, a0, a1;
    int army;
    bool sight;
};
struct Span {        // a band's piece of a union: its left and right x at the band's top (l0, r0) and bottom (l1, r1)
    float l0, r0, l1, r1;
};
struct Fill {        // an army's fire union as bands of BAND px from y0 down
    int army{};
    float y0 = 0;
    std::vector<std::vector<Span>> bands;
};
struct Shape {
    bool made = false;
    uint64_t key = 0;   // what it was made from (the caller's)
    int rings = 0;      // the rings after equal ones were made one
    int bands = 0;
    std::vector<Arc> arcs;
    std::vector<Fill> fills;
};

// The visible arcs of a group's rings (one army, one kind): each ring less what lies inside another ring of the group.
void arcs(const std::vector<Ring>& group, std::vector<Arc>& out);
// A group's union as bands, within the box (lo_x, lo_y) - (hi_x, hi_y).
Fill bands(const std::vector<Ring>& group, int army, float lo_x, float lo_y, float hi_x, float hi_y);
// The shape of a list of rings (sorted and made unique in place): equal rings at one point made one (a car and its
// turret), then the arcs of each army's and kind's union and the fire's bands within the map (map_w x map_h) and MARGIN.
void build(Shape& s, std::vector<Ring>& rings, uint64_t key, float map_w, float map_h);

}  // namespace ranges
