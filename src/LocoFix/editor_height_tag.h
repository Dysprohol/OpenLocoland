// The height tag (docs/dev/editor-ui.md "The height tag"): while something of the held map is raised or lowered - an
// object, several, a region, a sheet of water or lava, what is about to be placed - a small plate in the rows' look stands
// beside it with its level and the change since the raising began, and a second line with how far that is above or below
// the ground there; a thin line runs from it to the ground, with a small foot mark. It shows while the height changes and
// LIFE_MS after the last change, then goes. Only the view: nothing of it is in the map, the history or the play.
//
// One call for every place that changes a height - `show`, with what to show and a function that reads it as it is now -
// so the editor's keys, wheel, rows and panels (editor_edit.cpp) and later the waters' own panels (water_layers.h) give
// the same tag. editor_height_tag.cpp draws it; the parts here below "pure" (the words, the plate's place) need nothing
// of the game and are tested on their own (tools/test_height_tag.cpp).
#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace height_tag {

enum class Kind { Object, Water };   // the words: an object's height, or the level of water (a region's of water or fog)

struct Rect {
    float l = 0, t = 0, r = 0, b = 0;
    bool empty() const { return r <= l || b <= t; }
    bool meets(const Rect& o) const { return !empty() && !o.empty() && l < o.r && o.l < r && t < o.b && o.t < b; }
    bool holds(const Rect& o) const { return o.l >= l && o.r <= r && o.t >= t && o.b <= b; }
    Rect with(const Rect& o) const {   // both
        if (empty()) return o;
        if (o.empty()) return *this;
        return {l < o.l ? l : o.l, t < o.t ? t : o.t, r > o.r ? r : o.r, b > o.b ? b : o.b};
    }
};

// One thing the tag shows, as the map draws it (the map's pixels, the camera not taken off): its point - x, and its
// row, the map's y less its level -, the box it is drawn in, its level and how far that is above the ground at its point
// (negative: below). The ground's place on the screen is row + above.
struct Spot {
    float x = 0, row = 0;
    Rect box;
    int level = 0, above = 0;
    bool gone = false;   // taken away since (deleted, undone): left out
};

// The things as they are now, one Spot for each id given to `show`, in that order.
using Reader = std::function<void(std::vector<Spot>&)>;

constexpr unsigned LIFE_MS = 2000;   // shown this long after the last change

// Show the height of `ids` (the things' own pointers - an object, a region, a kind of water -, only compared): called
// for every change of their height, before it is made (the levels then are where the change shown starts) or with
// `start` (the levels before it, one for each id). The same ids again while the tag is still shown go on from the same
// start: a key held, the wheel turned, LEVEL - + clicked over and over make one raising. `read` is called each frame
// while the tag shows (the things can move, go, come back with undo), so it must not keep anything that can go away
// before LIFE_MS is up - and `hide` is called when the map goes.
void show(const std::vector<const void*>& ids, Kind kind, const Reader& read, const std::vector<int>* start = nullptr);
void hide();

// The frame (editor_edit.cpp): the lines on the map with its overlay (the view's pixels), the plate with the interface
// (under its scale).
void draw_marks(float cam_x, float cam_y);
void draw_plate();

// What editor_edit.cpp tells of the interface's screen this frame (edit_tag_frame).
struct Frame {
    Rect room;                // where the plate may stand: the view less a margin, above the rows and the bar
    Rect cursor;              // round the mouse's arrow (empty: no mouse)
    std::vector<Rect> avoid;  // what stands on the view there: an object's panel, the plates at the top right, the status lines...
    float cam_x = 0, cam_y = 0;
    bool hidden = false;      // a window (the Help, the Menu, a panel) is open: no plate
};

// ---- pure ----

struct Texts {   // the formats (the language pack's: TagHeight, TagLevel ...)
    const char* height = "HEIGHT %s  %s";   // the level (or the lowest..highest), the change
    const char* level = "LEVEL %s  %s";     // the same for water
    const char* above = "%d ABOVE THE GROUND";
    const char* below = "%d BELOW THE GROUND";
    const char* on_ground = "ON THE GROUND";
    const char* water_below = "%d BELOW: HIDDEN HERE";
    const char* water_at = "AT THE GROUND: HIDDEN HERE";
    const char* objects = "%d OBJECTS";
};

struct Lines {
    std::string first, second;
};

inline std::string signed_text(int v) {
    char s[16];
    std::snprintf(s, sizeof s, "%+d", v);
    return s;
}

// The plate's two lines for the things now and the levels they started at. One thing: its level and its change, then
// how far above (below) the ground it is - for water, whether it shows there ("HIDDEN HERE": the ground seen there
// is at or above the water's level, which the engine then does not draw). Several: their lowest..highest level and
// the change - one number when all moved alike (each object of several keeps to its own limits) -, then how many.
inline Lines words(Kind kind, const std::vector<Spot>& now, const std::vector<int>& start, const Texts& t) {
    int n = 0, lo = 0, hi = 0, dlo = 0, dhi = 0, above = 0;
    for (size_t i = 0; i < now.size(); ++i) {
        if (now[i].gone) continue;
        const int level = now[i].level, d = level - (i < start.size() ? start[i] : level);
        if (!n++) {
            lo = hi = level, dlo = dhi = d, above = now[i].above;
            continue;
        }
        lo = level < lo ? level : lo, hi = level > hi ? level : hi;
        dlo = d < dlo ? d : dlo, dhi = d > dhi ? d : dhi;
    }
    if (!n) return {};
    char level_text[32], first[160], second[160];
    if (lo == hi) std::snprintf(level_text, sizeof level_text, "%d", lo);
    else std::snprintf(level_text, sizeof level_text, "%d..%d", lo, hi);
    const std::string change = dlo == dhi ? signed_text(dlo) : signed_text(dlo) + ".." + signed_text(dhi);
    std::snprintf(first, sizeof first, kind == Kind::Water ? t.level : t.height, level_text, change.c_str());
    if (n > 1 && kind == Kind::Object) std::snprintf(second, sizeof second, t.objects, n);
    else if (above > 0) std::snprintf(second, sizeof second, t.above, above);
    else if (kind == Kind::Water) {
        if (above < 0) std::snprintf(second, sizeof second, t.water_below, -above);
        else std::snprintf(second, sizeof second, "%s", t.water_at);
    } else if (above < 0) std::snprintf(second, sizeof second, t.below, -above);
    else std::snprintf(second, sizeof second, "%s", t.on_ground);
    return {first, second};
}

// How much of the plate at px, py the things it keeps clear of cover (the thing and the cursor counted thrice), 0: free.
inline float covered(const Rect& thing, float w, float h, const Rect& cursor, const std::vector<Rect>& avoid, float px, float py) {
    const Rect p{px, py, px + w, py + h};
    auto over = [&](const Rect& o) {
        if (!p.meets(o)) return 0.0f;
        const float l = p.l > o.l ? p.l : o.l, r = p.r < o.r ? p.r : o.r, t = p.t > o.t ? p.t : o.t, b = p.b < o.b ? p.b : o.b;
        return (r - l) * (b - t);
    };
    float n = 3 * (over(thing) + over(cursor));
    for (const Rect& a : avoid) n += over(a);
    return n;
}

// The plate's distance from the thing (0: touching or over it).
inline float apart(const Rect& thing, float w, float h, float px, float py) {
    const float dx = px > thing.r ? px - thing.r : thing.l > px + w ? thing.l - (px + w) : 0;
    const float dy = py > thing.b ? py - thing.b : thing.t > py + h ? thing.t - (py + h) : 0;
    return dx > dy ? dx : dy;
}

// Where the plate (w x h) stands by `thing`, whole inside `room`, never over the thing, the cursor (none: empty) or
// anything of `avoid` while any such place is there:
// 1. beside it: right of it, else left of it - level with its middle, pushed up or down into the room, or moved off the
//    cursor above or below it -, else above it, else below it (in the middle, pushed in at the room's sides, or off the
//    cursor), the plate's rows (columns) meeting the thing's; at the right edge of the view it flips to the left, at the
//    top it comes down into the room beside the thing;
// 2. else the free place nearest the thing anywhere in the room (a 4 px grid: below the hint, left of it under the status
//    lines ...) - the test rig, 2026-12-16: at twice the size by an object at the top every place of 1 met the status
//    lines, the hint or the plates at the top right, and no plate was shown;
// 3. else (nothing in the room is free) the place that covers least, nearest the thing.
// Always a place: false only for a room with no area at all (x, y then its top left corner).
inline bool place(const Rect& thing, float w, float h, const Rect& room, const Rect& cursor, const std::vector<Rect>& avoid, float gap,
                  float& x, float& y) {
    auto clamp = [](float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; };
    x = room.l, y = room.t;
    if (room.r <= room.l || room.b <= room.t) return false;
    if (w > room.r - room.l || h > room.b - room.t) return true;   // bigger than the view: its top left corner
    auto fits = [&](float px, float py) {
        const Rect p{px, py, px + w, py + h};
        if (!room.holds(p) || covered(thing, w, h, cursor, avoid, px, py) > 0) return false;
        x = px, y = py;
        return true;
    };
    const bool mouse = !cursor.empty();
    const float mid_y = (thing.t + thing.b) / 2, mid_x = (thing.l + thing.r) / 2;
    const float ys[3] = {clamp(mid_y - h / 2, room.t, room.b - h), clamp(cursor.b + gap, room.t, room.b - h), clamp(cursor.t - gap - h, room.t, room.b - h)};
    for (const float px : {thing.r + gap, thing.l - gap - w})
        for (int k = 0; k < (mouse ? 3 : 1); ++k)
            if ((k == 0 || (ys[k] < thing.b && ys[k] + h > thing.t)) && fits(px, ys[k])) return true;
    const float xs[3] = {clamp(mid_x - w / 2, room.l, room.r - w), clamp(cursor.r + gap, room.l, room.r - w), clamp(cursor.l - gap - w, room.l, room.r - w)};
    for (const float py : {thing.t - gap - h, thing.b + gap})
        for (int k = 0; k < (mouse ? 3 : 1); ++k)
            if ((k == 0 || (xs[k] < thing.r && xs[k] + w > thing.l)) && fits(xs[k], py)) return true;
    // 2 and 3: every place of a 4 px grid in the room (and its last column and row), the free one nearest the thing, else
    // the one covering least
    float best_cover = 1e30f, best_apart = 1e30f;
    const float x1 = room.r - w, y1 = room.b - h;
    for (float py = room.t;; py += 4) {
        if (py > y1) py = y1;
        for (float px = room.l;; px += 4) {
            if (px > x1) px = x1;
            const float c = covered(thing, w, h, cursor, avoid, px, py), d = apart(thing, w, h, px, py);
            if (c < best_cover || (c == best_cover && d < best_apart)) best_cover = c, best_apart = d, x = px, y = py;
            if (px >= x1) break;
        }
        if (py >= y1) break;
    }
    return true;
}

// The place while one raising goes on: the last one (`had`: there is one) as long as it is still in the room, free and
// KEEP_NEAR the thing (KEEP_NEAR px at most from it) - the plate does not jump about while the thing rises or sinks beside it -,
// else a new one (place).
constexpr float KEEP_NEAR = 48;
inline bool place_kept(bool had, float last_x, float last_y, const Rect& thing, float w, float h, const Rect& room, const Rect& cursor,
                       const std::vector<Rect>& avoid, float gap, float& x, float& y) {
    if (had && room.holds({last_x, last_y, last_x + w, last_y + h}) && covered(thing, w, h, cursor, avoid, last_x, last_y) <= 0 &&
        apart(thing, w, h, last_x, last_y) <= KEEP_NEAR) {
        x = last_x, y = last_y;
        return true;
    }
    return place(thing, w, h, room, cursor, avoid, gap, x, y);
}

}  // namespace height_tag
