// A mod's lamps that light the night and its things' damaged look (docs/dev/mods.md "Lamps at night", "A damaged look").
// Nothing of it is in the engine's tables while no mod asks for it, and all of it is in the drawing alone: no object, no
// value of the simulation changes.
//
// The night. The game darkens the ground and every picture without its own colours by the map's light (Graphics +0xba0:
// each channel times (256 - darken) / 256; the template's night leaves an eighth of the red), then a light multiplies what
// is on the screen by 1 + the light at most (ColorVid_Draw 0x44e980, Graphics_DrawLight 0x411dd0), so over the dark ground
// it is nearly nothing: every light of the game fades with the evening (engine.md "The lights"). A light with
// `nightLight` is drawn as many times as it takes to give each channel back what the night took from it, by the light's own
// colour: a white one brings the day's colours back in its middle, a warm one more of the red than of the blue. With 1
// that is all, and it starts with the street lamps (the test below), drawn exactly as before 585. With 2 the light is the
// game's ordinary one as well, and each channel gets the more of the two - by day the ordinary light alone, by night what
// the night took, never more (the passes rounded down), with no step at the lamps' test. A P_DblLight light's passes are
// counted as three times each, though the light is cut off at 1 before the doubling counts in its middle: there it stays
// short of the day. A
// picture with `nightLight` 1 (a lamp's lit glass) is seen by the street lamps' test (daynight.lgc: the squares of the
// light's three channels added, 10000 or more) - lit or not, as the game's lamp 157 / 158 - and its shadow with it; with 2
// it is always seen. A texture picture (GroundVid: the star 583) the same.
//
// The damage. A thing whose type has `damagedPicture` is drawn with that type's picture while it has half its life or
// less, the rule by which the engine sets it on fire (Object_SetHp 0x44a840), so mending it brings the whole one back. The
// picture has to be of the same kind and have as many frames; the shadow and all else stay the thing's own.
#include "mod_looks.h"

#include "mirrored.h"
#include "patch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

constexpr int TYPES = 2048;
ModLook g_looks[TYPES];

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t COLOR_VID_DRAW_SLOT = 0x475690 + 0x0c, SPRITE_VID_DRAW_SLOT = 0x4755c8 + 0x0c;
constexpr uintptr_t GROUND_VID_DRAW_SLOT = 0x475630 + 0x0c;
constexpr uintptr_t COLOR_VID_DRAW = 0x44e980, SPRITE_VID_DRAW = 0x450f10, GROUND_VID_DRAW = 0x4541e0;
constexpr size_t O_FRAME = 0x0c, O_VID = 0x1c, O_FLAGS = 0x28, O_HP = 0x54;
constexpr size_t V_NVID = 0x04, V_FLAGS = 0x14, V_FRAME_COUNT = 0x2a4, V_MAX_HP_ARMY = 0x388, CV_COLORS = 0x420, SV_DATA = 0x424;
constexpr size_t WORLD_VID_COUNT = 0x290, WORLD_VIDS = 0x294, G_DARKEN = 0xba0;
constexpr uint32_t P_GAMMA = 0x800, P_DBL_LIGHT = 0x800000;
constexpr int LAMPS_LIT = 10000;   // daynight.lgc ChangeFonarState
constexpr int MOST_PASSES = 6;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
using Draw_t = void(__fastcall*)(uint8_t* vid, void* edx, uint8_t* o);
Draw_t g_color_draw = nullptr, g_sprite_draw = nullptr, g_ground_draw = nullptr;

const ModLook* look_of(const uint8_t* vid) {
    const int n = *reinterpret_cast<const int*>(vid + V_NVID);
    return n >= 0 && n < TYPES ? &g_looks[n] : nullptr;
}

// What the map's light takes from each channel (0-255, blue first); whether it is dark enough for the street lamps.
bool lamps_lit(int (&taken)[3]) {
    const uint32_t d = at<uint32_t>(*reinterpret_cast<uint8_t**>(G_GRAPHICS), G_DARKEN);
    int strength = 0;
    for (int i = 0; i < 3; ++i) {
        taken[i] = (d >> (8 * i)) & 0xff;
        strength += (taken[i] / 2) * (taken[i] / 2);   // SetGamma's value holds half of it
    }
    return strength >= LAMPS_LIT;
}

// A picture with nightLight 1 is left out while the street lamps are out.
bool hidden(const ModLook* look) {
    int taken[3];
    return look && look->night == NIGHT_ONLY && !lamps_lit(taken);
}

void __fastcall ColorVid_Draw_night(uint8_t* vid, void* edx, uint8_t* o) {
    const ModLook* look = look_of(vid);
    if (!look || !look->night) return g_color_draw(vid, edx, o);
    int taken[3];
    const bool lit = lamps_lit(taken);
    const bool day_too = look->night == DAY_TOO;
    if (!day_too && !lit) return;   // 1: by the street lamps' test alone, as before 585 - nothing until they are lit
    uint32_t& colour = at<uint32_t*>(vid, CV_COLORS)[at<int>(o, O_FRAME)];
    const uint32_t own = colour, flags = at<uint32_t>(vid, V_FLAGS);
    if (day_too) g_color_draw(vid, edx, o);   // the ordinary light, as the game draws it
    // each channel: what the night took given back (1 + this times the screen), over what the ordinary light gave already
    // one pass: the screen times 1 + the light (P_DblLight: twice it, cut off at 1)
    const float most = flags & P_DBL_LIGHT ? 2.0f : 1.0f;
    float gain[3], highest = 1;
    for (int i = 0; i < 3; ++i) {
        const float channel = static_cast<float>((own >> (8 * i)) & 0xff), c = channel / 255.0f;
        // in the order of before 585 (times the channel, then / 255): the same float, so 1 rounds to the same levels
        const float back = 1 + (256.0f / (256 - taken[i]) - 1) * channel / 255.0f;
        const float ordinary = day_too ? 1 + (std::min)(1.0f, most * c * (256 - taken[i]) / 256.0f) : 1;   // the map's light dims it
        gain[i] = back > ordinary ? back / ordinary : 1;
        if (gain[i] > highest) highest = gain[i];
    }
    if (day_too && highest <= 1.0f + 1.0f / 512) return;   // 2: nothing to give back (by day, or the ordinary light gave it)
    // the passes counted as before 585, a P_DblLight one as three times: the lamps made on that look as they did (its
    // middle stays short of the day, docs/dev/mods.md)
    int passes = 1;
    while (passes < MOST_PASSES && std::pow(1 + most, static_cast<float>(passes)) < highest) ++passes;
    uint32_t light = own & 0xff000000;
    // 2 rounded down, the passes together never more than the night took; 1 rounded as before 585, so that every lamp
    // made with 1 is drawn exactly as it was
    const float half = day_too ? 0.0f : 0.5f;
    for (int i = 0; i < 3; ++i) {
        const int level = static_cast<int>((std::pow(gain[i], 1.0f / passes) - 1) / most * 255 + half);
        light |= static_cast<uint32_t>(level > 255 ? 255 : level) << (8 * i);
    }
    if (day_too && !(light & 0xffffff)) return;
    colour = light;
    at<uint32_t>(vid, V_FLAGS) = flags | P_GAMMA;   // the map's light is in it already
    for (int i = 0; i < passes; ++i) g_color_draw(vid, edx, o);
    colour = own;
    at<uint32_t>(vid, V_FLAGS) = flags;
}

void __fastcall GroundVid_Draw_look(uint8_t* vid, void* edx, uint8_t* o) {
    if (hidden(look_of(vid))) return;
    g_ground_draw(vid, edx, o);
}

void __fastcall SpriteVid_Draw_look(uint8_t* vid, void* edx, uint8_t* o) {
    const ModLook* look = look_of(vid);
    if (hidden(look)) return;
    if (look && look->damaged > 0) {   // a number below 0 would read the world's VID count as a picture (619)
        uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
        const int army = (at<uint32_t>(o, O_FLAGS) >> 10) & 3, most = at<int>(vid, V_MAX_HP_ARMY + 4 * army);
        uint8_t* other = look->damaged < at<int>(world, WORLD_VID_COUNT) ? at<uint8_t*>(world, WORLD_VIDS + 4 * look->damaged) : nullptr;
        if (most > 0 && at<int>(o, O_HP) <= most / 2 && other && at<void*>(other, 0) == at<void*>(vid, 0) && at<void*>(other, SV_DATA) &&
            at<short>(other, V_FRAME_COUNT) == at<short>(vid, V_FRAME_COUNT))
            vid = other;
    }
    g_sprite_draw(vid, edx, o);
}

bool hooks() {
    static int done = 0;   // 1 taken, -1 not possible
    if (done) return done > 0;
    done = -1;
    // the SpriteVid slot holds the engine's function, or mirrored.cpp's that calls it (installed before the mods are read)
    const uintptr_t sprite_now = *reinterpret_cast<const uintptr_t*>(SPRITE_VID_DRAW_SLOT);
    const uintptr_t slots[] = {COLOR_VID_DRAW_SLOT, SPRITE_VID_DRAW_SLOT, GROUND_VID_DRAW_SLOT};
    const bool sprite_ok = sprite_now == SPRITE_VID_DRAW || sprite_now == mirrored_draw_function();
    for (int i = 0; i < 3; ++i) {
        const uintptr_t expected = i == 0 ? COLOR_VID_DRAW : i == 2 ? GROUND_VID_DRAW : sprite_now;
        if ((i == 1 && !sprite_ok) || !patch::check(slots[i], &expected, sizeof expected)) {
            patch::log("skipped the mods' night lights and damaged looks: unexpected bytes at %08X", static_cast<unsigned>(slots[i]));
            return false;
        }
    }
    g_color_draw = *reinterpret_cast<Draw_t*>(COLOR_VID_DRAW_SLOT);
    g_sprite_draw = *reinterpret_cast<Draw_t*>(SPRITE_VID_DRAW_SLOT);
    g_ground_draw = *reinterpret_cast<Draw_t*>(GROUND_VID_DRAW_SLOT);
    const void* color = reinterpret_cast<void*>(&ColorVid_Draw_night);
    const void* sprite = reinterpret_cast<void*>(&SpriteVid_Draw_look);
    const void* ground = reinterpret_cast<void*>(&GroundVid_Draw_look);
    patch::write(COLOR_VID_DRAW_SLOT, &color, sizeof color);
    patch::write(SPRITE_VID_DRAW_SLOT, &sprite, sizeof sprite);
    patch::write(GROUND_VID_DRAW_SLOT, &ground, sizeof ground);
    done = 1;
    return true;
}

}  // namespace

bool mod_look_night(int nvid) { return nvid >= 0 && nvid < TYPES && g_looks[nvid].night; }

bool mod_look_hidden(const void* object) {
    const uint8_t* vid = *reinterpret_cast<const uint8_t* const*>(static_cast<const uint8_t*>(object) + O_VID);
    return vid && hidden(look_of(vid));
}

int mod_look_bars(int nvid) { return nvid >= 0 && nvid < TYPES ? g_looks[nvid].bars : 0; }

void mod_looks_use(const std::map<int, ModLook>& looks) {
    for (ModLook& l : g_looks) l = ModLook();
    // the lamps and the damaged looks need the draw slots' hooks; the bars do not (unit_info.cpp asks mod_look_bars)
    bool drawn = false;
    for (const auto& [nvid, l] : looks) drawn |= l.night != 0 || l.damaged != 0;
    const bool hooked = drawn && hooks();
    int night = 0, day_too = 0, damaged = 0, bars = 0;
    for (const auto& [nvid, l] : looks) {
        if (nvid < 0 || nvid >= TYPES) continue;
        g_looks[nvid].bars = l.bars;
        bars += l.bars != 0;
        if (!hooked) continue;
        g_looks[nvid].night = l.night;
        g_looks[nvid].damaged = l.damaged;
        night += l.night == NIGHT_ONLY;
        day_too += l.night == DAY_TOO;
        damaged += l.damaged > 0;
    }
    if (hooked)
        patch::log("mods: %d type(s) lit at night only (nightLight 1), %d by day too (2), %d with a damaged look (damagedPicture)", night,
                   day_too, damaged);
    if (bars) patch::log("mods: %d type(s) with bars of their own (bars: always, cursor or never)", bars);
}
