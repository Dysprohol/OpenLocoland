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
#include "patch.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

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

}  // namespace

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
