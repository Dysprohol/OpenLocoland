// Tests of the ground a point of the screen shows (src/LocoFix/ground.h highest_under / shown_at), the rule of the
// editor's cursor and of a shot at a point (point_attack.cpp), without the game: flat ground gives the height at the
// point itself (the engine's own result), a pass between two hills gives the pass, a hill in front hides the ground
// behind it, a slope gives the ground drawn under the point. Built and run by tools\test_ground_shown.py.
#include "../src/LocoFix/ground.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

struct Column {   // one column of the height grid, read as the engine's GetGroundZ reads it: one cell, clamped
    std::vector<short> cells;
    float z(float y) const {
        const int cy = std::clamp(static_cast<int>(std::floor(y / ground::CELL)), 0, static_cast<int>(cells.size()) - 1);
        return cells[cy];
    }
    bool shown(float screen_y, float& z_out) const {
        const int highest = ground::highest_under(screen_y, static_cast<int>(cells.size()), [&](int cy) { return cells[cy]; });
        return ground::shown_at(screen_y, highest, [&](float y) { return z(y); }, z_out);
    }
};

}  // namespace

int main() {
    Column flat{std::vector<short>(256, 70)};
    bool same = true;
    for (float y = 0; y < 1500; y += 7) {
        float z = -1;
        same = same && flat.shown(y, z) && z == flat.z(y);
    }
    expect(same, "flat ground: the height at the point itself, as the engine reads it");

    Column hills{std::vector<short>(256, 70)};
    for (int cy = 122; cy <= 131; ++cy) hills.cells[cy] = 160;   // hill A (y 976-1055)
    for (int cy = 144; cy <= 153; ++cy) hills.cells[cy] = 110;   // hill B (y 1152-1231)
    // The pass (y 1056-1151, height 70) is drawn at screen y 986-1081; at the screen y 1020 the engine read 160 (hill A).
    float z = -1;
    expect(hills.z(1020) == 160, "the pass: the engine's own read takes hill A's height at the screen point");
    expect(hills.shown(1020, z) && z == 70, "the pass: the ground shown there is the pass's (70)");
    expect(hills.shown(1000, z) && z == 70, "the pass's near end: still the pass");
    // Hill B's top (y 1152-1231 at 110) is drawn at 1042-1121; its front hides the pass behind it from 1042 on.
    expect(hills.shown(1100, z) && z == 110, "hill B in front hides the pass behind it");
    // Hill A's top is drawn at 816-895; the ground behind it (north, 70) at y up to 975 is drawn up to 905.
    expect(hills.shown(850, z) && z == 160, "hill A's top: its own height");
    expect(hills.shown(700, z) && z == 70, "the flat ground north of hill A: 70");

    Column slope{std::vector<short>(256, 70)};
    for (int cy = 131; cy <= 150; ++cy) slope.cells[cy] = static_cast<short>(70 + (cy - 130) * 6);   // up to 190
    for (int cy = 151; cy < 256; ++cy) slope.cells[cy] = 190;
    bool drawn = true;
    for (float y = 900; y < 1100; y += 3) {
        float zz = -1;
        if (!slope.shown(y, zz)) { drawn = false; break; }
        // the point found is drawn at or above y, and the next pixel nearer the viewer is drawn above y too
        const float wy = y + zz;
        drawn = drawn && wy - slope.z(wy) <= y;
    }
    expect(drawn, "a slope: the ground found is drawn at the screen point");

    // The search's steps counted (changes.md 526): the same answer as the loop of a float y less 1 a pixel at a time,
    // and an end at a y of 2^24 and more, where that loop never ended.
    const auto old_shown = [](const Column& c, float screen_y, float& z_out) {
        const int highest = ground::highest_under(screen_y, static_cast<int>(c.cells.size()), [&](int cy) { return c.cells[cy]; });
        for (float wy = screen_y + highest + 8; wy >= screen_y - 8; wy -= 1) {
            const float gz = c.z(wy);
            if (wy - gz <= screen_y) {
                z_out = gz;
                return true;
            }
        }
        return false;
    };
    bool as_before = true;
    int compared = 0;
    for (const Column* c : {&flat, &hills, &slope})
        for (float y = -40; y < 2100; y += 0.75f) {
            for (const float fy : {y, y + 0.3f}) {
                float a = -1, b = -1;
                const bool fa = old_shown(*c, fy, a), fb = c->shown(fy, b);
                as_before = as_before && fa == fb && (!fa || a == b);
                ++compared;
            }
        }
    char line[120];
    std::snprintf(line, sizeof line, "the counted steps give the old loop's answer at %d screen points of three columns", compared);
    expect(as_before, line);
    long calls = 0;
    float zbig = -1;
    const bool big = ground::shown_at(20000000.0f, 190, [&](float) { ++calls; return -1000.0f; }, zbig);
    expect(!big && calls > 0 && calls <= 190 + 17, "a screen y of 20000000: the search ends, nothing found");
    calls = 0;
    ground::shown_at(16777215.0f, 100, [&](float) { ++calls; return -1000.0f; }, zbig);
    expect(calls > 0 && calls <= 100 + 17, "a screen y of 16777215 (its top past 2^24): the search ends");

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
