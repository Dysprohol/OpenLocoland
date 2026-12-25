// Tests of the editor's one rule for height (src/LocoFix/editor_height_rule.h): what Shift+wheel and PgUp / PgDn / Home
// change in each tool, and by how much. Built and run by tools/test_height_rule.py.
#include "../src/LocoFix/editor_height_rule.h"

#include <cstdio>

using namespace height_rule;

namespace {

int g_failed = 0, g_passed = 0;

void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    (ok ? g_passed : g_failed)++;
}

Situation in(Tool t) {
    Situation s;
    s.tool = t;
    return s;
}

}  // namespace

int main() {
    // the tools with a height of their own
    check(target(in(Tool::Bridges), 1) == Target::BridgeLift && target(in(Tool::Bridges), 0) == Target::BridgeLift,
          "Bridges: up, down and Home its height on top");
    check(target(in(Tool::Track), 1) == Target::Ramp && target(in(Tool::Track), -1) == Target::Ramp, "Track: the ramp");
    check(target(in(Tool::Track), 0) == Target::None, "Track: Home is nothing of the ramp's");
    Situation place = in(Tool::Place);
    check(target(place, 1) == Target::PlaceLift && target(place, 0) == Target::PlaceLift, "an object to place: HEIGHT (Home: 0)");
    place.own_height = false;
    check(target(place, 1) == Target::PlaceLiftNot, "a fort to place (the track decides): said, HEIGHT stays");
    place.own_height = true;
    place.picked = false;
    check(target(place, 1) == Target::None, "a palette with nothing picked and nothing selected: nothing");
    place.selection = true;
    check(target(place, 1) == Target::Selection, "a palette with nothing picked: the selection");
    check(target(in(Tool::Decals), -1) == Target::PlaceLift, "Decals: HEIGHT of what it lays");
    // the liquids
    Situation water = in(Tool::Water);
    check(target(water, 1) == Target::Say, "the Water tool: no LEVEL - + of its own - said");
    water.stroke = true;
    check(target(water, 1) == Target::Ignored, "the Water tool in a stroke: Shift is the eraser, nothing changes");
    Situation region = in(Tool::Region);
    region.sheet = true;
    region.selection = true;
    check(target(region, 1) == Target::SheetLevel && target(region, -1) == Target::SheetLevel, "Region with a sheet: its LEVEL");
    check(target(region, 0) == Target::Say, "Region with a sheet: Home said (a sheet has no ground of its own)");
    region.sheet = false;
    check(target(region, 1) == Target::Selection, "Region making regions, one selected: its level (the selection)");
    region.selection = false;
    check(target(region, 1) == Target::Say, "Region making regions, nothing selected: said");
    // the rest
    Situation select = in(Tool::Select);
    check(target(select, 1) == Target::None, "Select, nothing selected: nothing");
    select.selection = true;
    check(target(select, 1) == Target::Selection && target(select, 0) == Target::Selection, "Select: the selection's height, Home on the ground");
    Situation brush = in(Tool::Brush);
    check(target(brush, 1) == Target::None, "a brush with no height (Paint, gravel, Ground height): nothing - the wheel sizes it");
    brush.selection = true;
    check(target(brush, 1) == Target::Selection, "a brush tool with something selected: PgUp the selection, as it did already");
    brush.wheel = true;
    check(target(brush, 1) == Target::None, "a brush tool with something selected: Shift+wheel sizes the brush, as it did");
    Situation push = in(Tool::PushLine);
    push.selection = true;
    check(target(push, 1) == Target::None, "Push line: nothing (its keys are its own)");
    // the steps
    check(step(Target::Selection, true, false) == 4 && step(Target::Selection, false, false) == 4 && step(Target::Selection, false, true) == 16,
          "objects: a notch 4, PgUp 4, Shift+PgUp 16");
    check(step(Target::PlaceLift, false, true) == 16 && step(Target::BridgeLift, true, false) == 4, "HEIGHT and the bridges alike");
    check(step(Target::SheetLevel, true, false) == 1 && step(Target::SheetLevel, false, false) == 1 && step(Target::SheetLevel, false, true) == 4,
          "a sheet's level: a notch 1, PgUp 1, Shift+PgUp 4 (as LEVEL - +)");
    check(step(Target::Selection, false, false, true) == 1 && step(Target::PlaceLift, false, false, true) == 1 &&
              step(Target::BridgeLift, false, false, true) == 1 && step(Target::SheetLevel, false, false, true) == 1,
          "Ctrl+PgUp: 1 for objects, HEIGHT, the bridges and a sheet alike");
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
