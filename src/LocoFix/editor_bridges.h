// The bridges of the editor's Bridges tool (editor_edit.cpp "the Bridges tool"): what each bridge object of the
// game is, how its pieces join one after another, and where a rail lies on its deck. Plain C++ without the game.
//
// A bridge of the game is a row of pieces of one VID, each a picture of one stretch of the bridge in one of its
// looks; the pieces stand one step apart along the look's line, all at one height. The steps are the missions'
// own where the missions chain that look (the arched bridge 776: l05, l09, l12, l13, l15; the paved bridge 906:
// l09; the footbridge 184: l06), and for the others measured from the pictures - the deck's ends meeting with no
// gap - and checked in the game (docs/dev/editor-objects.md "Laying bridges").
#pragma once
#include <vector>

namespace bridges {

constexpr int LOOKS = 4;       // every bridge has four looks to chain: across, down the screen and the two diagonals
constexpr int MAX_PIECES = 200;   // pieces of one drag

enum class Axis { Across, Down, DownRight, UpRight };

struct Look {
    int frame;        // the frame of the VID's picture (direction: the editor's direction_of_frame)
    float dx, dy;     // the step from a piece to the next along its line, map px (y down the screen)
    bool missions;    // the step is the missions' (else measured from the picture)
    Axis axis;
};

struct Kind {
    int nvid;
    const char* english;   // its name where the palette has none (the editor shows the palette's, ObjNNN)
    Look looks[LOOKS];
    float deck;            // the deck's top above the piece's z: a rail on it stands at z + deck - 4
    bool rails;            // a flat deck the Track tool lays rails onto (ONTO BRIDGES)
};

const std::vector<Kind>& kinds();
const Kind* kind_of(int nvid);
int kind_index(int nvid);                   // -1: not a bridge
int look_of_frame(const Kind& k, int frame);   // the look showing that frame, -1 none (a footbridge's curve or ramp)

struct Piece {
    float x, y;
};

// The pieces of a chain begun at (ax, ay) and dragged to (bx, by): one step of the look apart along its line,
// as many as the drag's length along the line (either way) gives, the first at the start; at most `max`.
// `cut` gets true when the drag was longer than that.
std::vector<Piece> chain(const Look& l, float ax, float ay, float bx, float by, int max = MAX_PIECES, bool* cut = nullptr);

// The look of a kind whose line runs along the direction (ux, uy) within `degrees` (either way), -1 none.
int look_along(const Kind& k, float ux, float uy, float degrees);

// The point of the line through (px, py) along the look's step nearest to (x, y).
void onto_line(const Look& l, float px, float py, float& x, float& y);

// The distance of (x, y) from the stretch of a piece's deck at (px, py): half a step to each side along its line.
float from_deck(const Look& l, float px, float py, float x, float y);

}  // namespace bridges
