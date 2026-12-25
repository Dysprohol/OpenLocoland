// Test mode only: the determinism probe - is the game's simulation the same twice given the same start and the
// same input? The first step towards a lockstep multiplayer (docs/dev/lockstep-design.md).
//
// LOCOFIX_DET=<step ms>[,<file>] next to LOCOFIX_TEST=1 (and LOCOFIX_RECORD_SEED=<n> for the seed, recorder.cpp):
// - a fixed step: Game_Step (0x41f3a0) takes timeGetTime() - g_realTime (at most 71 ms) as the step; here every
//   step is <step ms> (times the game speed, as before) whatever the frame rate. The bytes of the two timeGetTime
//   calls and the clamp are rewritten in place (0x41f3b3-0x41f3d9);
// - a virtual real time: g_realTime (0x4a9d68) is read by simulation code too (Object_Construct, Object_Action,
//   Object_SetArmy, Object_MoveTo, the script's effects), so it starts at a fixed value on every level load
//   (Level_Load's timeGetTime at 0x41df11) and grows by <step ms> a step; no loading picture
//   (Graphics_ShowLoadingFrame, which sets g_realTime to the wall clock and draws on a timer);
// - rand() (crt_rand 0x456efc) replaced with the same generator, counting its calls per step: calls during
//   Graphics_DrawScene (the rain, the snow, the scene's own) and from the sound functions (SoundChannel_PickRandom,
//   SoundBuffer_Process) count as "view" calls, the rest as "sim". LOCOFIX_DET_SPLIT=1 gives the view calls a
//   generator of their own (seeded once), so drawing and sound no longer move the simulation's numbers;
// - a line per step to <file> (logs\det.txt by default), taken at the start of each Game_Step (after the previous
//   frame's updates):
//     S <step> t <game time> h <hash> o <objects> sim <calls> view <calls> L <hash of each layer 0-15>
//   the hash (FNV-1a) over every object of the world's 16 layer lists in their order - nvid, flags, x, y, z, speed,
//   hp, animation, direction, frame, timer, the number of its commands -, the four players' money, the script's
//   int variables and the generator's state. "L <level>" when a level loads. Two runs compared line by line give
//   the first step where they part, and the layer that parts first.
// LOCOFIX_DET_DUMP=<step> writes every object of that step ("D <layer> <index> v<nvid> f<flags> x,y,z ..."),
// LOCOFIX_DET_CALLERS=1 the return address of every rand() call to <file>.callers ("<step> <address> s|v <thread>"),
// to find what parts two runs.
// LOCOFIX_DET_STEPS=<n> ends the game (ExitProcess) after n steps of a level other than the logo and the menu.
// The interface against the world: what a player's input reaches.
// LOCOFIX_DET_WATCH=1 (2: every change of the interface's phases written, not only the first three of a kind) takes a snapshot of the world at the borders of the frame's phases (Game_Step with the
// window messages, the script, the scene, the object updates, Menu_Update, MouseTip_Update, World_UpdateScroll,
// each player's HandleInput) and writes what each phase changed to <file>.watch ("W <step> <from>..<to> <what>":
// an object's fields, an object made or gone, the simulation's random numbers, money, a player's flagman or flags,
// the script's variables, the World flags); the phases of the simulation itself (the script, the object updates,
// Avia_UpdateAttached) only as counts. <file>.sum: every kind of change with its count, rewritten every 600 steps.
// LOCOFIX_DET_INPUTWATCH=1 puts the CPU's four data breakpoints on the input state (World +0x230: Mouse.buttons,
// worldX, screenX, key) and writes every instruction that touches them, with the phase, to <file>.input
// ("X <step> <phase> <field> <address>", the first time of each) and to the summary.
// LOCOFIX_DET_REC=1 records the input state after each Game_Step (when it changed) to <file>.rec
// ("I <level> <step> <7 dwords>"); LOCOFIX_DET_PLAY=<file> plays such a record back: after each Game_Step the
// input state is the recorded one, whatever the mouse does. LOCOFIX_DET_HUMAN=1 (test.cpp) lets the real mouse
// and keyboard play the game in test mode, for a recorded game played by hand.
// Nothing of this runs outside test mode.
#include "damage_vs.h"
#include "game_loop.h"
#include "patch.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <intrin.h>
#include <map>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

extern "C" int g_det_phase = 0;   // the phase of GameWorld_Run for the callers log (see det_mark)
extern "C" void __cdecl det_mark(int id);   // a border between two phases of the frame (LOCOFIX_DET_WATCH)
extern "C" IMAGE_DOS_HEADER __ImageBase;
void mp_step(uint8_t* world);   // mp.cpp: the network mode's turn (commands, the other machine)
void money_test_step();         // money_test.cpp: LOCOFIX_MONEYTEST (tests)
void player_orders_commands(bool begin);   // player_orders.cpp: a match's commands watched for a player's order
void mp_level_start();          // mp.cpp
extern "C" int g_mp_nodraw;     // mp.cpp: this frame of the network mode is not drawn

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GAME_TIME = 0x4a9d64, G_REAL_TIME = 0x4a9d68, CRT_HOLDRAND = 0x47fa6c;
constexpr uintptr_t GAME_STEP = 0x41f3a0, GAME_STEP_TIME = 0x41f3b3, LEVEL_LOAD_REAL_TIME = 0x41df11;
constexpr uintptr_t SHOW_LOADING_FRAME = 0x40f780;
constexpr uintptr_t CRT_RAND = 0x456efc, DRAW_SCENE = 0x40f0c0;
constexpr uintptr_t SOUND_PICK = 0x4434e0, SOUND_PICK_END = 0x443550, SOUND_PROCESS = 0x444950, SOUND_PROCESS_END = 0x444d60;
constexpr size_t WORLD_FLAGS = 0x04, WORLD_LEVEL_FILE = 0x14, WORLD_LAYERS = 0x4c, WORLD_PLAYERS = 0x220;
constexpr size_t SCRIPT_SYMBOL_COUNT = 0x14c + 0x14, SCRIPT_SYMBOLS = 0x14c + 0x1c, SCRIPT_STACK = 0x14c + 0x0c;
constexpr size_t O_VID = 0x1c, O_SPEED = 0x20, O_FLAGS = 0x28, O_X = 0x30, O_Z = 0x38, O_ANIMATION = 0x48,
                 O_DIRECTION = 0x4c, O_TIMER = 0x50, O_HP = 0x54, O_COMMANDS_COUNT = 0x58 + 0x04, O_FRAME = 0x0c;
constexpr size_t V_NVID = 0x04;
constexpr unsigned REAL_TIME_START = 1000000;

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

FILE* g_file = nullptr;
uint32_t g_last_hash = 0;   // the world's hash at the start of the step about to run (write_step)
// LOCOFIX_DET_CODEHASH=1: the script's bytecode in the hash too - `iff` turns its statement into a jump past it the
// first time its condition holds (docs/dev/engine.md), so a script's state is in its code as well as its variables.
bool g_code_hash = false;
int g_step_ms = 0;
bool g_split = false;
unsigned g_view_state = 12345;
unsigned g_sim_calls = 0, g_view_calls = 0;
int g_in_scene = 0;
unsigned g_step = 0, g_stop_after = 0;
int g_dump_step = -1;
int g_dump_raw = 0;      // LOCOFIX_DET_DUMP=<step>: every object of that step written out
bool g_callers = false;    // LOCOFIX_DET_CALLERS=1: the return address of every rand() call, by step
FILE* g_callers_file = nullptr;
std::string g_level;
bool g_closing = false;
bool g_nodraw = false;
uint32_t g_flags_mask = 0xffff;
unsigned g_heap_jitter = 0;  // LOCOFIX_DET_HEAPJIT=<seed>: every heap block of the game a random 0-240 bytes larger
using HeapAlloc_t = void*(__cdecl*)(size_t size);
HeapAlloc_t g_heap_alloc = nullptr;
bool g_zero_alloc = false;   // LOCOFIX_DET_ZEROALLOC=1: every new heap block filled with zeros (no garbage to read)
// LOCOFIX_DET_POISON=<hex byte> or r<seed>: every new heap block, and 16 KB of the stack under the frame's phases
// (det_mark), filled with that byte or with random bytes instead of whatever was there - two runs with different
// fillings part where the game reads memory it never wrote (the review's "poisoning" check).
int g_poison = -1;            // the byte, 256 = random
unsigned g_poison_state = 1;
void poison_fill(void* p, size_t n) {
    uint8_t* b = static_cast<uint8_t*>(p);
    if (g_poison < 256) { std::memset(b, g_poison, n); return; }
    for (size_t i = 0; i < n; ++i) {
        g_poison_state = g_poison_state * 1103515245u + 12345u;
        b[i] = static_cast<uint8_t>(g_poison_state >> 16);
    }
}
__declspec(noinline) void poison_stack() {
    volatile uint8_t below[16384];
    poison_fill(const_cast<uint8_t*>(below), sizeof below);
}
void* __cdecl heap_alloc_jitter(size_t size) {
    size_t extra = 0;
    if (g_heap_jitter) {
        g_heap_jitter = g_heap_jitter * 1103515245u + 12345u;
        extra = ((g_heap_jitter >> 16) & 15) * 16;
    }
    void* block = g_heap_alloc(size + extra);
    if (block && g_poison >= 0) poison_fill(block, size + extra);
    else if (block && g_zero_alloc) std::memset(block, 0, size + extra);
    return block;
}      // LOCOFIX_DET_NODRAW=1: Graphics_DrawScene not called (a headless simulation)
int g_fpu_cw = -1;          // LOCOFIX_DET_FPU=<hex>: the x87 control word set at every step
struct Order { unsigned step; int army, com, x, y, nvid; };
Order g_orders[64];         // LOCOFIX_DET_ORDERS=<step>:<army>:<x>:<y>[:<com>];... : a train order to that army's flagman
int g_order_count = 0;
bool g_select = false;
bool g_ui_fix = false;      // LOCOFIX_DET_UIFIX=1: interface types (B_FRAME, B_TEXT, VID 603) draw no random numbers and stay out of the hash
bool g_mask_hide = false;
std::vector<std::string> g_sv_skip;   // LOCOFIX_DET_SVSKIP=a,b,...: script variables left out of the hash (local ones)
bool sv_skipped(const char* name) {
    for (const std::string& n : g_sv_skip) if (name && n == name) return true;
    return false;
}
bool g_squall_fix = false;  // LOCOFIX_DET_SQUALLFIX=1: Graphics_UpdateSquall once a step after Game_Step, not in the scene   // LOCOFIX_DET_MASKHIDE=1: the flag 0x8000 ("invisible to the local player") out of the hash

// LOCOFIX_DET_WATCH / INPUTWATCH / REC / PLAY (see the top)
constexpr size_t WORLD_MOUSE = 0x230, MOUSE_SIZE = 0x1c;
bool g_watch = false, g_input_watch = false;
FILE* g_watch_file = nullptr;
FILE* g_input_file = nullptr;
FILE* g_rec_file = nullptr;
std::string g_sum_path;
std::map<uint64_t, std::vector<uint8_t>> g_play;   // (level << 32 | step) -> the input state
bool g_playing = false;
uint64_t g_play_last = 0;   // the record's last (level << 32 | step): the playback ends 600 steps after it
uint8_t g_mouse_last[MOUSE_SIZE] = {};
unsigned g_level_index = 0;

bool is_ui_vid(const void* vid) {
    if (!vid) return false;
    const int cls = at<int>(vid, 0x10);
    return cls == 10 || cls == 19 || at<int>(vid, V_NVID) == 603;
}

struct Fnv {
    uint32_t h = 2166136261u;
    void add(uint32_t v) {
        for (int i = 0; i < 4; ++i) { h ^= (v >> (8 * i)) & 0xff; h *= 16777619u; }
    }
};

bool g_ui_rand = false;   // LOCOFIX_DET_UIRAND=1: the interface's phases (m, t, c, i) draw from the view's generator
bool view_caller(uintptr_t ret) {
    return g_in_scene || (g_ui_rand && g_det_phase && g_det_phase != 's') || (ret >= SOUND_PICK && ret < SOUND_PICK_END) || (ret >= SOUND_PROCESS && ret < SOUND_PROCESS_END);
}

bool returns_after_call(uintptr_t v);   // below (the input watch)
int __cdecl rand_det() {
    uintptr_t caller_esi;   // Object_Construct's object (esi) when the call comes from there (the callers log's VID)
    __asm mov caller_esi, esi
    const uintptr_t ret = reinterpret_cast<uintptr_t>(_ReturnAddress());
    unsigned* state = reinterpret_cast<unsigned*>(CRT_HOLDRAND);
    if (g_callers_file) {
        int nvid = -1, cls = -1;
        std::string chain;
        if (ret == 0x445934 && !IsBadReadPtr(reinterpret_cast<const void*>(caller_esi + 0x1c), 4)) {
            const uint8_t* vid = *reinterpret_cast<const uint8_t* const*>(caller_esi + 0x1c);
            if (vid && !IsBadReadPtr(vid + V_NVID, 0x14)) nvid = at<int>(vid, V_NVID), cls = at<int>(vid, 0x10);
            if (g_det_phase == 'i') {   // who in the input handling made it: the return addresses on the stack
                const uintptr_t* sp = reinterpret_cast<const uintptr_t*>(_AddressOfReturnAddress());
                for (int i = 1, n = 0; i < 96 && n < 6; ++i)
                    if (!IsBadReadPtr(sp + i, 4) && returns_after_call(sp[i])) {
                        char b[12];
                        std::snprintf(b, sizeof b, " %08x", static_cast<unsigned>(sp[i]));
                        chain += b;
                        ++n;
                    }
            }
        }
        std::fprintf(g_callers_file, "%u %08x %c %u %c v%d c%d%s\n", g_step, static_cast<unsigned>(ret), view_caller(ret) ? 'v' : 's',
                     GetCurrentThreadId(), g_det_phase ? g_det_phase : '-', nvid, cls, chain.c_str());
    }
    if (view_caller(ret)) {
        ++g_view_calls;
        if (g_split) state = &g_view_state;
    } else {
        ++g_sim_calls;
    }
    *state = *state * 0x343fd + 0x269ec3;
    return static_cast<int>((*state >> 16) & 0x7fff);
}

using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);
uintptr_t g_scene_next = DRAW_SCENE;   // the next of the scene's chain (game_loop.h): Graphics_DrawScene
void __fastcall DrawScene_det(void* g, void* edx, int draw) {
    det_mark(12);
    ++g_in_scene;
    if (!g_nodraw && !g_mp_nodraw) reinterpret_cast<DrawScene_t>(g_scene_next)(g, edx, draw);
    --g_in_scene;
    det_mark(13);
}

// Relations: an object pointer hashed as the object's number in this step's walk of the layer lists (its address
// differs between machines), 0xffffffff for one that is in no list, 0 for none.
std::unordered_map<const void*, uint32_t> g_ids;
uint32_t id_of(const void* p) {
    if (!p) return 0;
    auto it = g_ids.find(p);
    return it == g_ids.end() ? 0xffffffffu : it->second;
}

// LOCOFIX_DET_DEEP=1: every field of an object, not only GameObject's - the whole structure of its VID's class
// (re/types.txt sizes: Depo's queue, Engine's route and cars, Unit's ammo and behaviour...). An object's pointer is
// hashed as its number; another value that lies where the heap is (a list's or a record's block) as a constant; the
// reference count (references from the interface's lists too), the extra record (the gamma of the object under the
// cursor) and the high half of the flags are left out.
bool g_deep = false;
uintptr_t g_heap_lo = 0, g_heap_hi = 0;   // (unused: a span missed blocks far from the objects)
// "A heap address": committed private memory of the process (the heaps; not the exe's image, whose addresses are the
// same on every machine). The answer per 64 KB region is kept for the run (the heaps only grow).
// A "no" is asked again in a later step (the region may have become heap since).
std::unordered_map<uint32_t, std::pair<bool, unsigned>> g_private_regions;
bool is_heap_address(uint32_t v) {
    if (v < 0x10000) return false;
    auto it = g_private_regions.find(v >> 16);
    if (it != g_private_regions.end() && (it->second.first || it->second.second == g_step)) return it->second.first;
    MEMORY_BASIC_INFORMATION mbi = {};
    const bool heap = VirtualQuery(reinterpret_cast<const void*>(static_cast<uintptr_t>(v)), &mbi, sizeof mbi) &&
                      mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE;
    g_private_regions[v >> 16] = {heap, g_step};
    return heap;
}
size_t class_size(const void* vid) {
    switch (vid ? at<int>(vid, 0x10) : -1) {
    case 0: case 1: return 0x78;   // Terrain
    case 2: case 4: return 0xa0;   // Unit, Avia
    case 3: return 0xac;           // Building
    case 5: return 0x74;           // Cannon
    case 12: return 0x84;          // Linker
    case 20: return 0xb8;          // CivRobot
    case 21: return 0xad0;         // Engine
    case 22: return 0x80;          // Rail
    case 23: return 0xd0;          // Region
    case 24: return 0x498;         // Depo
    case 25: case 26: return 0xa8; // Creature, Balloon
    default: return 0x70;          // GameObject (B_PRIMITIVE, B_SPRITE, B_MISSILE...: no larger structure known)
    }
}
uint32_t id_of(const void* p);
uint32_t deep_hash(const void* o) {
    Fnv f;
    const size_t size = class_size(at<const void*>(o, O_VID));
    for (size_t k = 0x04; k + 4 <= size; k += 4) {
        if (k == 0x2c || k == 0x68) continue;   // refCount, extra
        uint32_t v = at<uint32_t>(o, k);
        if (k == O_FLAGS) v &= g_flags_mask & (g_mask_hide ? ~0x8000u : ~0u);
        else if (is_heap_address(v)) {
            const uint32_t id = id_of(reinterpret_cast<const void*>(v));
            v = id != 0xffffffffu ? id : 0xfffffffeu;
        }
        f.add(v);
    }
    return f.h;
}

uint32_t object_hash(const void* o) {
    Fnv f;
    if (g_ui_fix && is_ui_vid(at<const void*>(o, O_VID))) return 0;
    const void* vid = at<const void*>(o, O_VID);
    f.add(vid ? at<uint32_t>(vid, V_NVID) : 0xffffffffu);
    // only the low 16 bits: the constructor sets the flags bit by bit (read-modify-write) and never clears the top
    // half, which keeps whatever the heap block held before - garbage that differs with the heap's layout and that
    // nothing is known to read (LOCOFIX_DET_FULLFLAGS=1 hashes it too)
    f.add(at<uint32_t>(o, O_FLAGS) & g_flags_mask & (g_mask_hide ? ~0x8000u : ~0u));
    for (size_t k = O_X; k <= O_Z; k += 4) f.add(at<uint32_t>(o, k));
    f.add(at<uint32_t>(o, O_SPEED));
    f.add(at<uint32_t>(o, O_HP));
    f.add(at<uint32_t>(o, O_ANIMATION));
    f.add(at<uint32_t>(o, O_DIRECTION));
    f.add(at<uint32_t>(o, O_FRAME));
    f.add(at<uint32_t>(o, O_TIMER));
    f.add(at<uint32_t>(o, O_COMMANDS_COUNT));
    f.add(id_of(at<const void*>(o, 0x3c)));   // goal
    f.add(id_of(at<const void*>(o, 0x40)));   // link
    f.add(id_of(at<const void*>(o, 0x44)));   // uplink
    f.add(id_of(at<const void*>(o, 0x6c)));   // priority target
    if (g_deep) f.add(deep_hash(o));
    if (const uint32_t rest = damage_vs_rest(o)) f.add(rest);   // a mod's damageVs left over (damage_vs.cpp): none without one
    if (at<uint32_t>(o, 0) == 0x4759b0) {     // CivRobot: state, target, the two words after
        f.add(at<uint32_t>(o, 0xa8));
        f.add(id_of(at<const void*>(o, 0xac)));
        f.add(at<uint32_t>(o, 0xb0));
    }
    return f.h;
}

// The script's code as two games in different languages hold it alike (docs/dev/lockstep-design.md, "Languages"). The
// language packs' scripts differ from each other only in their texts - comments and the string literals of debug
// lines and the end screen's score line - and a text is in the bytecode itself (0x02 and its characters), so every
// jump, call and statement after it sits at another offset. What decides the game is the rest: the opcodes, the
// numbers, the variables' slots, the externs, where each jump and call goes. So the code is read once, as compiled,
// into its instructions (engine.md "Bytecode"), and hashed without the texts and the statements' line numbers, with
// every jump and call as the number of the instruction it goes to: the code's logic. A step's hash takes that and
// what the running script changed in its code since - an `iff` turned into a jump past its statement (0x1c written
// over the statement's first instruction), a mod's call made a push (mods_scripts_guard.cpp) - as the instruction
// changed, its new opcode and, for a jump or a call, the instruction it now goes to. Code that cannot be read so (an
// opcode the engine does not have, a jump into an instruction's middle) is hashed whole, as before: two games then
// agree only with the same bytes.
struct CodeMap {
    const uint8_t* code = nullptr;
    int size = 0;
    std::string level;
    std::vector<uint8_t> original;   // the code as it was first read
    std::vector<int> starts;         // each instruction's offset
    bool ok = false;
    uint32_t logic = 0;
    int failed_at = -1;
};
CodeMap g_code;

// The bytes of an instruction's operand, -1 for an opcode the engine does not have.
int operand_bytes(const uint8_t* code, int at_, int size) {
    const uint8_t op = code[at_];
    switch (op) {
    case 0x01: case 0x18: case 0x19: case 0x1c: case 0x1d: case 0x1e:
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26:
        return 4;
    case 0x27:
        return 5;   // the slot and the binary opcode
    case 0x02: {    // a text to its zero
        const void* end = std::memchr(code + at_ + 1, 0, static_cast<size_t>(size - at_ - 1));
        return end ? static_cast<int>(static_cast<const uint8_t*>(end) - (code + at_ + 1)) + 1 : -1;
    }
    default:
        return (op >= 0x03 && op <= 0x17) || op == 0x1a || op == 0x1f || op == 0x28 || (op >= 0x41 && op <= 0xfe) ? 0 : -1;
    }
}

// The instruction starting at that offset (the code's end counts as one more), -1 for none.
int instruction_at(const CodeMap& m, int offset) {
    if (offset == m.size) return static_cast<int>(m.starts.size());
    const auto it = std::lower_bound(m.starts.begin(), m.starts.end(), offset);
    return it != m.starts.end() && *it == offset ? static_cast<int>(it - m.starts.begin()) : -1;
}

int32_t operand(const uint8_t* code, int at_) {
    int32_t v;
    std::memcpy(&v, code + at_ + 1, 4);
    return v;
}

bool goes_to(uint8_t op) { return op == 0x18 || op == 0x1c || op == 0x1d || op == 0x1e; }

// A jump's or a call's instruction number, from the operand at `at_` (a jump's offset counts from its operand).
int target_of(const CodeMap& m, const uint8_t* code, int at_) {
    if (code[at_] == 0x1e) return instruction_at(m, operand(code, at_));   // a call: an offset from the code's start
    return instruction_at(m, at_ + 1 + operand(code, at_));
}

// Reads the code into its instructions and its logic; m.ok false when it cannot be read so.
void decode(CodeMap& m, const uint8_t* code, int size) {
    m.code = code, m.size = size;
    if (!code || size <= 0) return;
    int p = 0;
    while (p < size) {
        const int n = operand_bytes(code, p, size);
        if (n < 0 || p + 1 + n > size) break;
        m.starts.push_back(p);
        p += 1 + n;
    }
    m.ok = p == size;
    Fnv logic;
    for (size_t i = 0; m.ok && i < m.starts.size(); ++i) {
        const int at_ = m.starts[i];
        const uint8_t op = code[at_];
        logic.add(op);
        if (goes_to(op)) {
            const int t = target_of(m, code, at_);
            if (t < 0) { m.ok = false, p = at_; break; }
            logic.add(static_cast<uint32_t>(t));
        } else if (op == 0x01 || (op >= 0x20 && op <= 0x27)) {
            logic.add(static_cast<uint32_t>(operand(code, at_)));
            if (op == 0x27) logic.add(code[at_ + 5]);
        }   // 0x02's text and 0x19's line number left out
    }
    m.logic = logic.h;
    m.failed_at = m.ok ? -1 : p;
}

void read_code(const uint8_t* code, int size) {
    if (g_code.code == code && g_code.size == size && g_code.level == g_level) return;
    g_code = CodeMap{};
    g_code.level = g_level;
    decode(g_code, code, size);
    if (code && size > 0) g_code.original.assign(code, code + size);
    if (g_code.ok)
        patch::log("test: determinism probe - the script's code read: %zu instructions in %d bytes, its logic %08x", g_code.starts.size(),
                   size, g_code.logic);
    else
        patch::log("test: determinism probe - the script's code could not be read at byte %d: its bytes hashed as they are", g_code.failed_at);
}

// The hash of the script's code for a step (the "sc" of the S line).
uint32_t code_state(const uint8_t* code, int size) {
    read_code(code, size);
    Fnv c;
    if (!g_code.ok) {
        for (int i = 0; code && i + 4 <= size; i += 4) c.add(at<uint32_t>(code, i));
        return c.h;
    }
    c.add(g_code.logic);
    const uint8_t* orig = g_code.original.data();
    for (int p = 0; p < size; ) {
        if (p + 8 <= size && std::memcmp(code + p, orig + p, 8) == 0) { p += 8; continue; }
        if (code[p] == orig[p]) { ++p; continue; }
        const auto it = std::upper_bound(g_code.starts.begin(), g_code.starts.end(), p) - 1;
        const int i = static_cast<int>(it - g_code.starts.begin());
        c.add(static_cast<uint32_t>(i));
        if (*it != p) {   // within an instruction: the byte as it is now
            c.add(static_cast<uint32_t>(p - *it));
            c.add(code[p]);
            ++p;
            continue;
        }
        const uint8_t op = code[p];
        c.add(op);
        int n = operand_bytes(code, p, size);
        if (n < 0 || n > 4 || p + 1 + n > size) n = 0;   // nothing an `iff` or the mods' guard writes: its byte alone
        if (n == 4 && std::memcmp(code + p + 1, orig + p + 1, 4) != 0) {   // a new operand: where it goes, or its value
            if (goes_to(op)) c.add(static_cast<uint32_t>(target_of(g_code, code, p)));
            else c.add(static_cast<uint32_t>(operand(code, p)));
        }
        p += 1 + n;
    }
    return c.h;
}

void write_step(const uint8_t* world) {
    Fnv all;
    uint32_t layer_hash[16];
    int objects = 0;
    g_ids.clear();
    for (int l = 0; l < 16; ++l) {
        const uint8_t* list = world + WORLD_LAYERS + l * 0x10;
        const int count = at<int>(list, 0x04);
        void* const* items = at<void* const*>(list, 0x0c);
        for (int i = 0; items && i < count; ++i)
            if (items[i] && !(g_ui_fix && is_ui_vid(at<const void*>(items[i], O_VID))))
                g_ids.emplace(items[i], static_cast<uint32_t>(g_ids.size() + 1));
    }
    if (g_deep) {
        uintptr_t lo = ~uintptr_t(0), hi = 0;
        for (const auto& e : g_ids) {
            const uintptr_t a = reinterpret_cast<uintptr_t>(e.first);
            lo = a < lo ? a : lo; hi = a > hi ? a : hi;
        }
        g_heap_lo = lo > 0x1000000 ? lo - 0x1000000 : 0x10000;   // 16 MB either side of the objects
        g_heap_hi = hi + 0x1000000;
    }
    for (int l = 0; l < 16; ++l) {
        const uint8_t* list = world + WORLD_LAYERS + l * 0x10;
        const int count = at<int>(list, 0x04);
        void* const* items = at<void* const*>(list, 0x0c);
        Fnv f;
        for (int i = 0; items && i < count; ++i) {
            if (!items[i]) continue;
            if (g_ui_fix && is_ui_vid(at<const void*>(items[i], O_VID))) continue;
            f.add(object_hash(items[i]));
            ++objects;
        }
        layer_hash[l] = f.h;
        if (static_cast<int>(g_step) == g_dump_step)
            for (int i = 0; items && i < count; ++i) {
                const void* o = items[i];
                if (!o) continue;
                const void* vid = at<const void*>(o, O_VID);
                std::fprintf(g_file, "D %d %d v%d f%08x %.3f,%.3f,%.3f s%g hp%d a%d d%d fr%d tm%d c%d\n", l, i,
                             vid ? at<int>(vid, V_NVID) : -1, at<uint32_t>(o, O_FLAGS), at<float>(o, O_X), at<float>(o, O_X + 4),
                             at<float>(o, O_Z), at<float>(o, O_SPEED), at<int>(o, O_HP), at<int>(o, O_ANIMATION),
                             at<int>(o, O_DIRECTION), at<int>(o, O_FRAME), at<int>(o, O_TIMER), at<int>(o, O_COMMANDS_COUNT));
                if (g_dump_raw) {   // LOCOFIX_DET_DUMPRAW=<bytes>: the object's first bytes as dwords
                    std::fprintf(g_file, "R %d %d", l, i);
                    for (int k = 0; k < g_dump_raw && !IsBadReadPtr(static_cast<const uint8_t*>(o) + k, 4); k += 4)
                        std::fprintf(g_file, " %08x", at<uint32_t>(o, k));
                    std::fputc('\n', g_file);
                }
            }
        all.add(f.h);
    }
    uint32_t money[4] = {};
    for (int p = 0; p < 4; ++p)
        if (const void* player = at<const void*>(world, WORLD_PLAYERS + 4 * p)) all.add(money[p] = at<uint32_t>(player, 0x04));
    // the wind (Object_ComputeMove drifts the objects of VID flag 0x1000 by it, Object_Action turns objects to it):
    // Graphics +0xbac its direction, +0xbb0 its strength, the squall's bit ENV_SQUALL 0x80 of +0xba8, the wind before
    // the squall (g_squallWind 0x47a5e8) and the squall's start (g_squallStart 0x4a9a20) - the logic's alone since
    // logic_side.cpp. Not the other environment bits: the drawing of the rain and the snow moves their "starting" and
    // "stopping" states by the frames it draws, and nothing of the logic reads them.
    uint32_t wind_h = 0;
    int squall = 0;   // in the S line: q1 while a squall blows
    if (const uint8_t* g = *reinterpret_cast<const uint8_t* const*>(0x4a9a14)) {
        squall = (at<uint32_t>(g, 0xba8) & 0x80) != 0;
        Fnv w;
        w.add(at<uint32_t>(g, 0xba8) & 0x80);
        w.add(at<uint32_t>(g, 0xbac));
        w.add(at<uint32_t>(g, 0xbb0));
        w.add(*reinterpret_cast<const uint32_t*>(0x47a5e8));
        w.add(*reinterpret_cast<const uint32_t*>(0x4a9a20));
        all.add(wind_h = w.h);
    }
    Fnv script;
    const int symbols_count = at<int>(world, SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
    const uint8_t* stack = at<const uint8_t*>(world, SCRIPT_STACK);
    for (int i = 0; symbols && stack && i < symbols_count; ++i) {
        const uint8_t* s = symbols + i * 0x18;
        if (at<uint8_t>(s, 0x04) != 1) continue;   // variables only
        if (sv_skipped(at<const char*>(s, 0x00))) continue;
        const uint8_t* slot = stack + at<int>(s, 0x0c) * 0xc;
        const uint8_t flags = at<uint8_t>(slot, 0);
        if ((flags & 2) && !(flags & 0x35)) {   // an int, not a string/array/object/pointer
            all.add(at<uint32_t>(slot, 4));
            script.add(at<uint32_t>(slot, 4));
            if (static_cast<int>(g_step) == g_dump_step)
                std::fprintf(g_file, "V %s %d\n", at<const char*>(s, 0x00) ? at<const char*>(s, 0x00) : "?", at<int>(slot, 4));
        }
    }
    all.add(*reinterpret_cast<const uint32_t*>(CRT_HOLDRAND));
    uint32_t code_h = 0;
    if (g_code_hash) {   // Script +0x34 code, +0x38 codeSize (World +0x14c)
        code_h = code_state(at<const uint8_t*>(world, 0x14c + 0x34), at<int>(world, 0x14c + 0x38));
        all.add(code_h);
    }
    // the map hash (g_objectMap 0x4a9c10): the unit list and every cell list, in their order, as object numbers
    Fnv om;
    if (const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(0x4a9c10)) {
        const int units = at<int>(map, 0x38);
        void* const* unit_items = at<void* const*>(map, 0x40);
        for (int i = 0; unit_items && i < units; ++i) om.add(id_of(unit_items[i]));
        const int cells = at<int>(map, 0x20) * at<int>(map, 0x24);
        const uint8_t* cell = at<const uint8_t*>(map, 0x30);
        for (int c = 0; cell && c < cells; ++c) {
            const uint8_t* list = cell + c * 0x10;
            const int count = at<int>(list, 0x04);
            void* const* items = at<void* const*>(list, 0x0c);
            if (count) om.add(0x80000000u | c);
            for (int i = 0; items && i < count; ++i) om.add(id_of(items[i]));
        }
    }
    all.add(om.h);
    g_last_hash = all.h;
    std::fprintf(g_file, "S %u t %u h %08x o %d sim %u view %u L", g_step, *reinterpret_cast<const unsigned*>(G_GAME_TIME),
                 all.h, objects, g_sim_calls, g_view_calls);
    for (uint32_t h : layer_hash) std::fprintf(g_file, " %08x", h);
    uint16_t cw = 0;
    __asm fnstcw cw
    std::fprintf(g_file, " cw %04x", cw);
    std::fprintf(g_file, " om %08x", om.h);
    std::fprintf(g_file, " r %08x m %d %d %d %d sv %08x", *reinterpret_cast<const uint32_t*>(CRT_HOLDRAND), money[0], money[1],
                 money[2], money[3], script.h);
    if (g_code_hash) std::fprintf(g_file, " sc %08x", code_h);
    std::fprintf(g_file, " w %08x q%d", wind_h, squall);
    std::fputc('\n', g_file);
    if (g_step % 60 == 0) std::fflush(g_file);
}


// ---- LOCOFIX_DET_WATCH: what each phase of the frame changes ----
// The borders (det_mark ids): Game_Step in/out, the wrapped calls of GameWorld_Run in/out, the scene in/out.
const char* const MARK_NAMES[] = {"step<", "step>", "script<", "script>", "menu<", "menu>", "tip<", "tip>",
                                  "scroll<", "scroll>", "input<", "input>", "scene<", "scene>"};
constexpr int MARK_COUNT = 14;
const char MARK_PHASE[MARK_COUNT] = {0, 0, 's', 0, 'm', 0, 't', 0, 'c', 0, 'i', 0, 0, 0};   // g_det_phase inside

// Only values: an object of the snapshot before can be gone (a level change frees them all), so the comparison never
// reads through the pointers of an older snapshot.
struct Snap {
    const void* o;
    int nvid;
    uint32_t flags, x, y, z, speed, hp, anim, dir, frame, timer, ncmd;
    const void* goal; const void* link; const void* uplink; const void* prio;
    uint32_t deep;   // LOCOFIX_DET_DEEP: the whole structure (pointers to objects as pointers: one walk)
};
static_assert(std::has_unique_object_representations_v<Snap>, "Snaps compared with memcmp: no gaps between the fields");
struct Globals {
    uint32_t money[4]; const void* flagman[4]; int flagman_nvid[4]; uint32_t pflags[4];
    uint32_t rand, sv, wflags, speed;
    unsigned sim_calls;
};
std::vector<Snap> g_prev, g_cur;
Globals g_prev_g = {}, g_cur_g = {};
bool g_have_prev = false;
int g_last_mark = -1;
struct SigCount { unsigned count, first, last; };
std::map<std::string, SigCount> g_sigs;
std::map<std::string, SigCount> g_xs;   // the input watch: "<phase> <field> <address>"
std::map<std::string, SigCount> g_seg_bulk;   // the simulation's own phases: how many objects they change
unsigned g_sum_written = 0;

std::string segment(int from, int to) {
    return std::string(from >= 0 ? MARK_NAMES[from] : "?") + ".." + MARK_NAMES[to];
}

bool sim_segment(int from, int to) {   // the simulation's own phases: Avia_UpdateAttached, the script, the objects
    return (from == 1 && to == 2) || (from == 2 && to == 3) || (from == 13 && to == 4);
}

uint32_t script_hash(const uint8_t* world) {
    Fnv f;
    const int count = at<int>(world, SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
    const uint8_t* stack = at<const uint8_t*>(world, SCRIPT_STACK);
    for (int i = 0; symbols && stack && i < count; ++i) {
        const uint8_t* sym = symbols + i * 0x18;
        if (at<uint8_t>(sym, 0x04) != 1) continue;
        if (sv_skipped(at<const char*>(sym, 0x00))) continue;
        const uint8_t* slot = stack + at<int>(sym, 0x0c) * 0xc;
        const uint8_t flags = at<uint8_t>(slot, 0);
        if ((flags & 2) && !(flags & 0x35)) f.add(at<uint32_t>(slot, 4));
    }
    return f.h;
}

void snapshot(const uint8_t* world, std::vector<Snap>& out, Globals& g) {
    out.clear();
    for (int l = 0; l < 16; ++l) {
        const uint8_t* list = world + WORLD_LAYERS + l * 0x10;
        const int count = at<int>(list, 0x04);
        void* const* items = at<void* const*>(list, 0x0c);
        for (int i = 0; items && i < count; ++i) {
            const void* o = items[i];
            if (!o) continue;
            const void* vid = at<const void*>(o, O_VID);
            if (g_ui_fix && is_ui_vid(vid)) continue;
            Snap n;
            n.o = o; n.nvid = vid ? at<int>(vid, V_NVID) : -1;
            n.flags = at<uint32_t>(o, O_FLAGS) & g_flags_mask & (g_mask_hide ? ~0x8000u : ~0u);
            n.x = at<uint32_t>(o, O_X); n.y = at<uint32_t>(o, O_X + 4); n.z = at<uint32_t>(o, O_Z);
            n.speed = at<uint32_t>(o, O_SPEED); n.hp = at<uint32_t>(o, O_HP); n.anim = at<uint32_t>(o, O_ANIMATION);
            n.dir = at<uint32_t>(o, O_DIRECTION); n.frame = at<uint32_t>(o, O_FRAME); n.timer = at<uint32_t>(o, O_TIMER);
            n.ncmd = at<uint32_t>(o, O_COMMANDS_COUNT);
            n.goal = at<const void*>(o, 0x3c); n.link = at<const void*>(o, 0x40); n.uplink = at<const void*>(o, 0x44);
            n.prio = at<const void*>(o, 0x6c);
            n.deep = 0;
            if (g_deep) {   // pointers kept as they are: within one run they compare as well as numbers
                Fnv d;
                const size_t size = class_size(vid);
                for (size_t k = 0x70; k + 4 <= size; k += 4) d.add(at<uint32_t>(o, k));
                d.add(at<uint32_t>(o, 0x04)); d.add(at<uint32_t>(o, 0x14)); d.add(at<uint32_t>(o, 0x18)); d.add(at<uint32_t>(o, 0x24));
                n.deep = d.h;
            }
            out.push_back(n);
        }
    }
    for (int p = 0; p < 4; ++p) {
        const void* player = at<const void*>(world, WORLD_PLAYERS + 4 * p);
        g.money[p] = player ? at<uint32_t>(player, 0x04) : 0;
        g.flagman[p] = player ? at<const void*>(player, 0x10) : nullptr;
        const void* fv = g.flagman[p] ? at<const void*>(g.flagman[p], O_VID) : nullptr;
        g.flagman_nvid[p] = fv ? at<int>(fv, V_NVID) : 0;
        g.pflags[p] = player ? at<uint32_t>(player, 0x28) : 0;
    }
    g.rand = *reinterpret_cast<const uint32_t*>(CRT_HOLDRAND);
    g.sv = script_hash(world);
    g.wflags = at<uint32_t>(world, WORLD_FLAGS);
    g.speed = at<uint32_t>(world, 0x0c);   // World.gameSpeed
    g.sim_calls = g_sim_calls;
}

int nvid_of(const void* vid) { return vid ? at<int>(vid, V_NVID) : -1; }
int army_of(uint32_t flags) { return static_cast<int>((flags >> 10) & 3); }
float as_float(uint32_t v) { float f; std::memcpy(&f, &v, 4); return f; }

bool g_watch_all = false;   // LOCOFIX_DET_WATCH=2: every change of the interface's phases, not only the first three
void report(const std::string& seg, const std::string& sig, const std::string& detail) {
    SigCount& c = g_sigs[seg + " " + sig];
    if (c.count++ == 0) c.first = g_step;
    c.last = g_step;
    if ((c.count <= 3 || g_watch_all) && g_watch_file) std::fprintf(g_watch_file, "W %u %s %s | %s\n", g_step, seg.c_str(), sig.c_str(), detail.c_str());
}

void diff_world(int from, int to) {
    const std::string seg = segment(from, to);
    const bool sim = sim_segment(from, to);
    char buf[512];
    // the globals first
    if (g_cur_g.rand != g_prev_g.rand) {
        std::snprintf(buf, sizeof buf, "%u sim calls", g_cur_g.sim_calls - g_prev_g.sim_calls);
        if (!sim) report(seg, "rand", buf);
    }
    for (int p = 0; p < 4; ++p) {
        if (g_cur_g.money[p] != g_prev_g.money[p]) {
            std::snprintf(buf, sizeof buf, "%d > %d", g_prev_g.money[p], g_cur_g.money[p]);
            report(seg, "money p" + std::to_string(p), buf);
        }
        if (g_cur_g.flagman[p] != g_prev_g.flagman[p]) {
            std::snprintf(buf, sizeof buf, "v%d > v%d", g_prev_g.flagman_nvid[p], g_cur_g.flagman_nvid[p]);
            report(seg, "flagman p" + std::to_string(p), buf);
        }
        if (g_cur_g.pflags[p] != g_prev_g.pflags[p]) {
            std::snprintf(buf, sizeof buf, "%08x > %08x", g_prev_g.pflags[p], g_cur_g.pflags[p]);
            report(seg, "pflags p" + std::to_string(p), buf);
        }
    }
    if (g_cur_g.sv != g_prev_g.sv && !sim) report(seg, "script vars", "");
    if (g_cur_g.speed != g_prev_g.speed) {
        std::snprintf(buf, sizeof buf, "%.2f > %.2f", as_float(g_prev_g.speed), as_float(g_cur_g.speed));
        report(seg, "game speed", buf);
    }
    if (g_cur_g.wflags != g_prev_g.wflags) {
        std::snprintf(buf, sizeof buf, "%08x > %08x", g_prev_g.wflags, g_cur_g.wflags);
        report(seg, "world flags", buf);
    }
    // the objects: a quick test first, most phases change nothing
    if (g_cur.size() == g_prev.size() && std::memcmp(g_cur.data(), g_prev.data(), g_cur.size() * sizeof(Snap)) == 0) return;
    std::unordered_map<const void*, size_t> before;
    before.reserve(g_prev.size() * 2);
    for (size_t i = 0; i < g_prev.size(); ++i) before.emplace(g_prev[i].o, i);
    std::vector<std::pair<std::string, std::string>> found;
    unsigned changed = 0;
    for (const Snap& n : g_cur) {
        auto it = before.find(n.o);
        if (it == before.end()) {
            ++changed;
            if (!sim) {
                std::snprintf(buf, sizeof buf, "new v%d a%d", n.nvid, army_of(n.flags));
                std::string sig = buf;
                std::snprintf(buf, sizeof buf, "at %.1f,%.1f", as_float(n.x), as_float(n.y));
                found.emplace_back(sig, buf);
            }
            continue;
        }
        const Snap& o = g_prev[it->second];
        before.erase(it);
        if (std::memcmp(&o, &n, sizeof(Snap)) == 0) continue;
        ++changed;
        if (sim) continue;
        std::string fields, detail;
        auto field = [&](const char* name, uint32_t a, uint32_t b, bool f) {
            if (a == b) return;
            fields += fields.empty() ? name : std::string(",") + name;
            char v[96];
            if (f) std::snprintf(v, sizeof v, " %s %.3f>%.3f", name, as_float(a), as_float(b));
            else std::snprintf(v, sizeof v, " %s %d>%d", name, static_cast<int>(a), static_cast<int>(b));
            detail += v;
        };
        field("vid", static_cast<uint32_t>(o.nvid), static_cast<uint32_t>(n.nvid), false);
        if (o.flags != n.flags) {
            fields += fields.empty() ? "flags" : ",flags";
            char v[64];
            std::snprintf(v, sizeof v, " flags %08x>%08x", o.flags, n.flags);
            detail += v;
        }
        field("x", o.x, n.x, true); field("y", o.y, n.y, true); field("z", o.z, n.z, true);
        field("speed", o.speed, n.speed, true); field("hp", o.hp, n.hp, false); field("anim", o.anim, n.anim, false);
        field("dir", o.dir, n.dir, false); field("frame", o.frame, n.frame, false); field("timer", o.timer, n.timer, false);
        field("ncmd", o.ncmd, n.ncmd, false);
        if (o.goal != n.goal) fields += fields.empty() ? "goal" : ",goal";
        if (o.link != n.link) fields += fields.empty() ? "link" : ",link";
        if (o.uplink != n.uplink) fields += fields.empty() ? "uplink" : ",uplink";
        if (o.prio != n.prio) fields += fields.empty() ? "prio" : ",prio";
        if (o.deep != n.deep) fields += fields.empty() ? "deep" : ",deep";
        std::snprintf(buf, sizeof buf, "chg v%d a%d %s", n.nvid, army_of(n.flags), fields.c_str());
        found.emplace_back(buf, detail);
    }
    for (const auto& gone : before) {
        ++changed;
        if (sim) continue;
        const Snap& o = g_prev[gone.second];
        std::snprintf(buf, sizeof buf, "del v%d a%d", o.nvid, army_of(o.flags));
        found.emplace_back(buf, "");
    }
    if (sim || found.size() > 50) {
        std::snprintf(buf, sizeof buf, "%u objects", changed);
        if (sim) {
            SigCount& c = g_seg_bulk[seg];
            if (c.count++ == 0) c.first = g_step;
            c.last = g_step;
        } else {
            report(seg, "bulk", buf);
        }
        return;
    }
    for (const auto& f : found) report(seg, f.first, f.second);
}

void write_summary() {
    if (g_sum_path.empty()) return;
    FILE* f = std::fopen(g_sum_path.c_str(), "w");
    if (!f) return;
    std::fprintf(f, "# step %u, level %s\n# C <count> <first step> <last step> <phases> <change>\n", g_step, g_level.c_str());
    for (const auto& c : g_sigs) std::fprintf(f, "C %u %u %u %s\n", c.second.count, c.second.first, c.second.last, c.first.c_str());
    for (const auto& c : g_seg_bulk)
        std::fprintf(f, "B %u %u %u %s (the simulation's own phase: frames it changed objects)\n", c.second.count, c.second.first,
                     c.second.last, c.first.c_str());
    std::fprintf(f, "# X <count> <first step> <last step> <phase> <field> <address>\n");
    for (const auto& c : g_xs) std::fprintf(f, "X %u %u %u %s\n", c.second.count, c.second.first, c.second.last, c.first.c_str());
    std::fclose(f);
}

// ---- LOCOFIX_DET_INPUTWATCH: who touches the input state ----
// The watched fields: LOCOFIX_DET_INPUTWATCH=1 the input state (buttons, worldX, screenX, key), or up to four
// names of: buttons worldX worldY screenX screenY key (Mouse, World +0x230), camX camY (the camera, +0x44/+0x48),
// army (the local player's, +0x21c), scroll (+0x30), wflags (+0x04), flag0-3 (player n's flagman, Player +0x10),
// pflags0-3 (Player +0x28), env / wind (Graphics +0xba8 / +0xbb0: the environment bits and the wind).
struct WatchField { const char* name; int player; size_t offset; };
const WatchField WATCH_FIELDS[] = {
    {"buttons", -1, 0x230}, {"worldX", -1, 0x238}, {"worldY", -1, 0x23c}, {"screenX", -1, 0x240}, {"screenY", -1, 0x244},
    {"key", -1, 0x248}, {"camX", -1, 0x44}, {"camY", -1, 0x48}, {"army", -1, 0x21c}, {"scroll", -1, 0x30},
    {"wflags", -1, 0x04}, {"speed", -1, 0x0c}, {"flag0", 0, 0x10}, {"flag1", 1, 0x10}, {"flag2", 2, 0x10}, {"flag3", 3, 0x10},
    {"pflags0", 0, 0x28}, {"pflags1", 1, 0x28}, {"pflags2", 2, 0x28}, {"pflags3", 3, 0x28},
    {"env", -2, 0xba8}, {"wind", -2, 0xbb0}};   // -2: the Graphics object (g_graphics 0x4a9a14): environment bits, wind
const WatchField* g_watched[4] = {};
int g_watched_count = 0;
const char* INPUT_FIELDS[4] = {"", "", "", ""};
bool g_drs_set = false;
bool g_self_access = false;
bool g_watch_noscene = false;   // LOCOFIX_DET_INPUTWATCH_NOSCENE=1: the breakpoints off while the scene is drawn
DWORD g_dr7 = 0;
void set_dr7(DWORD dr7) {
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    GetThreadContext(GetCurrentThread(), &c);
    c.Dr7 = dr7;
    SetThreadContext(GetCurrentThread(), &c);
}   // the probe's own reads of the input state (the record, the playback) are not reported

std::string where(uintptr_t eip) {
    char buf[64];
    const uintptr_t self = reinterpret_cast<uintptr_t>(&__ImageBase);
    if (eip >= 0x400000 && eip < 0x600000) std::snprintf(buf, sizeof buf, "exe:%08x", static_cast<unsigned>(eip));
    else if (eip >= self && eip < self + 0x1000000) std::snprintf(buf, sizeof buf, "LocoFix+%x", static_cast<unsigned>(eip - self));
    else std::snprintf(buf, sizeof buf, "other:%08x", static_cast<unsigned>(eip));
    return buf;
}

// The caller of the code that touched a watched field: the first value on the stack that is a return address into the
// exe (the byte before it ends a call: E8 rel32, FF 15 [abs], FF /2 with a register or [reg+disp8]).
bool returns_after_call(uintptr_t v) {
    if (v < 0x401005 || v >= 0x46f000) return false;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(v);
    return p[-5] == 0xE8 || (p[-6] == 0xFF && p[-5] == 0x15) || (p[-2] == 0xFF && (p[-1] & 0xF8) == 0xD0) ||
           (p[-3] == 0xFF && (p[-2] & 0xF8) == 0x50) || (p[-6] == 0xFF && (p[-5] & 0xF8) == 0x90);
}
std::string caller_of(const CONTEXT* c) {
    const uintptr_t* sp = reinterpret_cast<const uintptr_t*>(c->Esp);
    for (int i = 0; i < 48; ++i)
        if (!IsBadReadPtr(sp + i, 4) && returns_after_call(sp[i])) {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(sp[i]));
            return buf;
        }
    return "?";
}

LONG CALLBACK input_watch_handler(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* c = e->ContextRecord;
    const DWORD hit = c->Dr6 & 0xf;
    if (!hit) return EXCEPTION_CONTINUE_SEARCH;
    if (g_self_access) { c->Dr6 = 0; return EXCEPTION_CONTINUE_EXECUTION; }
    for (int i = 0; i < 4; ++i) {
        if (!(hit & (1u << i))) continue;
        // the address is that of the instruction after the access; the phase is the one the frame is in
        const char* phase = g_last_mark >= 0 ? MARK_NAMES[g_last_mark] : "-";
        const std::string key = std::string(phase) + " " + INPUT_FIELDS[i] + " " + where(c->Eip) + " <- " + caller_of(c);
        SigCount& x = g_xs[key];
        if (x.count++ == 0) {
            x.first = g_step;
            if (g_input_file) std::fprintf(g_input_file, "X %u %s\n", g_step, key.c_str());
        }
        x.last = g_step;
    }
    c->Dr6 = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

void set_input_breakpoints(const uint8_t* world) {
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    DWORD* dr[4] = {&c.Dr0, &c.Dr1, &c.Dr2, &c.Dr3};
    DWORD dr7 = 0;
    for (int i = 0; i < g_watched_count; ++i) {
        const WatchField* f = g_watched[i];
        const uint8_t* base = f->player == -2 ? *reinterpret_cast<const uint8_t* const*>(0x4a9a14)
                            : f->player < 0 ? world : at<const uint8_t*>(world, WORLD_PLAYERS + 4 * f->player);
        if (!base) continue;
        *dr[i] = static_cast<DWORD>(reinterpret_cast<uintptr_t>(base + f->offset));
        INPUT_FIELDS[i] = f->name;
        dr7 |= (1u << (2 * i)) | (3u << (16 + 4 * i)) | (3u << (18 + 4 * i));   // local, read/write, 4 bytes
    }
    c.Dr7 = dr7;
    g_dr7 = dr7;
    const uintptr_t mouse = reinterpret_cast<uintptr_t>(world + WORLD_MOUSE);
    const BOOL ok = SetThreadContext(GetCurrentThread(), &c);
    CONTEXT check = {};
    check.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    GetThreadContext(GetCurrentThread(), &check);
    patch::log("test: determinism probe - input breakpoints at %08x: %s (dr7 %08lx)", static_cast<unsigned>(mouse),
               ok && check.Dr7 == dr7 ? "set" : "NOT set", static_cast<unsigned long>(check.Dr7));
}


// ---- LOCOFIX_DET_FUZZ=<seed>[,<period>]: random commands through the engine's own functions, for both armies ----
// Every 1..2*period steps (120 by default) one of: a train to a random point (Engine_CommandToPoint, COM_ENGINE_MOVE /
// MINE), a train at a random object (Engine_SetTrainCommand, LINK / CLASH / ATTACK / ONEATTACK), a train stopped, a
// depot's build list entry queued (Depo_AddToQueue), a queue entry paused or resumed (Depo_TogglePause), a player's
// flagman set (Player vtable slot 5). The generator is the probe's own: two runs with one seed get the same commands
// at the same steps, whatever else differs between them. "F <step> ..." lines in the probe's file.
unsigned g_fuzz = 0, g_fuzz_next = 0, g_fuzz_period = 120;
unsigned fuzz_rand() { g_fuzz = g_fuzz * 1103515245u + 12345u; return (g_fuzz >> 8) & 0xffffff; }
void fuzz_step(uint8_t* world) {
    if (!g_fuzz || g_step < g_fuzz_next) return;
    g_fuzz_next = g_step + 1 + fuzz_rand() % (2 * g_fuzz_period);
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(0x4a9c10);
    if (!map) return;
    std::vector<void*> engines[2], depots[2], targets;
    void* const* units = at<void* const*>(map, 0x40);
    for (int i = 0; units && i < at<int>(map, 0x38); ++i) {
        void* u = units[i];
        const void* vid = u ? at<const void*>(u, O_VID) : nullptr;
        if (!vid || (at<uint32_t>(u, O_FLAGS) & 0x100) || at<int>(u, O_HP) <= 0) continue;
        const int cls = at<int>(vid, 0x10);
        const int army = army_of(at<uint32_t>(u, O_FLAGS));
        if (cls == 21 && army < 2) engines[army].push_back(u);
        if (cls == 24 && army < 2) depots[army].push_back(u);
        if (cls == 2 || cls == 3 || cls == 4 || cls == 20 || cls == 21 || cls == 24 || cls == 25) targets.push_back(u);
    }
    const int army = static_cast<int>(fuzz_rand() % 2);
    const int action = static_cast<int>(fuzz_rand() % 7);
    const float w = at<float>(world, 0x28), h = at<float>(world, 0x2c);
    using ToPoint_t = void(__fastcall*)(void*, void*, int, int, int);
    using SetCommand_t = int(__fastcall*)(void*, void*, int, void*, void*, void*);
    using DepoInt_t = int(__fastcall*)(void*, void*, int);
    if ((action <= 2) && !engines[army].empty()) {
        void* e = engines[army][fuzz_rand() % engines[army].size()];
        if (action == 0) {
            const int com = 23 + static_cast<int>(fuzz_rand() % 2);
            const int x = static_cast<int>(fuzz_rand() % static_cast<unsigned>(w > 1 ? w : 1));
            const int y = static_cast<int>(fuzz_rand() % static_cast<unsigned>(h > 1 ? h : 1));
            reinterpret_cast<ToPoint_t>(0x442e20)(e, nullptr, com, x, y);
            std::fprintf(g_file, "F %u a%d point com %d %d,%d\n", g_step, army, com, x, y);
        } else if (action == 1 && !targets.empty()) {
            void* t = targets[fuzz_rand() % targets.size()];
            const int com = 26 + static_cast<int>(fuzz_rand() % 4);
            if (t != e) reinterpret_cast<SetCommand_t>(0x4078f0)(e, nullptr, com, t, nullptr, nullptr);
            std::fprintf(g_file, "F %u a%d goal com %d v%d\n", g_step, army, com, nvid_of(at<const void*>(t, O_VID)));
        } else {
            reinterpret_cast<SetCommand_t>(0x4078f0)(e, nullptr, 0, nullptr, nullptr, nullptr);
            std::fprintf(g_file, "F %u a%d stop\n", g_step, army);
        }
    } else if ((action == 3 || action == 4) && !depots[army].empty()) {
        uint8_t* d = static_cast<uint8_t*>(depots[army][fuzz_rand() % depots[army].size()]);
        if (action == 3) {
            const int n = at<int>(d, 0x90 + 0x04);
            const short* items = at<const short*>(d, 0x90 + 0x0c);
            if (n > 0 && items) {
                const int nvid = items[fuzz_rand() % static_cast<unsigned>(n)];
                reinterpret_cast<DepoInt_t>(0x404dd0)(d, nullptr, nvid);
                std::fprintf(g_file, "F %u a%d queue v%d\n", g_step, army, nvid);
            }
        } else if (at<int>(d, 0x494) > 0) {
            const int index = static_cast<int>(fuzz_rand() % static_cast<unsigned>(at<int>(d, 0x494)));
            reinterpret_cast<DepoInt_t>(0x4050e0)(d, nullptr, index);
            std::fprintf(g_file, "F %u a%d pause %d\n", g_step, army, index);
        }
    } else if (action >= 5) {
        void* player = at<void*>(world, WORLD_PLAYERS + 4 * army);
        std::vector<void*> own;
        for (void* t : targets) if (army_of(at<uint32_t>(t, O_FLAGS)) == army) own.push_back(t);
        if (player && !own.empty()) {
            void* u = own[fuzz_rand() % own.size()];
            using SetFlagman_t = void(__fastcall*)(void*, void*, void*);
            reinterpret_cast<SetFlagman_t>(at<const uintptr_t*>(player, 0)[5])(player, nullptr, u);
            std::fprintf(g_file, "F %u a%d flagman v%d\n", g_step, army, nvid_of(at<const void*>(u, O_VID)));
        }
    }
}

// ---- LOCOFIX_DET_REC / PLAY: the input state after Game_Step ----
void input_after_step(uint8_t* world) {
    uint8_t* mouse = world + WORLD_MOUSE;
    g_self_access = true;
    if (g_rec_file && std::memcmp(mouse, g_mouse_last, MOUSE_SIZE) != 0) {
        std::memcpy(g_mouse_last, mouse, MOUSE_SIZE);
        std::fprintf(g_rec_file, "I %u %u", g_level_index, g_step);
        for (size_t k = 0; k < MOUSE_SIZE; k += 4) std::fprintf(g_rec_file, " %08x", at<uint32_t>(mouse, k));
        std::fputc('\n', g_rec_file);
    }
    if (g_playing) {
        const uint64_t now = (static_cast<uint64_t>(g_level_index) << 32) | g_step;
        if (now > g_play_last + 600 && !g_closing) {   // the record is over (the player closed the window there)
            g_closing = true;
            std::fflush(g_file);
            if (g_watch_file) std::fflush(g_watch_file);
            write_summary();
            patch::log("test: determinism probe - the input record ended, closing");
            ExitProcess(0);
        }
        auto it = g_play.find(now);
        if (it != g_play.end()) std::memcpy(g_mouse_last, it->second.data(), MOUSE_SIZE);
        std::memcpy(mouse, g_mouse_last, MOUSE_SIZE);
    }
    g_self_access = false;
}

void load_play(const char* path) {
    FILE* f = std::fopen(path, "r");
    if (!f) { patch::log("test: determinism probe - no input record %s", path); return; }
    char line[256];
    unsigned n = 0;
    while (std::fgets(line, sizeof line, f)) {
        unsigned level, step, v[7];
        if (std::sscanf(line, "I %u %u %x %x %x %x %x %x %x", &level, &step, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) != 9) continue;
        std::vector<uint8_t> bytes(MOUSE_SIZE);
        std::memcpy(bytes.data(), v, MOUSE_SIZE);
        g_play[(static_cast<uint64_t>(level) << 32) | step] = bytes;
        { const uint64_t key = (static_cast<uint64_t>(level) << 32) | step; if (key > g_play_last) g_play_last = key; }
        ++n;
    }
    std::fclose(f);
    g_playing = true;
    patch::log("test: determinism probe - playing back %u input states of %s", n, path);
}

void mark_impl(int id) {
    g_det_phase = MARK_PHASE[id];
    static bool input_seen = false;   // once: the players' input phase runs (a match's commands are taken in it)
    if (id == 10 && !input_seen) {
        input_seen = true;
        patch::log("test: determinism probe - the players' input phase (HandleInput) runs at step %u", g_step);
    }
    if (g_poison >= 0) poison_stack();
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!world || (at<uint32_t>(world, WORLD_FLAGS) & 0x20)) {   // a level loads
        g_have_prev = false;
        g_last_mark = id;
        return;
    }
    if (g_input_watch && !g_drs_set) {
        g_drs_set = true;
        set_input_breakpoints(world);
    }
    if (g_watch_noscene && g_drs_set && (id == 12 || id == 13)) set_dr7(id == 12 ? 0 : g_dr7);
    if (g_watch) {
        g_self_access = true;
        snapshot(world, g_cur, g_cur_g);
        g_self_access = false;
        if (g_have_prev) diff_world(g_last_mark, id);
        std::swap(g_prev, g_cur);
        g_prev_g = g_cur_g;
        g_have_prev = true;
    }
    g_last_mark = id;
    if (id == 0 && (g_watch || g_input_watch) && (g_step < g_sum_written || g_step - g_sum_written >= 600)) {
        g_sum_written = g_step;
        write_summary();
        if (g_watch_file) std::fflush(g_watch_file);
        if (g_input_file) std::fflush(g_input_file);
        if (g_rec_file) std::fflush(g_rec_file);
    }
}

using GameStep_t = int(__fastcall*)(void* world, void* edx);
GameStep_t g_game_step = nullptr;

int __fastcall GameStep_det(void* world_, void* edx) {
    const uint8_t* world = static_cast<const uint8_t*>(world_);
    mark_impl(0);
    const char* level = at<const char*>(world, WORLD_LEVEL_FILE);
    if (!(at<uint32_t>(world, WORLD_FLAGS) & 0x20)) {   // not while a level loads
        if ((level ? level : "") != g_level) {
            g_level = level ? level : "";
            g_step = 0;
            ++g_level_index;
            std::fprintf(g_file, "L %s\n", g_level.c_str());
            if (g_rec_file) std::fprintf(g_rec_file, "L %u %s\n", g_level_index, g_level.c_str());
            if (g_watch_file) std::fprintf(g_watch_file, "L %s\n", g_level.c_str());
            if (g_input_file) std::fprintf(g_input_file, "L %s\n", g_level.c_str());
        }
        write_step(world);
        g_sim_calls = g_view_calls = 0;
        ++g_step;
        const bool menu = g_level.find("logo.map") != std::string::npos || g_level.find("menu.map") != std::string::npos;
        if (g_stop_after && !menu && g_step >= g_stop_after && !g_closing) {
            g_closing = true;
            std::fflush(g_file);
            if (g_callers_file) std::fflush(g_callers_file);
            patch::log("test: determinism probe - %u steps of %s done, closing", g_step, g_level.c_str());
            ExitProcess(0);   // the probe's file is all a run leaves to compare
        }
    }
    if (!(at<uint32_t>(world, WORLD_FLAGS) & 0x20)) {
        for (int i = 0; i < g_order_count; ++i) {
            const Order& o = g_orders[i];
            if (o.step + 1 != g_step) continue;   // given right after the hash of step o.step
            // the army's car of VID nvid (the first such in the unit list), else the army's flagman
            void* train = nullptr;
            if (o.nvid >= 0)
                if (const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(0x4a9c10)) {
                    void* const* units = at<void* const*>(map, 0x40);
                    for (int u = 0; units && u < at<int>(map, 0x38) && !train; ++u) {
                        const void* uv = units[u] ? at<const void*>(units[u], O_VID) : nullptr;
                        if (uv && at<int>(uv, 0x10) == 21 && at<int>(uv, V_NVID) == o.nvid &&
                            ((at<uint32_t>(units[u], O_FLAGS) >> 10) & 3) == static_cast<uint32_t>(o.army & 3))
                            train = units[u];
                    }
                }
            void* player = at<void*>(world, WORLD_PLAYERS + 4 * (o.army & 3));
            if (!train) train = player ? at<void*>(player, 0x10) : nullptr;
            const void* vid = train ? at<const void*>(train, O_VID) : nullptr;
            if (!vid || at<int>(vid, 0x10) != 21) {
                std::fprintf(g_file, "O %u army %d: no train as the flagman\n", o.step, o.army);
                continue;
            }
            if (g_select && player) {   // LOCOFIX_DET_SELECT=1: the train also made the army's flagman (the player's selection)
                using SetFlagman_t = void(__fastcall*)(void* player, void* edx, void* unit);
                const uintptr_t* vtable = at<const uintptr_t*>(player, 0);
                reinterpret_cast<SetFlagman_t>(vtable[5])(player, nullptr, train);
            }
            using ToPoint_t = void(__fastcall*)(void* engine, void* edx, int com, int x, int y);
            reinterpret_cast<ToPoint_t>(0x442e20)(train, nullptr, o.com, o.x, o.y);
            std::fprintf(g_file, "O %u army %d com %d to %d,%d\n", o.step, o.army, o.com, o.x, o.y);
        }
    }
    if (g_fpu_cw >= 0) {
        uint16_t cw = static_cast<uint16_t>(g_fpu_cw);
        __asm fldcw cw
    }
    if (!(at<uint32_t>(world, WORLD_FLAGS) & 0x20)) {
        player_orders_commands(true);   // the match's commands of the turn: a player's order seen (player_orders.cpp, only looks)
        mp_step(static_cast<uint8_t*>(world_));
        player_orders_commands(false);
        fuzz_step(static_cast<uint8_t*>(world_));
        money_test_step();
    }
    const int result = g_game_step(world_, edx);
    if (g_squall_fix && !(at<uint32_t>(world, WORLD_FLAGS) & 0x20))
        if (void* graphics = *reinterpret_cast<void**>(0x4a9a14))
            reinterpret_cast<void(__fastcall*)(void*, void*)>(0x4102d0)(graphics, nullptr);   // the squall's wind
    if (!(at<uint32_t>(world, WORLD_FLAGS) & 0x20)) input_after_step(static_cast<uint8_t*>(world_));
    mark_impl(1);
    return result;
}

}  // namespace

// Level_Load's timeGetTime for the seed (0x41d1a9, ebx = the world): g_realTime starts at a fixed value before
// anything of the level is made. LOCOFIX_DET_ARMY=<n> makes army n the local player's for the load and all of the
// level - what another player's machine would have: own_army.cpp, the one writer of World.army, asks det_local_army.
int g_det_army = -1;
int det_local_army() { return g_det_army; }
extern "C" void __cdecl det_mark_ui_vids(uint8_t* world) {
    if (!g_ui_fix || !world) return;
    for (int n = 0; n < 0x800; ++n) {
        uint8_t* vid = *reinterpret_cast<uint8_t**>(world + 0x294 + 4 * n);
        if (vid && is_ui_vid(vid)) *reinterpret_cast<uint32_t*>(vid + 0x14) |= 0x1000000u;
    }
}
extern "C" void __cdecl det_fpu_set() {   // LOCOFIX_DET_FPU: the control word also for the load (the level is made before step 0)
    if (g_fpu_cw < 0) return;
    uint16_t cw = static_cast<uint16_t>(g_fpu_cw);
    __asm fldcw cw
}
// LOCOFIX_DET_FPUPRESERVE=1: SetCooperativeLevel (0x414791: push hwnd / push ddraw / call [ecx+0x50]) gets
// DDSCL_FPUPRESERVE (0x1000) next to the game's flags, so Direct3D leaves the x87 control word alone.
extern "C" uintptr_t g_coop_ret = 0;
extern "C" __declspec(naked) void det_coop() {
    __asm {
        or dword ptr [esp + 4], 0x1000
        pop dword ptr [g_coop_ret]
        push edx
        push eax
        call dword ptr [ecx + 0x50]
        jmp dword ptr [g_coop_ret]
    }
}
// LOCOFIX_DET_CIVFIX=1: CivRobot_Construct (0x4371cf: mov [esi], 0x4759b0) also zeroes +0xb4, the field
// CivRobot_Action reads before it ever writes it - the fix of that read on its own, without zeroing the whole heap.
extern "C" __declspec(naked) void det_civ_construct() {
    __asm {
        mov dword ptr [esi], 0x4759b0
        mov dword ptr [esi + 0xb4], 0
        ret
    }
}
extern "C" void __cdecl det_mp_level_start();
extern "C" __declspec(naked) void det_level_start() {
    __asm {
        call det_fpu_set
        call det_mp_level_start
        push ebx
        call det_mark_ui_vids
        add esp, 4
        mov eax, 1000000
        mov ds:[0x4a9d68], eax
        ret
    }
}

extern "C" void __cdecl det_mark(int id) { mark_impl(id); }

// For mp.cpp (the network mode runs on the probe's machinery).
unsigned det_step() { return g_step ? g_step - 1 : 0; }
unsigned det_next_step() { return g_step; }   // the step the next Game_Step starts
void det_request_dump(unsigned step) { g_dump_step = static_cast<int>(step); }   // mp.cpp: the state after a desync
void det_flush() { if (g_file) std::fflush(g_file); }   // mp.cpp: the log complete before a desync's report
// A script int variable by its name (0 when there is none): mp.cpp reads pvp_result (pvp_tact.lgc).
int det_script_int(const char* name) {
    const uint8_t* world = *reinterpret_cast<const uint8_t* const*>(G_WORLD);
    if (!world) return 0;
    const int count = at<int>(world, SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
    const uint8_t* stack = at<const uint8_t*>(world, SCRIPT_STACK);
    for (int i = 0; symbols && stack && i < count; ++i) {
        const uint8_t* sym = symbols + i * 0x18;
        const char* n = at<const char*>(sym, 0x00);
        if (at<uint8_t>(sym, 0x04) != 1 || !n || std::strcmp(n, name) != 0) continue;
        const uint8_t* slot = stack + at<int>(sym, 0x0c) * 0xc;
        return (at<uint8_t>(slot, 0) & 2) ? at<int>(slot, 4) : 0;
    }
    return 0;
}
// An int variable of the running script by its name, for a caller that asks every frame (mods.cpp: the build mode's
// BuildTook in every player's input): the symbol's index is looked up once per loaded script - the symbols' table and
// their count are the key, `cache` the caller's - and the value's place is read from the stack each call. nullptr when
// the script has no such int variable.
struct DetScriptCache { const void* symbols; int count; int index; };   // the same in mods.cpp
int* det_script_int_at(const char* name, DetScriptCache& cache) {
    uint8_t* world = *reinterpret_cast<uint8_t* const*>(G_WORLD);
    if (!world) return nullptr;
    const int count = at<int>(world, SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = at<const uint8_t*>(world, SCRIPT_SYMBOLS);
    uint8_t* stack = at<uint8_t*>(world, SCRIPT_STACK);
    if (!symbols || !stack) return nullptr;
    // the key (the table and its count) says when to search early; the hit is made certain by the symbol at the index:
    // another script's table can come back at the same address with as many symbols and the name elsewhere or absent;
    // an absent name stays absent until the key changes - wrong at worst for a new script that has it (no swallow then),
    // never another variable read or written
    const auto named = [&](int i) {
        const uint8_t* sym = symbols + i * 0x18;
        const char* n = at<const char*>(sym, 0x00);
        return at<uint8_t>(sym, 0x04) == 1 && n && std::strcmp(n, name) == 0;
    };
    if (cache.symbols != symbols || cache.count != count || cache.index >= count ||
        (cache.index >= 0 && !named(cache.index))) {
        cache.symbols = symbols;
        cache.count = count;
        cache.index = -1;
        for (int i = 0; i < count; ++i) {
            const uint8_t* sym = symbols + i * 0x18;
            const char* n = at<const char*>(sym, 0x00);
            if (at<uint8_t>(sym, 0x04) == 1 && n && std::strcmp(n, name) == 0) { cache.index = i; break; }
        }
        patch::log("script: %s searched in a table of %d symbols at %p - %s %d", name, count, symbols,
                   cache.index < 0 ? "absent," : "symbol", cache.index);
    }
    if (cache.index < 0) return nullptr;
    uint8_t* slot = stack + at<int>(symbols + cache.index * 0x18, 0x0c) * 0xc;
    return (slot[0] & 2) ? reinterpret_cast<int*>(slot + 4) : nullptr;
}
uint32_t det_last_hash() { return g_last_hash; }

// The script's logic for the network match's handshake (mp.cpp): the same for two games whose scripts differ only in
// their texts (write_step above, "The script's code"); `readable` false when the code could not be read into its
// instructions - the hash is then of its bytes as they are.
uint32_t det_script_logic(const uint8_t* world, bool* readable) {
    CodeMap m;
    const uint8_t* code = world ? at<const uint8_t*>(world, 0x14c + 0x34) : nullptr;
    const int size = world ? at<int>(world, 0x14c + 0x38) : 0;
    decode(m, code, size);
    if (readable) *readable = m.ok;
    if (m.ok) return m.logic;
    Fnv c;
    for (int i = 0; code && i < size; ++i) c.add(code[i]);
    return c.h;
}
bool det_is_ui_vid(const void* vid) { return is_ui_vid(vid); }
extern "C" void __cdecl det_mp_level_start() { mp_level_start(); }

// The calls of GameWorld_Run around which the frame's phases are told apart (the callers log's phase, the watch's
// borders): World_CallScript (s), Menu_Update (m), MouseTip_Update (t), World_UpdateScroll (c), each player's
// HandleInput (i, Player vtable slot 6). Each gets a naked wrapper that marks the border before and after the
// original call (callee-cleaned or not: the return address is kept aside, so the original returns to the wrapper).
extern "C" uintptr_t g_det_ret[5] = {};
extern "C" uintptr_t g_det_target[5] = {0x41f590, 0x424290, 0x4257f0, 0x41c830, 0};
#define DET_WRAP(n)                                    \
    extern "C" __declspec(naked) void det_wrap_##n() { \
        __asm pushad                                    \
        __asm push 2 + 2 * n                            \
        __asm call det_mark                             \
        __asm add esp, 4                                \
        __asm popad                                     \
        __asm pop dword ptr [g_det_ret + 4 * n]         \
        __asm call dword ptr [g_det_target + 4 * n]     \
        __asm pushad                                    \
        __asm push 3 + 2 * n                            \
        __asm call det_mark                             \
        __asm add esp, 4                                \
        __asm popad                                     \
        __asm push dword ptr [g_det_ret + 4 * n]        \
        __asm ret                                       \
    }
DET_WRAP(0)
DET_WRAP(1)
DET_WRAP(2)
DET_WRAP(3)
DET_WRAP(4)

// test.cpp's install_test_mode (test mode only).
bool mp_installing();                  // mp.cpp: install_mp is running - every part of the match must go in
void mp_hook_missing(const char* what);   // mp.cpp: the match will not start, with this reason

// A part of the probe that could not go in: a line in LocoFix.log; in a match it stops the match from starting.
void det_missing(const char* what) {
    patch::log("test: determinism probe - %s", what);
    if (mp_installing()) mp_hook_missing(what);
}

// A match's side before install_mp has run (--mp-army still on the command line, mp.cpp takes it out).
static bool match_to_come() {
    const char* at = GetCommandLineA();
    while (*at) {
        while (*at == ' ' || *at == '	') ++at;
        if (patch::read_token(at) == "--mp-army") return true;
    }
    return false;
}

void install_determinism() {
    // test mode and the network mode (mp.cpp) can both ask for it; test mode asks first, before a match has set
    // LOCOFIX_DET, so only an ask with LOCOFIX_DET set counts (a match's side in test mode, its input from the test).
    // A match's side waits for the match's own ask whatever the environment held: its LOCOFIX_DET and the match's
    // settings (mp.cpp) go in together, or the two machines would hash different things (a false DESYNC)
    static bool installed = false;
    if (installed) return;
    if (!mp_installing() && match_to_come()) return;
    char value[MAX_PATH + 16] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_DET", value, sizeof value)) return;
    installed = true;
    g_step_ms = std::atoi(value);
    if (g_step_ms <= 0 || g_step_ms > 71) return;
    const char* comma = std::strchr(value, ',');
    const std::string file = comma && comma[1] ? comma + 1 : "logs\\det.txt";
    g_file = std::fopen(file.c_str(), "w");
    if (!g_file) {
        patch::log("test: determinism probe - %s could not be written", file.c_str());
        return;
    }
    char split[8] = {};
    g_split = GetEnvironmentVariableA("LOCOFIX_DET_SPLIT", split, sizeof split) && split[0] == '1';
    char dump[16] = {};
    if (GetEnvironmentVariableA("LOCOFIX_DET_DUMP", dump, sizeof dump)) g_dump_step = std::atoi(dump);
    if (GetEnvironmentVariableA("LOCOFIX_DET_DUMPRAW", dump, sizeof dump)) g_dump_raw = std::atoi(dump) & ~3;
    char callers[8] = {};
    if (GetEnvironmentVariableA("LOCOFIX_DET_CALLERS", callers, sizeof callers) && callers[0] == '1')
        g_callers_file = std::fopen((file + ".callers").c_str(), "w");
    char opt[512] = {};
    if (GetEnvironmentVariableA("LOCOFIX_DET_FULLFLAGS", opt, sizeof opt) && opt[0] == '1') g_flags_mask = 0xffffffffu;
    g_nodraw = GetEnvironmentVariableA("LOCOFIX_DET_NODRAW", opt, sizeof opt) && opt[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_DET_ARMY", opt, sizeof opt)) g_det_army = std::atoi(opt) & 3;
    if (GetEnvironmentVariableA("LOCOFIX_DET_FPU", opt, sizeof opt)) g_fpu_cw = static_cast<int>(std::strtoul(opt, nullptr, 16) & 0xffff);
    if (GetEnvironmentVariableA("LOCOFIX_DET_FPUPRESERVE", opt, sizeof opt) && opt[0] == '1') {
        const uint8_t coop[] = {0x8B, 0x96, 0xD0, 0x0B, 0x00, 0x00, 0x52, 0x50, 0xFF, 0x51, 0x50};
        if (patch::check(0x41478b, coop, sizeof coop)) {
            patch::write_call(0x414791, nullptr, 0, reinterpret_cast<void*>(&det_coop), 5);
            patch::log("test: determinism probe - SetCooperativeLevel with DDSCL_FPUPRESERVE");
        } else {
            det_missing("SetCooperativeLevel is not as expected, no DDSCL_FPUPRESERVE");
        }
    }
    g_ui_fix = GetEnvironmentVariableA("LOCOFIX_DET_UIFIX", opt, sizeof opt) && opt[0] == '1';
    g_ui_rand = GetEnvironmentVariableA("LOCOFIX_DET_UIRAND", opt, sizeof opt) && opt[0] == '1';
    g_deep = GetEnvironmentVariableA("LOCOFIX_DET_DEEP", opt, sizeof opt) && opt[0] == '1';
    g_code_hash = GetEnvironmentVariableA("LOCOFIX_DET_CODEHASH", opt, sizeof opt) && opt[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_DET_FUZZ", opt, sizeof opt) && opt[0]) {
        g_fuzz = static_cast<unsigned>(std::strtoul(opt, nullptr, 10)) | 1u;
        if (const char* c = std::strchr(opt, ',')) g_fuzz_period = static_cast<unsigned>(std::atoi(c + 1)) | 1u;
    }
    g_mask_hide = GetEnvironmentVariableA("LOCOFIX_DET_MASKHIDE", opt, sizeof opt) && opt[0] == '1';
    g_squall_fix = GetEnvironmentVariableA("LOCOFIX_DET_SQUALLFIX", opt, sizeof opt) && opt[0] == '1';
    static char skip[4096];
    if (GetEnvironmentVariableA("LOCOFIX_DET_SVSKIP", skip, sizeof skip))
        for (const char* p = skip; *p;) {
            const char* comma = std::strchr(p, ',');
            const size_t n = comma ? static_cast<size_t>(comma - p) : std::strlen(p);
            if (n) g_sv_skip.emplace_back(p, n);
            if (!comma) break;
            p = comma + 1;
        }
    if (g_squall_fix) {   // Graphics_DrawScene's call of Graphics_UpdateSquall (0x40f6a7) taken out
        const uint8_t call_squall[] = {0xE8, 0x24, 0x0C, 0x00, 0x00};
        const uint8_t nops[] = {0x90, 0x90, 0x90, 0x90, 0x90};
        if (patch::check(0x40f6a7, call_squall, sizeof call_squall)) patch::write(0x40f6a7, nops, sizeof nops);
        else if (patch::check(0x40f6a7, nops, sizeof nops)) {   // logic_side.cpp's: after the scene, in every game
            patch::log("test: determinism probe - the squall is already after the scene (logic_side.cpp), no SQUALLFIX");
            g_squall_fix = false;
        } else {
            det_missing("the squall's call is not as expected");
            g_squall_fix = false;
        }
    }
    g_select = GetEnvironmentVariableA("LOCOFIX_DET_SELECT", opt, sizeof opt) && opt[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_DET_ORDERS", opt, sizeof opt)) {
        for (const char* at_ = opt; *at_ && g_order_count < 64;) {
            Order o = {0, 0, 23, 0, 0, -1};
            const int n = std::sscanf(at_, "%u:%d:%d:%d:%d:%d", &o.step, &o.army, &o.x, &o.y, &o.com, &o.nvid);
            if (n >= 4) g_orders[g_order_count++] = o;
            const char* next = std::strchr(at_, ';');
            if (!next) break;
            at_ = next + 1;
        }
    }
    g_zero_alloc = GetEnvironmentVariableA("LOCOFIX_DET_ZEROALLOC", opt, sizeof opt) && opt[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_DET_POISON", opt, sizeof opt) && opt[0]) {
        if (opt[0] == 'r') g_poison = 256, g_poison_state = static_cast<unsigned>(std::strtoul(opt + 1, nullptr, 10)) | 1u;
        else g_poison = static_cast<int>(std::strtoul(opt, nullptr, 16) & 0xff);
    }
    if (GetEnvironmentVariableA("LOCOFIX_DET_CIVFIX", opt, sizeof opt) && opt[0] == '1') {
        const uint8_t civ_vtable[] = {0xC7, 0x06, 0xB0, 0x59, 0x47, 0x00};
        if (patch::check(0x4371cf, civ_vtable, sizeof civ_vtable))
            patch::write_call(0x4371cf, nullptr, 0, reinterpret_cast<void*>(&det_civ_construct), 6);
        else
            det_missing("CivRobot_Construct is not as expected, no CIVFIX");
    }
    char jit[32] = {};
    const bool jitter = GetEnvironmentVariableA("LOCOFIX_DET_HEAPJIT", jit, sizeof jit) != 0;
    if (jitter || g_zero_alloc || g_poison >= 0) {
        // the CRT's _heap_alloc (0x459690, under malloc and operator new): each block grows by a random amount, so the
        // blocks of a run lie at addresses in another order than in a run without it - anything ordered or decided
        // by an object's address shows
        g_heap_jitter = jitter ? (static_cast<unsigned>(std::strtoul(jit, nullptr, 10)) | 1u) : 0;
        const uint8_t alloc_start[] = {0xA1, 0x08, 0x40, 0x5D, 0x00};
        g_heap_alloc = reinterpret_cast<HeapAlloc_t>(patch::hook(0x459690, alloc_start, sizeof alloc_start,
                                                                  reinterpret_cast<void*>(&heap_alloc_jitter), "_heap_alloc (determinism)"));
        if (!g_heap_alloc) det_missing("_heap_alloc is not as expected");
    }
    if (GetEnvironmentVariableA("LOCOFIX_DET_HEAP", opt, sizeof opt)) {
        // the game's heap shifted: blocks of the game's own allocator (crt_new), every other one freed again, so the
        // level's objects lie at other addresses than in a run without it
        using New_t = void*(__cdecl*)(size_t);
        using Delete_t = void(__cdecl*)(void*);
        const int blocks = std::atoi(opt);
        for (int i = 0; i < blocks; ++i) {
            void* b = reinterpret_cast<New_t>(0x456b11)(static_cast<size_t>(16 + (i * 7919) % 900));
            if (i % 2) reinterpret_cast<Delete_t>(0x456a00)(b);
        }
    }
    char steps[16] = {};
    if (GetEnvironmentVariableA("LOCOFIX_DET_STEPS", steps, sizeof steps)) g_stop_after = static_cast<unsigned>(std::atoi(steps));

    // Game_Step: call edi / mov ecx,[realTime] / mov esi,eax / sub esi,ecx / call edi / mov [realTime],eax /
    // mov eax,[gameTime] / cmp esi,47h / mov [prevGameTime],eax / jbe +5 / mov esi,47h
    const uint8_t step_time[] = {0xFF, 0xD7, 0x8B, 0x0D, 0x68, 0x9D, 0x4A, 0x00, 0x8B, 0xF0, 0x2B, 0xF1, 0xFF,
                                 0xD7, 0xA3, 0x68, 0x9D, 0x4A, 0x00, 0xA1, 0x64, 0x9D, 0x4A, 0x00, 0x83, 0xFE,
                                 0x47, 0xA3, 0x60, 0x9D, 0x4A, 0x00, 0x76, 0x05, 0xBE, 0x47, 0x00, 0x00, 0x00};
    if (!patch::check(GAME_STEP_TIME, step_time, sizeof step_time)) {
        det_missing("Game_Step is not as expected, nothing done");
        return;
    }
    uint8_t code[sizeof step_time];
    std::memset(code, 0x90, sizeof code);
    size_t n = 0;
    code[n++] = 0xBE;   // mov esi, step
    std::memcpy(code + n, &g_step_ms, 4); n += 4;
    const uint8_t add_real[] = {0x01, 0x35, 0x68, 0x9D, 0x4A, 0x00};   // add [realTime], esi
    std::memcpy(code + n, add_real, sizeof add_real); n += sizeof add_real;
    const uint8_t keep_prev[] = {0xA1, 0x64, 0x9D, 0x4A, 0x00, 0xA3, 0x60, 0x9D, 0x4A, 0x00};   // prevGameTime = gameTime
    std::memcpy(code + n, keep_prev, sizeof keep_prev);
    patch::write(GAME_STEP_TIME, code, sizeof code);

    const uint8_t real_start[] = {0xFF, 0x15, 0xF8, 0x51, 0x47, 0x00};   // call [timeGetTime]
    if (patch::check(0x41d1a9, real_start, sizeof real_start)) {   // the seed's: the start of the load
        const uint8_t nop[] = {0x90};
        patch::write_call(0x41d1a9, nullptr, 0, reinterpret_cast<void*>(&det_level_start), 6);
        (void)nop;
    } else det_missing("the level load's start is not as expected");
    if (patch::check(LEVEL_LOAD_REAL_TIME, real_start, sizeof real_start)) {
        uint8_t mov[6] = {0xB8, 0, 0, 0, 0, 0x90};   // mov eax, REAL_TIME_START
        std::memcpy(mov + 1, &REAL_TIME_START, 4);
        patch::write(LEVEL_LOAD_REAL_TIME, mov, sizeof mov);
    } else det_missing("the level load's real time is not as expected");
    // Graphics_ShowLoadingFrame: while a level loads it sets g_realTime to the wall clock and draws a frame of the
    // loading picture whenever the picture's frame time has passed - so what that frame does (LocoFix's frame hooks)
    // falls at a point of the load that depends on how fast the load ran, and with it the order of the load's
    // rand() calls. The probe shows no loading picture: push esi / push edi -> ret 4.
    const uint8_t loading_start[] = {0x56, 0x57, 0x8B, 0xF1};
    if (patch::check(SHOW_LOADING_FRAME, loading_start, sizeof loading_start)) {
        const uint8_t ret4[] = {0xC2, 0x04, 0x00};
        patch::write(SHOW_LOADING_FRAME, ret4, sizeof ret4);
    } else det_missing("Graphics_ShowLoadingFrame is not as expected");
    const uint8_t rand_start[] = {0xA1, 0x6C, 0xFA, 0x47, 0x00};
    if (!patch::redirect(CRT_RAND, rand_start, sizeof rand_start, reinterpret_cast<void*>(&rand_det), "rand (determinism)"))
        det_missing("rand is not as expected");
    if (!game_scene_hook(SCENE_MATCH, reinterpret_cast<void*>(&DrawScene_det), &g_scene_next, "the determinism probe"))
        det_missing("the call of Graphics_DrawScene is someone else's, view calls not told apart");
    g_watch = GetEnvironmentVariableA("LOCOFIX_DET_WATCH", opt, sizeof opt) && (opt[0] == '1' || opt[0] == '2');
    g_watch_all = g_watch && opt[0] == '2';
    g_watch_noscene = GetEnvironmentVariableA("LOCOFIX_DET_INPUTWATCH_NOSCENE", opt, sizeof opt) && opt[0] == '1';
    if (GetEnvironmentVariableA("LOCOFIX_DET_INPUTWATCH", opt, sizeof opt) && opt[0]) {
        g_input_watch = true;
        const std::string list = std::strcmp(opt, "1") == 0 ? "buttons,worldX,screenX,key" : opt;
        size_t from = 0;
        while (from <= list.size() && g_watched_count < 4) {
            const size_t comma = list.find(',', from);
            const std::string name = list.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
            for (const WatchField& f : WATCH_FIELDS)
                if (name == f.name) g_watched[g_watched_count++] = &f;
            if (comma == std::string::npos) break;
            from = comma + 1;
        }
    }
    if (g_watch) g_watch_file = std::fopen((file + ".watch").c_str(), "w");
    if (g_input_watch) {
        g_input_file = std::fopen((file + ".input").c_str(), "w");
        AddVectoredExceptionHandler(1, &input_watch_handler);
    }
    if (g_watch || g_input_watch) g_sum_path = file + ".sum";
    if (GetEnvironmentVariableA("LOCOFIX_DET_REC", opt, sizeof opt) && opt[0] == '1') g_rec_file = std::fopen((file + ".rec").c_str(), "w");
    if (GetEnvironmentVariableA("LOCOFIX_DET_PLAY", opt, sizeof opt) && opt[0]) load_play(opt);
    if (g_callers_file || g_watch || g_input_watch || g_ui_rand) {   // the phases of the frame told apart
        const uintptr_t sites[4] = {0x4236fb, 0x423b7e, 0x423b8a, 0x423b91};
        void* stubs[4] = {reinterpret_cast<void*>(&det_wrap_0), reinterpret_cast<void*>(&det_wrap_1),
                          reinterpret_cast<void*>(&det_wrap_2), reinterpret_cast<void*>(&det_wrap_3)};
        for (int i = 0; i < 4; ++i) {
            uint8_t call[5] = {0xE8};
            const int32_t rel = static_cast<int32_t>(g_det_target[i] - (sites[i] + 5));
            std::memcpy(call + 1, &rel, 4);
            if (patch::check(sites[i], call, sizeof call)) patch::write_call(sites[i], nullptr, 0, stubs[i], 5);
            else {
                char what[64];
                std::snprintf(what, sizeof what, "the call at %08x is not as expected", static_cast<unsigned>(sites[i]));
                det_missing(what);
            }
        }
    }
    // A player's HandleInput (phase 'i') also in every network match: mp.cpp turns what a player does into the match's
    // commands only inside it (intercepting()); without the phase nothing would become a command.
    if (g_callers_file || g_watch || g_input_watch || g_ui_rand || mp_installing()) {
        const uintptr_t slot = 0x4758c4 + 6 * 4;   // Player vtable: HandleInput
        g_det_target[4] = *reinterpret_cast<const uintptr_t*>(slot);
        void* stub = reinterpret_cast<void*>(&det_wrap_4);
        patch::write(slot, &stub, 4);
    }
    const uint8_t step_start[] = {0x83, 0xEC, 0x28, 0x53, 0x55, 0x56, 0x57};
    g_game_step = reinterpret_cast<GameStep_t>(
        patch::hook(GAME_STEP, step_start, sizeof step_start, reinterpret_cast<void*>(&GameStep_det), "Game_Step (determinism)"));
    if (!g_game_step) det_missing("Game_Step's start is not as expected");
    patch::log("test: determinism probe - fixed step %d ms, real time from %u, view random numbers %s, steps to %s; "
               "draw %s, army %d, fpu %d, orders %d, watch %d, input watch %d, rec %d, play %d, poison %d", g_step_ms, REAL_TIME_START,
               g_split ? "split off" : "shared", file.c_str(), g_nodraw ? "off" : "on", g_det_army, g_fpu_cw, g_order_count,
               g_watch, g_input_watch, g_rec_file != nullptr, g_playing, g_poison);
}
