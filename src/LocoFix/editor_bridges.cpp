// The bridges of the editor's Bridges tool: the table and the chains' arithmetic (editor_bridges.h).
#include "editor_bridges.h"
#include <cmath>

namespace bridges {

namespace {
// The steps along each look's line, map px. "missions": the mean offset between neighbours of one VID and look
// in the missions' chains (776 frame 0: l05's four chains of five, 63-64 px; frames 1 and 3: l12, l13, l09, l15,
// 46-48 x 33-34 px, two thirds of a diagonal rail; 906 frame 3: l09's three, 87-88 x 61-62; 184: l06's
// footbridges, the rails' lattice at 25 x 17). The others from the pictures: the deck's top (its depth picture,
// flat or gently curved) end to end, as far as the ends meet without a gap, the missions' overlap of 776 kept for
// its twin 777.
const std::vector<Kind> KINDS = {
    {776, "arched bridge",
     {{0, 63.75f, 0, true, Axis::Across}, {1, 47.33f, 33.33f, true, Axis::DownRight},
      {2, 0, 45, false, Axis::Down}, {3, 47.33f, -33.33f, true, Axis::UpRight}},
     85, true},   // the missions' rails stand 81 above it
    {777, "brick arch bridge",
     {{0, 62, 0, false, Axis::Across}, {1, 44, 31, false, Axis::DownRight},
      {2, 0, 42, false, Axis::Down}, {3, 44, -31, false, Axis::UpRight}},
     88, true},
    {191, "bridge span",
     {{2, 59, 0, false, Axis::Across}, {3, 44, 31, false, Axis::DownRight},
      {0, 0, 42, false, Axis::Down}, {1, 44, -31, false, Axis::UpRight}},
     18, true},
    {907, "lattice bridge",
     {{2, 114, 0, false, Axis::Across}, {3, 80, 56, false, Axis::DownRight},
      {0, 0, 82, false, Axis::Down}, {1, 80, -56, false, Axis::UpRight}},
     38, false},   // a footway rising to its middle: no rails
    {906, "paved bridge",
     {{0, 132, 0, false, Axis::Across}, {1, 87.5f, 61.5f, false, Axis::DownRight},
      {2, 0, 92, false, Axis::Down}, {3, 87.5f, -61.5f, true, Axis::UpRight}},
     46, false},   // a humped road: no rails
    {184, "footbridge",
     {{1, 25, 0, true, Axis::Across}, {3, 25, 17, true, Axis::DownRight},
      {0, 0, 17, true, Axis::Down}, {2, 25, -17, true, Axis::UpRight}},
     18, false},   // the swamp's planks: the rails' 12 shapes small - the editor lays them as a path (any of the 12)
};
}  // namespace

const std::vector<Kind>& kinds() { return KINDS; }

int kind_index(int nvid) {
    for (size_t k = 0; k < KINDS.size(); ++k)
        if (KINDS[k].nvid == nvid) return static_cast<int>(k);
    return -1;
}

const Kind* kind_of(int nvid) {
    const int k = kind_index(nvid);
    return k < 0 ? nullptr : &KINDS[k];
}

int look_of_frame(const Kind& k, int frame) {
    for (int i = 0; i < LOOKS; ++i)
        if (k.looks[i].frame == frame) return i;
    return -1;
}

std::vector<Piece> chain(const Look& l, float ax, float ay, float bx, float by, int max, bool* cut) {
    const float len2 = l.dx * l.dx + l.dy * l.dy;
    int n = len2 > 0 ? static_cast<int>(std::lround(((bx - ax) * l.dx + (by - ay) * l.dy) / len2)) : 0;
    if (cut) *cut = false;
    if (std::abs(n) > max - 1) {
        n = n < 0 ? -(max - 1) : max - 1;
        if (cut) *cut = true;
    }
    std::vector<Piece> out;
    const int step = n < 0 ? -1 : 1;
    for (int k = 0;; k += step) {
        out.push_back({ax + l.dx * k, ay + l.dy * k});
        if (k == n) break;
    }
    return out;
}

int look_along(const Kind& k, float ux, float uy, float degrees) {
    const float len = std::hypot(ux, uy);
    if (len <= 0) return -1;
    int best = -1;
    float best_cos = std::cos(degrees * 3.14159265f / 180);
    for (int i = 0; i < LOOKS; ++i) {
        const Look& l = k.looks[i];
        const float c = std::fabs(ux * l.dx + uy * l.dy) / (len * std::hypot(l.dx, l.dy));
        if (c >= best_cos) best_cos = c, best = i;
    }
    return best;
}

void onto_line(const Look& l, float px, float py, float& x, float& y) {
    const float len2 = l.dx * l.dx + l.dy * l.dy;
    const float t = len2 > 0 ? ((x - px) * l.dx + (y - py) * l.dy) / len2 : 0;
    x = px + l.dx * t;
    y = py + l.dy * t;
}

float from_deck(const Look& l, float px, float py, float x, float y) {
    const float len2 = l.dx * l.dx + l.dy * l.dy;
    float t = len2 > 0 ? ((x - px) * l.dx + (y - py) * l.dy) / len2 : 0;
    t = t < -0.5f ? -0.5f : t > 0.5f ? 0.5f : t;
    return std::hypot(x - (px + l.dx * t), y - (py + l.dy * t));
}

}  // namespace bridges
