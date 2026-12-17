// The height tag (editor_height_tag.h; docs/dev/editor-ui.md "The height tag"): its state, its time and its drawing. What
// it shows comes from the caller's reader each frame; where the interface stands this frame from editor_edit.cpp
// (edit_tag_frame). Nothing here runs while no tag is shown but the two calls of the frame, which return at once.
#include "editor_height_tag.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "editor_text.h"

// editor_edit.cpp's (the interface's screen while the interface is drawn, the view's pixels in the map's overlay)
void edit_fill(float l, float t, float r, float b, uint32_t argb);
bool edit_font_size(int font, float& w, float& h);
void edit_tag_frame(height_tag::Frame& f);
void edit_map_to_ui(float& x, float& y);   // a point of the view (the map's overlay) in the interface's screen
void edit_tag_texts(int font, float x, float y, const char* text, int font2, float x2, float y2, const char* text2);

namespace height_tag {
namespace {

// The rows' look (editor_edit.cpp ROWS_PLATE, ROWS_EDGE): the dark plate the map shows through and its thin brass edge;
// the texts in the windows' menu font, the first line in its lit copy (the rows' CONTEXT_FONT, CONTEXT_LIT).
constexpr uint32_t PLATE = 0xb4000000, EDGE = 0xc0a08c5c;
constexpr int FONT = 2, FONT_LIT = 7;
constexpr float PAD = 6, LINE_GAP = 3, GAP = 10;
// The line to the ground: light in a dark border, so it reads on grass, sand, water and snow alike.
constexpr uint32_t LINE_LIGHT = 0xf0f0e080, LINE_DARK = 0xb0000000;
constexpr float FOOT = 5;   // half the foot mark's width

struct State {
    bool on = false;
    Kind kind = Kind::Object;
    std::vector<const void*> ids;
    Reader read;
    std::vector<int> start;
    DWORD last = 0;           // the last change (GetTickCount)
    std::vector<Spot> spots;  // this frame's (draw_marks reads them, draw_plate uses them)
    bool placed = false;      // the plate's place so far in this raising (place_kept)
    float px = 0, py = 0;
};
State g;

Texts texts() {
    Texts t;
    t.height = ui_format("TagHeight", t.height);
    t.level = ui_format("TagLevel", t.level);
    t.above = ui_format("TagAbove", t.above);
    t.below = ui_format("TagBelow", t.below);
    t.on_ground = ui_text("TagOnGround", t.on_ground);
    t.water_below = ui_format("TagWaterBelow", t.water_below);
    t.water_at = ui_text("TagWaterAt", t.water_at);
    t.objects = ui_format("TagObjects", t.objects);
    return t;
}

// A rectangle of the view (the map's overlay pixels) in the interface's screen.
Rect to_ui(float l, float t, float r, float b) {
    edit_map_to_ui(l, t);
    edit_map_to_ui(r, b);
    return {l, t, r, b};
}

// The thing's part of the screen: its box and its line to the ground (the camera off, in the interface's screen).
Rect thing_of(const Spot& s, float cam_x, float cam_y) {
    const float foot = s.row + static_cast<float>(s.above);
    const Rect box{s.box.l - cam_x, s.box.t - cam_y, s.box.r - cam_x, s.box.b - cam_y};
    const Rect line{s.x - FOOT - cam_x, (std::min)(s.row, foot) - 2 - cam_y, s.x + FOOT + 1 - cam_x, (std::max)(s.row, foot) + 2 - cam_y};
    const Rect both = box.with(line);
    return to_ui(both.l, both.t, both.r, both.b);
}

}  // namespace

void show(const std::vector<const void*>& ids, Kind kind, const Reader& read, const std::vector<int>* start) {
    if (ids.empty() || !read) return;
    const DWORD now = GetTickCount();
    const bool same = g.on && now - g.last <= LIFE_MS && g.kind == kind && g.ids == ids;
    g.read = read;
    g.last = now;
    if (same) return;
    g.on = true;
    g.kind = kind;
    g.ids = ids;
    g.placed = false;
    g.start.clear();
    std::vector<Spot> spots;
    read(spots);
    for (size_t i = 0; i < ids.size(); ++i)
        g.start.push_back(start && i < start->size() ? (*start)[i] : i < spots.size() ? spots[i].level : 0);
}

void hide() { g = State(); }

void draw_marks(float cam_x, float cam_y) {
    if (!g.on) return;
    if (GetTickCount() - g.last > LIFE_MS) {   // its time is up: gone, the reader and what it holds with it
        hide();
        return;
    }
    g.spots.clear();
    g.read(g.spots);
    Spot missing;   // a reader that gave fewer: the rest gone
    missing.gone = true;
    g.spots.resize(g.ids.size(), missing);
    for (const Spot& s : g.spots) {
        if (s.gone) continue;
        const float x = std::floor(s.x - cam_x), top = std::floor(s.row - cam_y), foot = std::floor(s.row + static_cast<float>(s.above) - cam_y);
        const float a = (std::min)(top, foot), b = (std::max)(top, foot);
        if (b > a) {
            edit_fill(x - 1, a, x + 2, b + 1, LINE_DARK);
            edit_fill(x, a, x + 1, b + 1, LINE_LIGHT);
        }
        edit_fill(x - FOOT - 1, foot - 1, x + FOOT + 2, foot + 2, LINE_DARK);   // the foot mark on the ground
        edit_fill(x - FOOT, foot, x + FOOT + 1, foot + 1, LINE_LIGHT);
        edit_fill(x - 2, top - 2, x + 3, top + 3, LINE_DARK);   // and the thing's own point
        edit_fill(x - 1, top - 1, x + 2, top + 2, LINE_LIGHT);
    }
}

void draw_plate() {
    if (!g.on || g.spots.empty()) return;
    Frame f;
    edit_tag_frame(f);
    if (f.hidden) return;
    const Lines lines = words(g.kind, g.spots, g.start, texts());
    if (lines.first.empty()) return;
    float cw = 8, ch = 13;
    edit_font_size(FONT, cw, ch);
    const size_t longest = (std::max)(lines.first.size(), lines.second.size());
    const float w = 2 * PAD + cw * static_cast<float>(longest);
    const float h = 2 * PAD + ch + (lines.second.empty() ? 0 : LINE_GAP + ch);
    // the things in sight: all of them together, else the one nearest the cursor alone
    Rect all;
    const Spot* nearest = nullptr;
    float best = 1e30f;
    const float mx = (f.cursor.l + f.cursor.r) / 2, my = (f.cursor.t + f.cursor.b) / 2;
    for (const Spot& s : g.spots) {
        if (s.gone) continue;
        float px = s.x - f.cam_x, py = s.row - f.cam_y;
        edit_map_to_ui(px, py);
        if (px < f.room.l || px > f.room.r || py < f.room.t || py > f.room.b) continue;   // off the view (or under the bar)
        all = all.with(thing_of(s, f.cam_x, f.cam_y));
        const float d = f.cursor.empty() ? 0 : (px - mx) * (px - mx) + (py - my) * (py - my);
        if (!nearest || d < best) nearest = &s, best = d;
    }
    if (!nearest) return;
    // always a place while the thing is in the view: the last one while it stays free and near, else beside all of them,
    // else (that covering something) beside the one nearest the cursor
    float x = 0, y = 0;
    if (!place_kept(g.placed, g.px, g.py, all, w, h, f.room, f.cursor, f.avoid, GAP, x, y)) return;
    if (covered(all, w, h, f.cursor, f.avoid, x, y) > 0) {
        const Rect one = thing_of(*nearest, f.cam_x, f.cam_y);
        float x2 = 0, y2 = 0;
        if (place(one, w, h, f.room, f.cursor, f.avoid, GAP, x2, y2) && covered(one, w, h, f.cursor, f.avoid, x2, y2) < covered(all, w, h, f.cursor, f.avoid, x, y))
            x = x2, y = y2;
    }
    x = std::floor(x), y = std::floor(y);
    g.placed = true;
    g.px = x, g.py = y;
    edit_fill(x, y, x + w, y + h, PLATE);
    edit_fill(x, y, x + w, y + 1, EDGE);
    edit_fill(x, y + h - 1, x + w, y + h, EDGE);
    edit_fill(x, y + 1, x + 1, y + h - 1, EDGE);
    edit_fill(x + w - 1, y + 1, x + w, y + h - 1, EDGE);
    edit_tag_texts(FONT_LIT, x + PAD, y + PAD, lines.first.c_str(), FONT, x + PAD, y + PAD + ch + LINE_GAP, lines.second.c_str());
}

}  // namespace height_tag
