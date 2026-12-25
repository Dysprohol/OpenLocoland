// Rows of choices in the editor's game-style panels (the Arrivals panel, a factory's panel): texts
// in the menu font (VID 2), a choice lit (VID 7) under the mouse and when it is set (then
// underlined too), and where the last frame drew each choice, for the next click.
#pragma once
#include <windows.h>
#include <climits>
#include <functional>
#include <string>
#include <vector>

#include "type_list.h"

// A number typed in place of a row's value (docs/dev/editor-mission.md "A number typed into a row", changes.md 479):
// a row opts in by giving its number, its limits and its setter - the one its - + call, so a number taken is one step
// of the history. A click on the value opens the input (number_field::start), the row draws number_field::text while
// it is open, Enter or a click elsewhere takes it (held to min..max, the status line says when it was), Esc leaves it.
struct NumberInput {
    const char* name = nullptr;   // tells the panel's rows apart (one input of a row is open at a time)
    int value = 0;                // the number now (the input starts with it)
    int min = 0, max = INT_MAX;   // the row's limits (every row gives a real max: the kinds below, changes.md 589)
    bool time = false;            // seconds shown as m:ss: "90" and "1:30" are both 90 s
    std::function<void(int)> set;
    explicit operator bool() const { return static_cast<bool>(set); }
};
// The highest number a row of each kind takes, typed or by + (changes.md 589): a time in seconds a day (the
// runner's tests add to it, so a number near INT_MAX overflowed them), a count 999, money MONEY's 999999, ALL
// ATTACK's minutes a day. A number read from a map above it is kept as it is: + leaves it, - and typing lower it.
constexpr int ROW_SECONDS_MAX = 86400, ROW_COUNT_MAX = 999, ROW_MONEY_MAX = 999999, ROW_MINUTES_MAX = 1440;
// v + by, a step up held to `max` (a number already above it stays) - in 64 bits, so a read number near INT_MAX
// cannot overflow
inline int step_capped(int v, int by, int max) {
    const long long n = static_cast<long long>(v) + by;
    return by > 0 && n > max ? (v > max ? v : max) : static_cast<int>(n);
}
namespace number_field {
// A click on the value of the row `id` (the panel's own name for it): the input opens with in.value.
void start(const std::string& id, const NumberInput& in);
// Drawing the row `id`: true when its input is open - its setter and limits are this frame's then, and `text`
// (the typed digits and the cursor, at least `width` characters) is what the row shows in place of its value.
bool here(const std::string& id, const NumberInput& in);
std::string text(size_t width);
bool open();   // an input is open
// The end of the editor's frame (draw_interface): an input whose row was drawn in neither this frame nor the last
// is closed, nothing taken (its panel was closed, its row went). Frames rather than time: a slow frame (a
// screenshot, a load) closes nothing.
void frame();
// editor_edit.cpp's edit_message first: true when the input took the message (keys, the right button); a left
// click takes the number and goes on (false).
bool message(UINT m, WPARAM w);
// The level goes (edit_reset: a load, New, Run the level and back): an open input is left, nothing taken - its
// setter names the level's objects (an object's row holds the object), which go with it (changes.md 612).
void drop();
}

class PanelRows {
public:
    static constexpr int FONT = 2, LIT = 7, STEP = 13;   // in front of the panel's picture (editor_panel.cpp's steps)
    static constexpr float ROW = 14;

    // A new frame: no choices yet, the mouse where it is.
    void begin(POINT mouse);
    // A text at x (y is the row's middle); with `act` a choice. Returns where the next one goes.
    float put(float x, float y, const std::string& text, bool current = false, std::function<void()> act = nullptr);
    // - n + : `by` gets -1 or 1. With `in`, a click on n types a number (NumberInput).
    float number(float x, float y, const std::string& shown, std::function<void(int)> by, const NumberInput& in = {});
    // A choice of any shape (an icon).
    void area(float l, float t, float r, float b, std::function<void()> act, const char* name = "");
    bool hover(float l, float t, float r, float b) const;
    // A click: runs the choice under it; true when there was one.
    bool click(POINT m);

    // What a row does, for the status line while the mouse is over the band l..r, t..b; tip_at gives
    // the one under the mouse, nothing when the rows were not drawn in the last 250 ms (the panel closed).
    void tip(float l, float t, float r, float b, const std::string& text, bool first = false);   // first: over the ones before
    const char* tip_at(POINT m) const;
    // the same with the band it belongs to (l, t, r, b): the hint beside the control stands beside it
    const char* tip_at(POINT m, float* box) const;
    bool fresh() const;   // drawn in the last 250 ms: the panel is open

    // Click-and-hold, the way building menus of the Anno games do it: on a hold area a short click
    // runs `click`; held HOLD_MS, a strip of `choices` (VIDs) opens above it and letting go on one runs
    // `pick` with it (elsewhere: nothing). hold_text draws a text choice as put does.
    static constexpr unsigned HOLD_MS = 350;
    void hold_area(float l, float t, float r, float b, std::function<void()> click, std::vector<int> choices,
                   std::function<void(int)> pick, const char* name = "");
    float hold_text(float x, float y, const std::string& text, std::function<void()> click, std::vector<int> choices,
                    std::function<void(int)> pick);
    bool press(POINT m);     // WM_LBUTTONDOWN: true on a hold area (nothing runs yet)
    bool release(POINT m);   // WM_LBUTTONUP after a press: the click or the pick; true when there was a press
    bool held() const;       // pressed long enough: the strip is open
    // While held: the strip of `size` px cells above the pressed area, inside left..right, each choice
    // drawn by `icon(vid, cx, cy, lit)`; returns the VID under the mouse, 0 none.
    int draw_hold(float size, float left, float right, const std::function<void(int, float, float, bool)>& icon);
    // More choices than HOLD_ROWS rows hold (582, type_list.h): a page of them, a band over the strip with the
    // palette's arrows and "n-m of N"; the button being held, the wheel over the strip turns it, and so does the
    // pointer resting on an arrow. hold_wheel: true when the wheel was over the open strip.
    static constexpr int HOLD_ROWS = 2;   // the game's 14 units fit in two (the strip as before 582)
    bool hold_wheel(POINT m, int by);

    float cw = 8, ch = 13;   // the font's character
    // The height of a text choice's click and hover band round its row (put, hold_text): ROW, from every begin(); a
    // panel that sets its rows of text closer together sets it to their pitch (the Arrivals panel's crowded arrival).
    float band = ROW;

    // Test mode (editor.cpp's panel commands): with `record` on, each frame keeps every text and
    // choice it drew - its box, its text, whether it is a choice - for the log and for a test's click.
    struct Drawn {
        float l, t, r, b;
        std::string text;
        bool choice;
        std::string kind;   // what the panel said it is (`kind` when it was drawn): "label", "value", ... or empty
    };
    static bool record;
    const std::vector<Drawn>& drawn() const { return shown_; }
    // What the next texts and choices are, for the test log (a panel that lays out columns says which is which).
    std::string kind;
    // Quiet: put, number, area, tip and the hold's texts only say where the next one goes - nothing is drawn,
    // nothing can be clicked, nothing recorded (a panel measuring its rows before it draws them: Mission settings).
    bool quiet = false;

private:
    struct Item {
        float l, t, r, b;
        std::function<void()> act;
    };
    struct Tip {
        float l, t, r, b;
        std::string text;
    };
    struct Hold {
        float l, t, r, b;
        std::function<void()> click;
        std::vector<int> choices;
        std::function<void(int)> pick;
    };
    struct Cell {
        float l, t, r, b;
        int vid;
    };
    std::vector<Item> items_;
    std::vector<Tip> tips_;
    std::vector<Hold> holds_;
    std::vector<Cell> cells_;
    std::vector<Drawn> shown_;
    Hold hold_;
    TypePages hold_pages_;
    int hold_per_ = 0;                          // the choices a page of the strip, 0 while it has one page
    float strip_[4] = {};                       // the strip's place last drawn (l, t, r, b), with its band
    int arrow_ = 0;                             // the band's arrow under the pointer (-1, 1), 0 none
    unsigned arrow_since_ = 0;
    bool pressed_ = false;
    unsigned since_ = 0, drawn_ = 0;
    POINT mouse_{};
};

// The cars of a train over a panel's three rows from y (the Arrivals panel's CARS:, a factory entry's), every action
// at once (the maintainer's report of 2026-11-30: a car picked, its < > and REMOVE stood where + CAR and TEMPLATE...
// were, so the train could not grow): the left column what goes for the whole train - CARS:, [+ CAR] at its end,
// [TEMPLATE...] -, the icons in the train's order (a click picks one, again: none; held, a unit in its place), and
// for the picked car a right column - [<] n [>] moves it (n: its place), [+ AFTER] adds one right after it,
// [REMOVE]. A longer train than the icons' room (four icons) scrolls with the [<] [>] after CARS:, the picked car in view.
struct TrainCars {
    std::vector<int> cars;
    size_t max_cars = 30;
    int* car = nullptr;     // the picked one (-1 none)
    int* first = nullptr;   // the first one shown
    std::function<void(const std::function<void(std::vector<int>&)>&)> change;   // one step of the panel's history
    std::function<void(int)> palette;   // the Vehicles palette, its car put in at this index (-1: at the end)
    std::function<void()> templates;
    const char* name = "car";   // the icons' names in the test mode's record ("car 2")
};
// Draws them with `rows` from `left` (the icons from `label` on at least) to `right`; the y after the three rows.
float draw_train_cars(PanelRows& rows, float left, float label, float right, float y, const TrainCars& t);
