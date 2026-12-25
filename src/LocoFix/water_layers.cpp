// The waters' model of the held level (water_layers.h): read from the world's objects and kept in step with them, so
// that every tool can ask one model where the water is. Nothing here changes an object, the map or what a tool does.
//
// When it is read anew (editor_edit.cpp calls rebuild_held): a level held (loaded, or back from Run the level:
// edit_level_held), and every step of the history that makes, takes away or moves a tile, a generator or a region, done,
// undone or redone - the editor changes an object only within a step (commit, then trim_history; undo), so those two
// places see all of it. In a stroke or a drag under way the objects change before their step: the model is the one of
// the step before until the step ends.
//
// In test mode the editor's old helpers - water_level_of, water_level_at, water_squares, water_in_square,
// liquid_over_map - also ask the model and a difference goes to LocoFix.log (counted; the first few in full, with what a
// fresh read answers, so a missed rebuild tells itself from a rule that differs). They keep their old answers. The test
// step W<tag> (editor.cpp, tools\test_game.ps1) writes the model, its invariants and the time of a rebuild.
#include "water_layers.h"
#include "patch.h"

bool editor_level_held();   // editor.cpp

#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <windows.h>

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_GRID = 0x204, W_GRID_WIDTH = 0x208, W_GRID_HEIGHT = 0x20c;
constexpr int LAYERS = 16;
// GameObject, Vid, CommandList (re/types.txt)
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_UPLINK = 0x44, O_COMMANDS = 0x58;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10;
constexpr uint32_t REMOVED = 0x100;   // the editor's delete (editor_edit.cpp)
// a region (editor_edit.cpp "regions": B_REGION, Region_Action's fields); the walkers World_FindRegionAt holds to one
constexpr int B_REGION = 23, B_CIV_ROBOT = 20, B_CREATURE = 25;
constexpr size_t RG_FLAGS = 0x7c, RG_HIGH = 0x80, RG_LOW = 0x84, RG_COLOUR = 0x88, RG_WIDTH = 0x90, RG_HEIGHT = 0x94, RG_FROM = 0xa0, RG_TO = 0xb8;
constexpr int SPLASH_WATER = 338, SPLASH_LAVA = 528;   // the pairs' second VIDs: a splash on water, on lava
constexpr int SPLASH_FROM[] = {308, 309};              // the big and the small explosion (editor_edit.cpp set_region_splash)
// what a plan is carried out with (editor_edit.cpp uses the same)
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640, COMMAND_PUSH_BOTTOM = 0x438790, REGION_INIT_FOG = 0x435c50;
constexpr size_t W_VTABLE_CREATE = 0x20, W_VID_COUNT = 0x290, W_VIDS = 0x294, V_FLAGS = 0x14;
constexpr uint32_t VID_FLAG_VARIANT = 0x2000000;   // Vid.flags: Vid_GetTerrainVariant looks at it
constexpr int ACT_UNDO_REMOVE = 132;
using MoveTo_t = void(__fastcall*)(void* o, void* edx, float x, float y, float z);
using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
using InitFog_t = void(__fastcall*)(void* region, void* edx, int low, int high, int colour);
using Create_t = uint8_t*(__fastcall*)(void* world, void* edx, void* vid, float x, float y, float z, unsigned dir, void* parent);
using Action_t = int(__fastcall*)(void* o, void* edx, int act, int v1, int v2, int v3);

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

bool g_test = false, g_test_read = false;
water::Model g_model;
bool g_built = false;
std::vector<water::Object> g_objects;   // what g_model was built of
std::unordered_map<uintptr_t, size_t> g_object_at;

bool test_mode() {
    if (!g_test_read) {
        char value[8] = {};
        g_test = GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
        g_test_read = true;
    }
    return g_test;
}

double now_ms() {
    LARGE_INTEGER t, hz;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&hz);
    return t.QuadPart * 1000.0 / static_cast<double>(hz.QuadPart);
}

uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }

// The layer's mark in an object's stack ({ACT_LAYER, id, 0, MAGIC}), 0 none.
int mark_of(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    for (int i = 0; items && i < count; ++i)
        if (items[4 * i] == water::ACT_LAYER && items[4 * i + 3] == water::MAGIC) return items[4 * i + 1];
    return 0;
}

// The held level's tiles, generators and regions (in the world's lists, not taken away), as the model reads them.
std::vector<water::Object> read_objects() {
    std::vector<water::Object> out;
    uint8_t* w = world();
    for (int layer = 0; w && layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; items && i < n; ++i) {
            uint8_t* o = items[i];
            uint8_t* v = o ? at<uint8_t*>(o, O_VID) : nullptr;
            if (!v || (at<uint32_t>(o, O_FLAGS) & REMOVED)) continue;
            const int nvid = at<int>(v, V_NVID);
            const bool walker = at<int>(v, V_CLASS) == B_CIV_ROBOT || at<int>(v, V_CLASS) == B_CREATURE;
            if (!water::is_water_object(nvid) && !walker) continue;
            water::Object r;
            r.handle = reinterpret_cast<uintptr_t>(o);
            r.nvid = nvid;
            r.x = at<float>(o, O_X), r.y = at<float>(o, O_Y), r.z = at<float>(o, O_Z);
            if (walker) {   // where it stands, for the regions it is held to (water::regions_held); no part of a water
                r.walker = true;
                out.push_back(r);
                continue;
            }
            r.mark = mark_of(o);
            r.uplink = reinterpret_cast<uintptr_t>(at<uint8_t*>(o, O_UPLINK));   // a linked part: left out by the model
            if (water::is_region_vid(nvid) && at<int>(v, V_CLASS) == B_REGION) {
                r.flags = at<uint32_t>(o, RG_FLAGS);
                r.w = at<float>(o, RG_WIDTH), r.h = at<float>(o, RG_HEIGHT);
                uint8_t* to = at<uint8_t*>(o, RG_TO);
                const int splash = to ? at<int>(to, V_NVID) : 0;
                r.splash = splash == SPLASH_WATER ? 1 : splash == SPLASH_LAVA ? 2 : 0;
                r.fog_low = at<int>(o, RG_LOW), r.fog_high = at<int>(o, RG_HIGH), r.fog_colour = at<uint32_t>(o, RG_COLOUR);
            }
            out.push_back(r);
        }
    }
    return out;
}

void frame(double& w, double& h) {
    uint8_t* wd = world();
    const bool grid = wd && at<short*>(wd, W_GRID);
    w = grid ? at<int>(wd, W_GRID_WIDTH) * 8.0 : 0;
    h = grid ? at<int>(wd, W_GRID_HEIGHT) * 8.0 : 0;
}

water::Model fresh_model(const std::vector<water::Object>& objects) {
    double w, h;
    frame(w, h);
    water::Model m;
    m.rebuild(objects, w, h);
    return m;
}

std::string summary(const water::Model& m) {
    const water::Stats& s = m.stats();
    return water::printf_text("%d layers (%d of tiles, %d of regions), %d tiles, %d effects, %d regions of water", s.layers, s.tile_layers,
                              s.region_layers, s.tiles, s.effects, s.regions);
}

// ---- the shadow check ----

struct Shadow {
    const char* name;
    unsigned calls = 0, differ = 0;
};
Shadow g_shadow[] = {{"water_level_of"}, {"water_level_at"}, {"water_squares"}, {"water_in_square"}, {"liquid_over_map"}};
enum { LEVEL_OF, LEVEL_AT, SQUARES, IN_SQUARE, LIQUID };
constexpr unsigned SHADOW_LOGGED = 5;   // differences written in full, a helper

// A difference of a helper: counted; the first few written with what a fresh read of the objects answers.
template <typename Answer> void differs(int which, const std::string& old_and_model, Answer fresh_answer) {
    Shadow& s = g_shadow[which];
    if (++s.differ > SHADOW_LOGGED) return;
    const water::Model fresh = fresh_model(read_objects());
    patch::log("water shadow: %s differs (%u of %u calls): %s; a fresh read: %s%s", s.name, s.differ, s.calls, old_and_model.c_str(),
               fresh_answer(fresh).c_str(), s.differ == SHADOW_LOGGED ? " (no more written)" : "");
}

std::string levels_text(const std::set<int>& v) {
    std::string s;
    for (int l : v) s += (s.empty() ? "" : "/") + std::to_string(l);
    return s.empty() ? "none" : s;
}

std::set<int> kind_levels(const water::Model& m, int nvid) {
    std::set<int> out;
    for (const water::Layer& l : m.all())
        if (!l.from_region && l.nvid() == nvid) out.insert(l.level);
    return out;
}

// The water over a map point above its ground: the highest layer whose tile (or area) holds the point at its level.
int level_over(const water::Model& m, double x, double y, double ground, const water::Layer** which = nullptr) {
    int best = -1;
    for (const water::Layer& l : m.all())
        if (l.level > ground && l.level > best && l.covers_map(x, y)) {
            best = l.level;
            if (which) *which = &l;
        }
    return best;
}

using Squares = std::map<std::pair<int, int>, std::vector<int>>;
Squares model_squares(const water::Model& m) {
    Squares out;
    for (const water::Layer& l : m.all())
        for (const water::Tile& t : l.tiles)
            out[{static_cast<int>(std::floor(t.x / 128)), static_cast<int>(std::floor(t.y / 128))}].push_back(l.nvid());
    for (auto& s : out) std::sort(s.second.begin(), s.second.end());
    return out;
}

std::vector<uintptr_t> model_in_square(const water::Model& m, int i, int j, const std::vector<int>& nvids, const std::vector<water::Object>& objects) {
    std::unordered_map<uintptr_t, const water::Object*> by;
    for (const water::Object& o : objects) by[o.handle] = &o;
    auto here = [&](double x, double y) { return static_cast<int>(std::floor(x / 128)) == i && static_cast<int>(std::floor(y / 128)) == j; };
    std::vector<uintptr_t> out;
    for (const water::Layer& l : m.all()) {
        if (l.from_region || std::find(nvids.begin(), nvids.end(), l.nvid()) == nvids.end()) continue;
        for (const water::Tile& t : l.tiles)
            if (here(t.x, t.y)) out.push_back(t.handle);
        for (uintptr_t e : l.effects) {
            const auto it = by.find(e);
            if (it != by.end() && here(it->second->x, it->second->y)) out.push_back(e);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace

namespace water {

const Model& held() { return g_model; }

unsigned g_generation = 0;
unsigned held_generation() { return g_generation; }
bool held_built() { return g_built; }

bool held_wet(double sx, double sy) { return !g_built || wet_at(g_model, sx, sy); }

int held_kind_level(int nvid) {
    if (!g_built) return -2;
    static unsigned of = ~0u;
    static std::map<int, int> levels;   // VID -> level
    if (of != g_generation) {
        of = g_generation;
        levels.clear();
        std::map<int, int> marked;
        for (const Object& o : g_objects) {
            if (kind_index(o.nvid) < 0 || o.walker) continue;
            const int level = static_cast<int>(std::lround(o.z));
            if (!o.mark) levels.emplace(o.nvid, level);
            else marked.emplace(o.nvid, level);
        }
        for (const auto& m : marked) levels.emplace(m.first, m.second);
    }
    const auto it = levels.find(nvid);
    return it == levels.end() ? -1 : it->second;
}

// The higher water drawn on top (water::draw_order): each list's water tiles that meet one of another level put in order
// among their own slots, the highest first (the engine draws a list from its end, so the first is drawn last). The objects
// stay the same objects; the map is saved in this order, so the game shows it too.
void order_for_drawing(bool test) {
    uint8_t* w = world();
    for (int layer = 0; w && layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        std::vector<int> slot;
        std::vector<water::Object> tiles;
        for (int i = 0; items && i < n; ++i) {
            uint8_t* o = items[i];
            uint8_t* v = o ? at<uint8_t*>(o, O_VID) : nullptr;
            if (!v || (at<uint32_t>(o, O_FLAGS) & REMOVED)) continue;
            const int nvid = at<int>(v, V_NVID);
            if (water::kind_index(nvid) < 0) continue;
            water::Object r;
            r.handle = reinterpret_cast<uintptr_t>(o);
            r.nvid = nvid;
            r.x = at<float>(o, O_X), r.y = at<float>(o, O_Y), r.z = at<float>(o, O_Z);
            slot.push_back(i);
            tiles.push_back(r);
        }
        const std::vector<std::pair<size_t, size_t>> order = water::draw_order(tiles);
        for (const auto& p : order) items[slot[p.first]] = reinterpret_cast<uint8_t*>(tiles[p.second].handle);
        if (!order.empty() && test)
            patch::log("water: drawn in order - %u tiles of list %d over one of another level put highest first", static_cast<unsigned>(order.size()), layer);
    }
}

// allocates nothing and throws nothing: the turn back runs from a scope guard however the save is left (editor.cpp
// write_map_files), so the session's list is never left turned round
void reverse_tiles_for_save() noexcept {
    uint8_t* w = world();
    const auto water_tile = [](uint8_t* o) {
        uint8_t* v = o ? at<uint8_t*>(o, O_VID) : nullptr;
        return v && !(at<uint32_t>(o, O_FLAGS) & REMOVED) && water::kind_index(at<int>(v, V_NVID)) >= 0;
    };
    for (int layer = 0; w && layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        if (!items) continue;
        // the first tile with the last, the second with the one before it, ... (two indices meeting in the middle)
        for (int a = 0, b = n - 1;; ++a, --b) {
            while (a < b && !water_tile(items[a])) ++a;
            while (a < b && !water_tile(items[b])) --b;
            if (a >= b) break;
            std::swap(items[a], items[b]);
        }
    }
}

void rebuild_held(const char* why) {
    const bool test = test_mode();
    const double t0 = test ? now_ms() : 0;
    // after a step of the editor's (not at a load: a mission's map keeps its order until the editor changes its waters)
    if (std::strcmp(why, "held") != 0 && std::strcmp(why, "a test operation") != 0) order_for_drawing(test);
    ++g_generation;
    g_objects = read_objects();
    g_model = fresh_model(g_objects);
    g_object_at.clear();
    for (size_t i = 0; i < g_objects.size(); ++i) g_object_at[g_objects[i].handle] = i;
    g_built = world() != nullptr;
    if (test)
        patch::log("water: the model read anew (%s) - %s, in %.2f ms", why, summary(g_model).c_str(), now_ms() - t0);
    else if (std::strcmp(why, "held") == 0 && g_model.stats().layers)
        patch::log("water: %s", summary(g_model).c_str());
}

void forget_held() {
    if (g_built && test_mode()) {
        std::string line;
        for (const Shadow& s : g_shadow)
            if (s.calls) line += water::printf_text("%s%s %u calls, %u differ", line.empty() ? "" : "; ", s.name, s.calls, s.differ);
        if (!line.empty()) patch::log("water shadow: the level goes - %s", line.c_str());
    }
    for (Shadow& s : g_shadow) s.calls = s.differ = 0;
    g_model.clear();
    g_objects.clear();
    g_object_at.clear();
    g_built = false;
    ++g_generation;
}

bool test_operation(const char* text);   // below: W:<operation>

void dump_held(const char* tag) {
    if (tag[0] == ':') {   // not a dump: an operation on a water (test_operation)
        test_operation(tag + 1);
        return;
    }
    const std::vector<Object> objects = read_objects();
    const std::string kept = g_model.dump();
    constexpr int ROUNDS = 20;
    std::vector<double> times;
    Model m;
    for (int r = 0; r < ROUNDS; ++r) {
        const double t0 = now_ms();
        m = fresh_model(objects);
        times.push_back(now_ms() - t0);
    }
    std::sort(times.begin(), times.end());
    const std::string text = m.dump();
    const bool same = g_built && text == kept;
    ++g_generation;
    g_objects = objects;
    g_model = m;
    g_object_at.clear();
    for (size_t i = 0; i < g_objects.size(); ++i) g_object_at[g_objects[i].handle] = i;
    g_built = true;
    size_t from = 0;
    while (from < text.size()) {
        const size_t end = text.find('\n', from);
        patch::log("water dump %s: %s", tag, text.substr(from, end - from).c_str());
        from = end == std::string::npos ? text.size() : end + 1;
    }
    double t0 = now_ms();
    const Check c = m.check(objects);
    const double check_ms = now_ms() - t0;
    patch::log("water check %s: the invariants %s (%d points against a plain scan of the objects, %.0f ms)%s%s", tag,
               c.ok() ? "hold" : "are broken", c.points, check_ms, c.ok() ? "" : ":\n", c.text.c_str());
    patch::log("water check %s: the model the editor kept %s a fresh read", tag, same ? "is the same as" : g_built ? "DIFFERS from" : "was not built before");
    {   // the parts of link chains the engine made (not the map's; tools/water_layers.py compare checks the count)
        std::map<int, int> linked;
        for (const Object& o : objects)
            if (o.uplink && !o.walker) ++linked[o.nvid];
        std::string line;
        int all = 0;
        for (const auto& l : linked) {
            line += printf_text("%sVID %d: %d", line.empty() ? "" : ", ", l.first, l.second);
            all += l.second;
        }
        patch::log("water check %s: linked parts left out %d%s%s", tag, all, line.empty() ? "" : " - ", line.c_str());
    }
    double w, h;
    frame(w, h);
    uint32_t seed = 12345;
    auto next = [&seed](double span) {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / 16777216.0 * span;
    };
    std::vector<std::pair<double, double>> points(1000000);
    for (auto& p : points) p = {next(w + 1024) - 512, next(h + 1024) - 512};
    t0 = now_ms();
    long long sum = 0;
    for (const auto& p : points)
        if (const Layer* l = m.top_at(p.first, p.second)) sum += l->id;
    patch::log("water check %s: a rebuild %.2f ms (the middle of %d; %.2f-%.2f), a million top_at %.0f ms (%lld)", tag, times[ROUNDS / 2], ROUNDS,
               times.front(), times.back(), now_ms() - t0, sum);
    for (const Shadow& s : g_shadow)
        patch::log("water check %s: shadow %s - %u calls, %u differ", tag, s.name, s.calls, s.differ);
}

bool shadow_on() { return g_built && test_mode(); }

void shadow_level_of(int nvid, int old) {
    ++g_shadow[LEVEL_OF].calls;
    const std::set<int> now = kind_levels(g_model, nvid);
    if ((old < 0 && now.empty()) || (now.size() == 1 && *now.begin() == old)) return;
    differs(LEVEL_OF, printf_text("VID %d old %d, the model's layers of it at %s", nvid, old, levels_text(now).c_str()),
            [nvid](const Model& f) { return levels_text(kind_levels(f, nvid)); });
}

void shadow_level_at(double x, double y, double ground, bool found, double level) {
    ++g_shadow[LEVEL_AT].calls;
    const Layer* which = nullptr;
    const int now = level_over(g_model, x, y, ground, &which);
    if ((now >= 0) == found && (!found || level_of(level) == now)) return;
    differs(LEVEL_AT,
            printf_text("map %.1f,%.1f ground %.1f: old %s %.1f, the model %d%s", x, y, ground, found ? "water at" : "none", found ? level : 0.0,
                        now, which ? (which->from_region ? " (a 750 region's)" : " (tiles')") : ""),
            [x, y, ground](const Model& f) { return std::to_string(level_over(f, x, y, ground)); });
}

void shadow_squares(const std::map<int, int>& levels, const std::map<std::pair<int, int>, std::vector<int>>& kinds) {
    ++g_shadow[SQUARES].calls;
    Squares old = kinds;
    for (auto& s : old) std::sort(s.second.begin(), s.second.end());
    const Squares now = model_squares(g_model);
    bool same = old == now;
    std::string level_text;
    for (const auto& k : levels) {
        const std::set<int> l = kind_levels(g_model, k.first);
        if (l.size() != 1 || *l.begin() != k.second) {
            same = false;
            level_text += printf_text(" VID %d old %d model %s;", k.first, k.second, levels_text(l).c_str());
        }
    }
    if (same) return;
    differs(SQUARES,
            printf_text("old %u squares, the model %u;%s", static_cast<unsigned>(old.size()), static_cast<unsigned>(now.size()), level_text.c_str()),
            [&old](const Model& f) { return std::string(model_squares(f) == old ? "the squares as old" : "the squares other than old"); });
}

void shadow_in_square(int i, int j, const std::vector<int>& nvids, const std::vector<uintptr_t>& found) {
    ++g_shadow[IN_SQUARE].calls;
    std::vector<uintptr_t> old = found;
    std::sort(old.begin(), old.end());
    const std::vector<uintptr_t> now = model_in_square(g_model, i, j, nvids, g_objects);
    if (old == now) return;
    unsigned old_tiles = 0, now_tiles = 0;
    for (uintptr_t h : old) {
        const auto it = g_object_at.find(h);
        old_tiles += it != g_object_at.end() && kind_index(g_objects[it->second].nvid) >= 0;
    }
    for (uintptr_t h : now) now_tiles += kind_index(g_objects[g_object_at[h]].nvid) >= 0;
    differs(IN_SQUARE,
            printf_text("square %d,%d: old %u objects (%u tiles), the model %u (%u tiles)", i, j, static_cast<unsigned>(old.size()), old_tiles,
                        static_cast<unsigned>(now.size()), now_tiles),
            [i, j, nvids, &old](const Model& f) {
                const std::vector<uintptr_t> v = model_in_square(f, i, j, nvids, read_objects());
                return printf_text("%u objects%s", static_cast<unsigned>(v.size()), v == old ? " (as old)" : "");
            });
}

int shadow_liquid(double sx, double sy, int old) {
    ++g_shadow[LIQUID].calls;
    const Layer* top = g_model.top_at(sx, sy);
    const int now = top ? top->level : -1;
    if (now != old)
        differs(LIQUID, printf_text("screen %.1f,%.1f: old %d, the model %d%s", sx, sy, old, now, top && top->from_region ? " (a 750 region's)" : ""),
                [sx, sy](const Model& f) {
                    const Layer* t = f.top_at(sx, sy);
                    return std::to_string(t ? t->level : -1);
                });
    return old;
}

// ---- carrying a plan out ----

namespace {

History g_history;

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = world();
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

int region_splash_of(uint8_t* o) {
    uint8_t* to = at<uint8_t*>(o, RG_TO);
    const int n = to ? at<int>(to, V_NVID) : 0;
    return n == SPLASH_WATER ? 1 : n == SPLASH_LAVA ? 2 : 0;
}

// The pairs of a region, as editor_edit.cpp set_region_splash sets them (and Region_Action when it loads them).
void set_splash(uint8_t* o, int splash) {
    for (int i = 0; i < 6; ++i) at<uint8_t*>(o, RG_FROM + 4 * i) = at<uint8_t*>(o, RG_TO + 4 * i) = nullptr;
    if (!splash) return;
    for (int i = 0; i < 2; ++i) {
        uint8_t* from = vid_by_number(SPLASH_FROM[i]);
        uint8_t* to = vid_by_number(splash == 1 ? SPLASH_WATER : SPLASH_LAVA);
        if (!from || !to) continue;
        at<uint8_t*>(o, RG_FROM + 4 * i) = from;
        at<uint8_t*>(o, RG_TO + 4 * i) = to;
        at<uint32_t>(from, V_FLAGS) |= VID_FLAG_VARIANT;
    }
}

// A region's rectangle, flags, pairs and fog as `want` has them.
void region_as(uint8_t* o, const Object& want) {
    at<float>(o, RG_WIDTH) = static_cast<float>(want.w);
    at<float>(o, RG_HEIGHT) = static_cast<float>(want.h);
    if (region_splash_of(o) != want.splash) set_splash(o, want.splash);
    if (at<int>(o, RG_LOW) != want.fog_low || at<int>(o, RG_HIGH) != want.fog_high || at<uint32_t>(o, RG_COLOUR) != want.fog_colour)
        reinterpret_cast<InitFog_t>(REGION_INIT_FOG)(o, nullptr, want.fog_low, want.fog_high, static_cast<int>(want.fog_colour));
    at<uint32_t>(o, RG_FLAGS) = want.flags;
}

uint8_t* made_as(const Object& want) {
    uint8_t* v = vid_by_number(want.nvid);
    uint8_t* w = world();
    if (!v || !w) return nullptr;
    auto create = reinterpret_cast<Create_t>(at<void**>(w, 0)[W_VTABLE_CREATE / 4]);
    uint8_t* o = create(w, nullptr, v, static_cast<float>(want.x), static_cast<float>(want.y), static_cast<float>(want.z), 0, nullptr);
    if (!o) return nullptr;
    if (is_region_vid(want.nvid)) region_as(o, want);
    set_object_mark(o, want.mark);
    return o;
}

void taken(uint8_t* o) {
    if (at<uint32_t>(o, O_FLAGS) & REMOVED) return;
    reinterpret_cast<Action_t>(at<void**>(o, 0)[1])(o, nullptr, ACT_UNDO_REMOVE, 0, 0, 0);   // its link chain with it
}

// The plan on the objects; the objects it made.
std::vector<uintptr_t> apply_plan(const Plan& plan) {
    std::vector<uintptr_t> made;
    for (const Edit& e : plan.edits) {
        uint8_t* o = reinterpret_cast<uint8_t*>(e.handle);
        switch (e.what) {
        case Edit::Move:
            if (kind_index(e.object.nvid) >= 0) {   // a tile laid again where it goes
                if (uint8_t* n = made_as(e.object)) made.push_back(reinterpret_cast<uintptr_t>(n));
                taken(o);
                break;
            }
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, static_cast<float>(e.object.x), static_cast<float>(e.object.y),
                                                       static_cast<float>(e.object.z));
            if (is_region_vid(e.object.nvid) && at<int>(at<uint8_t*>(o, O_VID), V_CLASS) == B_REGION) region_as(o, e.object);
            set_object_mark(o, e.object.mark);
            break;
        case Edit::Remove:
            taken(o);
            break;
        case Edit::Create:
            if (uint8_t* n = made_as(e.object)) made.push_back(reinterpret_cast<uintptr_t>(n));
            break;
        case Edit::Mark:
            set_object_mark(o, e.object.mark);
            break;
        }
    }
    return made;
}

}  // namespace

void set_history(History history) { g_history = std::move(history); }

const std::vector<Object>& held_objects() { return g_objects; }

int object_mark(void* o) {
    return o ? mark_in(at<int*>(static_cast<uint8_t*>(o) + O_COMMANDS, LIST_ITEMS), at<int>(static_cast<uint8_t*>(o) + O_COMMANDS, LIST_COUNT)) : 0;
}

void set_object_mark(void* object, int id) {
    auto* o = static_cast<uint8_t*>(object);
    if (!o || object_mark(o) == id) return;
    take_marks(at<int*>(o + O_COMMANDS, LIST_ITEMS), at<int>(o + O_COMMANDS, LIST_COUNT));
    if (id) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_LAYER, id, 0, MAGIC);
}

bool carry_out(const Plan& plan, const char* what) {
    if (!plan.ok || !world() || !editor_level_held()) return false;
    const std::vector<uintptr_t> touched = plan_touches(plan);
    size_t made = 0;
    const std::function<std::vector<uintptr_t>()> run = [&plan, &made] {
        const std::vector<uintptr_t> m = apply_plan(plan);
        made = m.size();
        return m;
    };
    const bool kept = g_history && g_history(what, touched, run);
    if (!g_history) run();
    rebuild_held(what);
    patch::log("water: %s of water %d - %u objects changed or taken away, %u made%s%s", what, plan.id, static_cast<unsigned>(touched.size()),
               static_cast<unsigned>(made), kept ? ", one step of the history" : g_history ? ", the history refused it" : " (no history registered yet: not undoable)",
               plan.held.empty() ? "" : printf_text("; its region held %u walkers: kept as their walking area, the water has a region of its own",
                                                    static_cast<unsigned>(plan.held.size())).c_str());
    return true;
}

// The test step W:<operation> (editor.cpp's TEST_WATER with a tag beginning with ':'): a plan on the held level, no
// interface - "move <id> <dx> <dy>", "level <id> <level>", "erase <id>", "duplicate <id> <dx> <dy>", "takeback <id>" (its
// strayed splash region). The model is read anew first, so the ids are the last W dump's.
bool test_operation(const char* text) {
    rebuild_held("a test operation");
    char op[16] = {};
    int id = 0;
    double a = 0, b = 0;
    const int n = std::sscanf(text, "%15s %d %lf %lf", op, &id, &a, &b);
    Plan plan;
    const std::string o = op;
    if (n >= 4 && o == "move") plan = plan_move(g_model, g_objects, id, a, b);
    else if (n >= 3 && o == "level") plan = plan_set_level(g_model, g_objects, id, static_cast<int>(a));
    else if (n >= 2 && o == "erase") plan = plan_erase(g_model, g_objects, id);
    else if (n >= 4 && o == "duplicate") plan = plan_duplicate(g_model, g_objects, id, a, b);
    else if (n >= 2 && o == "takeback") {
        uintptr_t region = 0;
        for (const Region& r : g_model.regions())
            if (r.stray_of == id) region = r.handle;
        plan = plan_take_back(g_model, g_objects, id, region);
    } else {
        plan.why = "not an operation: move, level, erase, duplicate, takeback";
    }
    if (!plan.ok) {
        patch::log("water op %s: refused - %s", text, plan.why.c_str());
        return false;
    }
    patch::log("water op %s: water %d, %u edits", text, plan.id, static_cast<unsigned>(plan.edits.size()));
    return carry_out(plan, o.c_str());
}

}  // namespace water
