// The way of a campaign's map page (campaigns.cpp, docs/dev/formats.md "Campaigns"): where a page's missions lie
// and the line between them. No Windows, no game: tools/test_campaign_way.cpp checks its rules for every count of
// missions and draws the pages without the game.
//
// As the game's own campaign map draws its way: one line winding freely and smoothly across the map - long round
// bends, S-curves and wide loops, the points on it at slightly uneven distances - but made by a rule, not by hand.
// The map's area is cut into cells (a quarter more than the way takes, CELL_MIN to CELL_MAX px); a random walk
// through the cells, never into one twice (a depth-first search that backs out of dead ends), from a corner cell;
// the cells' centres, each moved a little at random, are the control points of a clamped cubic B-spline (it runs
// between them, so the walk's corners become round bends), eased once more (relax); the curve is measured
// (smooth_ok: the tightest bend, the nearest two stretches, straight stretches, how much of the area it spreads
// over) and the missions are laid along it by arc length, the first at its start in the corner, the last at its
// end. The random numbers come from the campaign's folder name and the page, so a page looks the same at every
// start and another campaign or page gets a shape of its own. A try that breaks a hard rule is made again with
// the next seed, and of those that keep them the one that breaks the soft ones least is taken; with none in
// MAX_TRIES the page would take the plain rows of page_rows. tools/test_campaign_way.py checks every count.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace campaign_way {

// The map's area for the points, from the page picture's centre: under the page's header, a clear band above
// the line of the mission chosen (CAMP_INFO_Y of menu.lgc: its text from 98) - a point's lit sun reaches 10 px.
constexpr int AREA_LEFT = -165, AREA_RIGHT = 165, AREA_TOP = -68, AREA_BOTTOM = 74;
constexpr int PAGE_POINTS = 20;               // at most this many a page: the game's map holds its 20 missions on one
constexpr int ROW_POINTS = 5;                 // page_rows: at most this many a row
constexpr double CELL_MIN = 46;               // the walk's cells: never smaller (bends of a generous radius)
constexpr double CELL_MAX = 90;               // nor bigger (a few missions still wind)
constexpr double JITTER = 0.22;               // a control point moved from its cell's centre at most this much of the cell
// The way's checks, measured on it every SAMPLE px (the game's own map, measured the same way from its picture:
// radius 20 px at its tightest 5 %, 52 px typically; 25 px between neighbouring stretches, centre to centre):
constexpr double SAMPLE = 3;
constexpr double RADIUS_MIN = 15;             // the tightest bend (the circle through points 9 px either side)
constexpr double GAP_MIN = 27;                // between two stretches of the way, centre to centre
constexpr double STRAIGHT_MAX = 55;           // no straighter stretch (radius over STRAIGHT_RADIUS) longer than this
constexpr double STRAIGHT_RADIUS = 220;
constexpr double COVER_MIN = 0.8;             // the way spreads over this much of the area's width and height
constexpr double POINT_ROOM = 24;             // between two points: a point (12 px) and a margin
constexpr double POINT_CLEAR = 11;            // the way passes no other point nearer
constexpr double LINE_STEP = 2;               // between the line's dots: one line, as the game's
constexpr double LINE_GAP = 6;                // the line stops at a point's rim (the point is drawn over it)
constexpr int MAX_TRIES = 300;
inline int g_rejected[8] = {};   // why tries failed (tools/test_campaign_way.cpp prints it): walk, radius, straight, area, cover, gap, points, end

// As few pages as hold `places` PAGE_POINTS a page, the places shared evenly among them (21: 11 and 10, not 20
// and 1), so every page reads as a map of its own.
inline int pages_of(int places) { return places > 0 ? (places + PAGE_POINTS - 1) / PAGE_POINTS : 1; }
inline int per_page(int places) { return places > 0 ? (places + pages_of(places) - 1) / pages_of(places) : PAGE_POINTS; }

struct Rng {   // xorshift32: the same numbers on every machine
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9e3779b9u) {}
    double next() {   // 0 - 1
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (s & 0xffffff) / double(0x1000000);
    }
    double range(double a, double b) { return a + (b - a) * next(); }
};

inline uint32_t seed_of(const std::string& folder, int page, int attempt) {
    uint32_t h = 2166136261u;   // FNV-1a of the folder's name in small letters, the page and the try
    std::string name = folder;
    for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (char ch : name + "#" + std::to_string(page) + "#" + std::to_string(attempt)) {
        h ^= static_cast<unsigned char>(ch);
        h *= 16777619u;
    }
    return h;
}

struct PointF {
    double x, y;
};

inline double dist(const PointF& a, const PointF& b) { return std::hypot(a.x - b.x, a.y - b.y); }

inline bool in_area(const PointF& p, double margin) {
    return p.x >= AREA_LEFT + margin && p.x <= AREA_RIGHT - margin && p.y >= AREA_TOP + margin && p.y <= AREA_BOTTOM - margin;
}

// The plain rows (the first layout, the fallback): rows of at most ROW_POINTS from the bottom up, each the other way.
inline std::vector<PointF> page_rows(int count) {
    std::vector<PointF> out;
    const int rows = (count + ROW_POINTS - 1) / ROW_POINTS, per = (count + rows - 1) / rows;
    for (int i = 0; i < count; ++i) {
        const int row = i / per, j = i % per;
        const double y = rows == 1 ? (AREA_TOP + AREA_BOTTOM) / 2.0 : AREA_BOTTOM - 6 - row * double(AREA_BOTTOM - AREA_TOP - 12) / (rows - 1);
        double x = per == 1 ? 0 : AREA_LEFT + 10 + j * double(AREA_RIGHT - AREA_LEFT - 20) / (per - 1);
        if (row % 2) x = AREA_LEFT + AREA_RIGHT - x;
        out.push_back({x, y});
    }
    return out;
}

// A point of the Catmull-Rom curve through b and c (a before b, d after c) at t of 0-1.
inline PointF curve(const PointF& a, const PointF& b, const PointF& c, const PointF& d, double t) {
    auto f = [t](double p0, double p1, double p2, double p3) {
        return 0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t * t * t);
    };
    return {f(a.x, b.x, c.x, d.x), f(a.y, b.y, c.y, d.y)};
}

// The smooth way through given points in order, finely sampled.
inline std::vector<PointF> curve_through(const std::vector<PointF>& p) {
    std::vector<PointF> out;
    if (p.empty()) return out;
    out.push_back(p[0]);
    for (size_t i = 0; i + 1 < p.size(); ++i) {
        const PointF& a = p[i ? i - 1 : 0];
        const PointF& d = p[i + 2 < p.size() ? i + 2 : i + 1];
        for (int s = 1; s <= 24; ++s) out.push_back(curve(a, p[i], p[i + 1], d, s / 24.0));
    }
    return out;
}

// The arc length along a polyline at each of its vertices.
inline std::vector<double> arc_lengths(const std::vector<PointF>& w) {
    std::vector<double> s(w.size(), 0);
    for (size_t i = 1; i < w.size(); ++i) s[i] = s[i - 1] + dist(w[i - 1], w[i]);
    return s;
}

inline PointF at_length(const std::vector<PointF>& w, const std::vector<double>& s, double len) {
    size_t i = 1;
    while (i + 1 < w.size() && s[i] < len) ++i;
    const double seg = s[i] - s[i - 1], t = seg > 0 ? (len - s[i - 1]) / seg : 0;
    return {w[i - 1].x + (w[i].x - w[i - 1].x) * t, w[i - 1].y + (w[i].y - w[i - 1].y) * t};
}

// The cells: the area cut into about a third more cells than the walk takes, so the way spreads over the whole
// map as the game's does - big cells for a few missions, CELL_MIN at the most.
struct Grid {
    int cols, rows;
    double w() const { return double(AREA_RIGHT - AREA_LEFT) / cols; }
    double h() const { return double(AREA_BOTTOM - AREA_TOP) / rows; }
};
inline Grid grid_for(int cells) {
    const double width = AREA_RIGHT - AREA_LEFT, height = AREA_BOTTOM - AREA_TOP;
    const double want = std::ceil(cells * 1.25);
    double side = std::sqrt(width * height / want);
    side = (std::max)(CELL_MIN, (std::min)(CELL_MAX, side));
    return {(std::max)(2, static_cast<int>(std::lround(width / side))), (std::max)(1, static_cast<int>(std::lround(height / side)))};
}

// The walk through the cells: `cells` of them, from a corner, never twice into one; false when none was found.
inline bool cell_walk(Rng& r, const Grid& g, int cells, std::vector<std::pair<int, int>>& out) {
    const int cols = g.cols, rows = g.rows;
    if (cells > cols * rows) return false;
    const int corner = static_cast<int>(r.next() * 4) % 4;   // the first mission near a corner, as the game's
    std::vector<int> seen(cols * rows, 0);
    out.assign(1, {corner % 2 ? cols - 1 : 0, corner / 2 ? 0 : rows - 1});
    seen[out[0].second * cols + out[0].first] = 1;
    const int dc[] = {1, -1, 0, 0}, dr[] = {0, 0, 1, -1};
    std::vector<std::vector<int>> order(1);   // the moves still to try at each step
    int budget = 4000;
    auto free_around = [&](int c, int rr) {
        int n = 0;
        for (int k = 0; k < 4; ++k) {
            const int a = c + dc[k], b = rr + dr[k];
            n += a >= 0 && a < cols && b >= 0 && b < rows && !seen[b * cols + a];
        }
        return n;
    };
    auto moves = [&]() {
        const auto [c, rr] = out.back();
        int last = -1;
        if (out.size() > 1)
            for (int k = 0; k < 4; ++k)
                if (out[out.size() - 2].first + dc[k] == c && out[out.size() - 2].second + dr[k] == rr) last = k;
        std::vector<std::pair<double, int>> scored;
        for (int k = 0; k < 4; ++k) {
            const int a = c + dc[k], b = rr + dr[k];
            if (a < 0 || a >= cols || b < 0 || b >= rows || seen[b * cols + a]) continue;
            // on the way it went (long sweeps), a cell with fewer free neighbours first (no dead ends behind)
            const double score = r.next() + (k == last ? 0.15 : 0) - 0.12 * free_around(a, b);
            scored.push_back({score, k});
        }
        std::sort(scored.begin(), scored.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        std::vector<int> ks;
        for (const auto& s : scored) ks.push_back(s.second);   // the best last: taken from the back
        return ks;
    };
    order[0] = moves();
    while (static_cast<int>(out.size()) < cells) {
        if (--budget < 0) return false;
        if (order.back().empty()) {   // a dead end: back out
            if (out.size() == 1) return false;
            seen[out.back().second * cols + out.back().first] = 0;
            out.pop_back();
            order.pop_back();
            continue;
        }
        const int k = order.back().back();
        order.back().pop_back();
        out.push_back({out.back().first + dc[k], out.back().second + dr[k]});
        seen[out.back().second * cols + out.back().first] = 1;
        order.push_back(moves());
    }
    return true;
}

// A clamped uniform cubic B-spline through the control points' hull, from the first to the last, finely sampled.
inline std::vector<PointF> bspline(const std::vector<PointF>& c) {
    std::vector<PointF> p;
    p.push_back(c.front());
    p.push_back(c.front());
    p.insert(p.end(), c.begin(), c.end());
    p.push_back(c.back());
    p.push_back(c.back());
    std::vector<PointF> out;
    for (size_t i = 0; i + 3 < p.size(); ++i)
        for (int k = 0; k < 16; ++k) {
            const double t = k / 16.0, t2 = t * t, t3 = t2 * t;
            const double b0 = (1 - t) * (1 - t) * (1 - t) / 6, b1 = (3 * t3 - 6 * t2 + 4) / 6, b2 = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6,
                         b3 = t3 / 6;
            out.push_back({b0 * p[i].x + b1 * p[i + 1].x + b2 * p[i + 2].x + b3 * p[i + 3].x,
                           b0 * p[i].y + b1 * p[i + 1].y + b2 * p[i + 2].y + b3 * p[i + 3].y});
        }
    out.push_back(c.back());
    return out;
}

// The polyline again with a point every `step` along it.
inline std::vector<PointF> resample(const std::vector<PointF>& w, double step) {
    const std::vector<double> s = arc_lengths(w);
    std::vector<PointF> out;
    for (double len = 0; len < s.back(); len += step) out.push_back(at_length(w, s, len));
    out.push_back(w.back());
    return out;
}

// The way eased once more: each sample the mean of its neighbours RELAX_SPAN either side, twice (its ends kept),
// so no bend of the walk is tighter than the curve around it - one sweep of the hand.
constexpr int RELAX_SPAN = 5;   // 15 px
inline std::vector<PointF> relax(std::vector<PointF> w) {
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<PointF> out = w;
        for (size_t i = 1; i + 1 < w.size(); ++i) {
            const size_t a = i >= RELAX_SPAN ? i - RELAX_SPAN : 0, b = (std::min)(w.size() - 1, i + RELAX_SPAN);
            const size_t k = (std::min)(i - a, b - i);   // the same number either side near the ends
            double x = 0, y = 0;
            for (size_t j = i - k; j <= i + k; ++j) x += w[j].x, y += w[j].y;
            out[i] = {x / (2 * k + 1), y / (2 * k + 1)};
        }
        w = out;
    }
    return w;
}

// The radius of the bend at sample i: the circle through the samples `span` before and after it.
inline double radius_at(const std::vector<PointF>& w, size_t i, size_t span) {
    const PointF& a = w[i - span];
    const PointF& b = w[i];
    const PointF& c = w[i + span];
    const double area2 = std::fabs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
    return area2 < 1e-9 ? 1e9 : dist(a, b) * dist(b, c) * dist(a, c) / (2 * area2);
}

// The way's own checks (w sampled every SAMPLE px). Kept always (-1 when broken): no bend tighter than RADIUS_MIN,
// no two stretches nearer than GAP_MIN (nor crossing), inside the area. Kept as well as the tries can (the penalty,
// 0 when kept): no straight stretch longer than STRAIGHT_MAX, the way spread over COVER_MIN of the area.
inline double smooth_ok(const std::vector<PointF>& w, int count) {
    const size_t span = 3;   // 9 px either side
    if (w.size() < 2 * span + 2) return w.size() >= 2 ? 0 : -1;
    double straight = 0, longest = 0, min_x = 1e9, max_x = -1e9, min_y = 1e9, max_y = -1e9;
    for (size_t i = span; i + span < w.size(); ++i) {
        const double rad = radius_at(w, i, span);
        if (rad < RADIUS_MIN) return ++g_rejected[1], -1;
        straight = rad > STRAIGHT_RADIUS ? straight + SAMPLE : 0;
        longest = (std::max)(longest, straight);
    }
    for (const PointF& q : w) {
        if (!in_area(q, -6)) return ++g_rejected[3], -1;   // no further out than a point's rim
        min_x = (std::min)(min_x, q.x), max_x = (std::max)(max_x, q.x), min_y = (std::min)(min_y, q.y), max_y = (std::max)(max_y, q.y);
    }
    double cover = 0;
    if (count >= 6)
        cover = (std::max)(0.0, COVER_MIN - (max_x - min_x) / (AREA_RIGHT - AREA_LEFT)) +
                (std::max)(0.0, COVER_MIN - (max_y - min_y) / (AREA_BOTTOM - AREA_TOP));
    const size_t apart = static_cast<size_t>(GAP_MIN * 3.2 / SAMPLE);   // two samples this far along are two stretches
    for (size_t i = 0; i < w.size(); i += 1)
        for (size_t j = i + apart; j < w.size(); ++j)
            if (dist(w[i], w[j]) < GAP_MIN) return ++g_rejected[5], -1;
    // the soft part: a straight stretch longer than STRAIGHT_MAX, the area not spread over - the fewer the better
    if (longest > STRAIGHT_MAX) ++g_rejected[2];
    if (cover > 0) ++g_rejected[4];
    return (std::max)(0.0, longest - STRAIGHT_MAX) / 10 + cover * 20;
}

// The page's rules (see above); `pos` the points' places along the way.
inline bool way_ok(const std::vector<PointF>& w, const std::vector<double>& s, const std::vector<PointF>& pts,
                   const std::vector<double>& pos) {
    for (size_t i = 0; i < pts.size(); ++i) {
        if (!in_area(pts[i], 0)) return false;
        for (size_t j = i + 1; j < pts.size(); ++j)
            if (dist(pts[i], pts[j]) < POINT_ROOM) return false;
        for (size_t k = 0; k < w.size(); ++k)
            if (std::fabs(s[k] - pos[i]) > POINT_CLEAR * 1.6 && dist(w[k], pts[i]) < POINT_CLEAR + 1) return false;
    }
    for (const PointF& q : w)
        if (!in_area(q, -6)) return false;   // the line no further out than a point's rim
    return true;
}

// The points (`count`, at least 2) and the way of a page of the campaign `folder`; the way from the first point
// to the last. False (the rows taken) when no try kept the rules; `tries` how many it took.
inline bool free_page(const std::string& folder, int page, int count, std::vector<PointF>& pts, std::vector<PointF>& way,
                      int& tries) {
    const double area = double(AREA_RIGHT - AREA_LEFT) * (AREA_BOTTOM - AREA_TOP);
    const double gap = (std::max)(POINT_ROOM * 1.6, (std::min)(110.0, std::sqrt(area / count) * 0.95));
    const double length = gap * (count - 1);   // the way's length the missions need
    // the cells: as many as that length takes, of the size the grid gets for them (two passes); a B-spline is a
    // little shorter than its control points' walk
    int cells = (std::max)(2, static_cast<int>(length / (CELL_MIN * 0.95)) + 2);
    Grid g = grid_for(cells);
    cells = (std::max)(2, (std::min)(g.cols * g.rows, static_cast<int>(length / ((g.w() + g.h()) / 2 * 0.92)) + 2));
    g = grid_for(cells);
    cells = (std::max)(2, (std::min)(cells, g.cols * g.rows));
    std::vector<std::pair<int, int>> walk;
    double best = 1e18;   // the best try that keeps every hard rule: its penalty, points and way
    std::vector<PointF> best_pts, best_way;
    int best_try = 0;
    for (int attempt = 0; attempt < MAX_TRIES; ++attempt) {
        Rng r(seed_of(folder, page, attempt));
        if (!cell_walk(r, g, cells, walk)) { ++g_rejected[0]; continue; }
        // the cells' centres, each moved a little, are the control points of a cubic B-spline - it does not pass
        // through them but between them, so the walk's corners become round bends and its runs gentle waves
        std::vector<PointF> controls;
        for (const auto& [c, rr] : walk) {
            PointF p = {AREA_LEFT + (c + 0.5) * g.w(), AREA_TOP + (rr + 0.5) * g.h()};
            p.x += r.range(-JITTER, JITTER) * g.w();
            p.y += r.range(-JITTER, JITTER) * g.h();
            controls.push_back(p);
        }
        // the first mission close in its corner, whatever the cells' size
        controls[0] = {walk[0].first ? AREA_RIGHT - r.range(10, 22) : AREA_LEFT + r.range(10, 22),
                       walk[0].second ? AREA_BOTTOM - r.range(8, 16) : AREA_TOP + r.range(8, 16)};
        way = resample(relax(resample(bspline(controls), SAMPLE)), SAMPLE);
        const double penalty = smooth_ok(way, count);
        if (penalty < 0) continue;
        const std::vector<double> s = arc_lengths(way);
        std::vector<double> parts(count - 1);
        double sum = 0;
        for (double& part : parts) sum += (part = r.range(0.8, 1.2));   // slightly uneven, as the game's
        std::vector<double> pos(count, 0);
        for (int i = 1; i < count; ++i) pos[i] = pos[i - 1] + parts[i - 1] / sum * s.back();
        pts.clear();
        for (double len : pos) pts.push_back(at_length(way, s, len));
        if (count >= 3 && dist(pts.front(), pts.back()) < 110) { ++g_rejected[7]; continue; }   // the last away from the first
        if (!way_ok(way, s, pts, pos)) {
            ++g_rejected[6];
            continue;
        }
        if (penalty < best) {
            best = penalty;
            best_pts = pts;
            best_way = way;
            best_try = attempt + 1;
        }
        if (penalty == 0) break;   // every rule kept
    }
    if (best_try) {
        pts = best_pts;
        way = best_way;
        tries = best_try;
        return true;
    }
    tries = MAX_TRIES;
    pts = page_rows(count);
    way = curve_through(pts);
    return false;
}

// The line's dots: every LINE_STEP along the way, none within LINE_GAP of a point.
inline std::vector<PointF> line_dots(const std::vector<PointF>& way, const std::vector<PointF>& pts) {
    std::vector<PointF> out;
    if (way.size() < 2) return out;
    const std::vector<double> s = arc_lengths(way);
    for (double len = 0; len <= s.back(); len += LINE_STEP) {
        const PointF q = at_length(way, s, len);
        bool near_point = false;
        for (const PointF& k : pts) near_point |= dist(q, k) < LINE_GAP;
        if (!near_point) out.push_back({std::round(q.x), std::round(q.y)});
    }
    return out;
}

// The mouse tip of a page's point: its left and top (from the page's centre, as the points), for a tip `w` x `h`
// inside `field` (left, top, right, bottom). It never covers its own point (TIP_CLEAR around it); of the places
// left it takes the one over the fewest of the page's other points (each a point's disc, TIP_POINT) and then the
// fewest of the line's dots, the nearest its point at equal cost - above it first, then below, beside it last.
constexpr double TIP_CLEAR = 13;   // the lit point's sun reaches 10 px from its centre
constexpr double TIP_POINT = 9;
constexpr double TIP_ROOM = 36;    // the tip may go this much further up or down from right above / below its point
inline PointF tip_place(const std::vector<PointF>& pts, const std::vector<PointF>& dots, size_t own, double w, double h,
                        const double field[4]) {
    const PointF p = pts[own];
    auto inside = [](const PointF& q, double l, double t, double r, double b, double m) {
        return q.x >= l - m && q.x <= r + m && q.y >= t - m && q.y <= b + m;
    };
    const double above = p.y - TIP_CLEAR - h, below = p.y + TIP_CLEAR;
    PointF best = {p.x - w / 2, above};
    double best_cost = 1e30;
    std::vector<double> tys = {above, below};
    for (double ty = above - TIP_ROOM; ty <= below + TIP_ROOM; ty += 3) tys.push_back(ty);
    for (size_t k = 0; k < tys.size(); ++k) {
        // right above or below the point first, then beside it, then further off
        const double ty = tys[k];
        const double off = k == 0 ? 0 : k == 1 ? 3 : 4 + 0.15 * (std::min)(std::fabs(ty - above), std::fabs(ty - below));
        for (double dx = -w - TIP_CLEAR; dx <= TIP_CLEAR; dx += 4) {
            const double x = (std::max)(field[0], (std::min)(field[2] - w, p.x + dx));
            const double y = (std::max)(field[1], (std::min)(field[3] - h, ty));
            const double r = x + w, b = y + h;
            if (inside(p, x, y, r, b, TIP_CLEAR - 0.5)) continue;   // over its own point
            double cost = 0;
            for (size_t i = 0; i < pts.size(); ++i)
                if (i != own && inside(pts[i], x, y, r, b, TIP_POINT)) cost += 1000;
            for (const PointF& d : dots)
                if (inside(d, x, y, r, b, 2)) cost += 1;
            cost += 0.05 * dist({x + w / 2, y + h / 2}, p) + off;
            if (cost < best_cost) best_cost = cost, best = {x, y};
        }
    }
    return best;
}

}  // namespace campaign_way
