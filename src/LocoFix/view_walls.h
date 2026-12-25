// View walls: the geometry, apart from the game (docs/dev/editor-mission.md "View walls"). A map's author draws a
// wall as a line of points; a unit does not see another when the straight line between their places meets a wall.
// view_walls.cpp asks it for the engine; tools/test_view_walls.cpp tests it without the game.
//
// Every answer is integer arithmetic on whole pixels of the map (x, y; the height is not asked - a wall is a curtain
// of any height), so it is the same on every machine of a match and at every frame rate. The rules:
//  - both ways the same: a sees b exactly when b sees a;
//  - the sight line crossing a wall's segment blocks it, and so does a sight line through one of a wall's points
//    (the joint of two segments, or a wall's end): no gap at a joint;
//  - a unit standing on a wall's segment (its place exactly on it) is not blocked by that segment - it sees both
//    sides of it, and both sides see it;
//  - a sight line lying along a wall's segment, from beyond one end to beyond the other, is blocked (it passes the
//    wall's ends); one that ends on the segment is not (the rule above).
#pragma once

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace view_walls {

struct Point {
    int32_t x = 0, y = 0;
};

struct Segment {
    Point a, b;
    int32_t min_x = 0, min_y = 0, max_x = 0, max_y = 0;   // its box, to leave most segments at a compare or two
};

struct Wall {
    std::vector<Segment> segments;
    int32_t min_x = 0, min_y = 0, max_x = 0, max_y = 0;
};

// The orientation of c against the line a -> b: > 0 one side, < 0 the other, 0 on the line. Coordinates stay within
// +-2^20 (read_wall and whole_pixel clamp), so the products fit in 64 bits with room.
inline int64_t orient(Point a, Point b, Point c) {
    return static_cast<int64_t>(b.x - a.x) * (c.y - a.y) - static_cast<int64_t>(b.y - a.y) * (c.x - a.x);
}

// p on the segment a - b (its ends included).
inline bool on_segment(Point a, Point b, Point p) {
    if (orient(a, b, p) != 0) return false;
    const int32_t lo_x = a.x < b.x ? a.x : b.x, hi_x = a.x < b.x ? b.x : a.x;
    const int32_t lo_y = a.y < b.y ? a.y : b.y, hi_y = a.y < b.y ? b.y : a.y;
    return p.x >= lo_x && p.x <= hi_x && p.y >= lo_y && p.y <= hi_y;
}

inline int sign(int64_t v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// Whether the wall segment s blocks the sight line p - q.
inline bool blocks(const Segment& s, Point p, Point q) {
    if (on_segment(s.a, s.b, p) || on_segment(s.a, s.b, q)) return false;   // standing on it
    const int d1 = sign(orient(s.a, s.b, p)), d2 = sign(orient(s.a, s.b, q));
    const int d3 = sign(orient(p, q, s.a)), d4 = sign(orient(p, q, s.b));
    if (d1 * d2 < 0 && d3 * d4 < 0) return true;   // a crossing
    // A point of the wall on the sight line: a joint or an end it passes through, or the whole segment along it.
    return on_segment(p, q, s.a) || on_segment(p, q, s.b);
}

inline Segment make_segment(Point a, Point b) {
    Segment s;
    s.a = a;
    s.b = b;
    s.min_x = a.x < b.x ? a.x : b.x;
    s.max_x = a.x < b.x ? b.x : a.x;
    s.min_y = a.y < b.y ? a.y : b.y;
    s.max_y = a.y < b.y ? b.y : a.y;
    return s;
}

// Whether p sees q past every wall. A box test first: a wall (then a segment) whose box the sight line's box does not
// touch cannot meet it.
inline bool sees(const std::vector<Wall>& walls, Point p, Point q) {
    const int32_t lo_x = p.x < q.x ? p.x : q.x, hi_x = p.x < q.x ? q.x : p.x;
    const int32_t lo_y = p.y < q.y ? p.y : q.y, hi_y = p.y < q.y ? q.y : p.y;
    for (const Wall& w : walls) {
        if (w.max_x < lo_x || w.min_x > hi_x || w.max_y < lo_y || w.min_y > hi_y) continue;
        for (const Segment& s : w.segments) {
            if (s.max_x < lo_x || s.min_x > hi_x || s.max_y < lo_y || s.min_y > hi_y) continue;
            if (blocks(s, p, q)) return false;
        }
    }
    return true;
}

constexpr int32_t COORD_LIMIT = 1 << 20;   // far beyond any map (the largest are a few thousand pixels)
constexpr size_t POINTS_LIMIT = 256;       // per wall, as read (the editor writes at most 64)

inline int32_t clamp_coord(long v) {
    return v < -COORD_LIMIT ? -COORD_LIMIT : v > COORD_LIMIT ? COORD_LIMIT : static_cast<int32_t>(v);
}

// A wall from a define's value: `"x,y;x,y;..."` (the quotes optional, spaces allowed). Returns false, with `why`
// filled, when it is not one: fewer than two points, a number missing, more than POINTS_LIMIT points. Two equal
// points in a row are taken once; a wall of one place only is no wall.
inline bool read_wall(const std::string& text, Wall& out, std::string& why) {
    out = Wall();
    std::vector<Point> points;
    const std::string value = text.substr(0, text.find("//"));   // the compiler ends a define's value there too
    const char* at = value.c_str();
    auto skip = [&] { while (*at == ' ' || *at == '\t' || *at == '"') ++at; };
    skip();
    while (*at) {
        char* end = nullptr;
        const long x = std::strtol(at, &end, 10);
        if (end == at) { why = "a number expected"; return false; }
        at = end;
        skip();
        if (*at != ',') { why = "a comma expected after x"; return false; }
        ++at;
        skip();
        const long y = std::strtol(at, &end, 10);
        if (end == at) { why = "a number expected"; return false; }
        at = end;
        const Point p{clamp_coord(x), clamp_coord(y)};
        if (points.empty() || points.back().x != p.x || points.back().y != p.y) points.push_back(p);
        if (points.size() > POINTS_LIMIT) { why = "more than 256 points"; return false; }
        skip();
        if (*at == ';') { ++at; skip(); continue; }
        if (*at) { why = "a ; expected between points"; return false; }
    }
    if (points.size() < 2) { why = "fewer than two points"; return false; }
    for (size_t i = 1; i < points.size(); ++i) out.segments.push_back(make_segment(points[i - 1], points[i]));
    out.min_x = out.max_x = points[0].x;
    out.min_y = out.max_y = points[0].y;
    for (const Point& p : points) {
        if (p.x < out.min_x) out.min_x = p.x;
        if (p.x > out.max_x) out.max_x = p.x;
        if (p.y < out.min_y) out.min_y = p.y;
        if (p.y > out.max_y) out.max_y = p.y;
    }
    return true;
}

// A define's name that is a wall: VIEW_WALL and a number (VIEW_WALL0, VIEW_WALL12), its number in `index`. A count
// such as VIEW_WALLS is not one.
inline bool wall_define(const std::string& name, long& index) {
    if (name.size() <= 9 || name.compare(0, 9, "VIEW_WALL") != 0 || name[9] < '0' || name[9] > '9') return false;
    char* end = nullptr;
    index = std::strtol(name.c_str() + 9, &end, 10);
    return *end == 0;
}

// A wall's points again, in its order (the editor shows and edits them).
inline std::vector<Point> wall_points(const Wall& w) {
    std::vector<Point> points;
    for (const Segment& s : w.segments) {
        if (points.empty()) points.push_back(s.a);
        points.push_back(s.b);
    }
    return points;
}

// A place of the world (a float of an object's x or y) in whole pixels: rounded half up, clamped. The same float
// gives the same pixel on every machine (no rounding mode is asked: a compare and a truncation of a double).
inline int32_t whole_pixel(float v) {
    if (!(v == v)) return 0;   // NaN
    const double d = static_cast<double>(v) + 0.5;
    if (d <= -COORD_LIMIT) return -COORD_LIMIT;
    if (d >= COORD_LIMIT) return COORD_LIMIT;
    const int32_t t = static_cast<int32_t>(d);   // toward zero
    return (static_cast<double>(t) > d) ? t - 1 : t;   // floor
}

// What a goal point must give one train (view_walls.cpp's train_needs measures the train): room for its length
// (`radius`: the octagonal gaps of its cars added, rounded up to 16 px, + 16 - a curve's chord does not shorten it) and a
// goal within `need` of the point: the attacking car's `reach` less the farthest that car stands from the train's front,
// either end leading (`offset` from the first car, rounded up to 16 px) - wherever the front stops on the point, that car
// reaches the goal. No reach: no need (no point is in reach). The rounding keeps one answer for a train whose length
// changes by a few pixels on a curve: a new answer only where a 16 px step is crossed.
struct TrainNeeds {
    int radius = 16, need = 0, reach = 0;
};
constexpr int NEEDS_STEP = 16;
inline int round_up_step(int v) { return (v + NEEDS_STEP - 1) / NEEDS_STEP * NEEDS_STEP; }
inline TrainNeeds needs_of(int length, int offset, int reach) {
    TrainNeeds t;
    t.reach = reach > 0 ? reach : 0;
    t.radius = NEEDS_STEP + round_up_step(length);
    const int farthest = offset > length - offset ? offset : length - offset;
    t.need = t.reach > 0 ? t.reach - round_up_step(farthest) : 0;
    return t;
}

// The middle of a goal's 8 px cell on one axis (floor division: -1 is in the cell -8..-1): the goal point is chosen for
// it, at most 4 px from the goal - half the 8 px step at which the track's places are checked.
constexpr int GOAL_CELL = 8;
inline int goal_cell(int v) { return (v >= 0 ? v / GOAL_CELL : -((GOAL_CELL - 1 - v) / GOAL_CELL)) * GOAL_CELL + GOAL_CELL / 2; }

// The numbers the editor writes its `count` walls under (VIEW_WALL<n>): from 0 up, past every number `taken` by a wall
// the script defines itself outside the editor's block - the level keeps one wall per number, so a wall of the editor
// under a number the script uses took that wall's place in play.
inline std::vector<long> editor_wall_numbers(size_t count, const std::vector<long>& taken) {
    std::vector<long> out;
    long n = 0;
    while (out.size() < count) {
        bool used = false;
        for (long t : taken) used = used || t == n;
        if (!used) out.push_back(n);
        ++n;
    }
    return out;
}

}  // namespace view_walls
