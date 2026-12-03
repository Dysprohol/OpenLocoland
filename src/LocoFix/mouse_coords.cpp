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

}  // namespace

void install_mouse_coords() {
    install_cursor_guard();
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
