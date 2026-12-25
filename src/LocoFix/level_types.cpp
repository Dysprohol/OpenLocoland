// A level's changes to the object types end with the level (BUGS.md F56).
//
// A map's script changes the types themselves - the record every object of a VID reads - with
// SetVidData (script 163, Script_Execute 0x440eda): an army's colour (VID_GAMMA + army, slot 7
// SetGamma, which also paints the picture's palette of that army), maxHp, speed, moveMask, damage, the
// link, the children and their counts, frameSpeed, hidden, notCreateAsChild, the hp of an army
// (VID_MAXHP0-3, VID_HP_COEFF0-3), the weapon's ammo, lifeTime (with needsTimer of every VID sharing the
// weapon), detectRange, aim and buildTime, and VID_EXCHANGEVID swaps two types. The types are loaded
// once, from objects.res, and Level_Release (0x41ccd0) puts back only the counters (Vid_ResetCounters:
// the live and killed objects, maxHpArmy = maxHp): every other change stays for the rest of the game.
// The game's own scripts make the same calls on every level (InitDefault: SetArmyGamma, the
// difficulty's SetHpCoeff, the rain's children of 750 / 752 cleared - initdefault.lgc puts back what
// daynight.lgc set), so in the original nothing showed; the menu and the logo set nothing. A map maker's
// script that changes a type the missions do not set (SeaShoreTest's CustomInit darkens the game's
// buildings 144, 148, 149, 160, 161 and 848 with VID_GAMMA, 2026-12-10) left it so on every map loaded
// after it in that game - black buildings in the editor's next map.
//
// The engine way: as the level is released, after Level_Release has reset the counters, the types get
// back what a script may change - as objects.res and the mods made them, before the first level's script.
// Level_Load releases the level before it loads the next one (GameWorld vtable slot 5,
// GameWorld_ReleaseLevel), the first one too (GameWorld_Construct's: the world has a map size by then):
// that first release, before any map or script, takes the picture of those values - after the engine's
// own reset of the counters (maxHpArmy = maxHp: the constructor's reset ran before Vid_Read gave maxHp)
// and the state bar's hiding of its types (status_bar.cpp), which every release repeats. Each release
// after it puts back what differs: an exchange of two types is undone with World_ExchangeVids, an army's
// colour through the type's own SetGamma (the picture's palette is painted again, army_colours.cpp keeps
// the shared pictures), the weapons' records as they were.
// Only what differs is written, so a level that changed nothing is left as it was to the byte, and the
// game's missions, which set their colours again as they load, look and play the same. A level's own
// types (OBJ of the map, imageFlags 0x200) are gone by then; a type made later (none is in the game)
// is left alone. Deterministic: the values come from the same objects.res on every machine.
#include "patch.h"

#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

void engine_acts_level_released();   // engine_acts.cpp
void trigger_mark_level_releasing();   // trigger_mark.cpp
void kind_colour_level_released();   // editor_vid_colour.cpp
void kind_colour_mods_apply();       // editor_vid_colour.cpp: the mods' colours of their types (591)

namespace {

constexpr uintptr_t GAMEWORLD_RELEASE_LEVEL = 0x423d20;
constexpr uintptr_t VTBL_RELEASE_LEVEL = 0x4756f4 + 5 * 4;   // GameWorld vtable slot 5 (Level_Load calls it)
constexpr uintptr_t WORLD_EXCHANGE_VIDS = 0x421540;
constexpr int SET_GAMMA_SLOT = 7;   // Vid vtable: SetGamma(Gamma*, army)

// World
constexpr int W_WEAPON_COUNT = 0x288;
constexpr int W_WEAPONS = 0x28c;
constexpr int W_VID_COUNT = 0x290;
constexpr int W_VIDS = 0x294;
constexpr int MAX_VIDS = 0x800;
constexpr int WEAPON_SIZE = 0x44;
// Vid (re/types.txt)
constexpr int V_NVID = 0x004;
constexpr int V_FLAGS = 0x014;
constexpr int V_MOVE_MASK = 0x018;
constexpr int V_MAX_HP = 0x028;
constexpr int V_SPEED = 0x02c;
constexpr int V_DAMAGE = 0x048;
constexpr int V_LINK = 0x05c;
constexpr int V_CHILD_NVID = 0x1bc;   // int[17]
constexpr int V_CHILD = 0x200;        // Vid*[17]
constexpr int V_CHILD_COUNT = 0x244;  // int[17]
constexpr int V_FRAME_SPEED = 0x2a2;
constexpr int V_MAX_HP_ARMY = 0x388;  // int[4]
constexpr int V_ARMY_GAMMA = 0x398;   // Gamma[4], 8 bytes each
constexpr int V_NEEDS_TIMER = 0x414;
constexpr int V_NOT_CHILD = 0x418;
constexpr uint32_t VID_HIDDEN = 0x400;
constexpr int ANIMATIONS = 17;

template <typename T> T& at(uint8_t* p, int offset) { return *reinterpret_cast<T*>(p + offset); }

struct Gamma { uint32_t darken, brighten; };

struct Type {
    uint8_t* vid = nullptr;
    int nvid = 0;
    uint32_t hidden = 0;
    uint32_t move_mask = 0;
    int max_hp = 0;
    float speed = 0;
    int damage = 0;
    uint8_t* link = nullptr;
    int child_nvid[ANIMATIONS] = {};
    uint8_t* child[ANIMATIONS] = {};
    int child_count[ANIMATIONS] = {};
    uint16_t frame_speed = 0;
    int max_hp_army[4] = {};
    Gamma gamma[4] = {};
    int needs_timer = 0;
    int not_child = 0;
};

using Release_t = void(__fastcall*)(uint8_t* world, void* edx);
using Exchange_t = void(__fastcall*)(uint8_t* world, void* edx, uint8_t* a, uint8_t* b);
using SetGamma_t = void(__fastcall*)(uint8_t* vid, void* edx, Gamma* gamma, unsigned army);
Release_t g_release = nullptr;

bool g_taken = false;
std::vector<Type> g_types;          // by number, as the first release found them
uint8_t* g_weapons = nullptr;
std::vector<uint8_t> g_weapon_bytes;

uint8_t** vids(uint8_t* w) { return reinterpret_cast<uint8_t**>(w + W_VIDS); }

Type read_type(uint8_t* v) {
    Type t;
    t.vid = v;
    t.nvid = at<int>(v, V_NVID);
    t.hidden = at<uint32_t>(v, V_FLAGS) & VID_HIDDEN;
    t.move_mask = at<uint32_t>(v, V_MOVE_MASK);
    t.max_hp = at<int>(v, V_MAX_HP);
    t.speed = at<float>(v, V_SPEED);
    t.damage = at<int>(v, V_DAMAGE);
    t.link = at<uint8_t*>(v, V_LINK);
    std::memcpy(t.child_nvid, v + V_CHILD_NVID, sizeof t.child_nvid);
    std::memcpy(t.child, v + V_CHILD, sizeof t.child);
    std::memcpy(t.child_count, v + V_CHILD_COUNT, sizeof t.child_count);
    t.frame_speed = at<uint16_t>(v, V_FRAME_SPEED);
    std::memcpy(t.max_hp_army, v + V_MAX_HP_ARMY, sizeof t.max_hp_army);
    std::memcpy(t.gamma, v + V_ARMY_GAMMA, sizeof t.gamma);
    t.needs_timer = at<int>(v, V_NEEDS_TIMER);
    t.not_child = at<int>(v, V_NOT_CHILD);
    return t;
}

void take(uint8_t* w) {
    const int count = at<int>(w, W_VID_COUNT);
    g_types.assign(MAX_VIDS, Type{});
    int n = 0;
    for (int i = 0; i < count && i < MAX_VIDS; ++i)
        if (uint8_t* v = vids(w)[i]) { g_types[i] = read_type(v); ++n; }
    g_weapons = at<uint8_t*>(w, W_WEAPONS);
    const int weapons = at<int>(w, W_WEAPON_COUNT);
    if (g_weapons && weapons > 0) g_weapon_bytes.assign(g_weapons, g_weapons + weapons * WEAPON_SIZE);
    g_taken = true;
    patch::log("level types: %d types and %d weapons kept as objects.res made them; a level's changes to them "
               "end with the level", n, weapons);
}

// The types a level swapped (VID_EXCHANGEVID) back in their places; false when a type is no longer in the table.
void undo_exchanges(uint8_t* w, std::string& said, int& changed) {
    const int count = at<int>(w, W_VID_COUNT);
    for (int i = 0; i < MAX_VIDS && i < count; ++i) {
        uint8_t* own = g_types[i].vid;
        uint8_t* now = vids(w)[i];
        if (!own || now == own) continue;
        int where = -1;
        for (int j = 0; j < count && j < MAX_VIDS; ++j)
            if (vids(w)[j] == own) { where = j; break; }
        if (where < 0 || !now) {
            patch::log("level types: VID %d's type is not in the table (swapped with a level's own type?) - left", i);
            continue;
        }
        reinterpret_cast<Exchange_t>(WORLD_EXCHANGE_VIDS)(w, nullptr, own, now);
        ++changed;
        if (said.size() < 200) said += " " + std::to_string(i) + "<->" + std::to_string(where) + " swapped back";
    }
}

void restore(uint8_t* w) {
    std::string said, numbers;
    std::map<std::string, int> fields;   // what was put back -> of how many types
    int changed = 0;
    undo_exchanges(w, said, changed);
    const int count = at<int>(w, W_VID_COUNT);
    for (int i = 0; i < MAX_VIDS && i < count; ++i) {
        const Type& t = g_types[i];
        uint8_t* v = t.vid;
        if (!v || vids(w)[i] != v) continue;
        const Type now = read_type(v);
        std::string what;
        if (now.hidden != t.hidden) { at<uint32_t>(v, V_FLAGS) = (at<uint32_t>(v, V_FLAGS) & ~VID_HIDDEN) | t.hidden; what += " hidden"; }
        if (now.move_mask != t.move_mask) { at<uint32_t>(v, V_MOVE_MASK) = t.move_mask; what += " moveMask"; }
        if (now.max_hp != t.max_hp) { at<int>(v, V_MAX_HP) = t.max_hp; what += " maxHp"; }
        if (std::memcmp(&now.speed, &t.speed, sizeof t.speed)) { at<float>(v, V_SPEED) = t.speed; what += " speed"; }
        if (now.damage != t.damage) { at<int>(v, V_DAMAGE) = t.damage; what += " damage"; }
        if (now.link != t.link) { at<uint8_t*>(v, V_LINK) = t.link; what += " link"; }
        if (std::memcmp(now.child_nvid, t.child_nvid, sizeof t.child_nvid) || std::memcmp(now.child, t.child, sizeof t.child)) {
            std::memcpy(v + V_CHILD_NVID, t.child_nvid, sizeof t.child_nvid);
            std::memcpy(v + V_CHILD, t.child, sizeof t.child);
            what += " children";
        }
        if (std::memcmp(now.child_count, t.child_count, sizeof t.child_count)) {
            std::memcpy(v + V_CHILD_COUNT, t.child_count, sizeof t.child_count);
            what += " childCount";
        }
        if (now.frame_speed != t.frame_speed) { at<uint16_t>(v, V_FRAME_SPEED) = t.frame_speed; what += " frameSpeed"; }
        if (std::memcmp(now.max_hp_army, t.max_hp_army, sizeof t.max_hp_army)) {
            std::memcpy(v + V_MAX_HP_ARMY, t.max_hp_army, sizeof t.max_hp_army);
            what += " maxHpArmy";
        }
        if (now.needs_timer != t.needs_timer) { at<int>(v, V_NEEDS_TIMER) = t.needs_timer; what += " needsTimer"; }
        if (now.not_child != t.not_child) { at<int>(v, V_NOT_CHILD) = t.not_child; what += " notCreateAsChild"; }
        for (unsigned army = 0; army < 4; ++army) {
            if (now.gamma[army].darken == t.gamma[army].darken && now.gamma[army].brighten == t.gamma[army].brighten) continue;
            Gamma g = t.gamma[army];
            reinterpret_cast<SetGamma_t>(at<void**>(v, 0)[SET_GAMMA_SLOT])(v, nullptr, &g, army);
            what += " colour" + std::to_string(army);
        }
        if (what.empty()) continue;
        ++changed;
        numbers += " " + std::to_string(i);
        std::istringstream words(what);
        for (std::string word; words >> word;) ++fields[word];
    }
    uint8_t* weapons = at<uint8_t*>(w, W_WEAPONS);
    if (weapons && weapons == g_weapons && !g_weapon_bytes.empty() &&
        at<int>(w, W_WEAPON_COUNT) * WEAPON_SIZE == static_cast<int>(g_weapon_bytes.size()) &&
        std::memcmp(weapons, g_weapon_bytes.data(), g_weapon_bytes.size())) {
        for (size_t k = 0; k < g_weapon_bytes.size(); k += WEAPON_SIZE)
            if (std::memcmp(weapons + k, g_weapon_bytes.data() + k, WEAPON_SIZE)) {
                ++changed;
                ++fields["weapon"];
            }
        std::memcpy(weapons, g_weapon_bytes.data(), g_weapon_bytes.size());
    }
    if (changed) {
        std::string counts;
        for (const auto& f : fields) counts += " " + f.first + " " + std::to_string(f.second);
        patch::log("level types: %d changed by the level, back as objects.res made them -%s;%s VIDs%s", changed, counts.c_str(),
                   said.c_str(), numbers.c_str());
    }
}

int g_loads = 0;   // Level_Loads begun

void __fastcall release_level(uint8_t* world, void* edx) {
    trigger_mark_level_releasing();   // the objects a trigger or ON LEVELS took out: back, so the release deletes them
    g_release(world, edx);
    engine_acts_level_released();   // the rail points kept under a car (engine_acts.cpp) go with the level
    if (!world) return;
    if (!g_taken) {
        kind_colour_mods_apply();   // the types as the mods made them: their colours too, before they are taken
        take(world);
        if (g_loads > 1) patch::log("level types: taken only at the release of level %d - the first loaded none", g_loads);
    } else {
        restore(world);
    }
    kind_colour_level_released();   // the next map's decals in its block's colours before they are baked (editor_vid_colour.cpp)
}

}  // namespace

// Level_Load's start (LevelLoad_measured, frame_limit.cpp): counted, for the log above.
void level_types_loading(void*) { ++g_loads; }

void install_level_types() {
    if (*reinterpret_cast<uintptr_t*>(VTBL_RELEASE_LEVEL) != GAMEWORLD_RELEASE_LEVEL) {
        patch::log("skipped level types: unexpected bytes");
        return;
    }
    g_release = reinterpret_cast<Release_t>(GAMEWORLD_RELEASE_LEVEL);
    void* hook_fn = reinterpret_cast<void*>(&release_level);
    patch::write(VTBL_RELEASE_LEVEL, &hook_fn, sizeof hook_fn);
}
