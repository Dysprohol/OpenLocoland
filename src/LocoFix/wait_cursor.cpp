// wait_cursor.h: the hourglass through the start and the long steps, and the window answering Windows meanwhile
// (changes.md 668).
#include "wait_cursor.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <vector>

#include "patch.h"
#include "thread_pool.h"

bool test_registry_on();   // test_registry.cpp: a test run (its lines below only then)
bool draw_gateway_outside();   // draw_gateway.cpp: an outside drawing layer (not LocoFixDraw) is in use

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
constexpr uintptr_t IAT_RegisterClassA = 0x4751b8;
constexpr uintptr_t GAME_OPTIONS = 0x4a9a14;   // the exe's options; their first byte's 0x80: full screen (World_HandleMessage tests it)
constexpr DWORD ALIVE_EVERY_MS = 200;
constexpr size_t MAX_HELD = 64;   // the held messages kept at most (alive_wndproc)

int g_depth = 0;                 // the scopes open now (the start's counts as one)
HCURSOR g_before = nullptr;      // the cursor before the outermost scope
bool g_start = false;            // the start's scope is open: from DllMain to the end of the first level's load
DWORD g_thread = 0;              // the game's thread (DllMain's)
DWORD g_alive_at = 0;            // the last look at the input (GetTickCount)
DWORD g_longest = 0;             // test mode: the longest stretch of the outermost scope without a look
DWORD g_longest_at = 0, g_scope_from = 0;   // test mode: where it ended, from the scope's start
char g_last_file[96] = "", g_longest_after[96] = "";   // test mode: the last file opened before it
bool g_in_alive = false;
bool g_holding = false;          // inside the look: a message sent to the window now is held, not handled
WNDPROC g_game_wndproc = nullptr;   // the class's procedure inside this one (the other hooks' and the game's)
HWND g_held_window = nullptr;

// A message sent to the game's window that arrived during a look at the input (PeekMessage delivers them, whatever its
// filter): handled after the step, as it would have been before - only its sender has its answer at once.
struct Held {
    UINT m;
    WPARAM w;
    LPARAM l;
    std::vector<char> data;   // WM_COPYDATA: its bytes, which live only as long as the sending call
    COPYDATASTRUCT copy;
    WINDOWPOS pos;            // WM_WINDOWPOSCHANGED: the same
};
std::vector<Held> g_held;
unsigned g_looks = 0, g_held_count = 0, g_answered_count = 0, g_seen_count = 0, g_seen_in_step = 0;
int g_hang_test = 0;             // test mode, LOCOFIX_TEST_HANG=<s>: a stall of that many seconds outside any scope

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
CreateFileA_t g_create_file = nullptr;
using RegisterClassA_t = ATOM(WINAPI*)(const WNDCLASSA*);
RegisterClassA_t g_register_class = nullptr;

HCURSOR hourglass() {
    static const HCURSOR c = LoadCursor(nullptr, IDC_WAIT);
    return c;
}

int g_shown = 0;                 // ShowCursor(TRUE)s of the outermost scope, taken back at its end

void begin() {
    const HCURSOR was = SetCursor(hourglass());
    if (test_registry_on()) patch::log("wait cursor test: begin, depth %d, the cursor before %p", g_depth, static_cast<void*>(was));
    if (g_depth++ > 0) return;
    g_before = was;
    g_alive_at = g_scope_from = GetTickCount();
    g_longest = 0;
    g_longest_after[0] = 0;
    // The game hides the Windows cursor in World_Construct, before its long loads, and draws its own only in a frame:
    // with no frame drawn through a step nothing at all was seen over the window. The count is raised until the cursor
    // is seen and lowered as many times at the end - whatever the step itself does to the count stays (they add up).
    g_shown = 0;
    int count;
    do {
        count = ShowCursor(TRUE);
        ++g_shown;
    } while (count < 0 && g_shown < 64);
}

void replay_held();

void end() {
    if (g_depth <= 0) return;
    if (--g_depth > 0) return;
    const int shown = g_shown;
    for (; g_shown > 0; --g_shown) ShowCursor(FALSE);
    // A cursor the step set itself (the game sets its own as a level loads) stays: only the hourglass is taken back - to
    // the cursor before, or the arrow when there was none or it was the hourglass itself (a new process's thread
    // starts with it: DllMain's "before").
    const HCURSOR was = GetCursor();
    const HCURSOR back = was != hourglass() ? was : g_before && g_before != hourglass() ? g_before : LoadCursor(nullptr, IDC_ARROW);
    if (back != was) SetCursor(back);
    if (test_registry_on()) {
        const DWORD last = GetTickCount() - g_alive_at;
        patch::log("wait cursor test: end, %d ShowCursor taken back, the cursor %p (it was %p, the hourglass %p); the longest "
                   "stretch without a look at the input %lu ms (ended %lu ms into the step, the last file opened before it %s); looks so far %u, held %u, answered at once %u; the window procedure saw %u message(s), %u in a step",
                   shown, static_cast<void*>(back), static_cast<void*>(was), static_cast<void*>(hourglass()),
                   static_cast<unsigned long>(last > g_longest ? last : g_longest), static_cast<unsigned long>(g_longest_at), g_longest_after, g_looks, g_held_count, g_answered_count, g_seen_count, g_seen_in_step);
    }
    replay_held();
    if (g_hang_test && !g_start && g_depth == 0) {   // test mode: a real hang, after the first level, outside any step
        patch::log("wait cursor test: a stall of %d s outside any wait scope (LOCOFIX_TEST_HANG)", g_hang_test);
        const DWORD s = static_cast<DWORD>(g_hang_test);
        g_hang_test = 0;
        Sleep(s * 1000);
    }
}

// The class's procedure, outermost (its RegisterClassA hook is the first installed). Outside a look it only passes on.
LRESULT CALLBACK alive_wndproc(HWND window, UINT m, WPARAM w, LPARAM l) {
    ++g_seen_count;
    if (g_depth > 0) ++g_seen_in_step;
    if (m == WM_NCDESTROY && window == g_held_window) {   // its held messages go with it: none is handled by a window that is gone
        g_held.clear();
        g_held_window = nullptr;
    }
    if (g_holding && m != WM_NULL && test_registry_on()) patch::log("wait cursor test: 0x%04x sent during a look", m);
    if (!g_holding) return CallWindowProcA(g_game_wndproc, window, m, w, l);
    switch (m) {
    case WM_SETCURSOR:   // the pointer over the window through a step: the hourglass
        ++g_answered_count;
        SetCursor(hourglass());
        return TRUE;
    // Held: what carries values only, and the game reads as the state of its window - handled after the step in their
    // order, as they would have been before.
    case WM_ACTIVATEAPP: case WM_ACTIVATE: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_SIZE: case WM_MOVE:
    case WM_DISPLAYCHANGE: case WM_SHOWWINDOW: case WM_ENABLE: case WM_CLOSE: case WM_QUERYENDSESSION: case WM_ENDSESSION:
    case WM_CANCELMODE: case WM_CAPTURECHANGED: case WM_INPUTLANGCHANGE: case WM_SYSCOMMAND: case WM_TIMECHANGE:
    case WM_PALETTECHANGED: case WM_QUERYNEWPALETTE: case WM_POWERBROADCAST:
    // and two that point at data living only through the sending call: held with a copy of it
    case WM_COPYDATA: case WM_WINDOWPOSCHANGED:
        break;
    // The rest (a hit test, the frame's painting, a query of the size, the icon, the title ...) is answered at once by
    // Windows' own procedure, as for a window with no code of its own: none of the game's runs, and none of them may
    // wait - most point at data that lives only through the sending call.
    default:
        ++g_answered_count;
        return DefWindowProcA(window, m, w, l);
    }
    Held h{m, w, l, {}, {}, {}};
    if (m == WM_COPYDATA && l) {
        const auto* c = reinterpret_cast<const COPYDATASTRUCT*>(l);
        h.copy = *c;
        if (c->lpData && c->cbData) h.data.assign(static_cast<const char*>(c->lpData), static_cast<const char*>(c->lpData) + c->cbData);
    }
    if (m == WM_WINDOWPOSCHANGED && l) h.pos = *reinterpret_cast<const WINDOWPOS*>(l);
    // The window's state sent again and again (a flood of WM_SIZE, WM_MOVE, a switch away and back ...): only the last
    // of each is handled, the earlier one is dropped - the activation too: World_HandleMessage's WM_ACTIVATEAPP (0x41c56b)
    // stops or plays the music again at every one, whatever the state was (0x444d60 "stop FWMUSIC", 0x444db0 "play
    // FWMUSIC", mciSendStringA, and auxSetVolume), so the game comes back from a switch away and back during a step once,
    // with the music where it was. Past MAX_HELD anything more is answered by Windows' own procedure, not held.
    if (m == WM_SIZE || m == WM_MOVE || m == WM_WINDOWPOSCHANGED || m == WM_DISPLAYCHANGE || m == WM_ACTIVATEAPP ||
        m == WM_ACTIVATE || m == WM_SETFOCUS || m == WM_KILLFOCUS)
        for (auto it = g_held.begin(); it != g_held.end(); ++it)
            if (it->m == m) {
                g_held.erase(it);
                break;
            }
    if (g_held.size() >= MAX_HELD) {
        ++g_answered_count;
        return DefWindowProcA(window, m, w, l);
    }
    g_held_window = window;
    g_held.push_back(std::move(h));
    ++g_held_count;
    return m == WM_QUERYENDSESSION || m == WM_COPYDATA ? TRUE : 0;
}

ATOM WINAPI RegisterClassA_alive(const WNDCLASSA* cls) {
    WNDCLASSA copy = *cls;
    g_game_wndproc = copy.lpfnWndProc;
    copy.lpfnWndProc = &alive_wndproc;
    return g_register_class(&copy);
}

// The held messages, in their order, once the outermost step is over (one handled may open a step and hold more).
void replay_held() {
    while (!g_held.empty() && g_depth == 0) {
        std::vector<Held> now;
        now.swap(g_held);   // each held message handled once
        if (!IsWindow(g_held_window)) {
            g_held_window = nullptr;
            break;
        }
        if (test_registry_on()) patch::log("wait cursor test: %u message(s) held through the step handled now", static_cast<unsigned>(now.size()));
        for (Held& h : now) {
            LPARAM l = h.l;
            if (h.m == WM_COPYDATA && l) {
                h.copy.lpData = h.data.empty() ? nullptr : h.data.data();
                l = reinterpret_cast<LPARAM>(&h.copy);
            }
            if (h.m == WM_WINDOWPOSCHANGED && l) l = reinterpret_cast<LPARAM>(&h.pos);
            if (test_registry_on()) patch::log("wait cursor test: held 0x%04x (%08lx, %08lx) handled", h.m, static_cast<unsigned long>(h.w), static_cast<unsigned long>(h.l));
            if (!IsWindow(g_held_window)) break;   // closed by one handled before it
            CallWindowProcA(g_game_wndproc, g_held_window, h.m, h.w, l);
        }
    }
}

// The engine opens its files (the pictures, the sounds, the scripts, a map) one after another through its load: each
// open is a place to tell Windows that the thread is alive.
HANDLE WINAPI CreateFileA_alive(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD how, DWORD flags,
                                HANDLE pattern) {
    if (g_depth > 0 && name) lstrcpynA(g_last_file, name, sizeof g_last_file);
    wait_cursor_alive();
    return g_create_file(name, access, share, security, how, flags, pattern);
}

}  // namespace

void install_wait_cursor() {
    g_thread = GetCurrentThreadId();
    g_start = true;
    begin();
    g_register_class = *reinterpret_cast<RegisterClassA_t*>(IAT_RegisterClassA);   // the first hook: outermost
    void* register_class = reinterpret_cast<void*>(&RegisterClassA_alive);
    patch::write(IAT_RegisterClassA, &register_class, sizeof register_class);
    char hang[8] = {};
    if (test_registry_on() && GetEnvironmentVariableA("LOCOFIX_TEST_HANG", hang, sizeof hang)) g_hang_test = std::atoi(hang);
    patch::log("wait cursor: the hourglass through the start and the long steps, the window answering Windows meanwhile%s",
               g_hang_test ? " (test: a stall outside them after the first level)" : "");
}

// Every ~200 ms of a step, a look at the input that takes nothing out of the queue (PeekMessage, PM_NOREMOVE): a key,
// a click or WM_CLOSE posted to the window stays there and the game reads it after the step, as before; Windows sees a
// thread that looks at its input and does not take the window for hung. PeekMessage also delivers the messages other
// threads and Windows SENT to the window (WM_ACTIVATEAPP, WM_COPYDATA, WM_NULL ...), whatever its filter: during the
// look the outermost window procedure holds them and they are handled after the step (replay_held), only the few that
// Windows' own procedure answers are answered at once. Outside a step (play, the editor's frames), on any other thread,
// nothing. (MsgWaitForMultipleObjectsEx on QS_INPUT, which delivers nothing, did not keep the game's window from being
// taken for hung in the test rig.)
// An outside layer's full screen (Windows' own DirectDraw in exclusive mode, dgVoodoo ...): no look. Its DirectDraw
// subclasses the window above every procedure of ours and acts on a WM_ACTIVATEAPP at once - minimises the window,
// gives the screen its mode back, takes the surfaces away - which in the middle of a load would hit the surfaces the
// load is filling. There the window may be taken for hung through a long step, as before this change. Covered:
// LocoFixDraw in a window and in full screen (it never changes the screen's mode, draw_window.cpp), an outside layer in
// a window; the hourglass stays in every case. Before the layer is decided (the start's first files): looks.
static bool outside_full_screen() {
    if (!draw_gateway_outside()) return false;
    const uint8_t* options = *reinterpret_cast<const uint8_t* const*>(GAME_OPTIONS);
    if (!options || !(*options & 0x80)) return false;
    static bool said = false;
    if (!said) {
        said = true;
        patch::log("wait cursor: no look at the input in an outside draw layer's full screen");
    }
    return true;
}

void wait_cursor_alive() {
    if (g_depth <= 0 || g_in_alive || GetCurrentThreadId() != g_thread) return;
    if (outside_full_screen()) return;
    const DWORD now = GetTickCount(), gap = now - g_alive_at;
    if (gap < ALIVE_EVERY_MS) return;
    g_in_alive = true;
    if (gap > g_longest) {
        g_longest = gap;
        g_longest_at = now - g_scope_from;
        lstrcpynA(g_longest_after, g_last_file, sizeof g_longest_after);
    }
    MSG m;
    g_holding = true;
    PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_INPUT);
    ++g_looks;
    g_holding = false;
    g_alive_at = GetTickCount();
    g_in_alive = false;
}

// After language.cpp's CreateFileA hook, which takes the import only while it is Windows' own: the language pack's files
// are found as before, and every open of the exe's goes through here.
void install_wait_cursor_files() {
    g_create_file = *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA);
    void* create_file = reinterpret_cast<void*>(&CreateFileA_alive);
    patch::write(IAT_CreateFileA, &create_file, sizeof create_file);
}

void wait_cursor_launcher_closed() {
    if (!g_start || pool::on_worker()) return;
    SetCursor(hourglass());
    g_alive_at = GetTickCount();   // the launcher's own dialog took its messages while it was open
}

void wait_cursor_level_loaded() {
    if (!g_start || pool::on_worker()) return;
    g_start = false;
    end();
}

WaitCursor::WaitCursor() {
    if (!pool::on_worker()) begin();
}

WaitCursor::~WaitCursor() {
    if (!pool::on_worker()) end();
}
