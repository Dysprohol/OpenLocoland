// Test mode (environment variable LOCOFIX_TEST=1): mouse input only from the test.
//
// The game takes the mouse position from WM_NCHITTEST (Mouse_HandleMessage, 0x417a10),
// which Windows sends straight to the window procedure on every move of the real
// cursor, and the buttons from WM_LBUTTONDOWN/UP etc. Automated tests
// (tools/test_game.ps1) do not move the real cursor; they send WM_APP+1 to the window
// (wParam = mouse message - its high word the turn of a WM_MOUSEWHEEL -, lParam = x | y<<16
// in the game area). Here:
//  - on WM_APP+1 we set a virtual cursor, send the game WM_NCHITTEST with its position
//    and turn the message into an ordinary mouse message,
//  - messages from the real mouse in the queue are ignored,
//  - the window procedure gets the virtual cursor position in every WM_NCHITTEST,
//  - GetCursorPos/SetCursorPos work on the virtual cursor,
//  - the game stays active: WM_ACTIVATEAPP with FALSE is not passed on (World_HandleMessage
//    clears World flags 0x8 on it, after which GameWorld_Run sleeps and Mouse_HandleMessage
//    ignores the mouse), and WM_ACTIVATEAPP TRUE is posted once when the window is shown, in
//    case it came up behind another one - so a test runs with the game window behind the
//    user's and never has to bring it forward (test_game.ps1 does not).
// A quiet run (LOCOFIX_QUIET=1 next to LOCOFIX_TEST=1, test_game.ps1 without -Visible, which runs
// the game on a Win32 desktop of its own) also has no sound: the sound object's effects and music
// volumes (g_sound +0x3c4 / +0x3c8, 0-100) are held at 0 - SetSoundVolume and SetMusicVolume get 0
// whatever the script asks, and both fields are set to 0 every frame for a run whose scripts never
// set them. At 0 the engine plays no effect (it skips one under -3000 hundredths of a dB, and 0 is
// (0 - 100) * 32 = -3200) and starts no music (PlayMusicFile makes no stream at volume 0), so the
// sound code runs as ever, nothing is taken away, and nothing is written to the registry (the
// scripts keep their volumes with SetReg only on the settings page).
// Outside test mode nothing changes.
#include "patch.h"
#include "perf.h"
#include "thread_pool.h"
#include <ddraw.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

void recorder_tick();      // recorder.cpp
void recorder_frame();     // recorder.cpp: LOCOFIX_RECORD_TICKS, a line every frame
void draw_random_switch();   // draw_random.cpp: test command 40070
void fpu_word_switch();      // fpu_word.cpp: test command 40071
bool draw_layer_dump();    // draw_layer.cpp: the picture our drawing layer showed last, to a file
bool draw_layer_dump_depth(int w, int h);   // draw_layer.cpp: its z-buffer, to a file
bool draw_layer_lose_device();   // draw_layer.cpp: its device taken as lost at the next present
bool draw_layer_capture_window();   // draw_layer.cpp: the window's picture of the next present, to a file
extern bool g_sprite_runs_original;          // sprite_runs.cpp: the engine's own loops for a run of 0 pixels
void install_recorder();   // recorder.cpp
void install_determinism();   // determinism.cpp

namespace {

constexpr uintptr_t IAT_GetCursorPos = 0x4751e8;
constexpr uintptr_t IAT_SetCursorPos = 0x47517c;
constexpr uintptr_t IAT_PeekMessageA = 0x475198;
constexpr uintptr_t IAT_RegisterClassA = 0x4751b8;
constexpr uintptr_t IAT_timeGetTime = 0x4751f8;
constexpr UINT WM_TEST_MOUSE = WM_APP + 1;
constexpr uintptr_t G_SOUND = 0x5d3a54;               // g_sound: the sound object
constexpr uintptr_t SET_SOUND_VOLUME = 0x444f90, SET_MUSIC_VOLUME = 0x444fc0;
constexpr int SOUND_VOLUME = 0x3c4, MUSIC_VOLUME = 0x3c8;
bool g_quiet = false;

using SetVolume_t = void(__fastcall*)(void* sound, void* edx, int volume);
SetVolume_t g_set_sound = nullptr, g_set_music = nullptr;
void __fastcall quiet_set_sound(void* sound, void* edx, int) { g_set_sound(sound, edx, 0); }
void __fastcall quiet_set_music(void* sound, void* edx, int) { g_set_music(sound, edx, 0); }

void hold_silence() {
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND);
    if (!sound) return;
    *reinterpret_cast<int*>(sound + SOUND_VOLUME) = 0;
    *reinterpret_cast<int*>(sound + MUSIC_VOLUME) = 0;
}

POINT g_cursor = {0, 0};   // screen coordinates

// test_game.ps1's c40052: the game held still - paused as script Pause(1) pauses it (World_Pause: no
// object updates) and its clock stopped (the exe's timeGetTime gives the same time until c40052
// again), so every frame draws the same picture (what does not, draws by rand(): the rain, the snow,
// an earthquake). c40053: LocoFix's cheaper drawing (perf.h) switched off and on - with c40052 the
// same frame is taken both ways (the game's own screenshot, c40023) and compared pixel by pixel.
// c40054 only stops the clock: the objects are updated with no time going by, so nothing moves, and what the
// update draws (the state bar's minimap) is drawn every frame - its picture the same too. c40056 switches only the
// fixes from 56 on (the locks of the picture; perf.h), so their part of a frame can be timed apart from the lights';
// c40057 only the fixes from 60 on (the third round); c40060 + n one fix of the fourth round alone, fix 103 + n
// (perf.h: c40060 fix 103, c40061 fix 104 ...).
constexpr UINT TEST_FREEZE = 40052, TEST_PERF = 40053, TEST_CLOCK = 40054, TEST_PERF_LOCKS = 40056, TEST_PERF_ROUND3 = 40057,
               TEST_PERF_ROUND4 = 40060;
constexpr uintptr_t G_WORLD = 0x4a9d38, WORLD_PAUSE = 0x41fc20, WORLD_RESUME = 0x41fc40;
bool g_frozen = false;
bool g_human = false;   // LOCOFIX_DET_HUMAN=1: the real mouse plays
DWORD g_frozen_time = 0;

DWORD WINAPI timeGetTime_test() { return g_frozen ? g_frozen_time : timeGetTime(); }

void freeze() {
    void* world = *reinterpret_cast<void**>(G_WORLD);
    if (!world) return;
    using World_t = void(__fastcall*)(void* world, void* edx);
    if (!g_frozen) {
        g_frozen_time = timeGetTime();
        reinterpret_cast<World_t>(WORLD_PAUSE)(world, nullptr);
    } else {
        reinterpret_cast<World_t>(WORLD_RESUME)(world, nullptr);
    }
    g_frozen = !g_frozen;
    patch::log("test: the game %s", g_frozen ? "held still (paused, clock stopped)" : "running again");
}
WNDPROC g_game_wndproc = nullptr;

bool g_activated = false;
// LOCOFIX_TEST_FOCUS=1 (594): WM_ACTIVATEAPP FALSE reaches the game (test_game.ps1's ~0), and a test press while the
// game is inactive comes as a click into an inactive window does - its hit test first, while the game still ignores
// the mouse, then WM_ACTIVATEAPP TRUE, then the press with no hit test of its own
bool g_focus_test = false;
bool g_inactive = false;

// test_game.ps1's c40058: a burst of the game's own screenshots, faster than the test's steps can take them
// (each of those waits for its file): `count` pictures `every` ms apart (WM_TIMER), each the rectangle
// (x, y, w, h) of the back buffer (Graphics_SaveScreenshot 0x40f8c0, as the screenshot key 40023 takes the whole
// screen), written as Screens\burst_<n>_<game time in ms>.tga - the game's clock (g_gameTime, script GetTime()) in
// the name, so a script's log lines can be matched to the pictures. The values come from LOCOFIX_TEST_BURST
// ("x,y,w,h,every,count"; 0,0, the screen, 250, 40 when it is not set); c40058 again stops a burst under way.
constexpr UINT TEST_BURST = 40058;
// c40070: the drawing's and the sound's random numbers from the engine's one rand() again, or from their own generator
// (draw_random.cpp; LOCOFIX_TEST_DRAW_RANDOM=0 starts the run the engine's way).
constexpr UINT TEST_DRAW_RANDOM = 40070;
// c40071: the game's x87 control word held at 0x007f or left to the drawing layer (fpu_word.cpp; LOCOFIX_TEST_FPU_WORD=0
// starts the run without it).
constexpr UINT TEST_FPU_WORD = 40071;
// test_game.ps1's c40090: the picture our own drawing layer showed last, in 32-bit colour (draw_layer.cpp).
constexpr UINT TEST_DRAW_DUMP = 40090;
// c40091: its z-buffer, in grey.
constexpr UINT TEST_DRAW_DEPTH = 40091;
// c40092: its device taken as lost (DXGI_ERROR_DEVICE_REMOVED) at the next present, so the way back runs on a sound card.
constexpr UINT TEST_DRAW_LOSE = 40092;
// c40093: the window's picture of the layer's next present, as it goes to the screen (Screens\window_<n>.bmp).
constexpr UINT TEST_DRAW_WINDOW = 40093;
// c40094: the game's window (not full screen) to the next client size of 800x600, 1600x900, 1280x1024, 1024x768 in turn;
// c40095 minimises it, c40096 restores it - what a player does with the window's frame, for either drawing layer.
constexpr UINT TEST_WINDOW_SIZE = 40094, TEST_WINDOW_MIN = 40095, TEST_WINDOW_RESTORE = 40096;
// c40097: a sprite's run of 0 pixels drawn the engine's own way (one stray pixel) and again not (sprite_runs.cpp), so
// with the clock held the same frame is taken both ways.
constexpr UINT TEST_SPRITE_RUNS = 40097;
// c40098: the worker pool's splits on one thread (the one-core path) and again on the pool (thread_pool.cpp), so a run
// times both and takes the same frame both ways.
constexpr UINT TEST_POOL = 40098;
constexpr UINT_PTR BURST_TIMER = 0x7A12;
constexpr uintptr_t G_GRAPHICS = 0x4a9a14, SAVE_SCREENSHOT = 0x40f8c0, G_GAME_TIME = 0x4a9d64;
constexpr size_t GRAPHICS_SCREEN_W = 0x20c, GRAPHICS_SCREEN_H = 0x210;
int g_burst_left = 0, g_burst_index = 0, g_burst[4] = {};

void burst_shot() {
    auto* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (!graphics) return;
    char name[MAX_PATH];
    std::snprintf(name, sizeof name, "Screens\\burst_%03d_%07u.tga", ++g_burst_index, *reinterpret_cast<uint32_t*>(G_GAME_TIME));
    char* text = name;
    using Save_t = void(__fastcall*)(void* graphics, void* edx, char** file, int x, int y, int w, int h);
    reinterpret_cast<Save_t>(SAVE_SCREENSHOT)(graphics, nullptr, &text, g_burst[0], g_burst[1], g_burst[2], g_burst[3]);
}

void burst_start(HWND window) {
    if (g_burst_left > 0) {
        KillTimer(window, BURST_TIMER);
        g_burst_left = 0;
        patch::log("test: burst stopped");
        return;
    }
    auto* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (!graphics) return;
    int every = 250, count = 40;
    g_burst[0] = g_burst[1] = 0;
    g_burst[2] = static_cast<int>(*reinterpret_cast<float*>(graphics + GRAPHICS_SCREEN_W));
    g_burst[3] = static_cast<int>(*reinterpret_cast<float*>(graphics + GRAPHICS_SCREEN_H));
    char value[96] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST_BURST", value, sizeof value))
        std::sscanf(value, "%d,%d,%d,%d,%d,%d", &g_burst[0], &g_burst[1], &g_burst[2], &g_burst[3], &every, &count);
    CreateDirectoryA("Screens", nullptr);
    g_burst_left = count;
    SetTimer(window, BURST_TIMER, static_cast<UINT>((std::max)(every, 10)), nullptr);
    patch::log("test: burst of %d shots %d ms apart, %dx%d at %d,%d", count, every, g_burst[2], g_burst[3], g_burst[0], g_burst[1]);
}

// test_game.ps1's c40051: the display taken away and given back, as when another program takes the display
// (every surface lost): the screen's mode set to 1280x720 for a while (ChangeDisplaySettingsEx, not kept) and,
// 1.5 s later, back to the very mode it had (not the one the system keeps, which in the test rig's box is not the
// job's). (DirectDraw's SetDisplayMode is refused: the game's DirectDraw has
// no exclusive mode of its own, dgVoodoo draws in a window.)
constexpr UINT TEST_DISPLAY_FLIP = 40051;
constexpr UINT_PTR FLIP_TIMER = 0x7A11;
DEVMODEA g_flip_mode = {};

LRESULT CALLBACK test_wndproc(HWND window, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == TEST_DISPLAY_FLIP) {
        g_flip_mode = {};
        g_flip_mode.dmSize = sizeof g_flip_mode;
        if (!EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &g_flip_mode)) {
            patch::log("test: the display's mode cannot be read - no flip");
            return 0;
        }
        DEVMODEA mode = {};
        mode.dmSize = sizeof mode;
        mode.dmPelsWidth = 1280;
        mode.dmPelsHeight = 720;
        mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
        const LONG r = ChangeDisplaySettingsExA(nullptr, &mode, nullptr, CDS_FULLSCREEN, nullptr);
        patch::log("test: display mode 1280x720 (%ld), back in 1.5 s", r);
        SetTimer(window, FLIP_TIMER, 1500, nullptr);
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_FREEZE) {
        freeze();
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_CLOCK) {
        if (!g_frozen) g_frozen_time = timeGetTime();
        g_frozen = !g_frozen;
        patch::log("test: the clock %s", g_frozen ? "stopped" : "running again");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_PERF_LOCKS) {
        perf::g_locks_original = !perf::g_locks_original;
        patch::log("test: the locks of the picture by %s", perf::g_locks_original ? "the engine's own code" : "LocoFix's cheaper code");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_PERF_ROUND3) {
        perf::g_round3_original = !perf::g_round3_original;
        patch::log("test: the third round's drawing by %s", perf::g_round3_original ? "the engine's own code" : "LocoFix's cheaper code");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) >= TEST_PERF_ROUND4 && LOWORD(w) < TEST_PERF_ROUND4 + perf::ROUND4_COUNT) {
        const int k = LOWORD(w) - TEST_PERF_ROUND4;
        perf::g_round4_original[k] = !perf::g_round4_original[k];
        patch::log("test: fix %d by %s", perf::ROUND4_FIRST + k, perf::g_round4_original[k] ? "its old way" : "LocoFix's cheaper code");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_PERF) {
        perf::g_original = !perf::g_original;
        patch::log("test: drawing by %s", perf::g_original ? "the engine's own code" : "LocoFix's cheaper code");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_SPRITE_RUNS) {
        g_sprite_runs_original = !g_sprite_runs_original;
        patch::log("test: a sprite's run of 0 pixels %s", g_sprite_runs_original ? "drawn the engine's own way (one stray pixel)" : "draws nothing");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_POOL) {
        pool::test_switch();
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_DRAW_RANDOM) {
        draw_random_switch();
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_FPU_WORD) {
        fpu_word_switch();
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_DRAW_DUMP) {
        if (!draw_layer_dump()) patch::log("test: no picture of the drawing layer to write");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_DRAW_DEPTH) {
        auto* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
        if (!graphics || !draw_layer_dump_depth(static_cast<int>(*reinterpret_cast<float*>(graphics + GRAPHICS_SCREEN_W)),
                                                static_cast<int>(*reinterpret_cast<float*>(graphics + GRAPHICS_SCREEN_H))))
            patch::log("test: no z-buffer of the drawing layer to write");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_DRAW_WINDOW) {
        if (!draw_layer_capture_window()) patch::log("test: no window picture of the drawing layer to write");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_WINDOW_SIZE) {
        static const SIZE sizes[] = {{800, 600}, {1600, 900}, {1280, 1024}, {1024, 768}};
        static int next = 0;
        const SIZE s = sizes[next++ % 4];
        RECT r = {0, 0, s.cx, s.cy};
        AdjustWindowRectEx(&r, static_cast<DWORD>(GetWindowLongA(window, GWL_STYLE)), GetMenu(window) != nullptr,
                           static_cast<DWORD>(GetWindowLongA(window, GWL_EXSTYLE)));
        SetWindowPos(window, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
        RECT c;
        GetClientRect(window, &c);
        patch::log("test: the window's client area asked %ldx%ld, has %ldx%ld", s.cx, s.cy, c.right, c.bottom);
        return 0;
    }
    if (m == WM_COMMAND && (LOWORD(w) == TEST_WINDOW_MIN || LOWORD(w) == TEST_WINDOW_RESTORE)) {
        const bool min = LOWORD(w) == TEST_WINDOW_MIN;
        ShowWindow(window, min ? SW_MINIMIZE : SW_RESTORE);
        patch::log("test: the window %s", min ? "minimised" : "restored");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_DRAW_LOSE) {
        if (!draw_layer_lose_device()) patch::log("test: no device of the drawing layer to lose");
        return 0;
    }
    if (m == WM_COMMAND && LOWORD(w) == TEST_BURST) {
        burst_start(window);
        return 0;
    }
    if (m == WM_TIMER && w == BURST_TIMER) {
        if (g_burst_left > 0) {
            burst_shot();
            if (--g_burst_left == 0) {
                KillTimer(window, BURST_TIMER);
                patch::log("test: burst done, %d shots", g_burst_index);
            }
        }
        return 0;
    }
    if (m == WM_TIMER && w == FLIP_TIMER) {
        KillTimer(window, FLIP_TIMER);
        g_flip_mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;
        const LONG r = ChangeDisplaySettingsExA(nullptr, &g_flip_mode, nullptr, CDS_FULLSCREEN, nullptr);
        patch::log("test: display mode back to %lux%lu (%ld)", g_flip_mode.dmPelsWidth, g_flip_mode.dmPelsHeight, r);
        return 0;
    }
    if (m == WM_NCHITTEST && !g_human) {   // the virtual cursor, through the exe's GetCursorPos (LocoFixDraw's full screen maps it to the mode)
        POINT c = g_cursor;
        (*reinterpret_cast<BOOL(WINAPI**)(POINT*)>(IAT_GetCursorPos))(&c);
        l = MAKELPARAM(c.x, c.y);
    }
    if (m == WM_ACTIVATEAPP) {
        if (!w && !g_focus_test) return 0;   // the game keeps running behind other windows
        g_inactive = !w;
    }
    if (m == WM_SHOWWINDOW && w && !g_activated) {
        g_activated = true;
        PostMessageA(window, WM_ACTIVATEAPP, TRUE, 0);
    }
    return CallWindowProcA(g_game_wndproc, window, m, w, l);
}

using RegisterClassA_t = ATOM(WINAPI*)(const WNDCLASSA*);
RegisterClassA_t g_register_class = nullptr;   // the hook before this one (wait_cursor.cpp's), or Windows' own

ATOM WINAPI RegisterClassA_test(const WNDCLASSA* cls) {
    WNDCLASSA copy = *cls;
    g_game_wndproc = copy.lpfnWndProc;
    copy.lpfnWndProc = &test_wndproc;
    return g_register_class(&copy);
}

BOOL WINAPI virtual_GetCursorPos(POINT* p) {
    *p = g_cursor;
    return TRUE;
}

BOOL WINAPI virtual_SetCursorPos(int x, int y) {
    g_cursor = {x, y};
    return TRUE;
}

bool is_mouse(UINT message) {
    return message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
}

BOOL WINAPI PeekMessageA_test(MSG* m, HWND window, UINT first, UINT last, UINT remove) {
    if (g_quiet) hold_silence();
    recorder_tick();   // recorder.cpp: LOCOFIX_RECORD
    BOOL got = PeekMessageA(m, window, first, last, remove);
    if (!got) return got;
    if (m->message == WM_TEST_MOUSE && is_mouse(LOWORD(m->wParam))) {
        // the high word carries the turn of a WM_MOUSEWHEEL (test_game.ps1's s step)
        const WPARAM turn = m->wParam & 0xFFFF0000;
        m->message = LOWORD(m->wParam);
        m->wParam = m->message == WM_LBUTTONDOWN ? MK_LBUTTON : m->message == WM_RBUTTONDOWN ? MK_RBUTTON
                  : m->message == WM_MOUSEWHEEL ? turn : 0;
        POINT p = {static_cast<short>(LOWORD(m->lParam)), static_cast<short>(HIWORD(m->lParam))};
        ClientToScreen(m->hwnd, &p);
        g_cursor = p;
        SendMessageA(m->hwnd, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y));
        if (g_inactive && (m->message == WM_LBUTTONDOWN || m->message == WM_RBUTTONDOWN)) {
            patch::log("test: a press into the inactive window - WM_ACTIVATEAPP TRUE before it");
            SendMessageA(m->hwnd, WM_ACTIVATEAPP, TRUE, 0);
        }
    } else if (is_mouse(m->message) && !g_human) {
        m->message = WM_NULL;      // the real mouse has no effect on the test
    }
    return got;
}

void replace_iat(uintptr_t entry, void* function) {
    patch::write(entry, &function, sizeof function);
}

}  // namespace

// test_map.cpp, the test map just loaded: with LOCOFIX_TEST_FREEZE=<n> the game's clock is taken over - it goes on by
// exactly 16 ms a frame for n frames and then stands still (as c40054: the objects are updated, no time goes by) - so
// two runs, of two builds or of the two drawing layers, draw the very same frame (with -Seed, the same random numbers
// too) and can be compared pixel by pixel. (At the load's own moment the engine draws no ground yet.) A large n keeps
// it stepping 16 ms a frame for the whole run: the game's step is then the same in every run whatever the frame rate,
// which a per-frame record (recorder.cpp, LOCOFIX_RECORD_TICKS) needs. The engine's last real time (g_realTime, from
// which Game_Step takes its step) is put 16 ms back too, so the first step after the load is 16 ms as well and not the
// variable time the end of the load took.
// Two more test switches for the same runs, applied here once: LOCOFIX_TEST_ENV=<hex> sets that environment
// (Graphics_SetEnvironment, export.lgc ENV_...: 0xc00 rain, 0xc000 snow, 4 an earthquake) and LOCOFIX_TEST_WORLD_FLAGS=<hex>
// sets those World flags (0x400: every unit's health bar shown, the key i).
int g_step_frames = 0;   // frames the clock still goes on by 16 ms

void test_level_loaded() {
    char value[16] = {};
    void* world = *reinterpret_cast<void**>(G_WORLD);
    if (g_game_wndproc && world && GetEnvironmentVariableA("LOCOFIX_TEST_WORLD_FLAGS", value, sizeof value)) {
        const uint32_t flags = std::strtoul(value, nullptr, 16);
        *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(world) + 4) |= flags;
        patch::log("test: World flags 0x%x set (LOCOFIX_TEST_WORLD_FLAGS)", flags);
    }
    auto* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (g_game_wndproc && graphics && GetEnvironmentVariableA("LOCOFIX_TEST_ENV", value, sizeof value)) {
        const uint32_t env = std::strtoul(value, nullptr, 16);
        constexpr uintptr_t SET_ENVIRONMENT = 0x410270;
        reinterpret_cast<void(__fastcall*)(void*, void*, uint32_t)>(SET_ENVIRONMENT)(graphics, nullptr, env);
        patch::log("test: environment 0x%x set (LOCOFIX_TEST_ENV)", env);
    }
    if (!g_game_wndproc || !GetEnvironmentVariableA("LOCOFIX_TEST_FREEZE", value, sizeof value) || g_frozen) return;
    const int frames = std::atoi(value);
    if (frames <= 0) return;
    g_frozen_time = timeGetTime();
    g_frozen = true;
    g_step_frames = frames;
    constexpr uintptr_t G_REAL_TIME = 0x4a9d68;
    *reinterpret_cast<DWORD*>(G_REAL_TIME) = g_frozen_time - 16;
    patch::log("test: the clock taken over at the level's load: %d frames of 16 ms, then held (LOCOFIX_TEST_FREEZE)", frames);
}

// lost_surfaces.cpp, the start of every frame of GameWorld_Run.
void test_frame() {
    recorder_frame();
    if (g_step_frames <= 0) return;
    g_frozen_time += 16;
    if (--g_step_frames == 0) patch::log("test: the clock held (LOCOFIX_TEST_FREEZE)");
}

// editor.cpp's view step (test_game.ps1 V<x>:<y>): the test cursor to the middle of the game area, so
// the engine's scrolling at the screen's edge does not take the view away again towards a cursor
// left at an edge (where the real cursor was at the start, or the last m step's point).
void test_cursor_to_middle(HWND window) {
    if (!g_game_wndproc) return;   // not test mode
    RECT r;
    GetClientRect(window, &r);
    POINT p = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    ClientToScreen(window, &p);
    g_cursor = p;
    SendMessageA(window, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y));
}

void install_test_mode() {
    char value[8] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) || value[0] != '1') return;

    // LOCOFIX_DET_HUMAN=1: the real mouse and keyboard play (a game played by hand and recorded, determinism.cpp)
    g_human = GetEnvironmentVariableA("LOCOFIX_DET_HUMAN", value, sizeof value) && value[0] == '1';
    g_focus_test = GetEnvironmentVariableA("LOCOFIX_TEST_FOCUS", value, sizeof value) && value[0] == '1';
    if (g_focus_test) patch::log("test: WM_ACTIVATEAPP FALSE reaches the game (LOCOFIX_TEST_FOCUS)");
    GetCursorPos(&g_cursor);
    if (!g_human) {
        replace_iat(IAT_GetCursorPos, reinterpret_cast<void*>(&virtual_GetCursorPos));
        replace_iat(IAT_SetCursorPos, reinterpret_cast<void*>(&virtual_SetCursorPos));
    }
    replace_iat(IAT_PeekMessageA, reinterpret_cast<void*>(&PeekMessageA_test));
    g_register_class = *reinterpret_cast<RegisterClassA_t*>(IAT_RegisterClassA);
    replace_iat(IAT_RegisterClassA, reinterpret_cast<void*>(&RegisterClassA_test));
    replace_iat(IAT_timeGetTime, reinterpret_cast<void*>(&timeGetTime_test));
    patch::log(g_human ? "test mode: the real mouse plays (LOCOFIX_DET_HUMAN), the game stays active behind other windows"
                       : "test mode: mouse input from the test only, the game stays active behind other windows");
    install_recorder();   // LOCOFIX_RECORD: the units of a level every few seconds (recorder.cpp)
    install_determinism();   // LOCOFIX_DET: a fixed step and a hash of the world every step (determinism.cpp)

    if (!GetEnvironmentVariableA("LOCOFIX_QUIET", value, sizeof value) || value[0] != '1') return;
    // LOCOFIX_TEST_SOUND=1: a quiet run that keeps the game's own volumes (the test rig mutes the guest's speakers), so
    // the sound code takes the same path as a player's - its random numbers counted by recorder.cpp's census.
    if (GetEnvironmentVariableA("LOCOFIX_TEST_SOUND", value, sizeof value) && value[0] == '1') {
        patch::log("test mode: quiet, but the sound at the game's own volumes (LOCOFIX_TEST_SOUND)");
        return;
    }
    // mov eax,[esp+4] / test eax,eax ; push esi / push edi / mov edi,[esp+0xc]
    const uint8_t sound_start[] = {0x8B, 0x44, 0x24, 0x04, 0x85, 0xC0};
    const uint8_t music_start[] = {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C};
    g_set_sound = reinterpret_cast<SetVolume_t>(patch::hook(SET_SOUND_VOLUME, sound_start, sizeof sound_start,
                                                            reinterpret_cast<void*>(&quiet_set_sound), "SetSoundVolume"));
    g_set_music = reinterpret_cast<SetVolume_t>(patch::hook(SET_MUSIC_VOLUME, music_start, sizeof music_start,
                                                            reinterpret_cast<void*>(&quiet_set_music), "SetMusicVolume"));
    g_quiet = g_set_sound && g_set_music;
    patch::log(g_quiet ? "test mode: quiet - sound and music at 0" : "test mode: quiet, but the sound could not be held at 0");
}
