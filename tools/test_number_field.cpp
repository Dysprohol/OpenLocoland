// Tests of the typed number's input (src/LocoFix/editor_rows.cpp, number_field) without the game: what it does
// with its row's setter when the level goes (changes.md 612). editor_rows.cpp is compiled in, the game's drawing
// and texts stubbed below. Built and run by tools/test_number_field.py.
#include "../src/LocoFix/editor_rows.cpp"

#include <cstdarg>
#include <cstdio>

// ---- the game's side, stubbed: nothing here is under test ----
void edit_draw_picture(int, int, float, float, int) {}
float edit_draw_text(int, float x, float, const char*, int) { return x; }
bool edit_font_size(int, float& w, float& h) {
    w = 8, h = 13;
    return true;
}
void edit_fill(float, float, float, float, uint32_t) {}
int palette_icon(int) { return -1; }
bool palette_draw_icon(int, float, float, int) { return false; }
const char* object_name(int) { return ""; }
bool edit_ctrl_down() { return false; }
bool edit_alt_down() { return false; }
void edit_message_by(const std::function<std::string()>&) {}
const char* ui_text(const char*, const char* english) { return english; }
const char* ui_format(const char*, const char* english) { return english; }
std::string ui_printf(const char*, ...) { return ""; }
std::string ui_clickable(const std::string& text) { return text; }
std::vector<int> mods_cars() { return {}; }
namespace patch {
void log(const char* format, ...) {
    va_list a;
    va_start(a, format);
    std::printf("     log: ");
    std::vprintf(format, a);
    std::printf("\n");
    va_end(a);
}
}  // namespace patch

namespace {

int g_failed = 0, g_passed = 0;

void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    (ok ? g_passed : g_failed)++;
}

// What a row's setter of an object's panel does: writes into the object it was made for (an object's LIFE row
// holds the object). `alive` stands for the level's object: false once the level let it go.
struct Object {
    bool alive = true;
    int life = 100;
};
int g_calls = 0, g_written_dead = 0;

NumberInput life_row(Object* o) {
    return {"life", o->life, 10, 100, false, [o](int v) {
                ++g_calls;
                if (!o->alive) ++g_written_dead;   // in the game: the freed object written (612: the game ended)
                o->life = v;
            }};
}

void type(const char* digits) {
    for (const char* c = digits; *c; ++c) {
        number_field::message(WM_KEYDOWN, static_cast<WPARAM>(*c));
        number_field::message(WM_CHAR, static_cast<WPARAM>(*c));
    }
}

// Enter as a real key comes: its press, then its character (which the input eats)
bool enter() {
    const bool took = number_field::message(WM_KEYDOWN, VK_RETURN);
    number_field::message(WM_CHAR, '\r');
    return took;
}

void reset() {
    number_field::drop();
    g_calls = g_written_dead = 0;
}

void tests() {
    {   // the input as ever: typed, Enter takes it - one call of the row's setter
        reset();
        Object o;
        number_field::start("ctx:LIFE::1", life_row(&o));
        type("50");
        enter();
        check(!number_field::open() && g_calls == 1 && o.life == 50, "typed 50, Enter: the row's setter once, 50 taken");
    }
    {   // 612: a load with the input open - the level goes (edit_reset), an Enter that waited in the queue comes after
        reset();
        Object o;
        number_field::start("ctx:LIFE::1", life_row(&o));
        type("50");
        number_field::drop();   // edit_reset: the level goes
        o.alive = false;
        const bool took = enter();
        check(!number_field::open() && g_calls == 0 && g_written_dead == 0 && !took,
              "the level goes with the input open: closed, an Enter after it writes nothing");
    }
    {   // the same with a click (WM_LBUTTONDOWN takes an open input before the click acts)
        reset();
        Object o;
        number_field::start("ctx:LIFE::1", life_row(&o));
        type("70");
        number_field::drop();
        o.alive = false;
        number_field::message(WM_LBUTTONDOWN, 0);
        check(g_calls == 0 && g_written_dead == 0, "the level goes with the input open: a click after it writes nothing");
    }
    {   // a command that leaves the level as it is (the game's screenshot, 40023, which the tests post after every
        // step) goes by: the input stays open with its digits - the level's own go through edit_reset (drop)
        reset();
        Object o;
        number_field::start("ctx:LIFE::1", life_row(&o));
        type("30");
        const bool took = number_field::message(WM_COMMAND, 40023);
        const bool still = number_field::open();
        enter();
        check(!took && still && g_calls == 1 && o.life == 30, "a screenshot's command with the input open: it stays, 30 taken");
    }
    {   // drop() with nothing open, twice: nothing happens
        reset();
        number_field::drop();
        number_field::drop();
        check(!number_field::open() && g_calls == 0, "drop with no input open: nothing");
    }
    {   // the input opened again after a drop works as ever
        reset();
        Object o;
        number_field::start("ctx:LIFE::1", life_row(&o));
        type("40");
        enter();
        check(g_calls == 1 && o.life == 40, "opened again after a drop: typed 40, taken");
    }
}

}  // namespace

int main() {
    tests();
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
