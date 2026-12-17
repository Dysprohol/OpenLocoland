// The colour of a kind on a map (editor_vid_colour.cpp): the object's panel row KIND'S COLOUR, which gives every
// object of one VID - every army - a colour shift of the map's own, shown at once on the held level and saved in the
// editor's block of the map's script (docs/dev/editor-ground.md "The colour of a kind").
#pragma once
#include "editor_text.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The fourth byte of a kind's colour in the script (SetVidData(nvid, VID_GAMMA + army, KIND_COLOUR_MARK | 0xRRGGBB)):
// the engine paints only the three channels, so the game without it paints the colour as the armies' are painted, the
// map's light added; LocoFix lays the light over it (army_colours.cpp "a kind's colour under the map's light").
constexpr uint32_t KIND_COLOUR_MARK = 0x4B000000;

// A row of the object's panel as the panel has it (editor_edit.cpp ContextRow / Choice): a label, its choices (a
// choice with no act is a note, lit when current) and the row's tip. A colour's choice of the first row carries the
// colour it gives the kind by day (0xRRGGBB, the game's: the picture's average; -1 none): the Track tool's COLOUR row
// shows it as a swatch.
struct KindColourChoice {
    UiText text;
    bool current = false;
    std::function<void()> act;
    int swatch = -1;
};
struct KindColourRow {
    UiText label;
    std::vector<KindColourChoice> choices;
    UiText tip;
};

// The rows for an object of VID `nvid` (none for a picture with no palette).
std::vector<KindColourRow> kind_colour_rows(int nvid);
// The colour kind `nvid` has on this map as a colour shift of a picture (darken, brighten: the engine's Gamma, without
// the map's light) - the Track tool's RAIL pictures take it; false: the game's own colours.
bool kind_colour_shift(int nvid, uint32_t& darken, uint32_t& brighten);

// editor_mission.cpp: the map's script `map` was read (`lines`, the editor's main block between main_open and
// main_close, -1 none): the colours the block gives, the author's own colour lines outside it, the map's GAMMA1-4.
void kind_colour_load(const std::vector<std::string>& lines, int main_open, int main_close, const std::string& map);
// editor_mission.cpp push_block: the block's lines that give the colours (none when no kind has one).
std::vector<std::string> kind_colour_block(const std::string& indent);
// editor_edit.cpp edit_level_held: the held level painted with the map's colours (after the armies' colours), and
// shown in the light of its time of day.
void kind_colour_held();
// editor_edit.cpp draw_overlay, each frame of the held level: its light follows the time of day.
void kind_colour_frame();
// The editor's history: the colours as they are now, and set back.
std::shared_ptr<const void> kind_colour_state();
void kind_colour_restore(const std::shared_ptr<const void>& state);

// ---- the held level's light: the time of day (editor-ground.md "The time of day") ----
// The held level is shown in the light of one time of day: Mission settings' TIME OF DAY (START_DAYNIGHT), with the
// script's own GAMMA1-4 - or, on a map whose script the editor does not write, the one last chosen at the top right,
// shown only. The map's own light (its GRPH) is put back for every save and never changes.
int kind_light_time();          // the time shown, 1 day, 2 evening, 3 night, 4 morning
bool kind_light_view_only();    // the map's script is not the editor's to write: a time chosen is shown only
void kind_light_choose(int time);   // such a map: that time's light shown (nothing changes in the map)
void kind_light_follow();       // the light of the time wanted, at once (a change of the mission's time, undo, redo)
void kind_light_own();          // editor.cpp, before the map is written: the map's own light (its GRPH is written from it)
void kind_light_again();        // ... and after it: the time's light again
uint32_t kind_light_rgb(int time, uint32_t rgb);   // a colour (0xRRGGBB) as that time's light shows it
