// The weapons' ranges as shapes (editor_ranges.h; the Select tool's RANGES, editor_edit.cpp draw_ranges; change 658).
// A group's rings - one army's, one kind's - are made one union: a ring's arcs that lie inside another ring of the group
// are left out, where two circles cross worked out (the law of cosines), not sampled, so a cluster of guns has one
// outline round it however many guns it has; and the fire's union is cut into horizontal bands, each piece a trapezoid
// from the union's left edge to its right one, so a fill drawn from them is as faint over twenty guns as over one.
#include "editor_ranges.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ranges {

void arcs(const std::vector<Ring>& g, std::vector<Arc>& out) {
    std::vector<std::pair<float, float>> covered;
    for (size_t i = 0; i < g.size(); ++i) {
        const Ring& a = g[i];
        covered.clear();
        bool inside = false;
        for (size_t j = 0; j < g.size(); ++j) {
            if (j == i) continue;
            const Ring& b = g[j];
            const float dx = b.x - a.x, dy = b.y - a.y, d = std::sqrt(dx * dx + dy * dy);
            if (d >= a.r + b.r || d + b.r <= a.r) continue;   // apart, or b inside a
            if (d + a.r <= b.r) {                                // a inside b (two equal rings at one point were made one)
                inside = true;
                break;
            }
            const float c = (std::max)(-1.0f, (std::min)(1.0f, (d * d + a.r * a.r - b.r * b.r) / (2 * d * a.r)));
            const float half = std::acos(c);
            float s = std::fmod(std::atan2(dy, dx) - half, PI2);
            if (s < 0) s += PI2;
            const float e = s + 2 * half;
            if (e > PI2) {
                covered.push_back({s, PI2});
                covered.push_back({0.0f, e - PI2});
            } else {
                covered.push_back({s, e});
            }
        }
        if (inside) continue;
        std::sort(covered.begin(), covered.end());
        float from = 0;
        for (const auto& c : covered) {
            if (c.first - from > 1e-4f) out.push_back({a.x, a.y, a.r, from, c.first, a.army, a.sight});
            from = (std::max)(from, c.second);
        }
        if (PI2 - from > 1e-4f) out.push_back({a.x, a.y, a.r, from, PI2, a.army, a.sight});
    }
}

namespace {
struct Piece {
    float l, r;
    size_t lo, ro;   // the rings of its left and right end
};
bool by_left(const Piece& a, const Piece& b) { return a.l < b.l; }
}  // namespace

Fill bands(const std::vector<Ring>& g, int army, float lo_x, float lo_y, float hi_x, float hi_y) {
    Fill f;
    f.army = army;
    float top = hi_y, bottom = lo_y;
    for (const Ring& r : g) top = (std::min)(top, r.y - r.r), bottom = (std::max)(bottom, r.y + r.r);
    top = (std::max)(top, lo_y), bottom = (std::min)(bottom, hi_y);
    if (!(bottom > top)) return f;
    f.y0 = std::floor(top / BAND) * BAND;
    const int n = static_cast<int>(std::ceil((bottom - f.y0) / BAND));
    f.bands.resize(n);
    std::vector<std::pair<float, size_t>> order;   // the rings by their top
    for (size_t i = 0; i < g.size(); ++i) order.push_back({g[i].y - g[i].r, i});
    std::sort(order.begin(), order.end());
    auto edge = [&](size_t k, float y, float side) {
        const float d = y - g[k].y, h = std::sqrt((std::max)(0.0f, g[k].r * g[k].r - d * d));
        return (std::max)(lo_x, (std::min)(hi_x, g[k].x + side * h));
    };
    std::vector<Piece> pieces;
    std::vector<size_t> active, still;
    size_t next = 0;
    for (int k = 0; k < n; ++k) {
        const float y0 = f.y0 + k * BAND, y1 = y0 + BAND;
        while (next < order.size() && order[next].first <= y1) active.push_back(order[next++].second);
        still.clear();
        for (size_t i : active)
            if (g[i].y + g[i].r >= y0) still.push_back(i);
        active.swap(still);
        pieces.clear();
        for (size_t i : active) {
            const float near_y = (std::max)(y0, (std::min)(y1, g[i].y)), d = near_y - g[i].y;   // the band's widest row of it
            const float hh = g[i].r * g[i].r - d * d;
            if (hh > 0) pieces.push_back({g[i].x - std::sqrt(hh), g[i].x + std::sqrt(hh), i, i});
        }
        if (pieces.empty()) continue;
        std::sort(pieces.begin(), pieces.end(), by_left);
        std::vector<Span>& band = f.bands[k];
        Piece cur = pieces[0];
        for (size_t i = 1; i <= pieces.size(); ++i) {
            if (i < pieces.size() && pieces[i].l <= cur.r) {
                if (pieces[i].r > cur.r) cur.r = pieces[i].r, cur.ro = pieces[i].ro;
                continue;
            }
            band.push_back({edge(cur.lo, y0, -1), edge(cur.ro, y0, 1), edge(cur.lo, y1, -1), edge(cur.ro, y1, 1)});
            if (i < pieces.size()) cur = pieces[i];
        }
    }
    return f;
}

namespace {
int rank(const Ring& a) { return a.army * 2 + (a.sight ? 1 : 0); }
bool ring_order(const Ring& a, const Ring& b) {
    if (rank(a) != rank(b)) return rank(a) < rank(b);
    if (a.x != b.x) return a.x < b.x;
    if (a.y != b.y) return a.y < b.y;
    return a.r < b.r;
}
bool same_ring(const Ring& a, const Ring& b) {
    return rank(a) == rank(b) && std::fabs(a.x - b.x) < 0.5f && std::fabs(a.y - b.y) < 0.5f && std::fabs(a.r - b.r) < 0.5f;
}
}  // namespace

void build(Shape& s, std::vector<Ring>& rings, uint64_t key, float map_w, float map_h) {
    s = Shape();
    s.made = true;
    s.key = key;
    std::sort(rings.begin(), rings.end(), ring_order);
    rings.erase(std::unique(rings.begin(), rings.end(), same_ring), rings.end());
    s.rings = static_cast<int>(rings.size());
    for (size_t i = 0; i < rings.size();) {
        size_t j = i;
        while (j < rings.size() && rank(rings[j]) == rank(rings[i])) ++j;
        const std::vector<Ring> group(rings.begin() + i, rings.begin() + j);
        arcs(group, s.arcs);
        if (!group[0].sight) {
            s.fills.push_back(bands(group, group[0].army, -MARGIN, -MARGIN, map_w + MARGIN, map_h + MARGIN));
            s.bands += static_cast<int>(s.fills.back().bands.size());
        }
        i = j;
    }
}

}  // namespace ranges
