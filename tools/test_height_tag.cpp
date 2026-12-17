// Tests of the height tag's pure parts (src/LocoFix/editor_height_tag.h): the plate's words and its place beside the
// thing. Built and run by tools/test_height_tag.py.
#include "../src/LocoFix/editor_height_tag.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace height_tag;

namespace {

int g_failed = 0, g_passed = 0;

void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    (ok ? g_passed : g_failed)++;
}

void check_lines(const Lines& l, const char* first, const char* second, const char* what) {
    const bool ok = l.first == first && l.second == second;
    if (!ok) std::printf("     got \"%s\" / \"%s\", want \"%s\" / \"%s\"\n", l.first.c_str(), l.second.c_str(), first, second);
    check(ok, what);
}

Spot spot(int level, int above, bool gone = false) {
    Spot s;
    s.level = level;
    s.above = above;
    s.gone = gone;
    return s;
}

void words_tests() {
    const Texts t;
    check_lines(words(Kind::Object, {spot(86, 16)}, {70}, t), "HEIGHT 86  +16", "16 ABOVE THE GROUND", "an object raised by 16");
    check_lines(words(Kind::Object, {spot(54, -16)}, {70}, t), "HEIGHT 54  -16", "16 BELOW THE GROUND", "an object lowered under the ground");
    check_lines(words(Kind::Object, {spot(70, 0)}, {70}, t), "HEIGHT 70  +0", "ON THE GROUND", "an object on the ground, no change (Home there)");
    check_lines(words(Kind::Object, {spot(40, 8), spot(86, 12), spot(60, 4)}, {24, 70, 44}, t), "HEIGHT 40..86  +16", "3 OBJECTS",
                "several moved alike: their range and the one change");
    check_lines(words(Kind::Object, {spot(40, 8), spot(400, 330)}, {24, 388}, t), "HEIGHT 40..400  +12..+16", "2 OBJECTS",
                "several, one held at its limit: the changes' range");
    check_lines(words(Kind::Object, {spot(40, 8), spot(86, 16, true)}, {24, 70}, t), "HEIGHT 40  +16", "8 ABOVE THE GROUND",
                "one of two gone: the other alone");
    check_lines(words(Kind::Object, {spot(-8, -20), spot(16, 0)}, {-4, 20}, t), "HEIGHT -8..16  -4", "2 OBJECTS", "below the map's zero");
    check_lines(words(Kind::Water, {spot(44, 16)}, {40}, t), "LEVEL 44  +4", "16 ABOVE THE GROUND", "water over the ground");
    check_lines(words(Kind::Water, {spot(36, -4)}, {40}, t), "LEVEL 36  -4", "4 BELOW: HIDDEN HERE", "water under the ground: hidden");
    check_lines(words(Kind::Water, {spot(40, 0)}, {40}, t), "LEVEL 40  +0", "AT THE GROUND: HIDDEN HERE", "water at the ground's level: hidden");
    check(words(Kind::Object, {spot(40, 8, true)}, {40}, t).first.empty(), "everything gone: no words");
    check(words(Kind::Object, {}, {}, t).first.empty(), "nothing: no words");
    check_lines(words(Kind::Object, {spot(50, 10)}, {}, t), "HEIGHT 50  +0", "10 ABOVE THE GROUND", "no start known: no change");
    Texts pl;
    pl.height = "WYSOKOSC %s  %s";
    pl.above = "%d NAD ZIEMIA";
    check_lines(words(Kind::Object, {spot(86, 16)}, {70}, pl), "WYSOKOSC 86  +16", "16 NAD ZIEMIA", "a pack's formats");
}

const Rect ROOM{2, 2, 1022, 640};   // 1024 x 768 at scale 1, above the rows
constexpr float W = 150, H = 38, GAP = 10;

bool placed_ok(const Rect& thing, const Rect& cursor, const std::vector<Rect>& avoid, float x, float y) {
    const Rect p{x, y, x + W, y + H};
    if (!ROOM.holds(p) || p.meets(thing) || p.meets(cursor)) return false;
    for (const Rect& a : avoid)
        if (p.meets(a)) return false;
    return true;
}

void place_tests() {
    const Rect none{};
    float x = 0, y = 0;
    Rect thing{400, 300, 440, 360};
    check(place(thing, W, H, ROOM, none, {}, GAP, x, y) && x == 450 && y == 330 - H / 2, "right of the thing, level with its middle");
    thing = {900, 300, 940, 360};
    check(place(thing, W, H, ROOM, none, {}, GAP, x, y) && x == 900 - GAP - W && y == 330 - H / 2, "at the view's right edge: left of it");
    thing = {400, 0, 440, 20};
    check(place(thing, W, H, ROOM, none, {}, GAP, x, y) && x == 450 && y == ROOM.t, "at the view's top: beside it, pushed into the view");
    thing = {400, 620, 440, 680};
    check(place(thing, W, H, ROOM, none, {}, GAP, x, y) && x == 450 && y == ROOM.b - H, "at the rows: beside it, above them");
    thing = {400, 300, 440, 360};
    Rect cursor{455, 310, 483, 346};   // the cursor right of the thing
    check(place(thing, W, H, ROOM, cursor, {}, GAP, x, y) && placed_ok(thing, cursor, {}, x, y) && x == 450,
          "the cursor beside the thing: still beside it, above or below the cursor");
    const std::vector<Rect> panel{{445, 200, 700, 500}};   // an object's panel right of it
    check(place(thing, W, H, ROOM, none, panel, GAP, x, y) && x == 400 - GAP - W, "an object's panel on the right: left of the thing");
    const std::vector<Rect> both{{445, 295, 700, 640}, {0, 295, 395, 640}};
    check(place(thing, W, H, ROOM, none, both, GAP, x, y) && y + H <= thing.t && x < thing.r && x + W > thing.l,
          "both sides taken: above it");
    // KEEP_NEAR it, whatever the cursor: the plate's rows (or columns) meet the thing's
    std::mt19937 near_rng(11);
    std::uniform_real_distribution<float> spot(0, 1000);
    int far = 0;
    for (int i = 0; i < 5000; ++i) {
        const float cx = spot(near_rng), cy = spot(near_rng) * 0.64f;
        const Rect cu{cx - 6, cy - 6, cx + 22, cy + 30};
        if (place(thing, W, H, ROOM, cu, {}, GAP, x, y) && !(y < thing.b && y + H > thing.t) && !(x < thing.r && x + W > thing.l)) ++far;
    }
    check(far == 0, "the cursor anywhere: the plate stays level with the thing or over / under it");
    check(place({0, 0, 1024, 768}, W, H, ROOM, none, {}, GAP, x, y) && ROOM.holds({x, y, x + W, y + H}),
          "a thing over the whole view: a plate all the same (the place covering least)");
    check(!place(thing, W, H, {0, 0, 0, 0}, none, {}, GAP, x, y), "a view with no room at all: no plate");
    // the test rig's case (2026-12-16, twice the size, 1920 x 1080: a room of 956 x 466): an object at the top edge, three
    // status lines at the top left, the hint right below the cursor on the object, the plates at the top right
    {
        const Rect room{2, 2, 958, 468};
        const Rect top{430, 2, 482, 40};
        const Rect cur{446, 10, 474, 46};
        const std::vector<Rect> av{{0, 0, 520, 14}, {0, 14, 700, 28}, {0, 28, 380, 42}, {456, 52, 830, 70}, {700, 0, 960, 80}};
        check(place(top, W, H, room, cur, av, GAP, x, y) && covered(top, W, H, cur, av, x, y) == 0 && room.holds({x, y, x + W, y + H}),
              "an object at the top at twice the size, the status lines, the hint and the top plates: a free place below them");
    }
    // at random, at the interface's sizes 1, 2 and 3 (the room: 1024 x 768, 1920 x 1080 / 2, 2560 x 1440 / 3 less the rows),
    // 1-3 status lines at the top left, the hint under the cursor, the plates at the top right, an object's panel now and
    // then: a plate every time; free whenever a free place is there (a 2 px search says whether one is)
    std::mt19937 rr(5);
    int cases = 0, missing = 0, covered_needless = 0, outside = 0;
    for (int s = 1; s <= 3; ++s) {
        const float vw = s == 1 ? 1024.0f : s == 2 ? 960.0f : 853.0f, vh = s == 1 ? 768.0f : 540.0f, rows = s == 1 ? 128.0f : 74.0f;
        const Rect room{2, 2, vw - 2, vh - rows - 2};
        std::uniform_real_distribution<float> ux(room.l - 40, room.r + 40), uy(room.t - 40, room.b + 40), us(4, 220), u01(0, 1);
        for (int i = 0; i < 4000; ++i) {
            const float l = ux(rr), tp = uy(rr);
            const Rect th{l, tp, l + us(rr), tp + us(rr) / 2};
            const float mx = (th.l + th.r) / 2 + (u01(rr) - 0.5f) * 200, my = (th.t + th.b) / 2 + (u01(rr) - 0.5f) * 200;
            const Rect cu{mx - 6, my - 6, mx + 22, my + 30};
            std::vector<Rect> av;
            const int lines = 1 + static_cast<int>(u01(rr) * 3);
            for (int k = 0; k < lines; ++k) av.push_back({0, 14.0f * k, 200 + u01(rr) * 600, 14.0f * (k + 1)});
            av.push_back({vw - 280, 0, vw, 76});
            if (u01(rr) < 0.6f) av.push_back({mx + 14, my + 22, mx + 14 + 120 + u01(rr) * 250, my + 22 + 14 * (1 + (u01(rr) < 0.3f))});
            if (u01(rr) < 0.2f) av.push_back({th.r + 4, th.t - 60, th.r + 264, th.b + 60});
            const float cxm = (th.l + th.r) / 2, cym = (th.t + th.b) / 2;
            if (cxm < room.l || cxm > room.r || cym < room.t || cym > room.b) continue;   // off the view: the plate is not asked
            ++cases;
            if (!place(th, W, H, room, cu, av, GAP, x, y)) {
                ++missing;
                continue;
            }
            outside += !room.holds({x, y, x + W, y + H});
            if (covered(th, W, H, cu, av, x, y) > 0) {
                bool free = false;
                for (float py = room.t; py <= room.b - H && !free; py += 2)
                    for (float px = room.l; px <= room.r - W && !free; px += 2) free = covered(th, W, H, cu, av, px, py) == 0;
                covered_needless += free;
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "%d random cases at sizes 1-3: a plate in every one (%d without), inside the view (%d outside), free "
                  "whenever a free place was there (%d not)", cases, missing, outside, covered_needless);
    check(cases > 8000 && missing == 0 && outside == 0 && covered_needless == 0, line);
    // one raising: the thing rises 4-16 px a step; the plate keeps its place while that is free and KEEP_NEAR, so it moves only
    // when it must
    std::mt19937 rs(9);
    std::uniform_real_distribution<float> u(0, 1);
    int steps = 0, kept_when_free = 0, moved_needless = 0;
    for (int run = 0; run < 2000; ++run) {
        const float l = 40 + u(rs) * 900, tp = 120 + u(rs) * 480;
        Rect th{l, tp, l + 30 + u(rs) * 80, tp + 20 + u(rs) * 60};
        const Rect cu = u(rs) < 0.5f ? Rect{} : Rect{th.l + 10, th.t + 5, th.l + 38, th.t + 41};
        const std::vector<Rect> av{{0, 0, 500, 14}, {0, 14, 300, 28}, {744, 0, 1024, 76}};
        bool had = false;
        float lx = 0, ly = 0;
        for (int k = 0; k < 12; ++k) {
            const bool was_free = had && ROOM.holds({lx, ly, lx + W, ly + H}) && covered(th, W, H, cu, av, lx, ly) == 0 && apart(th, W, H, lx, ly) <= KEEP_NEAR;
            place_kept(had, lx, ly, th, W, H, ROOM, cu, av, GAP, x, y);
            if (had) {
                ++steps;
                if (was_free) kept_when_free += (x == lx && y == ly), moved_needless += !(x == lx && y == ly);
            }
            had = true, lx = x, ly = y;
            const float d = 4 + u(rs) * 12;
            th.t -= d, th.b -= d;   // raised: drawn higher
        }
    }
    std::snprintf(line, sizeof line, "2000 raisings, %d steps: the plate kept its place %d times it was still free and KEEP_NEAR, moved %d "
                  "times it need not", steps, kept_when_free, moved_needless);
    check(moved_needless == 0 && kept_when_free > steps / 2, line);
}

}  // namespace

int main() {
    words_tests();
    place_tests();
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
