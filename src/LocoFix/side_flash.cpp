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
//
// FLASHES on the settings page (optfields.lgc; Flashes of the Players key: "0" or none FULL, "1" SOFT, "2" OFF), for
// players sensitive to flashing light. Every flash of the screen is EFF_NUKE - the storm's lightning, the nuclear
// blast, the volcano, the captures, the win, the outro's salute - and these three quads are all it draws. FULL: as
// above. OFF: none is drawn. SOFT: a glow one sees, about a third of FULL's: a grey picture's relative luminance at
// most SOFT_GAIN times at the peak, the strength worked out per colour and the hue kept (a picture of mostly one hue
// rises more under a flash of that hue: on mission 15, mostly green, a green flash +0.19 and a magenta one +0.07,
// 40 % and 32 % of FULL's, the storm 31 %), and never more than can fall by the effect's end; rising over SOFT_RISE_MS at the fastest and falling over SOFT_FALL_MS, and for SOFT_HOLD_MS from a rise's start only rising
// or holding, so strikes closer than that are one glow - a flash by WCAG 2.3.1's measure (a change of 0.1), at most
// one a second where it allows three. Measured at 1024x768 (2026-12-22): a storm strike +0.14, the nuclear blast
// +0.15, against FULL's +0.45 / +0.65, at 1920x1080 the strike +0.13 (x1.80, the middle of three candidates: x1.48 / x1.80 / x2.16). Drawing
// only: the script's call, the effect's start and length (GetEffectState, the end screen's wait) and every random
// draw stay as they are, so players of one match may choose differently. The screen's shaking (Quake) is motion, not light, and stays.
#include "patch.h"
#include "reg_number.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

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

constexpr uintptr_t FIRST_QUAD = 0x40fe26;   // the return address of Graphics_DrawEffects' first BrightenRect
constexpr char PLAYERS_KEY[] = "SOFTWARE\\Gromada\\Locoland\\Players";   // the scripts' settings (player_registry.cpp)
enum Flashes { FULL = 0, SOFT = 1, OFF = 2 };
constexpr double SOFT_GAIN = 1.8;       // SOFT's peak: the picture's relative luminance times this (of x1.48 / x1.80 / x2.16)
constexpr int SOFT_QUADS = 3;           // the effect's three quads (Graphics_DrawEffects), each drawn with SOFT's colour
constexpr double SOFT_HOLD_MS = 1000;   // a rise, and strikes joined into it: at most one brightening a second
constexpr double SOFT_RISE_MS = 700;    // the whole rise at the fastest
constexpr double SOFT_FALL_MS = 1500;   // the whole fall at the fastest (the engine's own takes 2048 ms)

uint32_t channel(uint32_t c, int i) { return c >> (16 - 8 * i) & 0xff; }

// The player's choice: Flashes of the Players key, the text the settings page's SetReg writes (a DWORD taken too),
// read as the page reads it (reg_number.h); anything but 1 or 2 (no value, "abc", "1abc", "7", "-1") is FULL, as the
// game was.
Flashes read_flashes() {
    const int value = reg_number(HKEY_CURRENT_USER, PLAYERS_KEY, "Flashes").or_default(FULL);
    return value == SOFT ? SOFT : value == OFF ? OFF : FULL;
}

// Read at most 4 times a second, so a click on the settings page counts at once.
Flashes flashes() {
    static Flashes value = FULL;
    static DWORD at = 0;
    const DWORD now = GetTickCount();
    if (at == 0 || now - at >= 250) {
        const Flashes was = value;
        value = read_flashes();
        if (at == 0 || value != was)
            patch::log("flashes: %s", value == SOFT ? "soft - a slow, low brightening"
                                      : value == OFF ? "off - the screen is not brightened"
                                                     : "full - as the original");
        at = now ? now : 1;
    }
    return value;
}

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

// The effect's time left, ms (0 when none runs): its quads are drawn only until then.
uint32_t nuke_left(const uint8_t* gr) {
    const uint32_t start = *reinterpret_cast<const uint32_t*>(gr + EFFECT_START + 4 * EFF_NUKE);
    const uint32_t length = *reinterpret_cast<const uint32_t*>(gr + EFFECT_DURATION + 4 * EFF_NUKE);
    const uint32_t now = *reinterpret_cast<const uint32_t*>(G_REAL_TIME) - start;
    return !start || !length || now >= length ? 0 : length - now;
}

// The colour a flash brightens with, at full strength: the script's, or for a side's flash the side's (the black
// side's violet at the script's strength).
uint32_t lit_colour(uint32_t var) {
    if (!(var & TINT) || !(var & DARK)) return var & 0xffffff;
    const double c = (std::max)({channel(var, 0), channel(var, 1), channel(var, 2)}) / 255.0;
    uint32_t lit = 0;
    for (int i = 0; i < 3; ++i)
        lit |= static_cast<uint32_t>(std::lround(channel(BLACK_VIOLET[BLACK_FLASH], i) * c)) << (16 - 8 * i);
    return lit;
}

// SOFT's strength: the gain of the picture's relative luminance at the peak, SOFT_GAIN; in test mode
// LOCOFIX_TEST_SOFT_GAIN sets it (the candidates' measurement).
double soft_gain() {
    static const double gain = [] {
        char value[16] = {};
        if (GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1' &&
            GetEnvironmentVariableA("LOCOFIX_TEST_SOFT_GAIN", value, sizeof value)) {
            const double g = std::atof(value);
            if (g >= 1.0 && g <= 4.0) {
                patch::log("flashes: soft's gain %.2f (LOCOFIX_TEST_SOFT_GAIN)", g);
                return g;
            }
        }
        return SOFT_GAIN;
    }();
    return gain;
}

// The quad's strength p for a colour, so that a grey picture's luminance gain is `gain` whatever the hue: a channel of the
// colour's share a (of its strongest) times 1 + p * a, a picture's channel value v roughly v^2.2 in luminance, the
// channels weighed as relative luminance weighs them (a picture of mostly one hue rises more under a flash of it:
// see the top); p at most 1 (a quad, DESTCOLOR + ONE, doubles a channel at the most), the SOFT_QUADS quads of the effect.
double soft_strength(uint32_t lit, double gain) {
    const uint32_t top = (std::max)({channel(lit, 0), channel(lit, 1), channel(lit, 2)});
    if (!top) return 0;
    static const double W[3] = {0.2126, 0.7152, 0.0722};
    auto gain_of = [&](double p) {
        double sum = 0;
        for (int i = 0; i < 3; ++i) sum += W[i] * std::pow(1.0 + p * channel(lit, i) / top, 2.2 * SOFT_QUADS);
        return sum;
    };
    double lo = 0, hi = 1;
    if (gain_of(hi) <= gain) return hi;
    for (int n = 0; n < 30; ++n) {
        const double mid = (lo + hi) / 2;
        (gain_of(mid) < gain ? lo : hi) = mid;
    }
    return lo;
}

// SOFT: the light of the flashes now, 0 ... 1, following the engine's k at most as fast as SOFT_RISE_MS /
// SOFT_FALL_MS allow, by the effects' clock. For SOFT_HOLD_MS from a rise's start the light only rises or holds, so
// strikes closer than that are one brightening; a rise after a fall starts only SOFT_HOLD_MS after the last one.
double soft_light(const uint8_t* gr) {
    static double light = 0;
    static uint32_t last = 0, rise_at = 0;
    static bool falling = true;
    const uint32_t now = *reinterpret_cast<const uint32_t*>(G_REAL_TIME);
    const uint32_t dt = now - last;
    last = now;
    if (dt > 250) {   // a stall or a pause of the drawing: no rise in it, the fall at its pace (never a sudden drop)
        light = (std::max)(0.0, light - dt / SOFT_FALL_MS);
        falling = true;
        if (light <= 0) rise_at = now - static_cast<uint32_t>(SOFT_HOLD_MS);
    }
    const double step = dt > 250 ? 0 : dt;   // the gap's fall is counted above
    const double target = nuke_k(gr) / 256.0;
    const bool held = now - rise_at < SOFT_HOLD_MS;
    if (target > light) {
        if (falling && !held) {
            falling = false;
            rise_at = now;
        }
        if (!falling) light = (std::min)(target, light + step / SOFT_RISE_MS);
    } else if (target < light && !held) {
        falling = true;
        light = (std::max)(target, light - step / SOFT_FALL_MS);
    }
    // Never more than can fall by the effect's end at SOFT_FALL_MS, whose quads stop being drawn then: the game's own
    // flashes, 2304 ms (the engine's default length; every script passes none), never meet this, a mod's shorter one
    // (Effect's fourth argument) comes and goes lower instead of being cut in one frame.
    light = (std::min)(light, nuke_left(gr) / SOFT_FALL_MS);
    return light;
}

void soft_flash(void* g, void* edx, float l, float t, float r, float b, uint32_t var, bool first) {
    static double light = 0;
    if (first) light = soft_light(static_cast<uint8_t*>(g));
    const uint32_t lit = lit_colour(var);
    const uint32_t top = (std::max)({channel(lit, 0), channel(lit, 1), channel(lit, 2)});
    if (!top || light <= 0) return;
    const double p = soft_strength(lit, soft_gain()) * light;
    uint32_t colour = 0;   // DESTCOLOR + ONE: each channel times 1 + p * its share
    for (int i = 0; i < 3; ++i)
        colour |= static_cast<uint32_t>((std::min)(255L, std::lround(p * 255.0 * channel(lit, i) / top))) << (16 - 8 * i);
    if (colour) g_brighten(g, edx, l, t, r, b, colour);
}

void __fastcall brighten(void* g, void* edx, float l, float t, float r, float b, uint32_t colour) {
    const auto from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const bool effects = from >= EFFECTS_FROM && from < EFFECTS_TO;   // EFF_NUKE's three quads, nothing else
    const uint32_t var = effects ? *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(g) + EFFECT_VAR1 + 4 * EFF_NUKE) : 0;
    if (effects) {
        const Flashes mode = flashes();
        if (mode == OFF) return;
        if (mode == SOFT) {
            soft_flash(g, edx, l, t, r, b, var, from == FIRST_QUAD);   // the three quads, the light worked out at the first
            return;
        }
    }
    if (!(var & TINT)) return g_brighten(g, edx, l, t, r, b, colour);
    const uint32_t k = nuke_k(static_cast<uint8_t*>(g));
    if (!k) return;
    const bool dark = (var & DARK) != 0;
    // the strength: the colour's strongest channel (0x60 a factory, 0xff a fort; 0x40 on a map saved before)
    const double c = (std::max)({channel(var, 0), channel(var, 1), channel(var, 2)}) / 255.0;
    const uint32_t lit = lit_colour(var);   // the colour brightened, at full strength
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
