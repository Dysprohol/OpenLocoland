// The kinds of one VID (issue 485): a few VIDs' looks are two different things - the fence 626 is a white wall's four
// ways (looks 0-3) and a white picket fence's (4-7), the platform stairs 818 a ramp (the even looks) and stairs (the odd
// ones). game/editor/palette.tsv gives such a VID a row per kind with the looks that are it, in turning order, and the
// VID's number of looks ("0-3 of 8 half"; the game's copy "0,1,2,3/8h"). The palette shows each kind as an object of its
// own, with its own icon and name; placing, turning (R / E, the panel's TURN, a block's turn), the mirror and TURN:
// RANDOM keep an object within the looks of its kind. Nothing of it is in a map: the object is the VID with a direction
// as ever, and its kind is the one whose looks hold its direction's look. A look of such a VID in none of its kinds is
// unused - an empty picture (the mine annex 168's looks 16 and 17): nothing turns or draws an object to it, and an
// object a map has in it stays as it is.
#pragma once

#include <vector>

struct LookKind {
    std::vector<int> looks;   // in turning order
    bool half_turn = false;   // they cover half a turn (the fence's four ways of a wall: down, rising, across, falling)
};

// editor_panel.cpp: the kind of a VID that holds look `look` (0 .. nDir - 1) - false when the VID has no kinds (or a
// mod's type of that VID has another number of looks): every look is the one object.
bool palette_kind(int nvid, int look, LookKind& kind);
// Whether the VID's looks are split into kinds (the rows apply: the VID has the looks they are for).
bool palette_has_kinds(int nvid);
// Its name in the pack, else the VID's name (object_name); its icon's frame of VID 944, else the VID's (palette_icon).
const char* palette_kind_name(int nvid, int look);
int palette_kind_icon(int nvid, int look);
