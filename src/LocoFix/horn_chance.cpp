// The horn (SFX 153, wav\horn2.wav) seldom (docs/dev/changes.md 312).
//
// Every sound - the scripts' PlaySFX (extern 132) and the engine's own, the train's horn on a command among
// them - goes through the engine's PlaySFX (0x4447e0, g_sound in ecx). The horn on every command is spam
// (the maintainer's word, 2026-12-13), so SFX 153 plays only with a 20% chance here, at the one place every
// caller shares; every other sound goes through unchanged. The chance is drawn from a local generator of
// this fix's own (seeded at install from the clock): a skipped sound changes nothing in the world, and the
// simulation's random numbers (draw_random.cpp) are never touched, on either machine of a match alike.
#include "patch.h"

#include <cstdint>

namespace {

constexpr uintptr_t PLAY_SFX = 0x4447e0;   // PlaySFX(g_sound, nsfx, a, b): PlaySfx_t of editor_panel.cpp
constexpr int SFX_HORN2 = 153;             // wav\horn2.wav in objects.res' SFX table
using PlaySfx_t = void(__fastcall*)(void* sound, void* edx, int nsfx, int a, int b);
PlaySfx_t g_play_sfx = nullptr;
uint32_t g_rand = 1;

void __fastcall play_sfx_chance(void* sound, void* edx, int nsfx, int a, int b) {
    if (nsfx == SFX_HORN2) {
        uint32_t x = g_rand;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        g_rand = x;
        if (x % 100 >= 20) return;
    }
    if (g_play_sfx) g_play_sfx(sound, edx, nsfx, a, b);
}

}  // namespace

void install_horn_chance() {
    LARGE_INTEGER t = {};
    QueryPerformanceCounter(&t);
    g_rand = (static_cast<uint32_t>(t.QuadPart ^ (t.QuadPart >> 32)) ^ GetTickCount() ^ (GetCurrentProcessId() << 16)) | 1;
    const uint8_t start[] = {0x8B, 0x81, 0xA8, 0x03, 0x00, 0x00};   // mov eax,[ecx+0x3a8]
    g_play_sfx = reinterpret_cast<PlaySfx_t>(
        patch::hook(PLAY_SFX, start, sizeof start, reinterpret_cast<void*>(&play_sfx_chance), "PlaySFX (horn2)"));
    if (g_play_sfx) patch::log("horn2 (SFX 153) plays with a 20% chance - the other commands stay quiet");
}
