// Rows of choices of the editor's game-style panels (editor_rows.h).
#include "editor_rows.h"
#include "editor_text.h"
#include "mods.h"
#include "patch.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>

// editor_edit.cpp
void edit_draw_picture(int nvid, int frame, float x, float y, int step);
float edit_draw_text(int font, float x, float y, const char* text, int step);
bool edit_font_size(int font, float& w, float& h);
void edit_fill(float l, float t, float r, float b, uint32_t argb);
// editor_panel.cpp
int palette_icon(int nvid);
bool palette_draw_icon(int nvid, float x, float y, int step);   // editor_panel.cpp: its icon, a mod's too
const char* object_name(int nvid);

bool PanelRows::record = false;

void PanelRows::begin(POINT mouse) {
    mouse_ = mouse;
    items_.clear();
    shown_.clear();
    tips_.clear();
    holds_.clear();
    drawn_ = GetTickCount();
    band = ROW;
    edit_font_size(FONT, cw, ch);
}

void PanelRows::tip(float l, float t, float r, float b, const std::string& text, bool first) {
    if (quiet) return;
    if (first) tips_.insert(tips_.begin(), {l, t, r, b, text});
    else tips_.push_back({l, t, r, b, text});
}

bool PanelRows::fresh() const { return GetTickCount() - drawn_ <= 250; }

const char* PanelRows::tip_at(POINT m) const { return tip_at(m, nullptr); }

const char* PanelRows::tip_at(POINT m, float* box) const {
    if (!fresh()) return nullptr;
    for (const Cell& c : cells_)   // the strip of a held choice covers the rows
        if (held() && m.x >= c.l && m.x < c.r && m.y >= c.t && m.y < c.b) return nullptr;
    for (const Tip& t : tips_)
        if (m.x >= t.l && m.x < t.r && m.y >= t.t && m.y < t.b) {
            if (box) box[0] = t.l, box[1] = t.t, box[2] = t.r, box[3] = t.b;
            return t.text.c_str();
        }
    return nullptr;
}

void PanelRows::hold_area(float l, float t, float r, float b, std::function<void()> click, std::vector<int> choices,
                          std::function<void(int)> pick, const char* name) {
    if (quiet) return;
    if (record) shown_.push_back({l, t, r, b, name, true, kind});
    holds_.push_back({l, t, r, b, std::move(click), std::move(choices), std::move(pick)});
}

float PanelRows::hold_text(float x, float y, const std::string& text, std::function<void()> click, std::vector<int> choices,
                           std::function<void(int)> pick) {
    const std::string shown = ui_clickable(text);   // a choice: in brackets
    const float w = shown.size() * cw, t = y - ch / 2;
    const bool over = hover(x - 2, y - band / 2, x + w + 2, y + band / 2) || (pressed_ && hold_.l == x - 2 && hold_.t == y - band / 2);
    if (!quiet) edit_draw_text(over ? LIT : FONT, x, t, shown.c_str(), STEP);
    hold_area(x - 2, y - band / 2, x + w + 2, y + band / 2, std::move(click), std::move(choices), std::move(pick), text.c_str());
    return x + w + cw;
}

bool PanelRows::press(POINT m) {
    for (const Hold& h : holds_)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) {
            hold_ = h;
            pressed_ = true;
            since_ = GetTickCount();
            cells_.clear();
            hold_pages_ = TypePages();
            hold_per_ = 0;
            arrow_ = 0;
            return true;
        }
    return false;
}

bool PanelRows::held() const { return pressed_ && GetTickCount() - since_ >= HOLD_MS; }

bool PanelRows::release(POINT m) {
    if (!pressed_) return false;
    const bool long_press = held();
    pressed_ = false;
    const Hold h = hold_;   // the act may change the rows
    if (!long_press) {
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b && h.click) h.click();
    } else {
        for (const Cell& c : cells_)
            if (m.x >= c.l && m.x < c.r && m.y >= c.t && m.y < c.b && h.pick) {
                h.pick(c.vid);
                break;
            }
    }
    cells_.clear();
    return true;
}

namespace {
constexpr int VID_PREVIOUS = 475, VID_NEXT = 476;   // the palette's arrows (editor_panel.cpp), 63 x 22
constexpr float BAND = 24;
constexpr unsigned ARROW_TURN_MS = 500;            // the pointer resting on an arrow turns a page this often
}

int PanelRows::draw_hold(float size, float left, float right, const std::function<void(int, float, float, bool)>& icon) {
    if (!held() || hold_.choices.empty()) return 0;
    const int n = static_cast<int>(hold_.choices.size());
    const int per_row = (std::max)(1, (std::min)(n, static_cast<int>((right - left) / size)));
    const bool paged = (n + per_row - 1) / per_row > HOLD_ROWS;   // more than the rows hold: pages (582)
    hold_per_ = paged ? per_row * HOLD_ROWS : 0;
    const int per = paged ? hold_per_ : n;
    hold_pages_.clamp(n, per);
    const int first = hold_pages_.first(per), shown = (std::min)(per, n - first);
    const int rows = paged ? HOLD_ROWS : (n + per_row - 1) / per_row;
    float l = hold_.l;
    if (l + per_row * size > right) l = right - per_row * size;
    if (l < left) l = left;
    const float b = hold_.t - 4, t = b - rows * size, top = paged ? t - BAND : t;
    edit_fill(l - 3, top - 3, l + per_row * size + 3, b + 3, 0xe0202010);
    strip_[0] = l - 3, strip_[1] = top - 3, strip_[2] = l + per_row * size + 3, strip_[3] = b + 3;
    if (paged) {   // the band of every list of types at its right end, "<<< 1-18 OF 32 >>>" (type_list.h, 639)
        const float cy = t - BAND / 2, r = l + per_row * size, half = LIST_ARROW_W / 2;
        const bool previous = hold_pages_.previous(n, per), next = hold_pages_.next(n, per);
        const std::string mark = type_list_mark(hold_pages_, n, per);
        const ListBand pages = list_band(r, static_cast<float>(mark.size()) * cw);
        if (previous) edit_draw_picture(VID_PREVIOUS, 0, pages.previous, cy, STEP + 2);
        if (next) edit_draw_picture(VID_NEXT, 0, pages.next, cy, STEP + 2);
        edit_draw_text(FONT, pages.mark, cy - ch / 2, mark.c_str(), STEP + 3);
        const int on = previous && hover(pages.previous - half, t - BAND, pages.previous + half, t)   ? -1
                       : next && hover(pages.next - half, t - BAND, pages.next + half, t)             ? 1
                                                                                                    : 0;
        const unsigned now = GetTickCount();
        if (on != arrow_) arrow_ = on, arrow_since_ = now;
        else if (on && now - arrow_since_ >= ARROW_TURN_MS) {
            hold_pages_.turn(on, n, per);
            arrow_since_ = now;
        }
    }
    cells_.clear();
    int under = 0;
    for (int c = 0; c < shown; ++c) {
        const int i = first + c;
        const float cl = l + (c % per_row) * size, ct = t + (c / per_row) * size;
        const bool lit = hover(cl, ct, cl + size, ct + size);
        if (lit) under = hold_.choices[i];
        icon(hold_.choices[i], cl + size / 2, ct + size / 2, lit);
        cells_.push_back({cl, ct, cl + size, ct + size, hold_.choices[i]});
    }
    return under;
}

bool PanelRows::hold_wheel(POINT m, int by) {
    if (!held() || !hold_per_ || m.x < strip_[0] || m.x >= strip_[2] || m.y < strip_[1] || m.y >= strip_[3]) return false;
    hold_pages_.turn(by, static_cast<int>(hold_.choices.size()), hold_per_);
    return true;
}

bool PanelRows::hover(float l, float t, float r, float b) const {
    return mouse_.x >= l && mouse_.x < r && mouse_.y >= t && mouse_.y < b;
}

float PanelRows::put(float x, float y, const std::string& text, bool current, std::function<void()> act) {
    // a choice in brackets (ui_clickable), its underline under its words; the test log keeps its words
    const std::string shown = act ? ui_clickable(text) : text;
    const float w = shown.size() * cw, t = y - ch / 2, inner = shown.size() > text.size() ? cw : 0;
    const bool over = act && hover(x - 2, y - band / 2, x + w + 2, y + band / 2);
    if (quiet) return x + w + cw;
    edit_draw_text(current || over ? LIT : FONT, x, t, shown.c_str(), STEP);
    if (current && act) edit_fill(x + inner, t + ch, x + w - inner, t + ch + 2, 0xe0f0e080);
    if (record) shown_.push_back({x, t, x + w, t + ch, text, act != nullptr, kind});
    if (act) items_.push_back({x - 2, y - band / 2, x + w + 2, y + band / 2, std::move(act)});
    return x + w + cw;
}

float PanelRows::number(float x, float y, const std::string& shown, std::function<void(int)> by, const NumberInput& in) {
    x = put(x, y, "-", false, [by] { by(-1); });
    if (!in || quiet) {
        x = put(x, y, shown);
    } else {   // a typable number: lit under the mouse and while its input is open, a click opens it (changes.md 479)
        const std::string id = std::to_string(reinterpret_cast<uintptr_t>(this)) + ":" + (in.name ? in.name : "");
        const bool open = number_field::here(id, in);
        const std::string text = open ? number_field::text(shown.size()) : shown;
        const float l = x - 2, t = y - band / 2, r = x + text.size() * cw + 2, b = y + band / 2;
        tip(l, t, r, b, ui_text("TipNumberType", "A click types a number: Enter takes it, Esc leaves it"), true);
        area(l, t, r, b, [id, in] { number_field::start(id, in); }, shown.c_str());
        x = put(x, y, text, open || hover(l, t, r, b));
    }
    return put(x, y, "+", false, [by] { by(1); });
}

// ---- a number typed in place (editor_rows.h NumberInput) ----

// editor_edit.cpp
bool edit_ctrl_down();
bool edit_alt_down();
void edit_message_by(const std::function<std::string()>& build);   // the status line's message, built in the pack's and in English

namespace number_field {
namespace {
constexpr size_t MOST_DIGITS = 5;
bool g_open = false;
std::string g_id, g_typed;
NumberInput g_in;
bool g_replace = false;    // nothing typed yet: the first character replaces the number
bool g_key_down = false;   // a key went down while it was open: its character is typed (Mission settings' g_key_down)
bool g_eat_char = false;   // the character of a key the input took (Enter, Esc) after it closed
bool g_eat_rbutton = false;
bool g_seen = true;   // its row drawn since the last frame's end (number_field::frame)
int g_missed = 0;     // frames ended without it

std::string shown(int v, bool time) { return time ? ui_printf("%d:%02d", v / 60, v % 60) : std::to_string(v); }

void close() {
    g_open = false;
    g_typed.clear();
    g_in = NumberInput{};
}

void leave() {
    if (!g_open) return;
    patch::log("edit: number field %s left", g_id.c_str());
    close();
}

// The number typed: digits, a time's m:ss; false when there is none.
bool parse(const std::string& s, bool time, int& v) {
    const size_t colon = time ? s.find(':') : std::string::npos;
    const std::string a = colon == std::string::npos ? s : s.substr(0, colon), b = colon == std::string::npos ? "" : s.substr(colon + 1);
    if ((a.empty() || a == "-") && b.empty()) return false;   // nothing, or a minus alone
    v = (a.empty() ? 0 : std::atoi(a.c_str())) * (colon == std::string::npos ? 1 : 60) + (b.empty() ? 0 : std::atoi(b.c_str()));
    return true;
}

void take() {
    if (!g_open) return;
    const NumberInput in = g_in;
    const std::string typed = g_typed, id = g_id;
    const bool replace = g_replace;
    close();
    int v = 0;
    if (replace || !parse(typed, in.time, v)) {   // nothing typed: the number stays, no step
        patch::log("edit: number field %s: nothing typed", id.c_str());
        return;
    }
    const int to = (std::max)(in.min, (std::min)(in.max, v));
    patch::log("edit: number field %s: \"%s\" typed, %d taken (%d-%d)", id.c_str(), typed.c_str(), to, in.min, in.max);
    if (to != in.value) in.set(to);   // the row's own setter: one step of the history, as its + is
    if (to != v) {
        const std::string t = shown(v, in.time), held = shown(to, in.time);
        edit_message_by([&] {
            return to > v ? ui_printf(ui_format("MsgNumberLow", "%s typed - the least this row holds is %s"), t.c_str(), held.c_str())
                          : ui_printf(ui_format("MsgNumberHigh", "%s typed - the most this row holds is %s"), t.c_str(), held.c_str());
        });
    }
}
}  // namespace

void start(const std::string& id, const NumberInput& in) {
    take();   // another one open: taken first
    g_open = true;
    g_id = id;
    g_in = in;
    g_typed = shown(in.value, in.time);
    g_replace = true;
    g_key_down = false;   // the click that opened it types nothing
    g_seen = true;
    g_missed = 0;
    patch::log("edit: number field %s open at %s", id.c_str(), g_typed.c_str());
}

bool open() { return g_open; }

void drop() {
    if (!g_open) return;
    patch::log("edit: number field %s left - the level goes", g_id.c_str());
    close();
    g_key_down = false;
}

void frame() {
    if (!g_open) return;
    g_missed = g_seen ? 0 : g_missed + 1;
    g_seen = false;
    if (g_missed >= 2) {   // its row is no longer drawn: nothing taken
        patch::log("edit: number field %s closed - its row is gone", g_id.c_str());
        close();
    }
}

bool here(const std::string& id, const NumberInput& in) {
    if (!open() || id != g_id) return false;
    g_in = in;
    if (g_replace) g_typed = shown(in.value, in.time);   // nothing typed yet: the number as it is now (the click that
                                                         // opened it may have come with the last frame's)
    g_seen = true;
    return true;
}

std::string text(size_t width) {
    std::string s = g_typed + (GetTickCount() / 400 % 2 ? " " : "_");
    if (s.size() < width) s.resize(width, ' ');
    return s;
}

bool message(UINT m, WPARAM w) {
    if ((m == WM_CHAR || m == WM_SYSCHAR) && g_eat_char) {   // the character of a key the input took (Enter, Esc, Alt+digit)
        g_eat_char = false;
        return true;
    }
    if (m == WM_RBUTTONUP && g_eat_rbutton) {
        g_eat_rbutton = false;
        return true;
    }
    if (!open()) return false;
    switch (m) {
    case WM_LBUTTONDOWN:   // a click elsewhere takes it, and then does what it does there
        take();
        return false;
    case WM_RBUTTONDOWN:
        leave();
        g_eat_rbutton = true;
        return true;
    case WM_SYSKEYDOWN:   // Alt+digit, Alt+Shift+digit (the palette's favourites, changes.md 492) wait: the input
        if (w >= '1' && w <= '9') {   // keeps its focus and its text, nothing is picked or filled - Enter or Esc ends it
            g_eat_char = true;
            return true;
        }
        return false;
    case WM_KEYDOWN:
        if (w == VK_SHIFT || w == VK_CONTROL || w == VK_MENU) return false;   // their state is kept as ever
        if (edit_alt_down() && !edit_ctrl_down() && w >= '1' && w <= '9') {   // the same with Alt as the tests hold it
            g_eat_char = true;
            return true;
        }
        if (edit_ctrl_down()) {   // Ctrl+Z and the like are the editor's, never typed: the input left first
            leave();
            return false;
        }
        g_key_down = true;
        if (w == VK_RETURN || w == VK_ESCAPE) {
            g_key_down = false;
            g_eat_char = true;
            if (w == VK_RETURN) take();
            else leave();
        } else if (w == VK_BACK) {
            g_key_down = false;
            g_eat_char = true;
            if (g_replace) g_typed.clear();
            else if (!g_typed.empty()) g_typed.pop_back();
            g_replace = false;
        }
        return true;
    case WM_KEYUP:
        return w != VK_SHIFT && w != VK_CONTROL && w != VK_MENU;
    case WM_CHAR: {
        if (!g_key_down) return true;   // its key went down elsewhere (before the input opened)
        g_key_down = false;
        if (edit_ctrl_down()) return true;
        // a minus first where the row goes below 0 (a kind's colour channel, a bridge's height: changes.md 589)
        const bool digit = w >= '0' && w <= '9', colon = w == ':' && g_in.time, minus = w == '-' && g_in.min < 0;
        if (!digit && !colon && !minus) return true;
        if (g_replace) g_typed.clear();
        g_replace = false;
        if (minus && !g_typed.empty()) return true;   // only before the digits
        const size_t digits = static_cast<size_t>(std::count_if(g_typed.begin(), g_typed.end(), [](char c) { return c >= '0' && c <= '9'; }));
        if (colon && g_typed.find(':') != std::string::npos) return true;   // one colon
        // at most 5 digits, or one more than the row's highest has (MONEY's 999999: a 7th digit typed is held to it
        // with the message, changes.md 589)
        size_t most = MOST_DIGITS;
        if (g_in.max != INT_MAX) most = (std::max)(most, std::to_string(g_in.max).size() + 1);
        if (digit && digits >= most) return true;
        g_typed += static_cast<char>(w);
        return true;
    }
    default:
        return false;
    }
}
}  // namespace number_field

void PanelRows::area(float l, float t, float r, float b, std::function<void()> act, const char* name) {
    if (quiet) return;
    if (record) shown_.push_back({l, t, r, b, name, true, kind});
    items_.push_back({l, t, r, b, std::move(act)});
}

bool PanelRows::click(POINT m) {
    for (const Item& i : items_)
        if (m.x >= i.l && m.x < i.r && m.y >= i.t && m.y < i.b) {
            const std::function<void()> act = i.act;   // the act may change the items
            act();
            return true;
        }
    return false;
}

// ---- the cars of a train (editor_rows.h TrainCars) ----

namespace {
constexpr int VID_ICONS = 944, VID_FRAME = 456;   // the palette's icons, the lit frame round one
constexpr float ICON = 41;
// The units the click-and-hold strip offers: the game's factory units in their order (F1 ... ])., then the mods' cars (mods.cpp)
const std::vector<int>& hold_units() {
    static const std::vector<int> units = [] {
        std::vector<int> u = {5, 10, 20, 25, 80, 85, 45, 30, 35, 82, 97, 90, 75, 62};
        for (int car : mods_cars()) u.push_back(car);
        return u;
    }();
    return units;
}
}  // namespace

float draw_train_cars(PanelRows& rows, float left, float label, float right, float y, const TrainCars& t) {
    constexpr float ROW = PanelRows::ROW;
    const float cw = rows.cw;
    const int n = static_cast<int>(t.cars.size());
    int& car = *t.car;      // the panel's own (a global: the rows' acts keep it)
    int& first = *t.first;
    if (car >= n) car = -1;
    const auto change = t.change;
    const size_t max_cars = t.max_cars;
    rows.tip(left - 4, y - ROW / 2, right, y + 2 * ROW + ROW / 2,
             ui_text("TipArrCars", "Cars: the train in its order - on the left for the whole train, on the right for the car picked (a click "
                                   "on its icon)"));
    // what a control does: its own tip, over the rows' one (first)
    auto tip = [&rows](float l, float tt, float r, float b, const std::string& text) { rows.tip(l, tt, r, b, text, true); };
    auto text_tip = [&](float x, float ty, const char* text, const std::string& what) {
        tip(x - 2, ty - ROW / 2, x + (std::strlen(text) + UI_CLICKABLE_EXTRA) * cw + 2, ty + ROW / 2, what);
    };

    // the left column: the whole train
    const char* cars_label = ui_text("ArrCars", "CARS:");
    const char* add = ui_text("ArrAddCar", "+ CAR");
    const char* templates = ui_text("ArrTemplates", "TEMPLATE...");
    rows.put(left, y, cars_label);
    if (static_cast<size_t>(n) < max_cars) {   // a click opens the Vehicles palette; held, the units' strip adds the one let go on
        text_tip(left, y + ROW, add, ui_text("TipCarAdd", "Adds a car at the train's end: the Vehicles palette; held, the units - let go on one"));
        const auto palette = t.palette;
        rows.hold_text(left, y + ROW, add, [palette] { palette(-1); }, hold_units(), [change, max_cars](int v) {
            change([v, max_cars](std::vector<int>& c) {
                if (c.size() < max_cars) c.push_back(v);
            });
        });
    }
    text_tip(left, y + 2 * ROW, templates, ui_text("TipCarTemplate", "Puts an authors' train in place of this one (a list by name)"));
    rows.put(left, y + 2 * ROW, templates, false, t.templates);
    // CARS: and, for a train longer than the icons' room, its [<] [>] after it (the maintainer's report of 2026-12-09:
    // at the strip's two ends they took the room of two icons, so a picked car left two of five in view); the two
    // half a character apart, so their click areas (2 px past the text) do not meet, and the icons half a character
    // after the column - four icons in every language
    const float arrow = 1 + UI_CLICKABLE_EXTRA, scroll_chars = 2 * arrow + 0.5f;
    float widest = std::strlen(cars_label) + 1 + scroll_chars;
    for (const char* k : {add, templates}) widest = (std::max)(widest, static_cast<float>(std::strlen(k) + UI_CLICKABLE_EXTRA));
    const float strip_l = (std::max)(left + label, left + (widest + 0.5f) * cw);

    // the right column: the car picked - its room is kept with none picked too, so nothing moves on a click
    const char* after = ui_text("ArrAddAfter", "+ AFTER");
    const char* remove = ui_text("ArrRemoveCar", "REMOVE");
    size_t column = 2 * (1 + UI_CLICKABLE_EXTRA) + 2 + 2;   // [<] nn [>]
    for (const char* k : {after, remove}) column = (std::max)(column, std::strlen(k) + UI_CLICKABLE_EXTRA);
    const float rx = right - column * cw;
    if (car >= 0) {
        const auto move = [&](int by) {
            return [change, by, &car] {
                change([by, &car](std::vector<int>& c) {
                    const int to = car + by;
                    if (car < 0 || to < 0 || to >= static_cast<int>(c.size())) return;
                    std::swap(c[car], c[to]);
                    car = to;
                });
            };
        };
        float x = rows.put(rx, y, "<", false, move(-1));
        x = rows.put(x, y, std::to_string(car + 1));
        const float move_r = rows.put(x, y, ">", false, move(1)) - cw;
        tip(rx - 2, y - ROW / 2, move_r + 2, y + ROW / 2,
            ui_printf(ui_format("TipCarMove", "Moves car %d one place: < towards the train's front, > towards its end"), car + 1));
        if (static_cast<size_t>(n) < max_cars) {
            text_tip(rx, y + ROW, after,
                     ui_printf(ui_format("TipCarAddAfter", "Adds a car right after car %d: the Vehicles palette; held, the units - let go on "
                                                           "one"),
                               car + 1));
            const auto palette = t.palette;
            const int at = car + 1;
            rows.hold_text(rx, y + ROW, after, [palette, at] { palette(at); }, hold_units(), [change, max_cars, at, &car](int v) {
                change([v, max_cars, at, &car](std::vector<int>& c) {
                    if (c.size() >= max_cars || at > static_cast<int>(c.size())) return;
                    c.insert(c.begin() + at, v);
                    car = at;   // the new one picked: the next one goes after it
                });
            });
        }
        if (n > 1) {   // a train keeps one car at least
            text_tip(rx, y + 2 * ROW, remove, ui_printf(ui_format("TipCarRemove", "Takes car %d out of the train"), car + 1));
            rows.put(rx, y + 2 * ROW, remove, false, [change, &car] {
                change([&car](std::vector<int>& c) {
                    if (car >= 0 && car < static_cast<int>(c.size()) && c.size() > 1) c.erase(c.begin() + car);
                });
                car = -1;
            });
        }
    }

    // the icons between the two columns, as many as their room takes (four in every language: the room is 164-180 px,
    // an icon 41); a longer train scrolls with the [<] [>] after CARS:, the picked car always in view
    const float room = rx - cw / 2 - strip_l;
    const int shown = (std::max)(1, static_cast<int>(room / ICON));
    const bool scrolled = n > shown;
    // the first one shown: from lo to hi, which keep the picked car in view
    const int last = (std::max)(0, n - shown);
    const int lo = car >= 0 ? (std::max)(0, car - shown + 1) : 0, hi = car >= 0 ? (std::min)(car, last) : last;
    first = (std::max)(lo, (std::min)(first, hi));
    const float cy = y + ROW;   // the icons' middle
    float x = strip_l;
    if (scrolled) {   // an arrow that can go no further that way is a plain mark in its place
        const std::string scroll_tip =
            ui_printf(ui_format("TipCarsScroll", "The train's other cars: %d to %d of %d are shown"), first + 1, (std::min)(n, first + shown), n);
        float sx = left + (std::strlen(cars_label) + 1) * cw;
        const float sl = sx;
        for (int way : {-1, 1}) {
            const char* mark = way < 0 ? "<" : ">";
            const bool can = way < 0 ? first > lo : first < hi;
            if (can) rows.put(sx, y, mark, false, [&first, way, lo, hi] { first = (std::max)(lo, (std::min)(hi, first + way)); });
            else rows.put(sx + cw, y, mark);   // "<" where "[<]" stands, a bracket's room on each side
            sx += (arrow + 0.5f) * cw;
        }
        tip(sl - 2, y - ROW / 2, sx - cw / 2 + 2, y + ROW / 2, scroll_tip);
    }
    for (int i = first; i < n && i < first + shown; ++i) {
        const float cx = x + ICON / 2;
        if (!palette_draw_icon(t.cars[i], cx, cy, PanelRows::STEP - 1)) rows.put(x + 4, cy, std::to_string(t.cars[i]));
        if (i == car || rows.hover(x, cy - ICON / 2, x + ICON, cy + ICON / 2)) edit_draw_picture(VID_FRAME, 0, cx, cy, PanelRows::STEP);
        const char* name = object_name(t.cars[i]);
        tip(x, cy - ICON / 2, x + ICON, cy + ICON / 2,
            ui_printf(ui_format("TipCarIcon", "Car %d of %d: %s (VID %d) - a click picks it (again: none); held, the units - let go on one "
                                              "to put it here"),
                      i + 1, n, name ? name : "?", t.cars[i]));
        rows.hold_area(x, cy - ICON / 2, x + ICON, cy + ICON / 2, [i, &car] { car = car == i ? -1 : i; },   // picked, or none again
                       hold_units(), [change, i](int v) {   // held: swapped for the unit let go on
                           change([i, v](std::vector<int>& c) {
                               if (i < static_cast<int>(c.size())) c[i] = v;
                           });
                       }, (std::string(t.name) + " " + std::to_string(i + 1)).c_str());
        x += ICON;
    }
    return y + 3 * ROW;
}
