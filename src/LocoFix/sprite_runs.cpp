// A run of no pixels drew one pixel in a sprite with heights (BUGS.md F46; docs/dev/changes.md 190).
//
// A sprite frame's row is runs - a byte skip, a byte count, the count's pixels - ended by a zero short (formats.md
// "objects.res"); a run of 0 pixels is a gap only, which a picture wider than 255 needs for a gap of more than 255
// (the game's vid\102.vid, 165.vid and 290vulc.vid, and map_tool.py and mirrored.cpp write it so), and which some
// exporters write at every row's end. SpriteVid_Draw (0x450f10), for a picture with a height for each pixel (imageFlags
// 1 | 4 | 8, the kind of the game's own sprites), draws a run with a loop that tests its count only after the first
// pixel:
//
//   45169f: mov eax,ecx / add eax,[esi] / cmp ax,[ebx] / jle 4516bc   ; the pixel's depth against the depth buffer
//           ... the depth and the colour palette[byte] written ...
//   4516c8: dec dword [ebp-10h] / jg 45169f                           ; the count
//
// so a run of 0 pixels draws one pixel at the end of its skip: its height the two bytes after the run's head, its
// colour the palette entry of the first of them - the next run's head, or the row's end (0: black at 128 below the
// object). It is seen wherever it is above what the depth buffer holds there: a black line beside a mod's object raised
// more than 128 (paulevs, Discord 2026-12-06), and 3-5 coloured dots by the game's mine 165 in direction 224 (l09, l15,
// l18) and its volcano 290 (l12, l13). The same loop is there twice in the 16-bit draw (45169f the run not cut by the
// view, 4518de a run inside it; the three loops for a run the view's edge cuts get a count above 0 from their own
// tests) and twice in the 32-bit one (SpriteVid32_Draw: 45075f, 45099e). The engine's other kinds of sprite, its
// spans (Vid_BlendSpanDepth16 0x44ff10, which SpriteVid_DrawIntoTile uses too) and SpriteVid_MarkGroundHeight test
// the count first.
//
// The fix: the six-byte `mov ecx,[g_drawDepth]` before each of the four loops becomes a call of a stub that loads it
// as before and, for a run of no pixels, leaves the loop out - straight to the code after it, which takes the next run
// from the frame's data alone ([ebp-8] the count, [ebp+8] the run's pixels). A run with pixels goes through with the
// same registers as before. Test mode: test command 40097 switches the engine's own way back and again, so the same
// frame is taken both ways (test.cpp).
#include "patch.h"

bool g_sprite_runs_original = false;   // true: the engine's own loops (test mode only, test command 40097)

namespace {

// the sites: the `mov ecx,[0x47f818]` (g_drawDepth) before the loop, and the code after the loop
constexpr uintptr_t DRAW16_WHOLE = 0x451699;    // the loop 45169f, its count [ebp-10h], after it 4516cd
constexpr uintptr_t DRAW16_INSIDE = 0x4518d8;   // the loop 4518de, its count [ebp-1Ch], after it 45190c
constexpr uintptr_t DRAW32_WHOLE = 0x450759;    // the loop 45075f, its count [ebp-18h], after it 45078d
constexpr uintptr_t DRAW32_INSIDE = 0x450998;   // the loop 45099e, its count [ebp-18h], after it 4509cc

// called from a site: g_drawDepth into ecx as the six bytes did; for a run of no pixels the return goes past the loop
#define RUN_STUB(name, count, after)                     \
    __declspec(naked) void name() {                      \
        __asm mov ecx, dword ptr ds:[0x47f818]           \
        __asm cmp byte ptr [g_sprite_runs_original], 0   \
        __asm jne keep                                   \
        __asm cmp dword ptr [ebp - count], 0             \
        __asm jg keep                                    \
        __asm mov dword ptr [esp], after                 \
        __asm keep:                                      \
        __asm ret                                        \
    }

RUN_STUB(skip16_whole, 0x10, 0x4516cd)
RUN_STUB(skip16_inside, 0x1c, 0x45190c)
RUN_STUB(skip32_whole, 0x18, 0x45078d)
RUN_STUB(skip32_inside, 0x18, 0x4509cc)

struct Site {
    uintptr_t at;
    uint8_t loop[9];   // the loop's first instructions after the load: mov eax,ecx / add eax,[esi] / cmp ax,[ebx]
    uintptr_t count_at;   // the loop's `dec dword [ebp-n]`
    uint8_t count[3];
    void (*stub)();
};

}  // namespace

void install_sprite_runs() {
    const uint8_t load[] = {0x8B, 0x0D, 0x18, 0xF8, 0x47, 0x00};   // mov ecx,[0x47f818]
    const Site sites[] = {
        {DRAW16_WHOLE, {0x8B, 0xC1, 0x03, 0x06, 0x66, 0x3B, 0x03, 0x7E, 0x14}, 0x4516c8, {0xFF, 0x4D, 0xF0}, &skip16_whole},
        {DRAW16_INSIDE, {0x8B, 0xC1, 0x03, 0x06, 0x66, 0x3B, 0x03, 0x7E, 0x14}, 0x451907, {0xFF, 0x4D, 0xE4}, &skip16_inside},
        {DRAW32_WHOLE, {0x8B, 0xC1, 0x03, 0x06, 0x66, 0x3B, 0x03, 0x7E, 0x14}, 0x450788, {0xFF, 0x4D, 0xE8}, &skip32_whole},
        {DRAW32_INSIDE, {0x8B, 0xC1, 0x03, 0x06, 0x66, 0x3B, 0x03, 0x7E, 0x14}, 0x4509c7, {0xFF, 0x4D, 0xE8}, &skip32_inside},
    };
    for (const Site& s : sites)
        if (!patch::check(s.at, load, sizeof load) || !patch::check(s.at + sizeof load, s.loop, sizeof s.loop) ||
            !patch::check(s.count_at, s.count, sizeof s.count)) {
            patch::log("skipped the sprites' runs of no pixels @ %08X: unexpected bytes", static_cast<unsigned>(s.at));
            return;
        }
    for (const Site& s : sites) patch::write_call(s.at, nullptr, 0, reinterpret_cast<void*>(s.stub), sizeof load);
    patch::log("sprites' runs of no pixels installed @ %08X, %08X, %08X, %08X (a run of 0 pixels draws nothing)",
               static_cast<unsigned>(DRAW16_WHOLE), static_cast<unsigned>(DRAW16_INSIDE), static_cast<unsigned>(DRAW32_WHOLE),
               static_cast<unsigned>(DRAW32_INSIDE));
}
