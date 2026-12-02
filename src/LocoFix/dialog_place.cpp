// The Windows windows the game opens over itself stand in the middle of the window they belong to.
//
// The file dialogs (the editor's File > Load, Save, Export and Import: IFileOpenDialog / IFileSaveDialog with
// the game's window as their owner) open at the top-left corner of their owner's game area when Windows has no
// place of its own for them - at 2560 x 1440 a 1200 x 720 dialog sat in the corner of the screen, far from
// everything (seen in the rig, 2026-12-02, in a window and in full screen). The editor's own dialogs (New map,
// Map size, the long texts of Mission settings: DS_CENTER) and the message boxes centre themselves on the
// monitor, which is the middle of the game only when the game fills the monitor.
//
// So from the moment the game's window exists (window.cpp creates it) a CBT hook of the game's thread sees every
// window of the game being activated: a top-level window with an owner of this process (the game's window, a
// dialog over it) is put, the first time it is activated, in the middle of its owner, kept inside the work area
// of the owner's monitor (a dialog bigger than a 1024 x 768 window goes to the monitor's edge, not off it). It
// stays there until the player moves it: a file dialog is activated at its template's size (664 x 510) and only
// then grows to the size it remembers and goes back to its corner, so each move or size change of its own is
// turned into the middle again (WM_WINDOWPOSCHANGING) until the player first drags it (WM_ENTERSIZEMOVE).
// Its size, fonts and look stay Windows' own: the process is per-monitor DPI-aware (dpi_aware.cpp), so they
// follow the monitor's scale; a dialog moved to a monitor of another scale is resized by Windows. Windows
// without an owner (the start window, the game's window) are left alone.
#include "patch.h"

namespace {

HHOOK g_hook = nullptr;
const wchar_t* const PLACED = L"LocoFix.DialogPlaced";   // set at the first activation, never cleared before the end
const wchar_t* const PROC = L"LocoFix.DialogProc";       // the window's procedure while it is kept in the middle

bool ours(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

// The owner a window is centred on: a top-level window of this process, shown.
HWND owner_of(HWND window) {
    if (GetWindowLongW(window, GWL_STYLE) & WS_CHILD) return nullptr;
    const HWND owner = GetWindow(window, GW_OWNER);
    if (!owner || !ours(owner) || !IsWindowVisible(owner) || IsIconic(owner)) return nullptr;
    return owner;
}

// Where a window of width x height stands in the middle of its owner, inside the owner monitor's work area.
bool middle(HWND window, int width, int height, int& x, int& y) {
    const HWND owner = owner_of(window);
    RECT o = {};
    if (!owner || !GetWindowRect(owner, &o)) return false;
    MONITORINFO mi = {sizeof mi};
    if (!GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &mi)) return false;
    const RECT& work = mi.rcWork;
    x = o.left + ((o.right - o.left) - width) / 2;
    y = o.top + ((o.bottom - o.top) - height) / 2;
    if (x + width > work.right) x = work.right - width;
    if (y + height > work.bottom) y = work.bottom - height;
    if (x < work.left) x = work.left;
    if (y < work.top) y = work.top;
    return true;
}

void log_window(HWND window, const char* what, int width, int height, int x, int y) {
    wchar_t cls[64] = L"", title[96] = L"";
    GetClassNameW(window, cls, 64);
    GetWindowTextW(window, title, 96);
    char shown[192] = "";
    WideCharToMultiByte(CP_UTF8, 0, title, -1, shown, sizeof shown, nullptr, nullptr);
    patch::log("dialog: [%ls] '%s' %dx%d %s %d,%d", cls, shown, width, height, what, x, y);
}

LRESULT CALLBACK keep_in_middle(HWND window, UINT m, WPARAM w, LPARAM l);
const wchar_t* const FREE = L"LocoFix.DialogFree";       // the player moved it: passed on untouched from now

void let_go(HWND window, bool gone) {
    const auto previous = reinterpret_cast<WNDPROC>(GetPropW(window, PROC));
    if (!previous) return;
    if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC)) == &keep_in_middle) {
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(previous));
        RemovePropW(window, PROC);
    } else if (!gone) {
        SetPropW(window, FREE, reinterpret_cast<HANDLE>(1));   // subclassed after us: ours stays in the chain
        return;
    }
    if (gone) {
        RemovePropW(window, PROC);
        RemovePropW(window, FREE);
        RemovePropW(window, PLACED);
    }
}

LRESULT CALLBACK keep_in_middle(HWND window, UINT m, WPARAM w, LPARAM l) {
    const auto previous = reinterpret_cast<WNDPROC>(GetPropW(window, PROC));
    if (!previous) return DefWindowProcW(window, m, w, l);   // cannot happen: the property goes with the procedure
    if (m == WM_WINDOWPOSCHANGING && !GetPropW(window, FREE)) {
        auto* p = reinterpret_cast<WINDOWPOS*>(l);
        if ((p->flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) {
            RECT r = {};
            GetWindowRect(window, &r);
            const int width = (p->flags & SWP_NOSIZE) ? r.right - r.left : p->cx;
            const int height = (p->flags & SWP_NOSIZE) ? r.bottom - r.top : p->cy;
            int x = 0, y = 0;
            if (middle(window, width, height, x, y) && (x != ((p->flags & SWP_NOMOVE) ? r.left : p->x) ||
                                                        y != ((p->flags & SWP_NOMOVE) ? r.top : p->y))) {
                p->x = x;
                p->y = y;
                p->flags &= ~SWP_NOMOVE;
                if (width != r.right - r.left || height != r.bottom - r.top) log_window(window, "kept in the middle at", width, height, x, y);
            }
        }
    } else if (m == WM_ENTERSIZEMOVE || m == WM_NCDESTROY) {
        // the player moves it (or it goes): from now on it is where they put it
        const LRESULT result = CallWindowProcW(previous, window, m, w, l);
        let_go(window, m == WM_NCDESTROY);
        return result;
    }
    return CallWindowProcW(previous, window, m, w, l);
}

void place(HWND window) {
    if (!owner_of(window) || GetPropW(window, PLACED)) return;
    SetPropW(window, PLACED, reinterpret_cast<HANDLE>(1));
    RECT r = {};
    if (!GetWindowRect(window, &r)) return;
    const int width = r.right - r.left, height = r.bottom - r.top;
    int x = 0, y = 0;
    if (!middle(window, width, height, x, y)) return;
    // the property first: a message may come the moment the procedure is swapped
    const LONG_PTR previous = GetWindowLongPtrW(window, GWLP_WNDPROC);
    if (previous && SetPropW(window, PROC, reinterpret_cast<HANDLE>(previous)))
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&keep_in_middle));
    if (x == r.left && y == r.top) {
        log_window(window, "already in the middle of its owner at", width, height, x, y);
        return;
    }
    SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    log_window(window, "put in the middle of its owner at", width, height, x, y);
}

LRESULT CALLBACK cbt(int code, WPARAM w, LPARAM l) {
    if (code == HCBT_ACTIVATE) place(reinterpret_cast<HWND>(w));
    return CallNextHookEx(g_hook, code, w, l);
}

}  // namespace

// window.cpp, when the game's window is made (on the game's thread, where its dialogs open).
void dialogs_follow_game() {
    if (g_hook) return;
    g_hook = SetWindowsHookExW(WH_CBT, &cbt, nullptr, GetCurrentThreadId());
    if (!g_hook) patch::log("dialog: no CBT hook (error %lu) - dialogs open where Windows puts them", GetLastError());
}
