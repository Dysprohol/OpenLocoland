// LocoFixDraw in full screen: the game's window over its whole monitor, the mode's picture scaled into it keeping its
// proportions, and the mouse mapped back to the mode's pixels - what dgVoodoo does with FullscreenAttributes = fake
// and ScalingMode = stretched_ar (build.md "Graphics and dgVoodoo").
//
// The engine asks for exclusive full screen (SetCooperativeLevel with DDSCL_FULLSCREEN, SetDisplayMode, a flip
// chain). The screen's own mode is never changed: at SetDisplayMode the window becomes a popup of its monitor's size,
// in front but not topmost, so the editor's dialogs and Alt+Tab work as with any window and nothing is ever lost. Each
// Flip shows the back buffer (the mode's size) stretched to the largest rectangle of the mode's proportions in the
// middle of the window, black bars round it.
//
// The engine takes the mouse from WM_NCHITTEST (screen coordinates, less the game area's place) and the mouse
// messages: a window procedure of ours in front of all others maps the window's pixels to the mode's - a point at
// (x, y) of the picture's rectangle comes to the engine as the mode's pixel it shows - so the rest of LocoFix
// (screen_scaling.cpp's logical screen, test mode's virtual cursor) sees the coordinates it saw before. GetCursorPos
// and SetCursorPos of the exe go the same way. While the game is the active window the cursor is held in the
// picture (ClipCursor); it is let go when another window comes to the front.
#include "draw_layer.h"
#include "patch.h"

#include <windowsx.h>

namespace drawl {

namespace {

constexpr uintptr_t IAT_GetCursorPos = 0x4751e8;
constexpr uintptr_t IAT_SetCursorPos = 0x47517c;

HWND g_window = nullptr;
int g_mode_w = 0, g_mode_h = 0;
WNDPROC g_previous = nullptr;
using GetCursorPos_t = BOOL(WINAPI*)(POINT*);
using SetCursorPos_t = BOOL(WINAPI*)(int, int);
GetCursorPos_t g_get_cursor = nullptr;
SetCursorPos_t g_set_cursor = nullptr;
bool g_clipped = false;

// The window's client area in screen coordinates.
RECT client_on_screen() {
    RECT c = {};
    GetClientRect(g_window, &c);
    POINT o = {0, 0};
    ClientToScreen(g_window, &o);
    OffsetRect(&c, o.x, o.y);
    return c;
}

// A point of the window's client area -> the mode's pixel it shows (clamped to the picture).
POINT to_mode(POINT p) {
    RECT c;
    GetClientRect(g_window, &c);
    const RECT d = full_screen_picture(c.right, c.bottom);
    const int dw = d.right - d.left, dh = d.bottom - d.top;
    if (dw <= 0 || dh <= 0) return p;
    POINT m = {MulDiv(p.x - d.left, g_mode_w, dw), MulDiv(p.y - d.top, g_mode_h, dh)};
    if (m.x < 0) m.x = 0;
    if (m.y < 0) m.y = 0;
    if (m.x >= g_mode_w) m.x = g_mode_w - 1;
    if (m.y >= g_mode_h) m.y = g_mode_h - 1;
    return m;
}

// The other way: a mode's pixel -> the client area's point in the middle of what shows it.
POINT from_mode(POINT m) {
    RECT c;
    GetClientRect(g_window, &c);
    const RECT d = full_screen_picture(c.right, c.bottom);
    return {d.left + MulDiv(m.x, d.right - d.left, g_mode_w) + (d.right - d.left) / (2 * g_mode_w),
            d.top + MulDiv(m.y, d.bottom - d.top, g_mode_h) + (d.bottom - d.top) / (2 * g_mode_h)};
}

// A screen point -> the screen point the engine is to see (the client area's origin plus the mode's pixel).
POINT screen_to_mode(POINT s) {
    POINT o = {0, 0};
    ClientToScreen(g_window, &o);
    const POINT m = to_mode({s.x - o.x, s.y - o.y});
    return {o.x + m.x, o.y + m.y};
}

void clip(bool on) {
    if (on) {
        RECT c;
        GetClientRect(g_window, &c);
        RECT d = full_screen_picture(c.right, c.bottom);
        POINT o = {0, 0};
        ClientToScreen(g_window, &o);
        OffsetRect(&d, o.x, o.y);
        ClipCursor(&d);
    } else if (g_clipped) {
        ClipCursor(nullptr);
    }
    g_clipped = on;
}

LRESULT CALLBACK window_proc(HWND window, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST || m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL) {   // screen coordinates
        const POINT p = screen_to_mode({GET_X_LPARAM(l), GET_Y_LPARAM(l)});
        l = MAKELPARAM(p.x, p.y);
    } else if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) {   // client coordinates
        const POINT p = to_mode({GET_X_LPARAM(l), GET_Y_LPARAM(l)});
        l = MAKELPARAM(p.x, p.y);
    } else if (m == WM_ACTIVATEAPP) {
        clip(w != 0);
    } else if (m == WM_DISPLAYCHANGE) {   // the monitor's mode changed under the game: the window follows it
        full_screen_window(window, g_mode_w, g_mode_h);
    }
    return CallWindowProcA(g_previous, window, m, w, l);
}

BOOL WINAPI get_cursor(POINT* p) {
    if (!g_get_cursor(p)) return FALSE;
    if (g_window) *p = screen_to_mode(*p);
    return TRUE;
}

BOOL WINAPI set_cursor(int x, int y) {
    if (!g_window) return g_set_cursor(x, y);
    POINT o = {0, 0};
    ClientToScreen(g_window, &o);
    const POINT c = from_mode({x - o.x, y - o.y});
    return g_set_cursor(o.x + c.x, o.y + c.y);
}

}  // namespace

// The largest rectangle of the mode's proportions in the middle of a client area of cw x ch.
RECT full_screen_picture(int cw, int ch) {
    const int w = g_mode_w > 0 ? g_mode_w : cw, h = g_mode_h > 0 ? g_mode_h : ch;
    int tw = cw, th = w ? cw * h / w : ch;
    if (th > ch) {
        th = ch;
        tw = h ? ch * w / h : cw;
    }
    return {(cw - tw) / 2, (ch - th) / 2, (cw - tw) / 2 + tw, (ch - th) / 2 + th};
}

// SetDisplayMode in full screen: the window over its monitor, the mouse mapped from now on.
void full_screen_window(HWND window, int mode_w, int mode_h) {
    if (!window || mode_w <= 0 || mode_h <= 0) return;
    const bool first = g_window == nullptr;
    g_window = window;
    g_mode_w = mode_w;
    g_mode_h = mode_h;
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &mi);
    const RECT& r = mi.rcMonitor;
    const LONG style = GetWindowLongA(window, GWL_STYLE);
    SetWindowLongA(window, GWL_STYLE, (style & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_POPUP);
    SetWindowPos(window, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    if (first) {
        g_previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&window_proc)));
        g_get_cursor = *reinterpret_cast<GetCursorPos_t*>(IAT_GetCursorPos);
        g_set_cursor = *reinterpret_cast<SetCursorPos_t*>(IAT_SetCursorPos);
        void* get = reinterpret_cast<void*>(&get_cursor);
        void* set = reinterpret_cast<void*>(&set_cursor);
        patch::write(IAT_GetCursorPos, &get, sizeof get);
        patch::write(IAT_SetCursorPos, &set, sizeof set);
    }
    if (GetForegroundWindow() == window) clip(true);
    const RECT d = full_screen_picture(r.right - r.left, r.bottom - r.top);
    patch::log("LocoFixDraw: full screen %dx%d on a %ldx%ld monitor, the picture at %ld,%ld %ldx%ld", mode_w, mode_h,
               r.right - r.left, r.bottom - r.top, d.left, d.top, d.right - d.left, d.bottom - d.top);
}

}  // namespace drawl
