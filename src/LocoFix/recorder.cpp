// Test mode only: a record of what the units of a level do, to compare a level's behaviour between two builds.
//
// LOCOFIX_RECORD=<seconds>[,<file>] next to LOCOFIX_TEST=1 (test_game.ps1 -Record <seconds>): every <seconds> of
// game time (g_gameTime, script GetTime()) one sample of every object of the engine's unit list (g_objectMap +0x34,
// what the scripts' FirstUnit/NextUnit walk: the trains' cars, buildings, guns, robots, aircraft), written to
// <file> (logs\record.txt by default, relative to the game's folder; one file a run, its levels one after the
// other). Works on any map; nothing in it knows a mission. A line of a sample:
//   U <id> v<VID> c<class> a<army> <x>,<y> hp <hp>/<max> com <COM_> [goal <id>|v<VID> a<army> <x>,<y>]
//     [train <id of its first car> ammo <n> to <x>,<y>]
// - <id> a number given to an object the first time the record sees it (its pointer can be another object's later);
// - com the command bits of the object's flags (ACT_GET_COMMAND: export.lgc COM_..., 27 COM_ENGINE_CLASH a ram);
// - goal the object of its command (ACT_GET_GOAL) when it has one;
// - train, ammo and to for a car (B_ENGINE 21): its train's first car, its ammunition (ACT_GET_AMMO) and the rail
//   point the train drives to (none for a goal object).
// Events between the samples, at once: "L" a level loaded (its file), "E end=<n>" when the script variable `end`
// changes (maps\script\menuend.lgc: 1 the player won - Win() -, 2 lost - Loose()), "N" a level change asked for
// (World flags 0x40, the next file). Each sample starts with "T <game time ms> units <n>".
//
// LOCOFIX_RECORD_SEED=<n> (test mode) gives the engine's random numbers the seed n on every level load instead of
// the time (Level_Load seeds them with timeGetTime): crt_srand 0x456ef2 takes n. The scripts' Random and the
// engine's other rand() calls then start the same way each run; how many calls each frame makes still depends on
// the frame rate (Game_Step's step is the real time since the last), so two runs still part after a while.
// Nothing of this runs outside test mode.
//
// LOCOFIX_RECORD_TICKS=<file> (test mode; with LOCOFIX_TEST_FREEZE, test.cpp, the game's step is 16 ms every frame) writes
// one line a frame, at its start (Graphics_BeginScene of GameWorld_Run: after Game_Step, before the scripts, the drawing
// and the objects' updates):
//   F <frame> t<g_gameTime> r<holdrand> h<hash> o<objects> s<hash> | cam <x>,<y> rand sim <n> sound <n> scene <n>
//     (quake <n> snow <n> rain <n> other <n>) bars <n> drawgen <n>
// - the part before "|" is the simulation's state: the C runtime's random state (holdrand 0x47fa6c), a hash of every
//   object of the 16 layer lists in their order (VID, flags' low 16 bits, x, y, z, hp, frames, animation, direction,
//   timer, state, speeds, times, the command stack's length, goal / link / uplink / priority target as the other
//   object's place in that order) but the interface's (World.menu: the state bar's parts, placed by the screen's size),
//   their number, and apart ("s") a hash of the script's value stack (ints, texts, object references as places) - apart
//   because the scripts keep the interface's layout in it too (locals with screen positions differ with the window);
// - after "|" what the frame before did with the random numbers, by who called rand() (the census): the camera; calls
//   of the simulation; of the sound (SoundChannel_PickRandom 0x4434e0, SoundBuffer_Process 0x444950); inside
//   Graphics_DrawScene (0x40f0c0, its call in GameWorld_Run wrapped): the earthquake's 2, the snow's 6, the rain (the
//   engine's 3 and rain.cpp's), any other caller inside the scene; and "bars": calls made while Graphics_DrawVid
//   (0x411a00: health and ammo bars, the unit's number, the loading frame, the editor's pictures) runs - the stand-in
//   object it constructs (draw_random.cpp's hook tells when it runs; with its fix on, these calls take the drawing's
//   own state); "drawgen" the numbers the drawing's own generator gave (draw_random.cpp: with its fix on the earthquake,
//   the snow, the rain and the sound call it instead of rand(), so they count there and not above). Every 1200 frames
//   LocoFix.log gets the simulation's and the scene's other callers by call site, and once each VID Graphics_DrawVid
//   draws with the flags that decide its rand() calls.
// LOCOFIX_RECORD_DUMP=<frame>,<frame>... (or with + between) writes every object and script slot of those frames
// under a "D <frame>" line, to find what parts two records.
// Test mode always logs the x87 control word of the game thread at a level's first frame, at its 300th, and whenever it
// changes ("x87 control word"): the precision and rounding every float of the simulation is computed with.
#include "patch.h"

#include <intrin.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>

int draw_rand_depth();         // draw_random.cpp: inside Graphics_DrawVid
unsigned draw_rand_calls();    // draw_random.cpp: the drawing's own random numbers so far

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_OBJECT_MAP = 0x4a9c10, G_GAME_TIME = 0x4a9d64;
constexpr uintptr_t CRT_SRAND = 0x456ef2, CRT_HOLDRAND = 0x47fa6c;
constexpr size_t WORLD_FLAGS = 0x04, WORLD_LEVEL_FILE = 0x14, WORLD_NEXT_FILE = 0x18;
constexpr size_t SCRIPT_SYMBOL_COUNT = 0x14c + 0x14, SCRIPT_SYMBOLS = 0x14c + 0x1c, SCRIPT_STACK = 0x14c + 0x0c;
constexpr size_t MAP_UNITS_COUNT = 0x38, MAP_UNITS = 0x40;
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_GOAL = 0x3c, O_HP = 0x54;
constexpr size_t U_AMMO = 0x80, E_PREV = 0xa4, E_GOAL_DOT = 0xb0, DOT_X = 0xe0, DOT_Y = 0xe4;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_MAX_HP_ARMY = 0x388;
constexpr int B_ENGINE = 21;

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

FILE* g_file = nullptr;
unsigned g_every = 0, g_next = 0, g_last_time = 0;
std::string g_level;
int g_end = -1;
bool g_change_said = false;
std::map<const void*, int> g_ids;
unsigned g_seed = 0;

int id_of(const void* object) {
    auto it = g_ids.find(object);
    if (it != g_ids.end()) return it->second;
    const int id = static_cast<int>(g_ids.size()) + 1;
    g_ids[object] = id;
    return id;
}

int army_of(const void* o) { return (at<uint32_t>(o, O_FLAGS) >> 10) & 3; }

// The int of the script's variable `name` (its first slot), or -1 when the script has none.
int script_variable(const uint8_t* world, const char* name) {
    const int count = at<int>(world, SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
    const uint8_t* stack = at<const uint8_t*>(world, SCRIPT_STACK);
    for (int i = 0; symbols && stack && i < count; ++i) {
        const uint8_t* s = symbols + i * 0x18;
        const char* n = at<const char*>(s, 0x00);
        if (at<uint8_t>(s, 0x04) != 1 || !n || std::strcmp(n, name) != 0) continue;
        return at<int>(stack + at<int>(s, 0x0c) * 0xc, 4);
    }
    return -1;
}

void sample(unsigned time) {
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return;
    const int count = at<int>(map, MAP_UNITS_COUNT);
    void* const* units = at<void* const*>(map, MAP_UNITS);
    int n = 0;
    for (int i = 0; units && i < count; ++i) n += units[i] && !(at<uint32_t>(units[i], O_FLAGS) & 0x100);
    std::fprintf(g_file, "T %u units %d\n", time, n);
    for (int i = 0; units && i < count; ++i) {
        const void* o = units[i];
        if (!o || (at<uint32_t>(o, O_FLAGS) & 0x100)) continue;   // gone (ACT_UNDO_REMOVE's removed)
        const void* vid = at<const void*>(o, O_VID);
        if (!vid) continue;
        const int army = army_of(o);
        std::fprintf(g_file, "U %d v%d c%d a%d %.0f,%.0f hp %d/%d com %u", id_of(o), at<int>(vid, V_NVID),
                     at<int>(vid, V_CLASS), army, at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_HP),
                     at<int>(vid, V_MAX_HP_ARMY + 4 * army), (at<uint32_t>(o, O_FLAGS) >> 2) & 0x1f);
        if (const void* goal = at<const void*>(o, O_GOAL)) {
            const void* gv = at<const void*>(goal, O_VID);
            std::fprintf(g_file, " goal %d|v%d a%d %.0f,%.0f", id_of(goal), gv ? at<int>(gv, V_NVID) : -1, army_of(goal),
                         at<float>(goal, O_X), at<float>(goal, O_Y));
        }
        if (at<int>(vid, V_CLASS) == B_ENGINE) {
            const void* first = o;
            for (int k = 0; k < 64 && at<const void*>(first, E_PREV); ++k) first = at<const void*>(first, E_PREV);
            std::fprintf(g_file, " train %d ammo %d", id_of(first), at<int>(o, U_AMMO) / 64);
            if (const void* dot = at<const void*>(o, E_GOAL_DOT)) std::fprintf(g_file, " to %d,%d", at<int>(dot, DOT_X), at<int>(dot, DOT_Y));
        }
        std::fputc('\n', g_file);
    }
    std::fflush(g_file);
}

void __cdecl srand_pinned(unsigned) { *reinterpret_cast<unsigned*>(CRT_HOLDRAND) = g_seed; }

// ---- the per-frame record and the census of rand() ----

constexpr uintptr_t CRT_RAND = 0x456efc, RUN_CALL_DRAW_SCENE = 0x423a0f;
constexpr size_t W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48, W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_STACK_COUNT = 0x14c + 0x04, W_STACK = 0x14c + 0x0c, W_MENU = 0x24c;
constexpr int LAYERS = 16;

bool g_test_mode = false;
FILE* g_ticks = nullptr;
unsigned g_frame = 0;

// return addresses (the call + 5) of the engine's rand() calls on the drawing's and the sound's side
constexpr uintptr_t QUAKE[] = {0x40f10c, 0x40f127};
constexpr uintptr_t SNOW[] = {0x41141e, 0x41162e, 0x411661, 0x41169d, 0x4116cc, 0x4118ab};
constexpr uintptr_t RAIN[] = {0x4110e2, 0x411129, 0x411165};
constexpr uintptr_t SOUND[] = {0x4434f6, 0x444a65};

enum Kind { SIM, SOUND_K, QUAKE_K, SNOW_K, RAIN_K, SCENE_OTHER, BARS, KINDS };
unsigned g_count[KINDS] = {};
unsigned g_drawn_before = 0;   // draw_rand_calls() at the last line
int g_in_scene = 0;
uintptr_t g_module_lo = 0, g_module_hi = 0;   // LocoFix.dll: rain.cpp's calls
std::map<uintptr_t, unsigned> g_sim_callers, g_scene_callers;

template <size_t N> bool in(const uintptr_t (&set)[N], uintptr_t a) {
    for (uintptr_t s : set) if (s == a) return true;
    return false;
}

int __cdecl rand_counted() {
    const uintptr_t ret = reinterpret_cast<uintptr_t>(_ReturnAddress());
    Kind kind = SIM;
    if (in(SOUND, ret)) kind = SOUND_K;
    else if (draw_rand_depth()) kind = BARS;
    else if (in(QUAKE, ret)) kind = QUAKE_K;
    else if (in(SNOW, ret)) kind = SNOW_K;
    else if (in(RAIN, ret) || (g_in_scene && ret >= g_module_lo && ret < g_module_hi)) kind = RAIN_K;
    else if (g_in_scene) kind = SCENE_OTHER;
    ++g_count[kind];
    if (kind == SIM) ++g_sim_callers[ret];
    if (kind == SCENE_OTHER) ++g_scene_callers[ret];
    auto& state = *reinterpret_cast<uint32_t*>(CRT_HOLDRAND);   // the C runtime's own arithmetic
    state = state * 214013u + 2531011u;
    return static_cast<int>((state >> 16) & 0x7fff);
}

using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);
DrawScene_t g_draw_scene = nullptr;
void __fastcall scene_counted(void* g, void* edx, int draw) {
    ++g_in_scene;
    g_draw_scene(g, edx, draw);
    --g_in_scene;
}

std::map<const void*, bool> g_vids_said;

void dump_callers(const char* what, std::map<uintptr_t, unsigned>& callers) {
    std::string line;
    for (const auto& [ret, n] : callers) {
        char part[32];
        std::snprintf(part, sizeof part, " %06x:%u", static_cast<unsigned>(ret - 5), n);
        line += part;
        if (line.size() > 900) {
            patch::log("test: census %s (call site:calls)%s", what, line.c_str());
            line.clear();
        }
    }
    if (!line.empty()) patch::log("test: census %s (call site:calls)%s", what, line.c_str());
    callers.clear();
}

struct Hash {
    uint64_t h = 1469598103934665603ull;
    void add(const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    }
    template <typename T> void put(T v) { add(&v, sizeof v); }
};

std::unordered_map<const void*, int> g_place;
int place_of(const void* o) {
    if (!o) return -1;
    auto it = g_place.find(o);
    return it == g_place.end() ? -2 : it->second;
}

std::string g_dump_frames;   // LOCOFIX_RECORD_DUMP: ",1,2,300," - frames whose every object and script slot is written

void record_frame(const uint8_t* world) {
    const bool dump = g_dump_frames.find("," + std::to_string(g_frame) + ",") != std::string::npos;
    if (dump) std::fprintf(g_ticks, "D %u\n", g_frame);
    g_place.clear();
    // the interface: the state bar's parts are objects of the layer lists too (Frame_Construct), placed by the
    // screen's size and the camera - left out of the hash, as they are no part of the simulation
    std::unordered_map<const void*, bool> menu;
    {
        const int count = at<int>(world, W_MENU + LIST_COUNT);
        void* const* items = at<void* const*>(world, W_MENU + LIST_ITEMS);
        for (int i = 0; items && i < count; ++i)
            if (items[i]) menu[items[i]] = true;
    }
    int objects = 0;
    for (int l = 0; l < LAYERS; ++l) {
        const uint8_t* list = world + W_LAYERS + l * LIST_SIZE;
        const int count = at<int>(list, LIST_COUNT);
        void* const* items = at<void* const*>(list, LIST_ITEMS);
        for (int i = 0; items && i < count; ++i)
            if (items[i] && !menu.count(items[i])) g_place.emplace(items[i], objects++);   // the interface: no place
    }
    Hash h;
    for (int l = 0; l < LAYERS; ++l) {
        const uint8_t* list = world + W_LAYERS + l * LIST_SIZE;
        const int count = at<int>(list, LIST_COUNT);
        void* const* items = at<void* const*>(list, LIST_ITEMS);
        h.put(l);
        for (int i = 0; items && i < count; ++i) {
            const uint8_t* o = static_cast<const uint8_t*>(items[i]);
            if (!o || menu.count(o)) continue;
            const uint8_t* vid = at<const uint8_t*>(o, O_VID);
            h.put(vid ? at<int>(vid, V_NVID) : -1);
            h.add(o + 0x04, 0x1c - 0x04);   // state, firstFrame, frame, lastFrame, updateTime, createTime
            h.add(o + 0x20, 0x28 - 0x20);   // speed, zSpeed
            // flags: the low 16 bits only - Object_Construct keeps bits 16-31 of the new object's memory as they were
            // (flags & 0xffff0c00), so they hold whatever the heap had there, different from run to run; no engine
            // code reading them was found
            h.put(at<uint32_t>(o, 0x28) & 0xffff);
            h.add(o + 0x30, 0x3c - 0x30);   // x, y, z
            h.put(place_of(at<const void*>(o, 0x3c)));   // goal
            h.put(place_of(at<const void*>(o, 0x40)));   // link
            h.put(place_of(at<const void*>(o, 0x44)));   // uplink
            h.add(o + 0x48, 0x58 - 0x48);   // animation, direction, timer, hp
            h.put(at<int>(o, 0x5c));         // the command stack's length
            h.put(place_of(at<const void*>(o, 0x6c)));   // priority target
            if (dump)
                std::fprintf(g_ticks, "  O %d %d v%d st%d fr%d,%d,%d ut%u ct%u sp%08x,%08x fl%08x xyz%08x,%08x,%08x (%.2f,%.2f,%.2f) "
                             "g%d l%d u%d an%d dir%d tm%d hp%d cmd%d pt%d\n",
                             l, place_of(o), vid ? at<int>(vid, V_NVID) : -1, at<int>(o, 4), at<int>(o, 8), at<int>(o, 0xc),
                             at<int>(o, 0x10), at<unsigned>(o, 0x14), at<unsigned>(o, 0x18), at<unsigned>(o, 0x20),
                             at<unsigned>(o, 0x24), at<unsigned>(o, 0x28) & 0xffff, at<unsigned>(o, 0x30), at<unsigned>(o, 0x34),
                             at<unsigned>(o, 0x38), at<float>(o, 0x30), at<float>(o, 0x34), at<float>(o, 0x38),
                             place_of(at<const void*>(o, 0x3c)), place_of(at<const void*>(o, 0x40)),
                             place_of(at<const void*>(o, 0x44)), at<int>(o, 0x48), at<int>(o, 0x4c), at<int>(o, 0x50),
                             at<int>(o, 0x54), at<int>(o, 0x5c), place_of(at<const void*>(o, 0x6c)));
        }
    }
    const int slots = at<int>(world, W_STACK_COUNT);
    const uint8_t* stack = at<const uint8_t*>(world, W_STACK);
    std::unordered_map<int, std::string> names;   // a dump's symbol names by slot (kind 1 a variable)
    if (dump) {
        const int count = at<int>(world, SCRIPT_SYMBOL_COUNT);
        const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
        for (int i = 0; symbols && i < count; ++i) {
            const uint8_t* s = symbols + i * 0x18;
            const char* n = at<const char*>(s, 0);
            std::string& name = names[at<int>(s, 0x0c)];
            if (!name.empty()) name += "/";
            name += (n ? n : "?") + std::string(":") + std::to_string(at<uint8_t>(s, 0x04));
        }
    }
    Hash hs;   // the script's value stack, apart: it holds the interface's layout too (locals with screen positions)
    for (int i = 0; stack && i < slots; ++i) {
        const uint8_t* s = stack + i * 0xc;
        const uint8_t flags = s[0];
        hs.put(flags);
        if (flags & 0x10) hs.put(place_of(at<const void*>(s, 4)));
        else if (!(flags & 1) || (flags & 2)) hs.put(at<int>(s, 4));   // a text's slot: its int is left over, never read
        if ((flags & 1) && at<const char*>(s, 8)) hs.add(at<const char*>(s, 8), std::strlen(at<const char*>(s, 8)));
        if (dump)
            std::fprintf(g_ticks, "  S %d %s f%02x %d %s\n", i, names.count(i) ? names[i].c_str() : "-", flags,
                         (flags & 0x10) ? place_of(at<const void*>(s, 4)) : at<int>(s, 4),
                         (flags & 1) && at<const char*>(s, 8) ? at<const char*>(s, 8) : "");
    }
    std::fprintf(g_ticks, "F %u t%u r%08x h%016llx o%d s%016llx | cam %.1f,%.1f rand sim %u sound %u scene %u (quake %u snow %u rain %u "
                 "other %u) bars %u drawgen %u\n",
                 g_frame, *reinterpret_cast<const unsigned*>(G_GAME_TIME), *reinterpret_cast<const unsigned*>(CRT_HOLDRAND),
                 static_cast<unsigned long long>(h.h), objects, static_cast<unsigned long long>(hs.h), at<float>(world, W_CAMERA_X), at<float>(world, W_CAMERA_Y),
                 g_count[SIM], g_count[SOUND_K], g_count[QUAKE_K] + g_count[SNOW_K] + g_count[RAIN_K] + g_count[SCENE_OTHER],
                 g_count[QUAKE_K], g_count[SNOW_K], g_count[RAIN_K], g_count[SCENE_OTHER], g_count[BARS],
                 draw_rand_calls() - g_drawn_before);
    std::memset(g_count, 0, sizeof g_count);
    g_drawn_before = draw_rand_calls();
}

// the x87 control word: precision (bits 8-9) and rounding (bits 10-11)
unsigned short g_cw_said = 0;
unsigned g_level_frame = 0;
std::string g_cw_level;
void log_cw(const char* when) {
    unsigned short cw = 0;
    __asm fnstcw cw
    static const char* const precision[] = {"24 bits (single)", "reserved", "53 bits (double)", "64 bits (extended)"};
    static const char* const rounding[] = {"to nearest", "down", "up", "toward zero"};
    patch::log("test: x87 control word 0x%04x %s (frame %u of the level): precision %s, rounding %s, exceptions masked 0x%02x",
               cw, when, g_level_frame, precision[(cw >> 8) & 3], rounding[(cw >> 10) & 3], cw & 0x3f);
    g_cw_said = cw;
}

}  // namespace

// draw_random.cpp: Graphics_DrawVid entered with this VID - once each, with the flags that decide its stand-in's rand()
// calls (Object_Construct: 0x100 offset, no 0x1000000 a start frame) and what else its constructor and destructor do.
void recorder_draw_vid(const void* v) {
    if (!g_ticks || !v || g_vids_said[v]) return;
    g_vids_said[v] = true;
    const uint32_t flags = at<uint32_t>(v, 0x14);
    patch::log("test: census: Graphics_DrawVid draws VID %d: flags 0x%08x (0x100 offset by rand: %s, 0x1000000 no start "
               "frame by rand: %s), destroy script %d, needs timer %d, birth child %p, birth sound %d, link %p, "
               "spriteType 0x%x, layer %d",
               at<int>(v, 0x04), flags, (flags & 0x100) ? "yes" : "no", (flags & 0x1000000) ? "yes" : "no",
               at<int>(v, 0x3fc), at<int>(v, 0x414), at<void*>(v, 0x200 + 0xe * 4), at<int>(v, 0xac + 0xe * 4),
               at<void*>(v, 0x5c), at<uint32_t>(v, 0x0c), at<int>(v, 0x33c));
}

// test.cpp's test_frame: the start of every frame of GameWorld_Run (lost_surfaces.cpp's begin_scene_run).
void recorder_frame() {
    if (!g_test_mode) return;
    const uint8_t* world = *reinterpret_cast<const uint8_t* const*>(G_WORLD);
    if (!world) return;
    const char* level = at<const char*>(world, WORLD_LEVEL_FILE);
    if ((level ? level : "") != g_cw_level) {
        g_cw_level = level ? level : "";
        g_level_frame = 0;
        if (g_ticks) std::fprintf(g_ticks, "L %s\n", g_cw_level.c_str());
    }
    ++g_level_frame;
    unsigned short cw = 0;
    __asm fnstcw cw
    if (g_level_frame == 1) log_cw("at the level's first frame");
    else if (g_level_frame == 300) log_cw("during play");
    else if (cw != g_cw_said) log_cw("changed");
    if (!g_ticks) return;
    ++g_frame;
    record_frame(world);
    if (g_frame % 1200 == 0) {
        std::fflush(g_ticks);
        patch::log("test: census up to frame %u", g_frame);
        dump_callers("simulation", g_sim_callers);
        dump_callers("other callers inside the scene", g_scene_callers);
    }
}

// test.cpp's PeekMessageA_test, every turn of the game's loop.
void recorder_tick() {
    if (!g_file) return;
    const uint8_t* world = *reinterpret_cast<const uint8_t* const*>(G_WORLD);
    if (!world) return;
    const unsigned time = *reinterpret_cast<const unsigned*>(G_GAME_TIME);
    const char* level = at<const char*>(world, WORLD_LEVEL_FILE);
    if ((level ? level : "") != g_level || time < g_last_time) {   // a level loaded (or the same one again)
        g_level = level ? level : "";
        std::fprintf(g_file, "L %u %s\n", time, g_level.c_str());
        g_next = time;
        g_end = -1;
        g_change_said = false;
        g_ids.clear();
    }
    g_last_time = time;
    const int end = script_variable(world, "end");
    if (end != g_end) {
        if (g_end != -1 || end > 0) std::fprintf(g_file, "E %u end=%d\n", time, end);
        g_end = end;
    }
    if ((at<uint32_t>(world, WORLD_FLAGS) & 0x40) && !g_change_said) {
        const char* next = at<const char*>(world, WORLD_NEXT_FILE);
        std::fprintf(g_file, "N %u %s\n", time, next ? next : "");
        g_change_said = true;
    }
    if (time >= g_next) {
        sample(time);
        g_next = time + g_every;
    }
}

// test.cpp's install_test_mode (test mode only).
void install_recorder() {
    char value[MAX_PATH + 16] = {};
    g_test_mode = true;
    if (GetEnvironmentVariableA("LOCOFIX_RECORD_TICKS", value, sizeof value) && value[0]) {
        g_ticks = std::fopen(value, "w");
        char frames[256] = {};
        if (GetEnvironmentVariableA("LOCOFIX_RECORD_DUMP", frames, sizeof frames)) {
            g_dump_frames = std::string(",") + frames + ",";
            for (char& c : g_dump_frames) if (c == '+') c = ',';   // "1+2+300" as well as "1,2,300"
        }
        patch::log(g_ticks ? "test: a record line every frame to %s, rand() counted by caller" : "test: %s could not be written", value);
        if (g_ticks) {
            HMODULE self = nullptr;
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<const char*>(&install_recorder), &self);
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(self);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const uint8_t*>(self) + dos->e_lfanew);
            g_module_lo = reinterpret_cast<uintptr_t>(self);
            g_module_hi = g_module_lo + nt->OptionalHeader.SizeOfImage;
            const uint8_t rand_start[] = {0xA1, 0x6C, 0xFA, 0x47, 0x00};   // mov eax,[holdrand]
            if (!patch::redirect(CRT_RAND, rand_start, sizeof rand_start, reinterpret_cast<void*>(&rand_counted), "rand"))
                patch::log("test: rand() not counted");
            // Graphics_DrawVid's calls: draw_random.cpp's hook says when it runs (draw_rand_depth)
            // call Graphics_DrawScene in GameWorld_Run (or whoever took that call over before)
            const auto* site = reinterpret_cast<const uint8_t*>(RUN_CALL_DRAW_SCENE);
            if (site[0] == 0xE8) {
                g_draw_scene = reinterpret_cast<DrawScene_t>(RUN_CALL_DRAW_SCENE + 5 + *reinterpret_cast<const int32_t*>(site + 1));
                patch::write_call(RUN_CALL_DRAW_SCENE, nullptr, 0, reinterpret_cast<void*>(&scene_counted), 5);
            } else {
                patch::log("test: the scene's rand() calls not told apart: unexpected bytes at %08X", static_cast<unsigned>(RUN_CALL_DRAW_SCENE));
            }
        }
    }
    if (GetEnvironmentVariableA("LOCOFIX_RECORD_SEED", value, sizeof value)) {
        g_seed = static_cast<unsigned>(std::strtoul(value, nullptr, 10));
        const uint8_t srand_start[] = {0x8B, 0x44, 0x24, 0x04, 0xA3};   // mov eax,[esp+4] / mov [holdrand],eax
        if (patch::redirect(CRT_SRAND, srand_start, sizeof srand_start, reinterpret_cast<void*>(&srand_pinned), "srand"))
            patch::log("test: the random numbers seeded with %u on every level load", g_seed);
    }
    if (!GetEnvironmentVariableA("LOCOFIX_RECORD", value, sizeof value)) return;
    const int seconds = std::atoi(value);
    const char* comma = std::strchr(value, ',');
    const std::string file = comma && comma[1] ? comma + 1 : "logs\\record.txt";
    if (seconds <= 0) return;
    g_every = static_cast<unsigned>(seconds) * 1000;
    g_file = std::fopen(file.c_str(), "w");
    patch::log(g_file ? "test: recording the units every %d s of game time to %s" : "test: %d s, %s could not be written",
               seconds, file.c_str());
}
