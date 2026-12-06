// The capture flash of a side tints the whole screen (editor-mission.md "The flash by the side").
//
// EFF_NUKE (script Effect(eff_nuke, colour)) draws Graphics_BrightenRect three times a frame over the screen with
// the colour scaled by the effect's time (rising over its first ninth, then falling): the blend DESTCOLOR + ONE
// multiplies every pixel by (1 + colour), so a flash can only brighten each channel. A green flash over grass reads
// green, but a red one reads orange (the grass's green rises with nothing to hold it back) and a black one cannot
// be made at all. The game's own flashes (0x00ff00, 0x990000, 0x006000) are drawn as they always were.
//
// A script asks for a tint with the colour's top byte, which the engine never reads (the colour goes to the quad's
// vertices, whose alpha the blend ignores): TINT (0x01) - before each brighten the channels the
// colour leaves at 0 are darkened (Graphics_DarkenRect, blend ZERO + INVSRCCOLOR: times 1 - colour) by as much as
// the flash has risen, so the whole screen turns the colour; TINT | DARK (0x03) - the screen is only darkened,
// all its channels, and nothing brightened (the black side). The editor's arrivals runner and the forts' and mines'
// capture (ai_default_event_inherit.lgc.patch) ask for it on a map with a player's side only.
#include "patch.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr uintptr_t BRIGHTEN_RECT = 0x412ba0;   // Graphics_BrightenRect
constexpr uintptr_t DARKEN_RECT = 0x412a70;     // Graphics_DarkenRect
constexpr uintptr_t EFFECTS_FROM = 0x40fac0;    // Graphics_DrawEffects
constexpr uintptr_t EFFECTS_TO = 0x4100c0;      // the next function (GetEffectState)
constexpr int EFFECT_VAR1 = 0xaa0;              // Graphics: int[16], var1 of each EFF_
constexpr int EFF_NUKE = 1;
constexpr uint32_t TINT = 0x01000000, DARK = 0x02000000;

using Rect_t = void(__fastcall*)(void* g, void* edx, float l, float t, float r, float b, uint32_t colour);
Rect_t g_brighten = nullptr;

int channel(uint32_t c, int i) { return static_cast<int>(c >> (16 - 8 * i) & 0xff); }

void __fastcall brighten(void* g, void* edx, float l, float t, float r, float b, uint32_t colour) {
    const auto from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const uint32_t var = from >= EFFECTS_FROM && from < EFFECTS_TO
                             ? *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(g) + EFFECT_VAR1 + 4 * EFF_NUKE)
                             : 0;
    if (!(var & TINT)) return g_brighten(g, edx, l, t, r, b, colour);
    // how far the flash has risen, 0 ... 1: the brightest channel now against the script's colour
    int now = 0, full = 0;
    for (int i = 0; i < 3; ++i) {
        now = (std::max)(now, channel(colour, i));
        full = (std::max)(full, channel(var, i));
    }
    const double rise = full ? (std::min)(1.0, static_cast<double>(now) / full) : 0.0;
    if (rise > 0) {
        // the frame's darkening spread over its three quads (Graphics_DrawEffects draws three a frame), each a cube
        // root of it: the left-out channels kept at 1 - 0.85 x rise (all of them, to 1 - 0.8 x rise, on the dark side)
        const double keep = std::cbrt(1.0 - ((var & DARK) ? 0.8 : 0.85) * rise);
        const auto cut = static_cast<uint32_t>(std::lround((1.0 - keep) * 255));
        uint32_t dark = 0;
        for (int i = 0; i < 3; ++i)
            if ((var & DARK) || channel(var, i) == 0) dark |= cut << (16 - 8 * i);
        if (dark) reinterpret_cast<Rect_t>(DARKEN_RECT)(g, nullptr, l, t, r, b, dark);
    }
    if (!(var & DARK)) g_brighten(g, edx, l, t, r, b, colour & 0xffffff);
}

}  // namespace

void install_side_flash() {
    // sub esp,0x60 / mov edx,[esp+0x6c]
    const uint8_t start[] = {0x83, 0xEC, 0x60, 0x8B, 0x54, 0x24, 0x6C};
    g_brighten = reinterpret_cast<Rect_t>(
        patch::hook(BRIGHTEN_RECT, start, sizeof start, reinterpret_cast<void*>(&brighten), "Graphics_BrightenRect"));
}
