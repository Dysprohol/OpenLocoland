// Mouse_HandleMessage's WM_NCHITTEST: the cursor position read with its sign (F13), and no
// read of the cursor before it exists (F43).
//
// The engine takes the mouse position from WM_NCHITTEST, whose lParam holds the cursor in
// screen coordinates as two signed 16-bit numbers. Mouse_HandleMessage (0x417a10) splits it
// with `and ecx,0xffff` and `shr eax,0x10` - unsigned - and subtracts the top-left corner
// of the game area (GetWindowRect, the game area since LocoFix window.cpp). Screen
// coordinates are negative on a monitor left of or above the primary one, and Windows puts
// a minimised window at -32000: there x = -31488 is read as 34048 and the game area x comes
// out as 65536 + 512, which the clamp to the view turns into its right or bottom edge. The
// game then scrolls the map toward that edge, sees the HUD bar under the cursor (VID 450)
// and so no unit: a click selects nothing and a right click gives no order. LocoFix test
// mode met it whenever the test window was minimised.
//
// Sign extension instead, with instructions of the same length: `movsx ecx,cx` + 3 nops
// for the x, `sar eax,0x10` for the y (GET_X_LPARAM / GET_Y_LPARAM). Positive coordinates
// give the same numbers as before.
//
// The same message then moves the cursor sprite to the mouse's map position:
// `Object_MoveTo(g_cursor, worldX, worldY, g_cursor->z)` at 0x417b56, with no check of
// g_cursor. World_Construct (0x419880) shows the window, then sets up the graphics, the sound
// and the objects (Objects_Load), and makes the cursor only after them (right before
// Cursor_Show); the window may be active meanwhile, and a WM_NCHITTEST then - the system's
// cursor over the window as it comes up - reads z through
// the null pointer (`fld [ecx+0x38]` at 0x417b57, an access violation reading 0x38). Neither
// World_HandleMessage nor GameWindow_WndProc catches anything (their C++ frames have no try
// blocks); the system's callback dispatcher swallowed it (Wine: "ignoring exception", three
// times a start), and an emulator that does not turn the fault into an exception hung there.
// On Windows the window got no hit test that early in the test rig. The engine guards
// g_cursor elsewhere (World_HandleMessage's WM_ACTIVATEAPP). Here the call goes to
// cursor_follow, which moves the cursor the same way when there is one and does nothing
// when there is none; the rest of the message (the mouse state, the answer) is the
// engine's, as before.
#include "patch.h"

namespace {

constexpr uintptr_t X_PART = 0x417a77;   // and ecx,0xffff
constexpr uintptr_t Y_PART = 0x417a8f;   // shr eax,0x10

constexpr uintptr_t CURSOR_MOVE = 0x417b56;   // push ecx; fld [ecx+0x38]; fstp [esp]; push edx; push eax; call Object_MoveTo
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;
constexpr uintptr_t G_CURSOR = 0x4a9d44;
constexpr int OBJECT_Z = 0x38;

using MoveTo_t = void(__fastcall*)(void* object, void* edx, float x, float y, float z);

LONG g_skipped = 0;   // messages that came before the cursor existed (the original read through null)

void __stdcall cursor_follow(float x, float y) {
    auto* cursor = *reinterpret_cast<uint8_t**>(G_CURSOR);
    if (!cursor) {
        if (InterlockedIncrement(&g_skipped) <= 4)
            patch::log("mouse: WM_NCHITTEST before the cursor exists (%ld) - not moved", g_skipped);
        return;
    }
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(cursor, nullptr, x, y, *reinterpret_cast<float*>(cursor + OBJECT_Z));
}

void install_cursor_guard() {
    const uint8_t expected[] = {0x51, 0xD9, 0x41, 0x38, 0xD9, 0x1C, 0x24, 0x52, 0x50, 0xE8, 0xDC, 0xEA, 0x02, 0x00};
    static_assert(0x417b5f + 5 + 0x0002eadc == OBJECT_MOVE_TO, "the call's target");
    if (!patch::check(CURSOR_MOVE, expected, sizeof expected)) {
        patch::log("skipped the cursor guard @ %08X: unexpected bytes", static_cast<unsigned>(CURSOR_MOVE));
        return;
    }
    const uint8_t push_y_x[] = {0x52, 0x50};   // push edx (y); push eax (x) - cursor_follow pops both
    patch::write_call(CURSOR_MOVE, push_y_x, sizeof push_y_x, reinterpret_cast<void*>(&cursor_follow), sizeof expected);
}

// The game coming back to the front (594). While it is inactive (World flags 0x8 clear) World_HandleMessage gives the
// mouse no message at all (0x41c388), WM_NCHITTEST - the only one that moves Mouse.screenX/Y and the map point - too.
// When a click's hit test comes before WM_ACTIVATEAPP TRUE, the game drops it and takes the press at the cursor's place
// from before the switch: the first click after coming back lands there (a line of the build mode's box other than
// the one clicked, or nothing; the maintainer's report of 2026-12-22). That order was made in a test (test.cpp's
// LOCOFIX_TEST_FOCUS); a real click into the game's window on the test rig came after the activation's messages and
// took the clicked place without this - which case the maintainer met is not known. So
// once World_HandleMessage has made the game active again: the buttons' held bits cleared - a release while the game
// was inactive never reached it (DialogScope in editor.cpp does the same after a dialog); a press that brought the
// game back comes after this and sets them again - and the cursor's real place sent as a hit test of its own, through
// the whole window procedure chain (test mode's virtual cursor, the screen scaling's and the full screen's mapping),
// as every hit test goes.
constexpr uintptr_t WORLD_HANDLE_MESSAGE = 0x41c360;
constexpr size_t WORLD_FLAGS = 4, WORLD_MOUSE_BUTTONS = 0x230, WORLD_MOUSE_SCREEN = 0x240;
constexpr uint32_t WORLD_ACTIVE = 0x8, BUTTONS_HELD = 0x20 | 0x40;
using WorldMessage_t = int(__fastcall*)(uint8_t* world, void* edx, HWND window, UINT m, WPARAM w, LPARAM l);
WorldMessage_t g_world_message = nullptr;

int __fastcall world_message(uint8_t* world, void* edx, HWND window, UINT m, WPARAM w, LPARAM l) {
    const bool was_active = (*reinterpret_cast<uint32_t*>(world + WORLD_FLAGS) & WORLD_ACTIVE) != 0;
    const int r = g_world_message(world, edx, window, m, w, l);
    if (m != WM_ACTIVATEAPP || !w || was_active || !(*reinterpret_cast<uint32_t*>(world + WORLD_FLAGS) & WORLD_ACTIVE)) return r;
    const float* at = reinterpret_cast<const float*>(world + WORLD_MOUSE_SCREEN);
    const float was_x = at[0], was_y = at[1];
    const uint32_t buttons = *reinterpret_cast<uint32_t*>(world + WORLD_MOUSE_BUTTONS);
    *reinterpret_cast<uint32_t*>(world + WORLD_MOUSE_BUTTONS) &= ~BUTTONS_HELD;
    POINT c = {};
    const bool real = GetCursorPos(&c) != FALSE;   // LocoFix's own import: the real cursor (fails on a locked desktop)
    if (!real) {                                   // else where the last message found it
        const DWORD p = GetMessagePos();
        c = {static_cast<short>(LOWORD(p)), static_cast<short>(HIWORD(p))};
    }
    if (window) SendMessageA(window, WM_NCHITTEST, 0, MAKELPARAM(c.x, c.y));
    static int told = 0;
    if (told++ < 20)
        patch::log("mouse: the game active again (%s) - the cursor %.0f,%.0f -> %.0f,%.0f of the screen, buttons 0x%x",
                   !window ? "no window, no hit test" : real ? "the cursor's place" : "the last message's place",
                   was_x, was_y, at[0], at[1], static_cast<unsigned>(buttons));
    return r;
}

void install_activate_mouse() {
    const uint8_t expected[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};   // mov eax,fs:[0]
    g_world_message = reinterpret_cast<WorldMessage_t>(patch::hook(WORLD_HANDLE_MESSAGE, expected, sizeof expected,
                                                                   reinterpret_cast<void*>(&world_message), "World_HandleMessage"));
}

}  // namespace

void install_mouse_coords() {
    install_cursor_guard();
    install_activate_mouse();
    const uint8_t x_expected[] = {0x81, 0xE1, 0xFF, 0xFF, 0x00, 0x00};
    const uint8_t y_expected[] = {0xC1, 0xE8, 0x10};
    if (!patch::check(X_PART, x_expected, sizeof x_expected) ||
        !patch::check(Y_PART, y_expected, sizeof y_expected)) {
        patch::log("skipped signed mouse coordinates @ %08X: unexpected bytes",
                   static_cast<unsigned>(X_PART));
        return;
    }
    const uint8_t x_fixed[] = {0x0F, 0xBF, 0xC9, 0x90, 0x90, 0x90};   // movsx ecx,cx
    const uint8_t y_fixed[] = {0xC1, 0xF8, 0x10};                     // sar eax,0x10
    patch::write(X_PART, x_fixed, sizeof x_fixed);
    patch::write(Y_PART, y_fixed, sizeof y_fixed);
}
