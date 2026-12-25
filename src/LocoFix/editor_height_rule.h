// ONE RULE for height in the editor (the maintainer, 2026-12-17; editor_edit.cpp height_change, docs/dev/editor-ui.md
// "One rule for height"): Shift+wheel and PgUp / PgDn change the height of what the tool works on, whatever the Menu's
// WHEEL: ZOOM / TOOL says, and Home puts it back; Ctrl+wheel (or the plain wheel, the other way round) stays the tool's
// own (a brush's size, a turn, the ramp). What changes, and by how much, is decided here, apart from the game, so it is
// tested on its own (tools/test_height_rule.cpp).
#pragma once

namespace height_rule {

enum class Tool { Select, Place, Decals, Bridges, Track, Water, Region, Brush, PushLine, Other };   // Brush: Paint, gravel, Ground height

enum class Target {
    None,            // nothing of the tool has a height: the wheel sizes a brush (as it did), a key does nothing
    BridgeLift,      // the Bridges tool's height on top of the one chosen
    Ramp,            // the Track tool: the next rails climb / descend
    SheetLevel,      // the Region tool's sheet of water or lava: its LEVEL, as LEVEL - +
    PlaceLift,       // HEIGHT of the object to place, or of the Decals brush
    Selection,       // the selected objects' height, a region's level
    Say,             // a message why nothing changes (the Water tool's lake, a sheet's Home, the Region tool with nothing)
    PlaceLiftNot,    // the object to place has no height of its own (the track or the ground decides it): said
    Ignored,         // a Water tool stroke under way: Shift is its eraser
};

struct Situation {
    Tool tool = Tool::Other;
    bool picked = true;       // Place: an object is picked (not a palette with nothing chosen)
    bool own_height = true;   // Place: the object to place takes HEIGHT (own_height)
    bool sheet = false;       // Region: MAKES a sheet of water or lava
    bool selection = false;   // something is selected
    bool stroke = false;      // a Water tool stroke is under way
    bool wheel = false;       // Shift+wheel (not a key)
};

// `dir` 1 up, -1 down, 0 Home.
inline Target target(const Situation& s, int dir) {
    switch (s.tool) {
    case Tool::Bridges: return Target::BridgeLift;
    case Tool::Track: return dir == 0 ? Target::None : Target::Ramp;
    case Tool::Water: return s.stroke ? Target::Ignored : Target::Say;
    case Tool::Region:
        if (s.sheet) return dir == 0 ? Target::Say : Target::SheetLevel;
        return s.selection ? Target::Selection : Target::Say;
    case Tool::Place:
        if (s.picked) return s.own_height ? Target::PlaceLift : Target::PlaceLiftNot;
        return s.selection ? Target::Selection : Target::None;
    case Tool::Decals: return Target::PlaceLift;
    case Tool::PushLine: return Target::None;
    case Tool::Brush:   // no height of its own: Shift+wheel sizes it as before; a key lifts the selection as before
        return !s.wheel && s.selection ? Target::Selection : Target::None;
    default: return s.selection ? Target::Selection : Target::None;
    }
}

// How far a notch of the wheel or a key moves it: objects 4 (Shift with a key 16), a liquid's level 1 (Shift with a key 4);
// `fine` (Ctrl with a key; a map maker's wish of 2026-12-19) 1 for everything.
inline int step(Target t, bool wheel, bool big, bool fine = false) {
    if (fine) return 1;
    if (t == Target::SheetLevel) return wheel || !big ? 1 : 4;
    return wheel || !big ? 4 : 16;
}

}  // namespace height_rule
