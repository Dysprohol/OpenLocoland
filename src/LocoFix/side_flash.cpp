// The capture flash of a side in the side's colour (editor-mission.md "The flash by the side").
//
// EFF_NUKE (script Effect(eff_nuke, colour)) draws Graphics_BrightenRect three times a frame over the screen with
// the colour scaled by k/256 - k rising from 0 to 256 over the first ninth of the effect's time, then falling to
// 0 (Graphics_DrawEffects): the blend DESTCOLOR + ONE multiplies every pixel by (1 + colour), so a flash can only
// brighten each channel. The game's green over grass reads green, but a red one reads orange (the grass's green
// stays as it is) and a black one cannot be made at all. The game's own flashes (0x00ff00, 0x990000, 0x006000)
// are drawn as they always were.
//
// A script asks for a side's flash with the colour's top byte, which the engine never reads (the colour goes to
// the quad's vertices, whose alpha the blend ignores): TINT (0x01) - the brightening is the engine's own, with the
// engine's k; a colour with red also holds back the channels it leaves at 0 (Graphics_DarkenRect, blend ZERO +
// INVSRCCOLOR: times 1 - colour), so red reads red and yellow yellow; a colour without red (the green) needs
// nothing held back and is the game's own flash. TINT | DARK (0x03) - the black side: the violet of its icons
// (BLACK_VIOLET), at the strength the script's colour gives, over the screen dimmed (BLACK_FLASH). The holding back
// and the dimming are the brightening turned round: times 1 / (1 + c k/256)^3 in a frame (c the strength, the
// colour's strongest channel, 0 ... 1), stopped at FLOOR as a brightened channel stops at 255 - so they come in,
// stay and go with the brightening, frame by frame, and a colour of the game's own strength (0x60 for a factory,
// 0xff for a fort) keeps the game's timing.
// The editor's arrivals runner and the forts' and mines' capture (ai_default_event_inherit.lgc.patch) ask for
// it on our maps only.
#include "patch.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>

namespace {

// how far the held-back channels and the dimmed screen (black) go at most: 0.6 - as light as the
// game's own green; 0.45 - one step stronger (the maintainer's choice of 2026-12-09)
constexpr double FLOOR = 0.6;

// The black side's flash. Its icons in the state bar are violet (armyside.lgc's bar colour 0x1E450F; on the screen
// 169/108/176 the figures, 70/42/79 the ground, hue 285-294). A brightening only multiplies, and grass has almost no
// blue (12 of 255), so a violet over grass can only turn red-pink: the dark violet (2) brightens red little against
// blue and dims every channel under it, so the light ground (sand, the bar, glass) shows the icons' hue (282-292)
// and the grass goes dark; (1) is the violet built as the red (the icons' hue, red and blue brightened, green held
// back): magenta on the light ground, pink-red on grass; (0) only dims (2026-12-09's first proposal).
constexpr uint32_t BLACK_VIOLET[3] = {0x000000, 0xE500FF, 0x4000FF};
constexpr int BLACK_FLASH = 2;   // 2: the dark violet; 1: the violet built as the red; 0: only dimmed

constexpr uintptr_t BRIGHTEN_RECT = 0x412ba0;   // Graphics_BrightenRect
constexpr uintptr_t DARKEN_RECT = 0x412a70;     // Graphics_DarkenRect
constexpr uintptr_t EFFECTS_FROM = 0x40fac0;    // Graphics_DrawEffects
constexpr uintptr_t EFFECTS_TO = 0x4100c0;      // the next function (GetEffectState)
constexpr int EFFECT_VAR1 = 0xaa0;              // Graphics: int[16], var1 of each EFF_
constexpr int EFFECT_START = 0xb20, EFFECT_DURATION = 0xb60;   // Graphics.effectStart[16], effectDuration[16]
constexpr uintptr_t G_REAL_TIME = 0x4a9d68;     // the effects' clock (timeGetTime at the step's start)
constexpr int EFF_NUKE = 1;
constexpr uint32_t TINT = 0x01000000, DARK = 0x02000000;

using Rect_t = void(__fastcall*)(void* g, void* edx, float l, float t, float r, float b, uint32_t colour);
Rect_t g_brighten = nullptr;

uint32_t channel(uint32_t c, int i) { return c >> (16 - 8 * i) & 0xff; }

// k of Graphics_DrawEffects, 0 ... 256, by the effect's own clock and in the exe's integers: the colour the engine
// hands in for a colour with a top byte is not its k (its red channel overflows), so it is worked out again here
uint32_t nuke_k(const uint8_t* gr) {
    const uint32_t start = *reinterpret_cast<const uint32_t*>(gr + EFFECT_START + 4 * EFF_NUKE);
    const uint32_t length = *reinterpret_cast<const uint32_t*>(gr + EFFECT_DURATION + 4 * EFF_NUKE);
    const uint32_t now = *reinterpret_cast<const uint32_t*>(G_REAL_TIME) - start;
    if (!start || !length || now >= length) return 0;
    if (now < length / 9) return now * 0x900 / length;
    return (length - now) * 0x100 / (length - length / 9);
}

void __fastcall brighten(void* g, void* edx, float l, float t, float r, float b, uint32_t colour) {
    const auto from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const uint32_t var = from >= EFFECTS_FROM && from < EFFECTS_TO
                             ? *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(g) + EFFECT_VAR1 + 4 * EFF_NUKE)
                             : 0;
    if (!(var & TINT)) return g_brighten(g, edx, l, t, r, b, colour);
    const uint32_t k = nuke_k(static_cast<uint8_t*>(g));
    if (!k) return;
    const bool dark = (var & DARK) != 0;
    // the strength: the colour's strongest channel (0x60 a factory, 0xff a fort; 0x40 on a map saved before)
    const double c = (std::max)({channel(var, 0), channel(var, 1), channel(var, 2)}) / 255.0;
    uint32_t lit = var & 0xffffff;   // the colour brightened, at full strength
    if (dark) {
        lit = 0;
        for (int i = 0; i < 3; ++i)
            lit |= static_cast<uint32_t>(std::lround(channel(BLACK_VIOLET[BLACK_FLASH], i) * c)) << (16 - 8 * i);
    }
    const bool hold = channel(lit, 0) != 0;     // a colour with red holds the channels it leaves out back
    const bool dim = dark && BLACK_FLASH != 1;  // the black side's screen dimmed, every channel
    if (hold || dim) {
        const double keep = (std::max)(FLOOR, 1.0 / std::pow(1.0 + c * k / 256.0, 3));
        uint32_t held = 0;
        for (int i = 0; i < 3; ++i) {
            const double kept = (hold && channel(lit, i) == 0 ? keep : 1.0) * (dim ? keep : 1.0);
            // the frame's factor spread over its three quads (Graphics_DrawEffects draws three a frame), each a cube root
            held |= static_cast<uint32_t>(std::lround((1.0 - std::cbrt(kept)) * 255)) << (16 - 8 * i);
        }
        if (held) reinterpret_cast<Rect_t>(DARKEN_RECT)(g, nullptr, l, t, r, b, held);
    }
    if (!lit) return;
    uint32_t scaled = 0;   // as Graphics_DrawEffects scales a colour
    for (int i = 0; i < 3; ++i) scaled |= (channel(lit, i) * k >> 8) << (16 - 8 * i);
    g_brighten(g, edx, l, t, r, b, scaled);
}

}  // namespace

void install_side_flash() {
    // sub esp,0x60 / mov edx,[esp+0x6c]
    const uint8_t start[] = {0x83, 0xEC, 0x60, 0x8B, 0x54, 0x24, 0x6C};
    g_brighten = reinterpret_cast<Rect_t>(
        patch::hook(BRIGHTEN_RECT, start, sizeof start, reinterpret_cast<void*>(&brighten), "Graphics_BrightenRect"));
}
