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
// choice with no act is a note, lit when current) and the row's tip.
struct KindColourChoice {
    UiText text;
    bool current = false;
    std::function<void()> act;
};
struct KindColourRow {
    UiText label;
    std::vector<KindColourChoice> choices;
    UiText tip;
};

// The rows for an object of VID `nvid` (none for a picture with no palette).
std::vector<KindColourRow> kind_colour_rows(int nvid);

// editor_mission.cpp: the map's script was read (`lines`, the editor's main block between main_open and main_close,
// -1 none): the colours the block gives, the author's own colour lines outside it, the map's GAMMA1-4.
void kind_colour_load(const std::vector<std::string>& lines, int main_open, int main_close);
// editor_mission.cpp push_block: the block's lines that give the colours (none when no kind has one).
std::vector<std::string> kind_colour_block(const std::string& indent);
// editor_edit.cpp edit_level_held: the held level painted with the map's colours (after the armies' colours).
void kind_colour_held();
// editor_edit.cpp draw_overlay, each frame: the preview of the light ends once the panel is gone.
void kind_colour_frame();
// editor.cpp, before the map is written: the map's own light back (its GRPH is written from it).
void kind_colour_light_back();
// The editor's history: the colours as they are now, and set back.
std::shared_ptr<const void> kind_colour_state();
void kind_colour_restore(const std::shared_ptr<const void>& state);
