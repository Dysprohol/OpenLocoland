// The colour of a kind on a map: the object's panel row KIND'S COLOUR (a suggestion of paulevs on the Discord,
// 2026-12-10: "VID colorisation in Editor"; docs/dev/editor-ground.md "The colour of a kind").
//
// What the engine has (docs/dev/engine.md "Shared pictures and the armies' colours"). A VID's colour per army is a
// shift of its picture's palette, darken and brighten per channel (`Gamma`), given by a script with
// `SetVidData(nvid, VID_GAMMA + army, value)` (Gamma_FromScriptInt: per byte of 0x00RRGGBB, below 0x80 darkens by
// twice the byte, from 0x80 brightens by twice 255 minus it, 0 leaves the channel). The type's SetGamma (Vid vtable slot
// 7) keeps it in the VID's armyGamma and paints that army's palette from the picture's original at once, with the
// map's light added; a change of the light paints all four again. So one value on all four armies colours every object
// of the kind, through the day and the night, and pictures shared by several VIDs change together.
//
// The row. A palette's kinds (a sprite with a palette: imageFlags 8) that wear no army's colours get
//   KIND'S COLOUR: [GAME'S] [DARK STONE] [ASH] [SAND] [RUST] [MOSS] [OWN...]
// The ready colours are targets, not numbers: each is worked out for THIS kind from the average colour of its own
// picture (the original palette weighted by the pixels of its frames) - darken a channel to the target, or brighten it
// - so the dark stone is grey stone on a brick wall and on a white dome alike (a single value cannot be: it darkens
// and tints what is there; seen in the test rig, notes round8/vid-colour). OWN... opens a channel each, - and +, and
// ALL darker / lighter. Kinds that wear the armies' colours (units, cars, flags: SetArmyGamma, the player's side) or
// share a picture with one get a note instead; so does a kind the map's own script colours outside the editor's block,
// and a map whose script the editor does not write shows the row read-only. The Track tool's COLOUR row
// (editor_edit.cpp) is these rows for the rail kind chosen there, its colours as swatches: one setting per kind.
//
// The light. The held level is shown in the light of its time of day (Mission settings' TIME OF DAY, the four buttons
// at the top right: kind_light_*, below) - the map's own light (its GRPH) is put back for every save, so a kind's
// colour is seen as it will be in each light; until 2026-12-16 the panel's SEEN AT row showed it only while open.
//
// Saved: the editor's main block (editor_mission.cpp push_block) gets one line per kind, after the player's side, with
// the value on all four armies, marked in its fourth byte (KIND_COLOUR_MARK, 0x4B: the map's light is laid over the
// colour, army_colours.cpp; a game without it ignores the byte and adds the light, as before; a block of before the
// mark is read the same and written marked) - a mod's kind by its name ("1306/*folder:name*/", put right as the game opens the
// script, -1 without the mod) behind an `if` so a map without the mod runs as before. Nothing set: nothing written, so
// a map saved before is saved byte for byte as it was. Loaded back from the block alone; the author's own SetVidData
// lines elsewhere are never changed. The block runs after InitDefault and the author's start code, so in play the
// editor's colour wins for its kinds until the author's later code (a loop, a trigger) gives another. A level's
// changes to the types are put back at each release (level_types.cpp), so the next map has the game's colours.
#include "editor_vid_colour.h"
#include "editor_mission.h"
#include "mods.h"
#include "patch.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

void army_gamma_from_script(uint32_t v, uint32_t& darken, uint32_t& brighten);   // army_colours.cpp
const char* object_name(int nvid);                                                 // editor_panel.cpp
void edit_message_line(const std::string& text);                                   // editor_edit.cpp
bool edit_shift_down();                                                             // editor_edit.cpp
void edit_commit_colours(const UiText& what, const std::shared_ptr<const void>& before);   // editor_edit.cpp

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t GRAPHICS_SET_GAMMA = 0x4101d0;   // Graphics::SetGamma(Gamma*): the map's light, every VID painted
constexpr uintptr_t G_RED_MASK16 = 0x47a5d8, G_GREEN_MASK16 = 0x47a5dc, G_RED_SHIFT16 = 0x47a5e0, G_GREEN_SHIFT16 = 0x47a5e4;
constexpr uintptr_t SPRITE_VID_VTABLE = 0x4755c8, SPRITE_VID32_VTABLE = 0x4755fc;
constexpr int W_VID_COUNT = 0x290, W_VIDS = 0x294;
constexpr int G_LIGHT = 0xba0;   // Graphics.gamma, the map's light
constexpr int V_NVID = 0x04, V_IMAGE_FLAGS = 0x2a0, V_FRAME_COUNT = 0x2a4, V_IMAGE_WIDTH = 0x2a6, V_IMAGE_HEIGHT = 0x2a8;
constexpr int V_ARMY_GAMMA = 0x398, V_NEXT_SHARED = 0x408;
constexpr int SV_FRAME_OFFSETS = 0x41c, SV_DATA_SIZE = 0x420, SV_DATA = 0x424;
constexpr int SLOT_SET_GAMMA = 7, SLOT_PALETTE_SIZE = 11;
constexpr uint16_t HAS_PALETTE = 8, PER_ARMY = 0x400;

template <typename T>
T& at(void* base, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

struct Gamma {
    uint32_t darken, brighten;
};
using SetGamma_t = void(__fastcall*)(void* vid, void* edx, Gamma* gamma, unsigned army);
using PaletteSize_t = int(__fastcall*)(void* vid, void* edx);
using LightSet_t = void(__fastcall*)(void* graphics, void* edx, Gamma* gamma);

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

bool is_sprite(uint8_t* v) {
    const uintptr_t vt = at<uintptr_t>(v, 0);
    return vt == SPRITE_VID_VTABLE || vt == SPRITE_VID32_VTABLE;
}

// A kind the row can colour: a sprite with a palette and its data.
bool paintable(uint8_t* v) { return v && is_sprite(v) && (at<uint16_t>(v, V_IMAGE_FLAGS) & HAS_PALETTE) && at<uint8_t*>(v, SV_DATA); }

Gamma to_gamma(uint32_t value) {
    Gamma g = {0, 0};
    army_gamma_from_script(value, g.darken, g.brighten);
    return g;
}

void set_gamma(uint8_t* v, const Gamma& g, int army) {
    Gamma copy = g;
    reinterpret_cast<SetGamma_t>(at<void**>(v, 0)[SLOT_SET_GAMMA])(v, nullptr, &copy, static_cast<unsigned>(army));
}

// The VIDs of a picture's ring (itself first).
std::vector<int> ring_of(int nvid) {
    std::vector<int> out;
    uint8_t* first = vid_by_number(nvid);
    if (!first) return out;
    uint8_t* v = first;
    for (int guard = 0; v && guard < 4096; ++guard) {
        out.push_back(at<int>(v, V_NVID));
        v = at<uint8_t*>(v, V_NEXT_SHARED);
        if (v == first) break;
    }
    return out;
}

// ---- the state ----

struct State {
    std::map<int, uint32_t> colours;   // a kind (the VID its line names) -> the script's value, on all four armies
};
State g_state;
std::map<int, std::string> g_mod_names;   // a kind of a mod as the block named it ("folder:name")
std::map<std::string, uint32_t> g_missing;   // a mod's kind the block colours, its mod not in use: written again as it was
std::set<int> g_author;                    // kinds the map's own script colours outside the block
uint32_t g_light_values[4] = {0x00000000, 0x0000253f, 0x00715131, 0x001422f1};   // GAMMA1-4, the template's
std::map<int, Gamma> g_game[4];            // a kind's colours before the editor painted it (per army)
int g_open = -1;                           // the kind whose OWN... rows are open

// The colour the panel shows for `nvid`: the one its picture's ring has (one of the ring named in a line).
bool colour_of(int nvid, int& key, uint32_t& value) {
    for (int n : ring_of(nvid)) {
        auto it = g_state.colours.find(n);
        if (it != g_state.colours.end()) {
            key = n;
            value = it->second;
            return true;
        }
    }
    key = nvid;
    value = 0;
    return false;
}

// Paints kind `nvid` with `value` on all four armies; `line` false: the colours it had before the editor's (the game's,
// or its mod's colour - mods_kind_colours), a map's line of 0 the bare picture.
void paint(int nvid, uint32_t value, bool line) {
    uint8_t* v = vid_by_number(nvid);
    if (!paintable(v)) return;
    for (int a = 0; a < 4; ++a)
        if (!g_game[a].count(nvid)) g_game[a][nvid] = at<Gamma>(v, V_ARMY_GAMMA + 8 * a);
    const Gamma g = to_gamma(value | KIND_COLOUR_MARK);   // as the script's line: the light over it (army_colours.cpp)
    for (int a = 0; a < 4; ++a) set_gamma(v, line ? g : g_game[a][nvid], a);
}

// A mod's type's colour (591, the field colour; mods_kind_colours) as the script's value - a ready colour worked out
// from its picture, as the row's buttons are -; false when the type has none, or its picture cannot be averaged.
bool ready_value_at(int nvid, int ready, uint32_t& value);   // below
uint32_t with_channel_at(uint32_t value, int c, int level);    // below
bool mod_colour_value(int nvid, uint32_t& value) {
    const auto& colours = mods_kind_colours();
    const auto it = colours.find(nvid);
    if (it == colours.end() || it->second.size() != 4) return false;
    const std::string& raw = it->second;
    if (raw[3]) return ready_value_at(nvid, static_cast<unsigned char>(raw[3]) - 1, value);
    value = 0;
    for (int c = 0; c < 3; ++c) value = with_channel_at(value, c, static_cast<signed char>(raw[c]));
    return true;
}

// A kind that wears the armies' colours, or shares its picture with one: a VID of its ring the editor did not colour
// that has a colour on any army (set_army_gammas, a mod's follower of a unit) - the units' green is army 0's none.
bool wears_army_colours(int nvid, int& who) {
    int key;
    uint32_t value;
    if (colour_of(nvid, key, value)) return false;
    for (int n : ring_of(nvid)) {
        if (mods_kind_colours().count(n)) continue;   // a mod's colour of its type (591), the same on every army
        uint8_t* v = vid_by_number(n);
        for (int a = 0; v && a < 4; ++a) {
            const Gamma& g = at<Gamma>(v, V_ARMY_GAMMA + 8 * a);
            if (g.darken || g.brighten) {
                who = n;
                return true;
            }
        }
    }
    return false;
}

// ---- the kind's own colour ----

// The average colour of a kind's picture: the original palette (after the per-army ones) weighted by the pixels of
// every (frames / 16)-th frame - all of a picture of up to 31 frames, else 16 to 24 of them; false when its frames do
// not read.
struct Rgb {
    double r = 0, g = 0, b = 0;
};
std::map<int, Rgb> g_average;

bool palette_rgb(uint8_t* v, int index, int& r, int& g, int& b) {
    const int size = reinterpret_cast<PaletteSize_t>(at<void**>(v, 0)[SLOT_PALETTE_SIZE])(v, nullptr);
    const uint8_t* original = at<uint8_t*>(v, SV_DATA) + size * ((at<uint16_t>(v, V_IMAGE_FLAGS) & PER_ARMY) ? 4 : 1);   // not a role: a picture's four palettes, one an army's colour
    if (size == 0x400) {   // 32-bit entries: blue, green, red, alpha
        const uint8_t* e = original + 4 * index;
        b = e[0];
        g = e[1];
        r = e[2];
        return true;
    }
    if (size != 0x200) return false;
    uint16_t c;
    std::memcpy(&c, original + 2 * index, 2);   // the screen's 16-bit format (565 or 555)
    const uint32_t red_mask = *reinterpret_cast<uint32_t*>(G_RED_MASK16), green_mask = *reinterpret_cast<uint32_t*>(G_GREEN_MASK16);
    const int red_shift = *reinterpret_cast<int*>(G_RED_SHIFT16), green_shift = *reinterpret_cast<int*>(G_GREEN_SHIFT16);
    r = static_cast<int>((c & red_mask) >> red_shift) & 0xff;
    g = static_cast<int>((c & green_mask) >> green_shift) & 0xff;
    b = (c & 0x1f) << 3;
    return true;
}

bool average_colour(int nvid, Rgb& out) {
    auto it = g_average.find(nvid);
    if (it != g_average.end()) {
        out = it->second;
        return out.r + out.g + out.b > 0;
    }
    Rgb& avg = g_average[nvid];
    uint8_t* v = vid_by_number(nvid);
    if (!paintable(v)) return false;
    const uint16_t flags = at<uint16_t>(v, V_IMAGE_FLAGS);
    if (!(flags & 1)) return false;
    const int stride = (flags & 0xb) == 0xb ? 1 : (flags & 4) ? 3 : 1;   // as mirrored.cpp pixel_stride (a palette's)
    const uint8_t* data = at<uint8_t*>(v, SV_DATA);
    const int size = at<int>(v, SV_DATA_SIZE), frames = at<short>(v, V_FRAME_COUNT), width = at<short>(v, V_IMAGE_WIDTH);
    const int* offsets = at<int*>(v, SV_FRAME_OFFSETS);
    if (!data || !offsets || size <= 0 || frames <= 0 || width <= 0) return false;
    std::vector<double> count(256, 0);
    const int step = (std::max)(1, frames / 16);
    for (int f = 0; f < frames; f += step) {
        if (offsets[f] < 0 || offsets[f] >= size) continue;
        const uint8_t *p = data + offsets[f], *end = data + size;
        if (p + 2 > end) continue;
        short n;
        std::memcpy(&n, p, 2);
        if (n < 0 || p + 2 + 6 * n + 4 > end) continue;
        p += 2 + 6 * n;
        short rows;
        std::memcpy(&rows, p + 2, 2);
        p += 4;
        for (int row = 0; row < rows && p + 2 <= end; ++row) {
            for (int col = 0; p + 2 <= end;) {
                const int skip = p[0], length = p[1];
                p += 2;
                if (!skip && !length) break;
                col += skip;
                if (p + static_cast<size_t>(length) * stride > end || col + length > width) {
                    p = end;
                    break;
                }
                const uint8_t* index = stride == 3 ? p + 2 * length : p;   // the run's depth shorts first
                for (int i = 0; i < length; ++i) ++count[index[i]];
                p += static_cast<size_t>(length) * stride;
                col += length;
            }
        }
    }
    double total = 0;
    for (int i = 0; i < 256; ++i) {
        int r, g, b;
        if (!count[i] || !palette_rgb(v, i, r, g, b)) continue;
        avg.r += r * count[i];
        avg.g += g * count[i];
        avg.b += b * count[i];
        total += count[i];
    }
    if (total <= 0) {
        avg = Rgb();
        return false;
    }
    avg.r /= total;
    avg.g /= total;
    avg.b /= total;
    patch::log("kind colour: VID %d's picture averages %02X%02X%02X (%.0f pixels of %d frames)", nvid, static_cast<int>(avg.r),
               static_cast<int>(avg.g), static_cast<int>(avg.b), total, (frames + step - 1) / step);
    out = avg;
    return true;
}

// A channel's level: -127 (darkest) .. 0 (the game's) .. +127 (brightest); the script's byte of it and back.
int level_of(uint32_t byte) { return byte == 0 ? 0 : byte < 0x80 ? -static_cast<int>(byte) : 255 - static_cast<int>(byte); }
uint32_t byte_of(int level) {
    level = (std::max)(-127, (std::min)(127, level));
    return level == 0 ? 0 : level < 0 ? static_cast<uint32_t>(-level) : static_cast<uint32_t>(255 - level);
}
int channel(uint32_t value, int c) { return level_of((value >> (16 - 8 * c)) & 0xff); }   // c 0 red, 1 green, 2 blue
uint32_t with_channel(uint32_t value, int c, int level) {
    const int shift = 16 - 8 * c;
    return (value & ~(0xffu << shift)) | (byte_of(level) << shift);
}

// From the picture's average to a target colour, channel by channel: darken it down or brighten it up.
int level_to(double from, int to) {
    if (from < 1) from = 1;
    if (to < from) return -static_cast<int>((256.0 - to * 256.0 / from) / 2 + 0.5);
    return static_cast<int>((to - from) / 2 + 0.5);
}

struct Ready {
    const char* key;
    const char* english;
    uint32_t target;
};
const Ready READY[] = {
    {"CtxColourStone", "DARK STONE", 0x5A5C64}, {"CtxColourAsh", "ASH", 0x8E8E8A}, {"CtxColourSand", "SAND", 0xC8A878},
    {"CtxColourRust", "RUST", 0x8C4A2C},        {"CtxColourMoss", "MOSS", 0x5E6E3E},
};

bool ready_value(int nvid, const Ready& r, uint32_t& value) {
    Rgb avg;
    if (!average_colour(nvid, avg)) return false;
    value = 0;
    value = with_channel(value, 0, level_to(avg.r, (r.target >> 16) & 0xff));
    value = with_channel(value, 1, level_to(avg.g, (r.target >> 8) & 0xff));
    value = with_channel(value, 2, level_to(avg.b, r.target & 0xff));
    return true;
}
// READY by its number (mod_fields.h COLOURS, in the same order).
bool ready_value_at(int nvid, int ready, uint32_t& value) {
    return ready >= 0 && ready < static_cast<int>(std::size(READY)) && ready_value(nvid, READY[ready], value);
}
uint32_t with_channel_at(uint32_t value, int c, int level) { return with_channel(value, c, level); }

// ---- the held level's light ----
//
// The map's light is Graphics' gamma (+0xba0): Graphics::SetGamma (0x4101d0, the script's SetGamma 140) keeps it there
// and paints every VID's palettes again with it added (or, for a kind's colour, laid over it: army_colours.cpp), and
// the ground's tiles take it as the tint they are drawn with (GroundVid_Draw: the texture is never changed). Pictures
// drawn in their own colours (VID flag 0x800, P_Gamma: the interface's - the bar, its icons, the fonts, the editor's
// atlases, the minimap's frame) and class 8 take no light. Level_Save writes the field into the map's GRPH
// (Graphics_WriteMapSettings) - the only place the light can reach a saved map: OBJ is copied from the map's file, the
// ground's picture is written from its textures, a baked shadow is the picture darkened by the objects' strips
// (shadow_bake.cpp), the kinds' averages read the original palettes. So the map's own light, as the load read it from
// GRPH, is kept here and put back around every save (kind_light_own / kind_light_again), and a map saved unchanged
// is written byte for byte as it was. Nothing of this runs in play: a level that runs sets its own light from its
// script (daynight.lgc: SetGamma(GAMMA[START_DAYNIGHT]) a quarter of a second after the start).

Gamma g_light_own = {0, 0};   // the map's own light (its GRPH), read when the level was held
bool g_light_held = false;    // a level is held and its own light is known
int g_light_shown = 0;        // the time whose light is shown (0: the map's own)
int g_view_time = 0;          // a time chosen at the top right on a map the editor does not write (0: the mission's)
int g_mission_seen = 0;       // the mission's time when last looked at: a change of it ends g_view_time
std::string g_light_map;      // the map g_view_time was chosen on
bool g_light_saving = false;  // the map's own light is shown for a save

void* graphics() { return *reinterpret_cast<void**>(G_GRAPHICS); }

void set_light(const Gamma& g) {
    void* gr = graphics();
    if (!gr) return;
    Gamma copy = g;
    reinterpret_cast<LightSet_t>(GRAPHICS_SET_GAMMA)(gr, nullptr, &copy);
}

bool can_save() { return mission_managed() && !mission_own_script(); }

int light_wanted() {
    const int mission = (std::max)(1, (std::min)(4, mission_daytime()));
    if (mission != g_mission_seen) {   // Mission settings (or undo) changed the time: it is the one shown
        g_mission_seen = mission;
        g_view_time = 0;
    }
    return g_view_time ? g_view_time : mission;
}

}  // namespace

// The light the held level is shown in now, as the script's SetGamma value (light_looks.cpp: the kinds a script swaps by
// the light); false when no time's light is shown (no level held, or the map's own light put back for a save).
bool kind_light_value(uint32_t& value) {
    if (!g_light_held || g_light_shown <= 0 || g_light_saving) return false;
    value = g_light_values[(g_light_shown - 1) & 3];
    return true;
}

namespace {

void show_light(int time) {
    LARGE_INTEGER began, now, freq;
    QueryPerformanceCounter(&began);
    set_light(to_gamma(g_light_values[(time - 1) & 3]));
    g_light_shown = time;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    patch::log("light: the held level in the light of time %d (0x%08X%s), every type painted in %.2f ms", time,
               g_light_values[(time - 1) & 3], g_view_time ? ", shown only" : "", (now.QuadPart - began.QuadPart) * 1000.0 / freq.QuadPart);
}

// ---- the script's colour lines, as the editor and the game read them ----
//
// A map's script is anyone's text: a line of it is read by hand, every number checked against its type, so a number too
// big, junk, a call short of its fields or a line of thousands of characters is a line skipped (one line in the log),
// never an exception or a deep regex in the editor's or the game's thread. The editor's and the game's readers both
// take the calls from here (changes.md 487).

bool blank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }
bool name_char(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
void skip_blanks(const std::string& s, size_t& i) {
    while (i < s.size() && blank(s[i])) ++i;
}
bool take(const std::string& s, size_t& i, const char* word) {
    const size_t n = std::strlen(word);
    if (s.compare(i, n, word) != 0) return false;
    i += n;
    return true;
}

// Digits of `base` from i (at least one) into `out`, at most `max`. 1 read, 0 no digit there, -1 a number too big, -2 a
// digit not of the base.
int digits(const std::string& s, size_t& i, unsigned base, uint32_t max, uint32_t& out) {
    uint64_t v = 0;
    bool any = false, over = false;
    for (; i < s.size(); ++i) {
        const char c = s[i];
        unsigned d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (base == 16 && c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (base == 16 && c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else break;
        if (d >= base) return -2;   // an octal number with an 8 or a 9: no number of the script's
        any = true;
        if (!over) {
            v = v * base + d;
            over = v > max;
        }
    }
    if (!any) return 0;
    if (over) return -1;
    out = static_cast<uint32_t>(v);
    return 1;
}

// A value as the script writes it: 0x and hex, 0 and octal, or decimal - 32 bits at most (stoul's base 0, as before).
int value_at(const std::string& s, size_t& i, uint32_t& out) {
    if (i + 1 < s.size() && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
        i += 2;
        return digits(s, i, 16, 0xffffffffu, out);
    }
    if (i + 1 < s.size() && s[i] == '0' && s[i + 1] >= '0' && s[i + 1] <= '9') return digits(s, i, 8, 0xffffffffu, out);
    return digits(s, i, 10, 0xffffffffu, out);
}

// One call from the '(' after "SetVidData": (<number>[/*folder:name*/], VID_GAMMA[+<army>], <value>). A mod's kind
// may be "-1/*folder:name*/", as the editor writes one whose mod is not in use.
bool colour_call_at(const std::string& s, size_t i, ColourCall& c, const char*& why) {
    why = "not SetVidData(<kind>, VID_GAMMA[+<army>], <value>)";
    skip_blanks(s, i);
    if (!take(s, i, "(")) return false;
    skip_blanks(s, i);
    const bool minus = take(s, i, "-");
    uint32_t n = 0;
    int r = digits(s, i, 10, 0x7fffffffu, n);
    if (r < 0) why = "a kind's number too big";
    if (r <= 0) return false;
    skip_blanks(s, i);
    c.mod.clear();
    if (take(s, i, "/*")) {
        const size_t end = s.find("*/", i);
        if (end == std::string::npos) return false;
        c.mod = s.substr(i, end - i);
        if (c.mod.find('*') != std::string::npos) return false;
        i = end + 2;
        skip_blanks(s, i);
    }
    const bool by_name = c.mod.find(':') != std::string::npos;
    if (minus && (!by_name || n != 1)) return false;   // -1 only for a mod's kind
    c.nvid = minus ? -1 : static_cast<int>(n);
    if (!take(s, i, ",")) return false;
    skip_blanks(s, i);
    if (!take(s, i, "VID_GAMMA")) return false;
    skip_blanks(s, i);
    uint32_t army = 0;   // not a role: VID_GAMMA's slot (+0-3, one a colour of the map), none written - the first
    if (take(s, i, "+")) {
        skip_blanks(s, i);
        r = digits(s, i, 10, 0xffffffffu, army);
        if (r <= 0 || army > 3) {
            why = "an army not 0-3";
            return false;
        }
        skip_blanks(s, i);
    }
    c.army = army;
    if (!take(s, i, ",")) return false;
    skip_blanks(s, i);
    r = value_at(s, i, c.value);
    if (r == -1) why = "a value too big for 32 bits";
    if (r <= 0) return false;
    skip_blanks(s, i);
    return take(s, i, ")");
}

// The kind a call names here: a mod's by its name (-1: its mod not in use); false: a VID this game does not have.
bool resolve(ColourCall& c, const char*& why) {
    if (c.mod.find(':') != std::string::npos) {
        c.nvid = mods_number(c.mod);
        return true;
    }
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (w && c.nvid >= at<int>(w, W_VID_COUNT)) {
        why = "no such kind";
        return false;
    }
    return true;
}

void log_skipped(const std::string& map, int line_no, const std::string& line, const char* why) {
    std::string shown = line.substr(0, 100);
    for (char& ch : shown)
        if (static_cast<unsigned char>(ch) < 32) ch = ' ';
    patch::log("kind colour: %s line %d skipped (%s): %s%s", map.c_str(), line_no, why, shown.c_str(),
               line.size() > 100 ? " ..." : "");
}

// A map's script as the engine names it: the map's name before its last '.', then ".lgc".
std::string script_name(const std::string& map) {
    const size_t dot = map.find_last_of('.');
    return dot == std::string::npos ? map : map.substr(0, dot) + ".lgc";
}

}   // namespace

bool colour_calls(const std::string& line, std::vector<ColourCall>& out, const std::string& map, int line_no) {
    const size_t comment = line.find("//");
    const size_t code_end = comment == std::string::npos ? line.size() : comment;
    const std::string code = line.substr(0, code_end);
    bool good = true;
    for (size_t at_call = code.find("SetVidData"); at_call != std::string::npos; at_call = code.find("SetVidData", at_call + 10)) {
        if (at_call > 0 && name_char(code[at_call - 1])) continue;
        const size_t semicolon = code.find(';', at_call);
        if (code.substr(at_call, semicolon == std::string::npos ? std::string::npos : semicolon - at_call).find("VID_GAMMA") ==
            std::string::npos)
            continue;   // another field of the kind's: not a colour
        ColourCall c;
        const char* why = nullptr;
        if (colour_call_at(code, at_call + 10, c, why) && resolve(c, why)) {
            out.push_back(c);
            continue;
        }
        if (good && line_no > 0) log_skipped(map, line_no, line, why);
        good = false;
    }
    return good;
}

int light_define(const std::string& line, int& index, uint32_t& value, const std::string& map, int line_no) {
    size_t i = 0;
    skip_blanks(line, i);
    if (!take(line, i, "#define")) return 0;
    const size_t name = i;
    skip_blanks(line, i);
    if (i == name || !take(line, i, "GAMMA") || i >= line.size() || line[i] < '1' || line[i] > '4') return 0;
    index = line[i] - '1';
    ++i;
    if (i < line.size() && !blank(line[i])) return 0;   // GAMMA10, GAMMA1_X: another name
    skip_blanks(line, i);
    const char* why = "no value";
    const int r = i < line.size() ? value_at(line, i, value) : 0;
    if (r == -1) why = "a value too big for 32 bits";
    if ((r == 0 || r == -2) && i < line.size()) why = "not a number";
    if (r > 0) {
        skip_blanks(line, i);
        if (i == line.size() || line.compare(i, 2, "//") == 0 || line.compare(i, 2, "/*") == 0) return 1;
        why = "not a number";
    }
    log_skipped(map, line_no, line, why);
    return -1;
}

namespace {

// ---- texts ----

// Texts made here (numbers, names) live as long as the game: the panel keeps pointers to them.
const char* kept(const std::string& text) {
    static std::set<std::string> texts;
    return texts.insert(text).first->c_str();
}

std::string kind_name(int nvid) {
    const char* name = object_name(nvid);
    return ui_upper(name && *name ? name : ("VID " + std::to_string(nvid)));
}

// A channel's value as the row shows and types it (changes.md 589): what the engine does to the channel's palette,
// on a scale of 256 - +N adds N (twice the level), -N darkens by N/256 (twice the level: the script's byte below 0x80);
// -254 .. +254, even. Until 589 a darker channel showed the share it keeps ("72 %"), which no number typed could name.
int level_value(int level) { return 2 * level; }
std::string level_text(int level) {
    if (level == 0) return ui_text("CtxColourAsGame", "AS THE GAME'S");
    return ui_printf("%+d", level_value(level));
}

// A change of a kind's colour: painted now, one step of the history, the map changed.
void change(int nvid, uint32_t value, const char* what, bool keep = false) {
    int key;
    uint32_t old;
    colour_of(nvid, key, old);
    keep = keep && !value;   // a line of 0: a mod's kind shown bare on this map (OWN... at 0 0 0)
    if (old == value && (value || keep ? g_state.colours.count(key) != 0 : !g_state.colours.count(key))) return;
    const std::shared_ptr<const void> before = kind_colour_state();
    LARGE_INTEGER began, now, freq;
    QueryPerformanceCounter(&began);
    if (value || keep)
        g_state.colours[key] = value;
    else
        g_state.colours.erase(key);
    if (value || keep) {
        const std::string id = mods_id(key);
        if (!id.empty()) g_mod_names[key] = id;
    }
    paint(key, value, value || keep);
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    patch::log("kind colour: VID %d (%s) 0x%06X, its four palettes painted in %.3f ms", key, what, value,
               (now.QuadPart - began.QuadPart) * 1000.0 / freq.QuadPart);
    edit_commit_colours({"OpKindColour", "the colour of a kind"}, before);
    uint32_t mod_value = 0;
    edit_message_line(value || keep ? ui_printf(ui_format("MsgKindColour", "colour of this kind: %s - %s (every one on this map, every army; "
                                                                           "saved with the map)"),
                                                kind_name(key).c_str(), what)
                      : mod_colour_value(key, mod_value)
                          ? ui_printf(ui_format("MsgKindColourMod", "colour of this kind: %s - its mod's again"), kind_name(key).c_str())
                          : ui_printf(ui_format("MsgKindColourGame", "colour of this kind: %s - the game's again"), kind_name(key).c_str()));
}

}   // namespace

// ---- the panel's rows ----

std::vector<KindColourRow> kind_colour_rows(int nvid) {
    std::vector<KindColourRow> rows;
    uint8_t* v = vid_by_number(nvid);
    if (!paintable(v)) return rows;
    const UiText label{"CtxKindColour", "KIND'S COLOUR:"};
    int who = 0;
    if (wears_army_colours(nvid, who)) {
        rows.push_back({label,
                        {{{"CtxKindColourArmies", "THE ARMIES' COLOURS (PLAYER'S SIDE)"}, true, nullptr}},
                        {"TipKindColourArmies", "Colour of this kind: it wears the armies' colours - units, cars and flags take them "
                                                "from the game; Mission settings > Player's side swaps them"}});
        return rows;
    }
    int key;
    uint32_t value;
    const bool set = colour_of(nvid, key, value);
    uint32_t mod_value = 0;
    const bool mod = mod_colour_value(key, mod_value);   // a mod's colour of its type (591): the kind's own, before the map's
    if (!set && mod) value = mod_value;                  // OWN... starts from it
    const bool save = can_save();
    auto act = [save](std::function<void()> f) { return save ? f : std::function<void()>(); };
    KindColourRow row{label, {}, {"TipKindColour", "Colour of this kind on this map: every one of every army, worked out from its own "
                                                   "colours, shown now and saved with the map"}};
    if (!save)
        row.tip = {"TipKindColourReadOnly", "Colour of this kind: this map's script is not written by the editor (a campaign's "
                                            "mission, or Mission settings > the author's own script) - nothing can be saved"};
    Rgb avg;
    const bool averaged = average_colour(key, avg);
    auto rgb = [](double r, double g, double b) {
        auto byte = [](double c) { return static_cast<int>((std::max)(0.0, (std::min)(255.0, c + 0.5))); };
        return (byte(r) << 16) | (byte(g) << 8) | byte(b);
    };
    const UiText first = mod ? UiText{"CtxColourMod", "MOD'S"} : UiText{"CtxColourGame", "GAME'S"};
    row.choices.push_back({first, !set, act([nvid, first] {
                               g_open = -1;
                               change(nvid, 0, ui_text(first.key, first.english));
                           }),
                           averaged ? rgb(avg.r, avg.g, avg.b) : -1});
    bool ready_lit = false;
    for (const Ready& r : READY) {
        uint32_t want = 0;
        if (!ready_value(key, r, want)) continue;
        const bool current = set && want == value && g_open != key;
        ready_lit = ready_lit || current;
        row.choices.push_back({{r.key, r.english}, current, act([nvid, want, r] {
                                   g_open = -1;
                                   change(nvid, want, ui_text(r.key, r.english));
                               }),
                               static_cast<int>(r.target)});
    }
    const bool own = g_open == key || (set && !ready_lit);
    row.choices.push_back({{"CtxColourOwn", "OWN..."}, own, act([key, own] { g_open = own ? -1 : key; })});
    rows.push_back(row);
    if (g_author.count(key) || g_author.count(nvid))
        rows.push_back({{"CtxKindColourScript", "MAP'S SCRIPT:"},
                        {{{"CtxKindColourScriptToo", "COLOURS IT TOO (ITS OWN LINES)"}, true, nullptr}},
                        {"TipKindColourScript", "The map's script: its own lines (outside the editor's block) colour this kind too - "
                                                "in play the one run last wins; the editor does not change them"}});
    const std::vector<int> ring = ring_of(nvid);
    if (ring.size() > 1) {
        std::string names;
        for (int n : ring)
            if (n != nvid) names += (names.empty() ? "" : ", ") + kind_name(n);
        rows.push_back({{"CtxKindColourShared", "ALSO CHANGES:"},
                        {{{nullptr, kept(names)}, true, nullptr}},
                        {"TipKindColourShared", "Also changes: these kinds have the same picture, so they take the same colour"}});
    }
    if (own) {
        // changes.md 589 (paulevs on the Discord, 2026-12-22: "the lower value to +72 is +40"): - / + by 4 levels (8 on
        // the row's scale; 16 levels until 589), with Shift by the smallest step the script holds (1 level: 2) - Shift is the
        // finer step in every panel (the maintainer, 2026-12-22); a click on the value
        // types it (-254 .. +254; an odd number is taken as the even one below it, toward 0, and the status line says so)
        static const UiText NAMES[3] = {{"CtxColourRed", "RED:"}, {"CtxColourGreen", "GREEN:"}, {"CtxColourBlue", "BLUE:"}};
        static const char* const IDS[3] = {"colour red", "colour green", "colour blue"};
        const UiText tip{"TipKindColourOwn2", "Own colour: + brightens the channel, - darkens it, by 8 a click (Shift: by 2); "
                                              "a click on the number types one, -254 to +254 (0 the game's)"};
        const int big = 4;   // a plain click: 4 levels (8 on the row); Shift: 1 level (2) - Shift is the finer step in every panel
        for (int c = 0; c < 3; ++c) {
            const int level = channel(value, c);
            KindColourRow ch{NAMES[c], {}, tip};
            ch.choices.push_back({{nullptr, "-"}, false, act([nvid, value, c, level, big, mod] {
                                      change(nvid, with_channel(value, c, level - (edit_shift_down() ? 1 : big)), ui_text("CtxColourOwn", "OWN..."), mod);
                                  })});
            KindColourChoice shown{{nullptr, kept(level_text(level))}, true, nullptr};
            if (save) shown.act = [] {};   // drawn as a choice: its click opens the input (the input comes before act)
            if (save)
                shown.input = NumberInput{IDS[c], level_value(level), -254, 254, false, [nvid, value, c, mod, n = NAMES[c]](int typed) {
                                              const int level = typed / 2;   // toward 0: -57 -> -28, 57 -> 28
                                              change(nvid, with_channel(value, c, level), ui_text("CtxColourOwn", "OWN..."), mod);
                                              if (typed % 2)
                                                  edit_message_line(ui_printf(ui_format("MsgColourEven", "%s %d is taken as %d - a channel "
                                                                                                         "goes by 2"),
                                                                              n.get(), typed, level_value(level)));
                                          }};
            ch.choices.push_back(shown);
            ch.choices.push_back({{nullptr, "+"}, false, act([nvid, value, c, level, big, mod] {
                                      change(nvid, with_channel(value, c, level + (edit_shift_down() ? 1 : big)), ui_text("CtxColourOwn", "OWN..."), mod);
                                  })});
            rows.push_back(ch);
        }
        auto all = [value](int by) {
            uint32_t v = value;
            for (int c = 0; c < 3; ++c) v = with_channel(v, c, channel(value, c) + by);
            return v;
        };
        rows.push_back({{"CtxColourAll", "ALL:"},
                        {{{"CtxColourDarker", "DARKER"}, false,
                          act([nvid, all, big, mod] { change(nvid, all(edit_shift_down() ? -1 : -big), ui_text("CtxColourOwn", "OWN..."), mod); })},
                         {{"CtxColourLighter", "LIGHTER"}, false,
                          act([nvid, all, big, mod] { change(nvid, all(edit_shift_down() ? 1 : big), ui_text("CtxColourOwn", "OWN..."), mod); })}},
                        tip});
    }
    return rows;
}

bool kind_colour_shift(int nvid, uint32_t& darken, uint32_t& brighten) {
    darken = brighten = 0;
    int key;
    uint32_t value;
    if (!paintable(vid_by_number(nvid)) || !colour_of(nvid, key, value) || !value) return false;
    const Gamma g = to_gamma(value);   // three channels: the mark is the script's, not the picture's
    darken = g.darken;
    brighten = g.brighten;
    return darken || brighten;
}

// ---- loading, saving, the held level ----

void kind_colour_load(const std::vector<std::string>& lines, int main_open, int main_close, const std::string& map) {
    g_state = State();
    g_mod_names.clear();
    g_missing.clear();
    g_author.clear();
    for (auto& game : g_game) game.clear();
    g_average.clear();
    g_open = -1;
    g_light_held = false;   // until the level is held (kind_colour_held reads its own light then)
    // a time chosen to be shown stays for the same map (back from Run the level), not for another one
    if (_stricmp(map.c_str(), g_light_map.c_str()) != 0) g_view_time = 0;
    g_light_map = map;
    // GAMMA1-4 as the level runs them: the script's defines, else daynight.lgc's own (its #ifndef values; the
    // editor's template and every mission define theirs)
    static const uint32_t DAYNIGHT[4] = {0x00000000, 0x00272727, 0x00505050, 0x00272727};
    std::copy(DAYNIGHT, DAYNIGHT + 4, g_light_values);
    int skipped = 0;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const std::string& line = lines[i];
        int light = 0;
        uint32_t light_value = 0;
        if (line.find("GAMMA") != std::string::npos) {
            const int r = light_define(line, light, light_value, script_name(map), i + 1);
            if (r > 0) g_light_values[light] = light_value;
            if (r < 0) ++skipped;   // daynight.lgc's own value stays
        }
        if (line.find("VID_GAMMA") == std::string::npos) continue;
        const bool in_block = main_open >= 0 && i > main_open && i < main_close;
        std::vector<ColourCall> calls;
        // a bad line of the block is left out (and so not written again); the author's own lines are only counted
        if (!colour_calls(line, calls, script_name(map), in_block ? i + 1 : 0) && in_block) ++skipped;
        for (const ColourCall& c : calls) {
            if (c.nvid < 0) {   // a mod not in use: its line stays in the block
                // not a role: the block's four lines of a kind carry one value, its first slot's is read
                if (in_block && c.army == 0) g_missing[c.mod] = c.value & 0xffffffu;   // not a role: the first of the four slots
                continue;
            }
            if (!in_block) {
                g_author.insert(c.nvid);
                continue;
            }
            if (c.army != 0) continue;   // not a role: the block writes one value to the four slots; the first slot's is read
            g_state.colours[c.nvid] = c.value & 0xffffffu;   // marked or not (a block written before the mark)
            if (!c.mod.empty()) g_mod_names[c.nvid] = c.mod;
        }
    }
    if (skipped) patch::log("kind colour: %d lines of the map's script skipped, the rest read", skipped);
    if (!g_state.colours.empty() || !g_author.empty())
        patch::log("kind colour: the map gives %d kinds a colour in the editor's block, its own lines %d more", static_cast<int>(g_state.colours.size()),
                   static_cast<int>(g_author.size()));
}

std::vector<std::string> kind_colour_block(const std::string& indent) {
    std::vector<std::string> out;
    if (g_state.colours.empty() && g_missing.empty()) return out;
    out.push_back(indent + "// the colours of kinds on this map (the object's panel: KIND'S COLOUR), every army the same; 0x4B.....: the map's "
                           "light over the colour");
    std::vector<std::pair<std::string, uint32_t>> kinds;   // (the reference, the value)
    for (const auto& [nvid, value] : g_state.colours) {
        std::string id = mods_id(nvid);
        if (id.empty() && g_mod_names.count(nvid)) id = g_mod_names.at(nvid);
        kinds.push_back({std::to_string(nvid) + (id.empty() ? "" : "/*" + id + "*/"), value});
    }
    for (const auto& [id, value] : g_missing)
        if (std::none_of(kinds.begin(), kinds.end(), [&](const auto& k) { return k.first.find("/*" + id + "*/") != std::string::npos; }))
            kinds.push_back({"-1/*" + id + "*/", value});
    for (const auto& [ref, value] : kinds) {
        const bool mod = ref.find("/*") != std::string::npos;
        const int nvid = std::atoi(ref.c_str());
        char hex[16];
        std::snprintf(hex, sizeof hex, "0x%08X", (value & 0xffffffu) | KIND_COLOUR_MARK);
        std::string calls;
        for (int a = 0; a < 4; ++a)
            calls += std::string(a ? " " : "") + "SetVidData(" + ref + ", VID_GAMMA" + (a ? "+" + std::to_string(a) : "") + ", " + hex + ");";
        if (!mod) {
            out.push_back(indent + calls);
        } else {   // a mod's kind: nothing without its mod (the number is -1 then)
            out.push_back(indent + "if( " + ref + ">=0 )");
            out.push_back(indent + "{");
            out.push_back(indent + "  " + calls);
            out.push_back(indent + "}");
        }
    }
    patch::log("kind colour: %d kinds into the script's block", static_cast<int>(kinds.size()));
    for (const std::string& line : out) patch::log("kind colour:   %s", line.c_str() + indent.size());
    return out;
}

void kind_colour_held() {
    for (auto& game : g_game) game.clear();
    for (const auto& [nvid, value] : g_state.colours) paint(nvid, value, true);
    // the level was just loaded: Graphics' light is the one its GRPH gave (Graphics_ReadMapSettings stores it even
    // when it equals the light shown before) - the map's own, written back at every save
    if (void* gr = graphics()) g_light_own = at<Gamma>(gr, G_LIGHT);
    g_light_held = true;
    g_light_saving = false;
    g_light_shown = 0;
    g_mission_seen = (std::max)(1, (std::min)(4, mission_daytime()));
    kind_light_follow();
}

void kind_colour_frame() { kind_light_follow(); }

int kind_light_time() { return light_wanted(); }

bool kind_light_view_only() { return !can_save(); }

void kind_light_choose(int time) {
    if (time < 1 || time > 4) return;
    g_view_time = time == (std::max)(1, (std::min)(4, mission_daytime())) ? 0 : time;
    kind_light_follow();
}

void kind_light_follow() {
    if (!g_light_held || g_light_saving || !graphics()) return;
    const int want = light_wanted();
    if (want != g_light_shown) show_light(want);
}

void kind_light_own() {
    if (!g_light_held || g_light_saving) return;
    g_light_saving = true;
    if (!g_light_shown) return;
    set_light(g_light_own);
    patch::log("light: the map's own light (0x%08X 0x%08X) for the save", g_light_own.darken, g_light_own.brighten);
}

void kind_light_again() {
    if (!g_light_saving) return;
    g_light_saving = false;
    if (!g_light_shown) return;
    g_light_shown = 0;   // shown again from the map's own
    kind_light_follow();
}

uint32_t kind_light_rgb(int time, uint32_t rgb) {
    const Gamma g = to_gamma(g_light_values[(time - 1) & 3]);
    uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {   // Color_ApplyGamma: c x (256 - darken) / 256 + brighten
        const uint32_t c = (rgb >> shift) & 0xff, d = (g.darken >> shift) & 0xff, b = (g.brighten >> shift) & 0xff;
        out |= (std::min)(255u, c * (256 - d) / 256 + b) << shift;
    }
    return out;
}

std::shared_ptr<const void> kind_colour_state() { return std::make_shared<State>(g_state); }

void kind_colour_restore(const std::shared_ptr<const void>& state) {
    if (!state) return;
    const State& s = *static_cast<const State*>(state.get());
    std::set<int> kinds;
    for (const auto& c : g_state.colours) kinds.insert(c.first);
    for (const auto& c : s.colours) kinds.insert(c.first);
    g_state = s;
    for (int nvid : kinds) {
        auto it = g_state.colours.find(nvid);
        paint(nvid, it == g_state.colours.end() ? 0 : it->second, it != g_state.colours.end());
    }
}

// ---- in play: the decals take the block's colours before they are baked ----
//
// A decal (class 8: the grass, bushes, flowers and stones of the Decals strip) is painted into the ground's picture as
// it is made (Class8's constructor, 0x41c000.c: GroundVid_BakeObject of VID 1024, SpriteVid_DrawIntoTile with the
// palette of the moment) - while Level_Load reads the map's SPR records, before it loads the script. The block's
// SetVidData lines run at the script's first frame: the decals were in the ground already in the game's colours, so a
// map started from the main menu, a players' campaign, Play the map or a match showed them uncoloured (the maintainer's
// item 461, paulevs, 2026-12-21). The editor's quick test showed them: in editor mode the decals are loaded as objects
// (class 0, editor-objects.md) and drawn live. As the level loads (frame_limit.cpp), the lines of the map's own
// script's block (the editor's main block, `<map>.lgc` as the engine names it) are read, and once the level before it
// is released (level_types.cpp, after the types are put back) the decal kinds among them are given those values, each
// line's army as the script will give it - the same values from the map's own files on every machine, palettes only.
// The script gives them again at its start; the next release puts them back as for any change of a level's. Other
// kinds are left to the script, as before; an author's own lines outside the block too.
namespace {
struct BlockColour {
    int nvid;
    unsigned army;
    uint32_t value;
};
std::vector<BlockColour> g_before_bake;
constexpr int V_SPRITE_CLASS = 0x10;
}   // namespace

bool editor_mode_on();   // editor.cpp

void kind_colour_level_loading(const char* map) {
    g_before_bake.clear();
    if (!map || editor_mode_on()) return;   // the editor loads the decals as objects: the script colours them
    const std::string lgc = script_name(map);   // Level_Load's Script_Load
    if (lgc == map) return;
    FILE* f = std::fopen(lgc.c_str(), "rb");
    if (!f) return;
    std::string text;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, n);
    std::fclose(f);
    bool in_block = false;
    size_t start = 0;
    for (int line_no = 1; start < text.size(); ++line_no) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        const size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (line.compare(first, 17, "// </editor main>") == 0) break;
        if (line.compare(first, 16, "// <editor main>") == 0) {
            in_block = true;
            continue;
        }
        if (!in_block || line.find("VID_GAMMA") == std::string::npos) continue;
        std::vector<ColourCall> calls;
        colour_calls(line, calls, lgc, line_no);   // a bad line: logged and left out, as in the editor
        for (const ColourCall& c : calls)
            if (c.nvid >= 0) g_before_bake.push_back({c.nvid, c.army, c.value});   // -1: its mod not in use
    }
}

// The mods' colours of their types (591, the field colour; docs/dev/mods.md "A type's colour"): once, at the first
// release of a level - before level_types.cpp takes the types as objects.res and the mods made them -, so every level
// starts from them and a map's line (its script runs later) wins for that map. On all four armies, marked: the map's
// light over the colour. A type whose picture is no sprite with a palette keeps its colours, with a line.
void kind_colour_mods_apply() {
    static bool done = false;
    if (done) return;
    done = true;
    int painted = 0;
    for (const auto& [nvid, raw] : mods_kind_colours()) {
        uint8_t* v = vid_by_number(nvid);
        uint32_t value = 0;
        if (!paintable(v)) {
            patch::log("mods: VID %d (%s) - its picture is not a sprite with a palette: its colour (colour) is left out",
                       nvid, mods_name_of(nvid).c_str());
            continue;
        }
        if (!mod_colour_value(nvid, value)) {
            patch::log("mods: VID %d (%s) - its picture's average colour cannot be read: its colour (colour) is left out",
                       nvid, mods_name_of(nvid).c_str());
            continue;
        }
        const Gamma g = to_gamma(value | KIND_COLOUR_MARK);
        for (int a = 0; a < 4; ++a) set_gamma(v, g, a);
        ++painted;
        patch::log("mods: VID %d (%s) in its colour 0x%06X on every army", nvid, mods_name_of(nvid).c_str(), value);
    }
    if (painted) patch::log("mods: %d type(s) in their mods' colours", painted);
}

void kind_colour_level_released() {
    if (g_before_bake.empty()) return;
    std::set<int> kinds;
    for (const BlockColour& b : g_before_bake) {
        uint8_t* v = vid_by_number(b.nvid);
        if (!paintable(v) || at<int>(v, V_SPRITE_CLASS) != 8) continue;
        set_gamma(v, to_gamma(b.value), static_cast<int>(b.army));   // as SetVidData does: Gamma_FromScriptInt, slot 7
        kinds.insert(b.nvid);
    }
    g_before_bake.clear();
    if (kinds.empty()) return;
    std::string numbers;
    for (int n : kinds) numbers += " " + std::to_string(n);
    patch::log("kind colour: %d decal kinds in the colours of the map's block before its objects are baked - VIDs%s",
               static_cast<int>(kinds.size()), numbers.c_str());
}
