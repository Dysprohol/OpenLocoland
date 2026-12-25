// The drawing's own random numbers (docs/dev/changes.md 196, engine.md "Random numbers").
//
// The engine has one random generator, the C runtime's rand() (crt_rand 0x456efc, its state holdrand 0x47fa6c, seeded
// by Level_Load with the time), and the simulation - the objects' updates, the AI, the scripts' Random - and the
// presentation both take from it. So what is drawn and heard changed what the game does: the rain makes drops again
// with rand() and makes more of them on a bigger view (rain.cpp), the snow and the earthquake's shake take theirs every
// frame they are on, the sound picks a channel with one (SoundChannel_PickRandom 0x4434e0, its queue fed only by the
// sounds near the camera and loud enough) and its music one a frame (SoundBuffer_Process 0x444950, only while music
// plays), and every picture Graphics_DrawVid (0x411a00) draws - the health and ammo bars over the units, the unit's
// number, the loading frame, the editor's pictures - constructs a stand-in object whose constructor (Object_Construct
// 0x4457e0) takes up to four. Two runs with the same seed and the same steps went different ways as soon as one had a
// bigger window, more bars on the screen, the camera elsewhere or the music off - which also rules out two players
// computing the same game side by side (lockstep).
//
// Here the presentation gets a generator of its own: the same arithmetic as the C runtime's (state * 214013 + 2531011,
// bits 16-30), its own state, seeded at each level load from the simulation's state after the load (read, not taken),
// so a seeded run draws the same way every time and an ordinary one differently each game, as before.
// - The engine's 13 calls of rand() in the drawing and the sound (the earthquake 2, the snow 6, the rain 3, the sound 2)
//   call draw_rand() instead; rain.cpp's calls too.
// - Graphics_DrawVid runs with the presentation's state in holdrand: the simulation's state is put aside when it is
//   entered and back when it returns, so whatever the stand-in's constructor (and destructor) draws comes from the
//   presentation, and the simulation's random numbers come out of a frame the same whatever was drawn.
// - The same for the interface's objects made through the engine (Object_Construct takes a start frame by rand() for
//   them as for any object): the state bar and its side tiles (status_bar.cpp: as many tiles as the view is wide,
//   built again by a zoom or TAB), the panels (depot_rows.cpp's Player_SetPanel), the message lines and the mouse tip
//   (interface_texts.cpp: MessageList_ShowLine, MouseTip_Update - a tip comes by where the mouse rests) and the
//   markers on the route of the player's train (Train_CreateRouteMarkers 0x40b190, hooked here): DrawRandomScope.
// Nothing else changes: the missions play by the same rules; only which random numbers the simulation gets is new
// (with the same seed a run is not today's run any more). Test mode: LOCOFIX_TEST_DRAW_RANDOM=0 starts with the
// engine's way, and the test command 40070 switches between the two.
#include "patch.h"

void recorder_draw_vid(const void* vid);   // recorder.cpp: the census's note of a VID drawn (test mode)
#include "draw_random.h"

namespace {

constexpr uintptr_t CRT_RAND = 0x456efc, HOLDRAND = 0x47fa6c, DRAW_VID = 0x411a00, ROUTE_MARKERS = 0x40b190;
// the calls of rand() on the drawing's and the sound's side
constexpr uintptr_t SITES[] = {
    0x40f107, 0x40f122,                                           // Graphics_DrawScene: the earthquake's shake
    0x411419, 0x411629, 0x41165c, 0x411698, 0x4116c7, 0x4118a6,   // Graphics_DrawSnow (snow.cpp draws it instead)
    0x4110dd, 0x411124, 0x411160,                                 // Graphics_DrawRain (rain.cpp draws it instead)
    0x4434f1,                                                     // SoundChannel_PickRandom
    0x444a60,                                                     // SoundBuffer_Process (the music)
};

uint32_t g_state = 1;
bool g_original = false;   // test: the engine's way, one rand() for everything
int g_depth = 0;           // inside Graphics_DrawVid or the interface's objects being made (draw_random_enter)
bool g_swapped = false;    // holdrand holds the drawing's state, the simulation's is in g_simulation
uint32_t g_simulation = 0;
unsigned g_calls = 0;      // draw_rand's numbers so far (recorder.cpp's census)

using DrawVid_t = void(__fastcall*)(void* g, void* edx, void* vid, int frame, float x, float y, float z);
DrawVid_t g_draw_vid = nullptr;

// The stand-in also adds itself to its layer's list (Object_AddToWorld) and leaves its slot there empty when it goes:
// a list grew by one empty slot for every picture drawn, until Game_Step compacts the lists on a step whose game time
// is a multiple of 4 ms. The objects' order is the same either way, but the lists' lengths and when they grow (a new
// array from the engine's heap) followed what was drawn. So after the picture the slots it added at a list's end are
// taken back when they are empty: the lists are as before the drawing.
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr int LAYERS = 16;

void __fastcall draw_vid(void* g, void* edx, void* vid, int frame, float x, float y, float z) {
    recorder_draw_vid(vid);
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    int counts[LAYERS] = {};
    const bool trim = world && !g_original;
    for (int l = 0; trim && l < LAYERS; ++l) counts[l] = *reinterpret_cast<int*>(world + W_LAYERS + l * LIST_SIZE + LIST_COUNT);
    draw_random_enter();
    g_draw_vid(g, edx, vid, frame, x, y, z);
    draw_random_leave();
    for (int l = 0; trim && l < LAYERS; ++l) {
        uint8_t* list = world + W_LAYERS + l * LIST_SIZE;
        int& count = *reinterpret_cast<int*>(list + LIST_COUNT);
        void** items = *reinterpret_cast<void***>(list + LIST_ITEMS);
        while (items && count > counts[l] && !items[count - 1]) --count;
    }
}

// Train_CreateRouteMarkers (0x40b190, from Train_ShowRoute): the markers on the route of the player's train.
using RouteMarkers_t = void(__fastcall*)(void* engine, void* edx, void* start, void* list, int nvid);
RouteMarkers_t g_route_markers = nullptr;
void __fastcall route_markers(void* engine, void* edx, void* start, void* list, int nvid) {
    draw_random_enter();
    g_route_markers(engine, edx, start, list, nvid);
    draw_random_leave();
}

}  // namespace

namespace {
int __cdecl own_rand() {
    ++g_calls;
    g_state = g_state * 214013u + 2531011u;
    return static_cast<int>((g_state >> 16) & 0x7fff);
}
uintptr_t g_crt_rand = CRT_RAND;   // a variable: the jump below reads it
}  // namespace

// The fix off: a jump to the engine's rand(), so its caller's return address is the one rand() sees (recorder.cpp's
// census tells the callers apart by it).
__declspec(naked) int __cdecl draw_rand() {
    __asm {
        cmp g_original, 0
        jne engine
        jmp own_rand
    engine:
        jmp dword ptr [g_crt_rand]
    }
}

// While something of the presentation makes objects through the engine (Graphics_DrawVid's stand-in, the state bar's
// parts and side tiles of status_bar.cpp - their number follows the screen's width, and a zoom or TAB builds them
// again): the drawing's state in holdrand, the simulation's put aside; nested calls keep the outer one's.
void draw_random_enter() {
    if (g_depth++ == 0 && !g_original) {
        auto& holdrand = *reinterpret_cast<uint32_t*>(HOLDRAND);
        g_simulation = holdrand;
        holdrand = g_state;
        g_swapped = true;
    }
}
void draw_random_leave() {
    if (--g_depth == 0 && g_swapped) {
        auto& holdrand = *reinterpret_cast<uint32_t*>(HOLDRAND);
        g_state = holdrand;
        holdrand = g_simulation;
        g_swapped = false;
    }
}

bool draw_random_own() { return !g_original && g_draw_vid && g_depth == 0; }
uint32_t draw_random_state() { return g_state; }
int draw_random_steps(uint32_t from, uint32_t to, int limit) {
    for (int n = 0; n <= limit; ++n, from = from * 214013u + 2531011u)
        if (from == to) return n;
    return -1;
}
void draw_random_set(uint32_t state) { g_state = state; }
void draw_random_advance(int steps) {
    for (int n = 0; n < steps; ++n) g_state = g_state * 214013u + 2531011u;
}

int draw_rand_depth() { return g_depth; }
unsigned draw_rand_calls() { return g_calls; }

// frame_limit.cpp's LevelLoad_measured, after the engine's load.
void draw_random_level_loaded() {
    g_state = *reinterpret_cast<const uint32_t*>(HOLDRAND) ^ 0x5eed5eedu;
}

// test.cpp: the test command 40070.
void draw_random_switch() {
    g_original = !g_original;
    patch::log("test: the drawing's random numbers %s", g_original ? "from the engine's one rand() (its own way)"
                                                                  : "from a generator of their own");
}

void install_draw_random() {
    char value[8] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST_DRAW_RANDOM", value, sizeof value) && value[0] == '0')
        g_original = true;
    int done = 0;
    for (uintptr_t site : SITES) {
        const auto* code = reinterpret_cast<const uint8_t*>(site);
        if (code[0] != 0xE8 || site + 5 + *reinterpret_cast<const int32_t*>(code + 1) != CRT_RAND) {
            patch::log("skipped the drawing's random numbers @ %08X: unexpected bytes", static_cast<unsigned>(site));
            continue;
        }
        patch::write_call(site, nullptr, 0, reinterpret_cast<void*>(&draw_rand), 5);
        ++done;
    }
    const uint8_t start[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};   // mov eax,fs:[0]
    g_draw_vid = reinterpret_cast<DrawVid_t>(
        patch::hook(DRAW_VID, start, sizeof start, reinterpret_cast<void*>(&draw_vid), "Graphics_DrawVid"));
    const uint8_t markers_start[] = {0xA1, 0xFC, 0xE9, 0x47, 0x00};   // mov eax,[0x47e9fc]
    g_route_markers = reinterpret_cast<RouteMarkers_t>(patch::hook(ROUTE_MARKERS, markers_start, sizeof markers_start,
                                                                   reinterpret_cast<void*>(&route_markers),
                                                                   "Train_CreateRouteMarkers"));
    patch::log("the drawing's own random numbers: %d of %d calls, Graphics_DrawVid %s, route markers %s%s", done,
               static_cast<int>(sizeof SITES / sizeof SITES[0]), g_draw_vid ? "on its own state" : "NOT",
               g_route_markers ? "too" : "NOT", g_original ? " (test: off at the start)" : "");
}
