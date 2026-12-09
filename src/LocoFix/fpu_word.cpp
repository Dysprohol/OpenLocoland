// The x87 control word the game's logic runs with (docs/dev/changes.md 202, engine.md "The FPU's control word").
//
// The exe does its arithmetic on the x87 FPU, and the precision of every intermediate result is the control word's
// (bits 8-9). Its C runtime sets 53 bits at start (crt_fpinit 0x4569b0 -> _controlfp(_PC_53, _MCW_PC), 0x027f); its
// only other changes are crt_ftol and the math helpers, which put back the word they found. It asks DirectDraw for
// DDSCL_NORMAL (8) in a window or DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT | DDSCL_EXCLUSIVE (0x13) in full screen
// (Graphics_InitDirectDraw 0x414793), neither DDSCL_FPUSETUP nor DDSCL_FPUPRESERVE, and Direct3D 7 then does what
// DDSCL_FPUSETUP asks ("assumed by default in DirectX 7"): the device's creation (IDirect3D7::CreateDevice,
// 0x414bdb) sets the thread's word to single precision, round to nearest, every exception masked - 0x007f from the
// runtime's 0x027f - and leaves it so. Graphics_InitDirectDraw runs before the first level, so in 2003 every mission
// was played and tested on 0x007f. dgVoodoo2 does the same (the test rig: 0x027f before the device, 0x007f from its
// creation on); LocoFixDraw did not touch the word and the game ran on 0x027f, its floats rounded otherwise: the same
// seeded run under the two layers parted at frame 171 of mission 1.
//
// So: LocoFixDraw's CreateDevice does what Direct3D 7 did (fpu_direct3d7_setup, draw_device.cpp), and because another
// layer - somebody else's, or a future one - may leave another word, or something loaded on the way may change it, the
// game's logic gets 0x007f put back at the start of every turn of the game's loop (GameWorld_Run, before Game_Step,
// the scripts, the drawing and the objects' updates) and before every level load. The engine's drawing ran on the same
// word in 2003, so nothing needs another one; LocoFix's own code is compiled for SSE2 and does not use the word.
// One fldcw a frame when it differs. Test mode: LOCOFIX_TEST_FPU_WORD=0 starts without the guard (the layer's word
// stays), the test command 40071 switches it.
#include "patch.h"

void fpu_game_word_now();

namespace {

constexpr unsigned short GAME_WORD = 0x007f;   // 24-bit precision, round to nearest, all exceptions masked
constexpr uintptr_t VTBL_RUN = 0x4756f4 + 3 * 4;   // GameWorld vtable slot 3: GameWorld_Run, called by WinMain
constexpr uintptr_t GAME_WORLD_RUN = 0x423550;

bool g_off = false;
unsigned g_corrections = 0;

unsigned short word() {
    unsigned short cw;
    __asm fnstcw cw
    return cw;
}
void set_word(unsigned short cw) {
    __asm fldcw cw
}

using Run_t = int(__fastcall*)(void* world, void* edx);

int __fastcall run(void* world, void* edx) {
    fpu_game_word_now();
    return reinterpret_cast<Run_t>(GAME_WORLD_RUN)(world, edx);
}

}  // namespace

// The game's logic's word, put back when something left another one.
void fpu_game_word_now() {
    if (g_off) return;
    const unsigned short cw = word();
    if (cw == GAME_WORD) return;
    set_word(GAME_WORD);
    if (g_corrections++ < 4) patch::log("x87 control word 0x%04x found, the game's 0x%04x put back", cw, GAME_WORD);
}

// LocoFixDraw's IDirect3D7::CreateDevice without DDSCL_FPUPRESERVE: as Direct3D 7, single precision, round to nearest,
// exceptions masked (the precision and rounding bits cleared, the six masks set), left so.
void fpu_direct3d7_setup() {
    if (g_off) return;   // test: the layer as before this fix, the word left as it was
    const unsigned short before = word();
    set_word(static_cast<unsigned short>((before & ~0x0f3f) | 0x003f));
    patch::log("LocoFixDraw: the device made - x87 control word 0x%04x -> 0x%04x, as Direct3D 7's DDSCL_FPUSETUP",
               before, word());
}

// test.cpp: the test command 40071.
void fpu_word_switch() {
    g_off = !g_off;
    patch::log("test: the game's x87 control word %s", g_off ? "left to the drawing layer" : "held at 0x007f");
}

void install_fpu_word() {
    char value[8] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST_FPU_WORD", value, sizeof value) && value[0] == '0')
        g_off = true;
    if (*reinterpret_cast<uintptr_t*>(VTBL_RUN) != GAME_WORLD_RUN) {
        patch::log("skipped the game's x87 control word: GameWorld's vtable is not the expected one");
        return;
    }
    const uintptr_t ours = reinterpret_cast<uintptr_t>(&run);
    patch::write(VTBL_RUN, &ours, sizeof ours);
    patch::log("the game's x87 control word: 0x%04x at every turn of the loop and level load%s (the word now 0x%04x)",
               GAME_WORD, g_off ? " - test: off at the start" : "", word());
}
