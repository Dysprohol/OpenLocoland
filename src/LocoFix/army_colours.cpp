// The armies' colours: shared pictures keep the colours they were given, and which side's colour each
// army shows (for what the engine colours by army itself: the minimap's dots), and a picture drawn by
// Graphics_DrawVid in a chosen army's colours (the editor's Place previews: "a picture drawn in an army's colours").
//
// Where a side's colour comes from (DEVELOPERS.md "The armies' colours", editor-ground.md). The
// mission script gives every unit's VID one colour shift per army (`SetVid(nvid, VID_GAMMA + army,
// value)`: SetArmyGamma of maps\script\setarmygamma.lgc, called by InitDefault) - army 0 untinted,
// the pictures' own green, army 1 the enemy's red (0xe83917), army 2 the neutrals' yellow, army 3 the
// pirates' dark. A mission that lets the player play another side's colour swaps army 0's colours with
// that army's (SetPlayerSide of maps\script\armyside.lgc, the editor's "Player's side"; SHEN-KA-DOO's
// RecolorArmy by hand, the red) - the player stays army 0 in the engine.
//
// ---- shared pictures ----
//
// VIDs with the same image file share one picture (World_LoadVid 0x421900 clones it: the nextShared
// ring, Vid+0x408), and the per-army palettes live in that shared data: SpriteVid_SetGamma
// (0x44f850, Vid vtable slot 7) for army 0-3 keeps the shift in the VID's own armyGamma[army]
// (Vid+0x398) and paints palette `army` of the shared data from the picture's original, so the VID
// set last gives the picture its colours. "Army" 4 is a change of the map's light: Graphics'
// SetGamma (0x4101d0; script SetGamma 140 - the rain and the night of daynight.lgc, the first time a
// quarter of a second after the level starts when START_DAYNIGHT differs from the map's own gamma)
// calls slot 7 with 4 for every VID, 0 to 2047 in turn, and each VID of a ring paints the shared
// palettes again from its OWN armyGamma - so the sharer with the highest number wins, whatever it
// was given. SetArmyGamma sets 84 (the falling paratrooper) and not 307 (the mortar's ball), which
// share vid\307cann.vid: from the first change of the light on, the enemy's paratroopers fell
// untinted, green as the player's (seen in the test rig, 2026-11-29: red balls before SetGamma, grey
// after). A map that sets 72 or 77 (the miner, the mechanic: the game leaves them untinted) lost
// their colours to 74 and 79 the same way (SHEN-KA-DOO); 61 / 70 and 64 / 71 are safe only because
// the unset sharer has the lower number.
//
// Fix: at a change of the light each army's palette of a ring is painted once, from the sharer that was
// given that army's colours last (as the picture looked before the change) - a script may give one sharer
// all four armies and another only two (SetPlayerSide: armies 0 and 1). An army no sharer was ever given
// is painted as the engine does (all of them untinted), and so is a VID alone.
//
// ---- a change of the light and the mods' followers ----
//
// A mod's type with a picture of its own wears the army colours of a game VID (VID 5, mods.cpp plan_colours): each
// colour given to that VID is painted on the follower too, and the follower keeps it in its own armyGamma. A mod's
// script may then give the follower a colour of its own (SetVid(GetModVid(...), VID_GAMMA + 1, 0xf42d14)). The engine
// paints a VID alone again for a change of the light by calling slot 7 - this hook - with army 0-3 and the VID's own
// armyGamma; that repaint of VID 5 went on to the followers as if VID 5 had been given its colours again, so after the
// first night the follower wore VID 5's (the game's red 0xe83917) for good. A repaint for the light now paints only
// the VID itself and counts as no colour given; each follower is repainted from its own armyGamma by its own turn of
// the same change. A colour a script gives VID 5 later still goes on to the followers.
//
// ---- a kind's colour under the map's light ----
//
// The palette of an army is the original with the army's shift and the map's light (Graphics+0xba0/0xba4, read
// when it is painted) ADDED byte by byte with saturation (Gamma_AddSaturated, paddusb) - a darkening summed with
// the night's. A kind the editor gave a colour (editor_vid_colour.cpp, "KIND'S COLOUR") went navy at night: the
// night (GAMMA3 0x715131: red -226, green -162, blue -98) and a kind darkened to a grey took the whole of its green
// while some blue stayed (the maintainer, 2026-12-10). For those kinds the light is laid OVER the kind's colour
// instead - out = light(kind(c)): darken = k + l - k x l / 256, brighten = b x (256 - l) / 256 + light's - by
// giving the engine the kind's shift times (256 - the light's darkening) / 256 per channel before it adds the
// light. The mark is the script value's fourth byte, KIND_COLOUR_MARK (0x4B......, darken's top byte 0x96 or 0x97
// after Gamma_FromScriptInt): the engine paints only the three channels (SpriteVid_ApplyGamma, SpriteVid32_ApplyGamma
// and Color_ApplyGamma never read the fourth byte), so a version without this paints such a map as before, the
// sum. Every other shift - the armies' colours, an author's own SetVidData, the highlights - is painted as before,
// to the bit. The VID keeps the shift it was given (its armyGamma), so a change of the light paints it again from
// that. Only palettes change: nothing of the simulation reads them.
//
// ---- the highlight of the selected ----
//
// GameWorld_Run (0x423732 ...) lights the player's flagman (and the object on it, its +0x40) with the gamma
// of CNST 20 (g_options+0x50, 0x00DD00: green brightened) and the enemy's object under the cursor with
// CNST 21 (+0x54, 0x8C0059: red brightened; others CNST 22, yellow), through the object's own gamma
// (Object_SetGamma 0x448a20 - ObjectExtra +0x18/+0x1c). SpriteVid_Draw draws an object with a gamma of its
// own on the picture's untinted palette with that gamma, not its army's colours: the flagman glows the
// pictures' own green brightened. On a map whose player is the red side the selected train turned green
// (SHEN-KA-DOO, "zaznaczanie nadal pokazuje zielony"). The two are the sides' highlights: the flagman glows
// in the colour army 0 shows and the enemy under the cursor in army 1's (army_shows) - on a map whose player
// took the red, the flagman CNST 21's red and the enemy CNST 20's green; on the yellow and the black side the
// flagman a gold and a light grey glow of ours (glow, below) and the enemy the game's red. Any other object under
// the cursor the engine lights with CNST 22, the game's pale yellow: since 2026-11-29 the player's own (army 0)
// a lighter shade of the player's colour instead, on every side (other_highlight), the neutrals' and the
// pirates' still CNST 22. A map with the game's colours gets the engine's flagman and enemy glows exactly. In
// a network match the local army is World.army's (mp.cpp sets it per connection): ours, the enemy's and the
// own hover follow it, so a red player's selected trains and buildings glow red and the enemy's green, as the
// colours are in a local game. The
// four loads become calls of ours (the registers they clear after them, as before).
#include "editor_vid_colour.h"
#include "mods.h"
#include "patch.h"
#include "local_army.h"

#include <cstdint>
#include <cstring>
#include <unordered_map>

bool mp_on();   // mp.cpp: the network mode (the local army is then World.army, +0x21c)
uint8_t* interface_vid(int nvid, int scale);   // interface_scale.cpp: the picture's copy at a bigger scale
int interface_nvid(int nvid, int scale);       // ...and the number that copy has (nvid when it has none)
#include <unordered_set>

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t SPRITE_VID_SET_GAMMA = 0x44f850;
constexpr int W_VID_COUNT = 0x290, W_VIDS = 0x294;
constexpr int V_IMAGE_FLAGS = 0x2a0;    // ushort: 0x400 per-army palettes
constexpr int V_ARMY_GAMMA = 0x398;     // Gamma[4] (darken, brighten)
constexpr int V_NEXT_SHARED = 0x408;    // the ring of VIDs sharing one picture
constexpr uint16_t PER_ARMY = 0x400;
constexpr unsigned LIGHT = 4;           // SetGamma's "army" for a change of the map's light

template <typename T>
T& at(void* base, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

struct Gamma {
    uint32_t darken, brighten;
};

using SetGamma_t = void(__fastcall*)(uint8_t* vid, void* edx, Gamma* gamma, unsigned army);
SetGamma_t g_set_gamma = nullptr;

// When each VID was last given each army's colours (a count, not a time; 0 never). A VID's memory reused
// by a later one keeps its counts - old ones, so a sharer given colours since wins.
struct Given {
    uint32_t when[4] = {};
};
std::unordered_map<const uint8_t*, Given> g_given;
uint32_t g_clock = 0;
std::unordered_set<uint64_t> g_logged;   // a sharer and an army the log named once
int g_lighting = 0;   // inside the engine's repaint of a VID for a change of the light (army 4)

int nvid_of(const uint8_t* vid) { return at<int>(const_cast<uint8_t*>(vid), 4); }

// The sharer of `vid`'s ring given army `army`'s colours last, or nullptr when none of them was.
uint8_t* last_given(uint8_t* vid, int army) {
    uint8_t* best = nullptr;
    uint32_t when = 0;
    uint8_t* v = vid;
    for (int guard = 0; v && guard < 4096; ++guard) {
        auto it = g_given.find(v);
        if (it != g_given.end() && it->second.when[army] > when) {
            when = it->second.when[army];
            best = v;
        }
        v = at<uint8_t*>(v, V_NEXT_SHARED);
        if (v == vid) break;
    }
    return best;
}

// The sharer of `vid`'s ring with the highest number: the last the engine's change of the light paints.
uint8_t* last_painted(uint8_t* vid) {
    uint8_t* best = vid;
    uint8_t* v = at<uint8_t*>(vid, V_NEXT_SHARED);
    for (int guard = 0; v && v != vid && guard < 4096; ++guard) {
        if (nvid_of(v) > nvid_of(best)) best = v;
        v = at<uint8_t*>(v, V_NEXT_SHARED);
    }
    return best;
}

bool same(const Gamma& a, const Gamma& b) { return a.darken == b.darken && a.brighten == b.brighten; }

uint8_t* vid_by_number(int nvid);

constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr int G_LIGHT = 0xba0;                        // Graphics' gamma: the map's light
constexpr int V_SPRITE_CLASS = 0x10, V_FLAGS = 0x14;   // class 8 and flag 0x800: painted without the light

bool kind_colour_marked(const Gamma& g) { return (g.darken >> 25) == (KIND_COLOUR_MARK >> 24); }

// The kind's shift as the engine must add it to the light for the light to lie over it (above).
Gamma under_light(uint8_t* vid, const Gamma& kind) {
    Gamma light = {0, 0};
    uint8_t* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    if (graphics && at<int>(vid, V_SPRITE_CLASS) != 8 && !(at<uint32_t>(vid, V_FLAGS) & 0x800)) light = at<Gamma>(graphics, G_LIGHT);
    Gamma out = {kind.darken & 0xff000000u, kind.brighten & 0xff000000u};
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t keep = 256 - ((light.darken >> shift) & 0xff);
        out.darken |= ((((kind.darken >> shift) & 0xff) * keep + 128) >> 8) << shift;
        out.brighten |= ((((kind.brighten >> shift) & 0xff) * keep + 128) >> 8) << shift;
    }
    return out;
}

// The engine's painting of palette `army` (0-3) from `gamma`: a kind's colour the light lies over, the VID keeping
// the shift it was given.
void paint_army(uint8_t* vid, void* edx, Gamma* gamma, unsigned army) {
    if (!kind_colour_marked(*gamma)) {
        g_set_gamma(vid, edx, gamma, army);
        return;
    }
    const Gamma given = *gamma;
    Gamma painted = under_light(vid, given);
    g_set_gamma(vid, edx, &painted, army);
    at<Gamma>(vid, V_ARMY_GAMMA + 8 * static_cast<int>(army)) = given;
}

void __fastcall sprite_set_gamma(uint8_t* vid, void* edx, Gamma* gamma, unsigned army) {
    if (army == LIGHT && (at<uint16_t>(vid, V_IMAGE_FLAGS) & PER_ARMY) && at<uint8_t*>(vid, V_NEXT_SHARED) != vid) {
        // the engine's own for this flag: slot 7 for each army with the VID's own colours - here only for the
        // armies this VID gave the picture last (or that no sharer was given)
        for (int a = 0; a < 4; ++a) {
            uint8_t* owner = last_given(vid, a);
            Gamma& own = at<Gamma>(vid, V_ARMY_GAMMA + 8 * a);
            if (!owner || owner == vid) {
                paint_army(vid, edx, &own, static_cast<unsigned>(a));
                continue;
            }
            // the log names, once, a picture the engine would have painted in other colours: the colours of
            // its sharer with the highest number - painted last - are not the ones given last
            const Gamma& kept = at<Gamma>(owner, V_ARMY_GAMMA + 8 * a);
            if (last_painted(vid) == vid && !same(own, kept) &&
                g_logged.insert(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(vid)) * 4 + a).second)
                patch::log("army colours: VID %d keeps army %d's colours at a change of the light (the engine painted "
                           "them over with those of VID %d, which shares its picture)", nvid_of(owner), a, nvid_of(vid));
        }
        return;
    }
    if (army == LIGHT) {
        // the engine paints the four palettes again through slot 7, i.e. through this hook with army 0-3, from the
        // VID's own armyGamma: a repaint, not a colour given - see "a change of the light" below
        ++g_lighting;
        g_set_gamma(vid, edx, gamma, army);
        --g_lighting;
        return;
    }
    if (army > LIGHT) {
        g_set_gamma(vid, edx, gamma, army);
        return;
    }
    if (g_lighting) {
        paint_army(vid, edx, gamma, army);
        return;
    }
    g_given[vid].when[army] = ++g_clock;
    paint_army(vid, edx, gamma, army);
    // the mods' types with pictures of their own that wear this VID's colours (mods.cpp plan_colours)
    for (int follower : mods_colour_followers(nvid_of(vid)))
        if (uint8_t* f = vid_by_number(follower); f && f != vid) {
            g_given[f].when[army] = ++g_clock;
            paint_army(f, edx, gamma, army);
        }
}

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

}  // namespace

// Gamma_FromScriptInt (0x442300), the script's SetVid(nvid, VID_GAMMA + army, value): a byte with bit 7
// clear darkens by twice its value, one with bit 7 set brightens by twice its complement's - the low byte
// by its 7 bits (mask 0x7f), each higher byte by the mask moved down one bit (0x7f80, 0x7f8000,
// 0xff800000), so bit 7 of the byte below comes in as its lowest bit (0xe83917 brightens red by 0x2f, not
// 0x2e). Done the engine's way, the colours the editor gives are the script's to the bit.
void army_gamma_from_script(uint32_t v, uint32_t& darken, uint32_t& brighten) {
    static const uint32_t MASK[4] = {0x7f, 0x7f80, 0x7f8000, 0xff800000};
    darken = brighten = 0;
    for (int k = 0; k < 4; ++k) {
        const uint32_t sign = 0x80u << (8 * k);
        if (v & sign) brighten |= (~v & MASK[k]) << 1;
        else darken |= (v & MASK[k]) << 1;
    }
}

// Which of the game's four colours army `army` (0-3) shows, by the colours the script gave the locomotive
// (VID 5, the first of SetArmyGamma's list): setarmygamma.lgc's army_gamma - 0 untinted, the game's green
// (the player's), 1 the enemy's red 0xe83917, 2 the neutrals' yellow 0xf40059, 3 the pirates' dark
// 0x2e451f -, -1 another colour or no locomotive.
int army_side_colour(int army) {
    static const uint32_t COLOURS[4] = {0, 0xe83917, 0xf40059, 0x2e451f};
    static Gamma converted[4];
    static bool ready = false;
    if (!ready) {
        for (int c = 0; c < 4; ++c) army_gamma_from_script(COLOURS[c], converted[c].darken, converted[c].brighten);
        ready = true;
    }
    uint8_t* v = vid_by_number(5);
    if (!v || army < 0 || army > 3) return -1;
    const Gamma& g = at<Gamma>(v, V_ARMY_GAMMA + 8 * army);
    for (int c = 0; c < 4; ++c)
        if (same(g, converted[c])) return c;
    return -1;
}

// The colour the player took (the editor's "Player's side", armyside.lgc's SetPlayerSide; SHEN-KA-DOO's red
// by hand): 1-3 when army 0 shows that colour and the army whose colour it is shows the game's green - the
// two swapped -, else 0: the game's colours (also a map whose script gave no colours at all, every army
// untinted, or colours of its own).
int player_side() {
    const int k = army_side_colour(0);
    return k > 0 && army_side_colour(k) == 0 ? k : 0;
}

// Whose colour army `army` shows: its own, but with the sides swapped army 0 the colour the player took and
// the army that had it the game's green. What the exe colours by army itself (the minimap's dots, the glow of
// the selected) asks this.
int army_shows(int army) {
    const int k = player_side();
    if (k && army == 0) return k;
    if (k && army == k) return 0;
    return army;
}

namespace {

constexpr uintptr_t G_OPTIONS = 0x489918;   // Options* g_options (CNST of objects.res)
constexpr int OPT_OURS_HIGHLIGHT = 0x50, OPT_ENEMY_HIGHLIGHT = 0x54;
constexpr uintptr_t FLAGMAN_HIGHLIGHT = 0x423732;   // mov eax,[g_options] / xor edx,edx / xor ecx,ecx / mov eax,[eax+0x50]
constexpr uintptr_t LINKED_HIGHLIGHT = 0x42381d;    // mov ecx,[g_options] / xor edx,edx / mov eax,[ecx+0x50] / xor ecx,ecx
constexpr uintptr_t GLOW_ARMY_TEST = 0x42390a;      // cmp edx,0x400 / jne 0x42391c: the engine's "the enemy's glow for army 1"
constexpr uintptr_t OTHER_HIGHLIGHT = 0x42391c;     // mov ecx,[g_options] / mov eax,[ecx+0x58] (eax was the object)
constexpr int OPT_OTHER_HIGHLIGHT = 0x58;

uint32_t option(int offset) {
    uint8_t* o = *reinterpret_cast<uint8_t**>(G_OPTIONS);
    return o ? at<uint32_t>(o, offset) : 0;
}
// The glow of each colour, in the script's form (Gamma_FromScriptInt), on the pictures' untinted green: the
// green's and the red's are the game's CNST 20 and 21. The yellow side's is gold (red brightened by about
// 0x7a, green by 0x42, blue darkened by 0x1e): the game's own yellow glow, CNST 22 (0xDDDD00, red and green
// by 0x44: a pale yellow), lights a neutral object under the cursor, and the selected train must not look
// like that. The black side's is a neutral light grey: a dark shift on a selected train would hide it rather
// than light it, so its glow is light, as the other sides' are, and grey as no other side's. A gamma shift adds
// the same to every pixel of a picture whose untinted colours vary (about 112,114,55 on average where the army
// colours go: dark parts bluish, bright parts yellowish after it), so the value was measured in the test rig by the
// median cast of the lit pixels: red and green brightened by about 0x14, blue by 0x38 gives a locomotive a mid grey
// of median brightness about 100 - darker than the own objects' hover on this side, which is the lighter one as on
// every side - with no colour cast to speak of. Near the main line's
// entry the red signal's light lies over the train and tints any glow there pink.
constexpr uint32_t YELLOW_GLOW = 0xC2DE0F, BLACK_GLOW = 0xF5F6E3;
uint32_t glow(int colour) {
    switch (colour) {
    case 1: return option(OPT_ENEMY_HIGHLIGHT);
    case 2: return YELLOW_GLOW;
    case 3: return BLACK_GLOW;
    default: return option(OPT_OURS_HIGHLIGHT);
    }
}
uint32_t __cdecl ours_highlight() { return glow(army_shows(local_army())); }

// The glow of the player's own object under the cursor (the maintainer's decision, 2026-11-29): the engine
// gives every object under the cursor that is not the enemy's CNST 22, the game's pale yellow - the player's
// own as the neutrals'. Now an own object (army 0) glows in a lighter shade of the player's colour than the
// selected train, so the two stay apart, on every side, the game's green too. Measured in the test rig on a
// rocket tower (untinted about 123,136,78; the neutrals' pale yellow CNST 22 about 184,163,63): a pale green
// (about 183,199,116), a light salmon red (about 239,141,129; a pink with blue brightened looked magenta),
// a light amber - warmer and brighter than the neutrals' lemon (0xAAD205: about 227,196,79) -, and on the black side a
// neutral light grey lighter than the selected train's (red and green brightened by about 0x38 and 0x34, blue by
// 0x6e: a median brightness of about 134 against the selected locomotive's 100). The neutrals, the pirates and
// anything else keep CNST 22.
constexpr uint32_t OWN_HOVER[4] = {0xE7C7E7, 0x9FFADC, 0xAAD205, 0xE3E5C8};
// One answer for every object under the cursor: the local player's own army its hover shade, its enemy in the roles
// (army_roles.h, the foes) the full glow in that army's shown colour, any other army the game's pale yellow. (The
// engine had two loads, chosen by the object's army: its test is taken out, every object goes the second way.)
uint32_t hover_glow(int army) {
    const int local = local_army();
    if (army == local) return OWN_HOVER[army_shows(local) & 3];
    if (army_foe_of(local, army)) return glow(army_shows(army));
    return option(OPT_OTHER_HIGHLIGHT);
}
uint32_t __cdecl other_highlight(const uint8_t* object) {
    return hover_glow(object ? static_cast<int>((at<uint32_t>(const_cast<uint8_t*>(object), 0x28) >> 10) & 3) : -1);
}

// In place of the load of CNST 22: the object (eax) in, the glow out in eax; ecx and edx are cleared after it.
__declspec(naked) void other_highlight_stub() {
    __asm {
        push eax
        call other_highlight
        add esp, 4
        ret
    }
}

void install_highlights() {
    const uint8_t flagman[] = {0xA1, 0x18, 0x99, 0x48, 0x00, 0x33, 0xD2, 0x33, 0xC9, 0x8B, 0x40, 0x50};
    const uint8_t linked[] = {0x8B, 0x0D, 0x18, 0x99, 0x48, 0x00, 0x33, 0xD2, 0x8B, 0x41, 0x50, 0x33, 0xC9};
    const uint8_t army_test[] = {0x81, 0xFA, 0x00, 0x04, 0x00, 0x00, 0x75, 0x0A};   // not a role: the engine's test this patch takes out
    const uint8_t other[] = {0x8B, 0x0D, 0x18, 0x99, 0x48, 0x00, 0x8B, 0x41, 0x58};
    if (!patch::check(FLAGMAN_HIGHLIGHT, flagman, sizeof flagman) || !patch::check(LINKED_HIGHLIGHT, linked, sizeof linked) ||
        !patch::check(GLOW_ARMY_TEST, army_test, sizeof army_test) || !patch::check(OTHER_HIGHLIGHT, other, sizeof other)) {
        patch::log("skipped the sides' highlights: unexpected bytes");
        return;
    }
    const uint8_t clear[] = {0x33, 0xD2, 0x33, 0xC9};   // xor edx,edx / xor ecx,ecx: as the engine leaves them
    patch::write_call(FLAGMAN_HIGHLIGHT, nullptr, 0, reinterpret_cast<void*>(&ours_highlight), sizeof flagman);
    patch::write(FLAGMAN_HIGHLIGHT + 5, clear, sizeof clear);
    patch::write_call(LINKED_HIGHLIGHT, nullptr, 0, reinterpret_cast<void*>(&ours_highlight), sizeof linked);
    patch::write(LINKED_HIGHLIGHT + 5, clear, sizeof clear);
    const uint8_t always[] = {0xEB};   // jne -> jmp: no object is told apart by its army's number here
    patch::write(GLOW_ARMY_TEST + 6, always, sizeof always);
    patch::write_call(OTHER_HIGHLIGHT, nullptr, 0, reinterpret_cast<void*>(&other_highlight_stub), sizeof other);
}

// ---- a picture drawn in an army's colours ----
//
// Graphics_DrawVid (0x411a00: the health bars, the loading frame, the editor's previews) draws a picture through a
// stand-in object on its stack: Object_Construct with no parent gives it the army of the VID's weapon (its default
// army), and the VID's DrawObject (SpriteVid_Draw for the software sprites) picks the palette of the object's army
// (Object+0x28 bits 10-11) - so a preview showed the VID's default army's colours, whatever army it would be placed
// with. The call of DrawObject (0x411bbf: mov ecx,edi / mov [esp+0x10c],ebx / call [edx+0xc], the stand-in pushed)
// goes through draw_object: with an army asked for (draw_vid_army) the stand-in carries that army while it is drawn,
// and its own afterwards (the constructor counted it in its VID's army, the destructor uncounts it by its flags).
// The engine paints the palettes, so the picture shows what an object of that army shows on this map (a map whose
// player took another side's colour too), and a VID with no per-army palettes looks the same in every army.
//
// A colour shift of the stand-in's own (draw_vid_shift; the Track tool's RAIL pictures in the colour their kind has on
// the map): Object_SetGamma (0x448a20) gives it one in its ObjectExtra - made there, freed by the stand-in's destructor
// (Object_Destruct deletes a non-null extra) - and SpriteVid_Draw then paints the picture's original palette with that
// shift: with the map's light added, or for a picture drawn in its own colours (VID flag 0x800, the editor's atlases)
// the shift alone (0x451238 ... 0x45127b: ApplyGamma, slot 12, with the extra's gamma). Nothing is kept in the VID.
constexpr uintptr_t DRAW_VID_DRAW_OBJECT = 0x411bbf;
constexpr uintptr_t OBJECT_SET_GAMMA = 0x448a20;
constexpr int O_FLAGS = 0x28;
constexpr uint32_t ARMY_BITS = 0xc00;
int g_draw_army = -1;   // -1: the VID's own (the engine's)
Gamma g_draw_shift = {0, 0};   // none: the army's palette

using DrawObject_t = void(__fastcall*)(uint8_t* vid, void* edx, uint8_t* object);
using ObjectSetGamma_t = void(__fastcall*)(uint8_t* object, void* edx, const Gamma* gamma);
void __fastcall draw_object(uint8_t* vid, uint8_t* object) {
    const auto draw = reinterpret_cast<DrawObject_t>(at<void**>(vid, 0)[3]);   // Vid vtable slot 3, DrawObject
    if (g_draw_shift.darken || g_draw_shift.brighten) reinterpret_cast<ObjectSetGamma_t>(OBJECT_SET_GAMMA)(object, nullptr, &g_draw_shift);
    if (g_draw_army < 0) {
        draw(vid, nullptr, object);
        return;
    }
    uint32_t& flags = at<uint32_t>(object, O_FLAGS);
    const uint32_t own = flags & ARMY_BITS;
    flags = (flags & ~ARMY_BITS) | (static_cast<uint32_t>(g_draw_army & 3) << 10);
    draw(vid, nullptr, object);
    flags = (flags & ~ARMY_BITS) | own;
}
// In place of `mov ecx,edi / mov [esp+0x10c],ebx / call [edx+0xc]`: the store kept, then this with the stand-in on
// the stack (the VID in edi); it pops the stand-in as the thiscall did.
__declspec(naked) void draw_object_stub() {
    __asm {
        mov ecx, edi
        mov edx, [esp + 4]
        call draw_object
        ret 4
    }
}

void install_draw_army() {
    const uint8_t call[] = {0x8B, 0xCF, 0x89, 0x9C, 0x24, 0x0C, 0x01, 0x00, 0x00, 0xFF, 0x52, 0x0C};
    if (!patch::check(DRAW_VID_DRAW_OBJECT, call, sizeof call)) {
        patch::log("skipped the pictures in an army's colours: unexpected bytes");
        return;
    }
    const uint8_t store[] = {0x89, 0x9C, 0x24, 0x0C, 0x01, 0x00, 0x00};   // mov [esp+0x10c],ebx (moved 2 bytes up)
    patch::write_call(DRAW_VID_DRAW_OBJECT, store, sizeof store, reinterpret_cast<void*>(&draw_object_stub), sizeof call);
}

}  // namespace

// ---- the state bar's picture (VID 455) ----
//
// One image whose four armies are the game's four looks, not four sides (setarmygamma.lgc's menu_gamma):
// 0 the bar's own, 1 the factory queue's yellow, 2 a unit that cannot be built, 3 the build choice. The
// looks that mean "the player's side" take that side's colour and the queue and the untinted stay the
// game's - a local game of another side gets exactly that from armyside.lgc's SetPlayerSide (455's armies
// 0 and 3 = bar_gamma[side]). In a network match the turn is World.army's (local_army below), so the same
// rows are painted for it here; as everywhere else in this file the colour is the one the local army
// shows, so a match of any side and a local game of any side go through the same entries. A picture that
// wears a side later is one number in STATE_BAR_PICTURES, a look that takes the side one in
// STATE_BAR_SIDE_ARMIES.
const int STATE_BAR_PICTURES[] = {455};
const unsigned STATE_BAR_SIDE_ARMIES[] = {0, 3};
// armyside.lgc's bar_gamma: the normal look of each side (green, red, yellow, black).
const uint32_t BAR_GAMMA[4] = {0x1FF351, 0xEF4848, 0xE7E750, 0x1E450F};

static Gamma local_bar_gamma() {
    Gamma gamma = {0, 0};
    army_gamma_from_script(BAR_GAMMA[army_shows(local_army()) & 3], gamma.darken, gamma.brighten);
    return gamma;
}

// One picture's armies that show the local side, in the colour it shows. The type's own slot 7 as the
// script's SetVid goes (editor_edit.cpp set_vid_gamma) paints a palette, and the shift is kept in
// armyGamma too: a picture without per-army palettes (VID 455, imageFlags 0x21) gets nothing from
// SpriteVid_SetGamma's palette branch (re/c/0044c000.c:2711 needs imageFlags 8), yet SpriteVid_Draw adds
// obj->vid->armyGamma[the drawing object's army] to its pixels (re/c/0044c000.c:3262).
void paint_state_bar_picture(uint8_t* picture) {
    if (!picture) return;
    const Gamma gamma = local_bar_gamma();
    using VidSetGamma_t = void(__fastcall*)(uint8_t* vid, void* edx, const Gamma* gamma, unsigned army);
    for (unsigned army : STATE_BAR_SIDE_ARMIES) {
        const int offset = V_ARMY_GAMMA + 8 * static_cast<int>(army);
        if (same(at<Gamma>(picture, offset), gamma)) continue;
        reinterpret_cast<VidSetGamma_t>(at<void**>(picture, 0)[7])(picture, nullptr, &gamma, army);
        at<Gamma>(picture, offset) = gamma;
    }
}

// Is this picture one the state bar draws (VID 455 or the interface scale's copy of it)?
bool is_state_bar_picture(int nvid) {
    for (int picture : STATE_BAR_PICTURES) {
        if (nvid == picture) return true;
        for (int s = 2; s <= 3; ++s)
            if (nvid == interface_nvid(picture, s)) return true;
    }
    return false;
}

// The shared picture and its bigger copies, before the bar's copies are made (status_bar.cpp show_bar:
// interface_copy_colours copies these armies to them).
// The game's scripts paint the bar for the single game's player as they always did (setarmygamma.lgc, armyside.lgc's
// SetPlayerSide) - they know one player, of the first army; for any other local player the rows are painted here.
static bool bar_painted_by_scripts() {
    return !mp_on() && local_army() == 0;   // a rule by the army's number, counted: the scripts' own player (docs/dev/armies.md, Not yet)
}
void match_bar_colours() {
    if (bar_painted_by_scripts()) return;
    uint8_t* icons = vid_by_number(STATE_BAR_PICTURES[0]);
    if (!icons) return;
    for (int s = 1; s <= 3; ++s) {
        uint8_t* v = s == 1 ? icons : interface_vid(STATE_BAR_PICTURES[0], s);
        if (!v || (v == icons && s > 1)) continue;
        paint_state_bar_picture(v);
    }
}

// The pictures the state bar's slots draw: a level's own 455 need not be the shared one match_bar_colours
// painted, and a panel change builds the list's objects with the interface scale's copies.
void match_bar_icons(uint8_t* const* items, int count) {
    if (bar_painted_by_scripts() || !items) return;
    for (int i = 0; i < count; ++i) {
        uint8_t* icon = items[i];
        if (!icon) continue;
        uint8_t* pic = at<uint8_t*>(icon, 0x1c);
        if (pic && is_state_bar_picture(at<int>(pic, 4))) paint_state_bar_picture(pic);
    }
}

// The army (0-3) whose colours Graphics_DrawVid draws the next pictures in, -1 each VID's own default (the engine's);
// returns the one set before.
int draw_vid_army(int army) {
    const int before = g_draw_army;
    g_draw_army = army >= 0 ? (army & 3) : -1;
    return before;
}

// The colour shift (darken, brighten as the engine's Gamma) Graphics_DrawVid's next pictures take as their own (both 0:
// none, the engine's way) - see "a picture drawn in an army's colours" above.
void draw_vid_shift(uint32_t darken, uint32_t brighten) {
    g_draw_shift.darken = darken;
    g_draw_shift.brighten = brighten;
}

// Both as they are now (overlay_cache.cpp: a picture's inputs).
void draw_vid_state(int& army, uint32_t& darken, uint32_t& brighten) {
    army = g_draw_army;
    darken = g_draw_shift.darken;
    brighten = g_draw_shift.brighten;
}

void install_army_colours() {
    install_highlights();
    install_draw_army();
    // sub esp,8 / push ebx / push ebp / mov ebp,ecx
    const uint8_t start[] = {0x83, 0xEC, 0x08, 0x53, 0x55, 0x8B, 0xE9};
    g_set_gamma = reinterpret_cast<SetGamma_t>(
        patch::hook(SPRITE_VID_SET_GAMMA, start, sizeof start, reinterpret_cast<void*>(&sprite_set_gamma), "SpriteVid_SetGamma"));
}
