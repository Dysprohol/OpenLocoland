// The waters of a map as one model: every water - the tiles of the five kinds, the light water's region 750 - read into
// layers, with the generators over them, their splash regions and their fogs (docs/dev/editor-ground.md "The waters'
// model"). The truth stays the map's objects, in the format the game reads: the model is rebuilt from them
// (water_layers.cpp, from the held level; tools/water_layers.py, the same from a .map file) and changes nothing.
//
// Header-only and without the engine's types: tools/test_water_layers.cpp tests it as it is, and tools/water_layers.py
// reads its table of kinds (KINDS, one row a kind, as written here).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace water {

// ---- the kinds of liquid ----
//
// The missions' water (MAP_RULES.md 2): animated tiles of 128 x 128 (GroundVid with flag 0x10000: layer 6, drawn after
// the ground with the depth test), on a grid of 128 from (64, 64) in the missions, over a ground whose picture is lower
// than their level where the water shows. Light water 204, dark water 199, swamp water 205 and 229, lava 293.
struct Kind {
    int nvid;
    const char* key;
    const char* english;
    int bed_texture;             // index in editor\textures.tsv's order: 3 sand, 10 swamp, 2 forest floor, 9 lava
    int effect, effect_spacing;  // the generator over it and how far apart (the missions')
    int second, second_spacing;  // a second one (0: none)
    int splash;                  // the region's pairs: 1 water, 2 lava
    int below;                   // a new water's level: this much below the ground
};
// The one table of the kinds: the Water tool (KIND, W), the Region tool's MAKES, the rising water, Mission settings'
// lists and this model read it. A new kind is one more row here - and its picture in the bar's atlas, VID 944's frames
// after the rails' in this order (tools/patch_data.py WATER_ICON_KINDS), which the build makes.
// The beds (the maintainer's decision, 2026-12-19; what BED: ON paints from then on - a map painted before keeps its own):
// the waters' sand (3, l11: the ground round the authors' lakes there, near l09's river bed; until then 11, l15's purple
// lake bed, a stain where a shore lay bare), the swamp's own (10), swamp 2's forest floor (2, its bed in l07; until then
// 10); the lava keeps its flat orange (9): the lava is drawn half see-through and needs it under itself, as the authors'
// lava has - dark rock under it (tried) let the lava vanish on many frames.
constexpr int FORMER_BEDS[] = {11};   // the bed the brush painted before: still a bed's pixel to the eraser
inline constexpr Kind KINDS[] = {
    {204, "WaterLight", "light water", 3, 504, 60, 510, 600, 1, 20},
    {199, "WaterDark", "dark water", 3, 504, 60, 510, 600, 1, 20},
    {205, "WaterSwamp", "swamp water", 10, 206, 200, 0, 0, 1, 16},
    {229, "WaterSwamp2", "swamp water 2", 2, 206, 200, 337, 220, 1, 16},
    {293, "WaterLava", "lava", 9, 441, 300, 206, 400, 2, 12},
};
inline constexpr int KIND_COUNT = static_cast<int>(sizeof KINDS / sizeof KINDS[0]);

inline int kind_index(int nvid) {
    for (int k = 0; k < KIND_COUNT; ++k)
        if (KINDS[k].nvid == nvid) return k;
    return -1;
}
// A generator the Water tool lays over a kind (any kind's effect or second): the missions put them over other kinds'
// water too (l17's bubbles 206 over dark water, l11's circles 337), so it belongs to the water under it, not by its VID.
inline bool is_effect(int nvid) {
    for (const Kind& k : KINDS)
        if (nvid == k.effect || (k.second && nvid == k.second)) return true;
    return false;
}

// The regions (B_REGION, editor_edit.cpp "regions"): 750 tiles the light water's picture over its rectangle - a water of
// its own (l01, l05) -, 751 and 752 turn explosions into splashes with their pairs (752 also grows rain circles when it
// rains, daynight.lgc), any of them may carry a fog.
constexpr int VID_REGION_WATER = 750, VID_REGION = 751, VID_REGION_RAIN = 752;
constexpr uint32_t REGION_WHOLE_MAP = 8;   // flag 8: the pairs (and the fog) over the whole map
constexpr uint32_t FOG_STRENGTH_BITS = 0xff00;   // a region's fog strength (fog_strength.h MASK; changes.md 572):
                                                 // cleared wherever its fog is taken away
// Which splash region is a water's answers two questions, by two rules - never one for the other:
//  - IN PLAY (what the player sees, Model::splash_in_play): Vid_GetTerrainVariant (0x435b30) turns an object made in a
//    region's rectangle on the map (or anywhere, flag 8) less than SPLASH_REACH above the region into the pair's second
//    VID - an explosion on the water at its level splashes when that level is under the region's + 25. A region over
//    the whole map is so every water's of its splash, shared;
//  - IN THE EDITOR (what its tools move, grow and take away with the water, Model::own_regions): the water's own region,
//    the Water tool's and the Region tool's rule (editor_edit.cpp: the stroke's region, region_level, the region taken
//    with a kind's last tile) - a 751 or 752 of the kind's splash whose level is within OWN_REGION_LEVELS of the water's
//    and which lies over the whole map (flag 8) or whose rectangle on the screen meets one of its tiles. l17's two 751s
//    at 45 splash its water at 63 in play and are no water's own in the editor.
constexpr double SPLASH_REACH = 25;
constexpr double OWN_REGION_LEVELS = 2;
inline bool is_region_vid(int nvid) { return nvid >= VID_REGION_WATER && nvid <= VID_REGION_RAIN; }
inline bool is_water_object(int nvid) { return kind_index(nvid) >= 0 || is_effect(nvid) || is_region_vid(nvid); }

// A layer's mark, a command of the object's own stack as frozen.h's 170, mirrored.h's 171, shadow_bake.h's 172 and
// target_mark.h's 173: {ACT_LAYER, id, 0, MAGIC}. 174 is no act of the engine (export.lgc's acts end at 159, then
// ACT_NONE 255; Object_Action has no case for it) nor of LocoFix (174 is the script function FWrite's number, another
// table). Only read so far: nothing writes it (operations, below).
constexpr int ACT_LAYER = 174;
constexpr int MAGIC = 0x72746157;   // "Watr"

constexpr double TILE = 128;
constexpr double TOUCH = TILE + 1.0 / 32;   // two tiles closer than this each way touch or overlap (8-connected)
inline int level_of(double z) { return static_cast<int>(std::floor(z + 0.5)); }

// ---- what the model reads ----

// One object of the map as the model reads it: a tile, a generator or a region (anything else is left out by the reader).
struct Object {
    uintptr_t handle = 0;   // the engine's object (its address) or the file's id
    int nvid = 0;
    double x = 0, y = 0, z = 0;
    int mark = 0;           // the id of its ACT_LAYER mark, 0 none
    // the object it hangs on in a link chain (GameObject +0x44), 0 none: a part the engine makes with its parent (the Vid's
    // link: each bubbles 206 makes its ripples 337), never saved with the map, moved with its parent by Object_MoveTo and
    // taken away and put back with it by ACT_UNDO_REMOVE / INSERT (Object_RemoveFromWorld / AddToWorld walk the chain) -
    // so no map object: the model leaves it out, as the editor's pickable does
    uintptr_t uplink = 0;
    // a region: its rectangle (around x, y on the map, drawn at y - z), flags, the pairs' kind and its fog
    double w = 0, h = 0;
    uint32_t flags = 0;
    int splash = 0;         // its pairs turn explosions into 1 water's or 2 lava's splashes, 0 none
    int fog_low = 0, fog_high = 0;
    uint32_t fog_colour = 0;
    // a walker: a civilian (CivRobot, class 20) or a creature (class 25: the dragon, the golem, the fish, the tornado),
    // which World_FindRegionAt holds to the region it starts in (region_held_by); no part of any water
    bool walker = false;
};

// A rectangle, left and top in, right and bottom out.
struct Box {
    double l = 0, t = 0, r = 0, b = 0;
    bool empty() const { return !(r > l && b > t); }
    bool contains(double x, double y) const { return x >= l && x < r && y >= t && y < b; }
    bool meets(const Box& o) const { return l < o.r && o.l < r && t < o.b && o.t < b; }
    void add(const Box& o) {
        if (o.empty()) return;
        if (empty()) {
            *this = o;
            return;
        }
        l = (std::min)(l, o.l), t = (std::min)(t, o.t), r = (std::max)(r, o.r), b = (std::max)(b, o.b);
    }
};

// The screen's rectangle of a tile at (x, y) and `level` (a point x, y at level z is drawn at x, y - z).
inline Box tile_box(double x, double y, int level) { return {x - TILE / 2, y - level - TILE / 2, x + TILE / 2, y - level + TILE / 2}; }

struct Tile {
    uintptr_t handle = 0;
    double x = 0, y = 0;
    int i = 0, j = 0;       // its cell on the layer's grid (when on_grid)
    bool on_grid = true;
};

struct Layer {
    int id = 0;
    int kind = -1;              // KINDS
    int level = 0;
    bool from_region = false;   // a 750 region (its area) rather than tiles
    uintptr_t region = 0;       // that region's object
    double ox = 0, oy = 0;      // its 128 grid: a tile's middle at ox + 64 + 128 i, oy + 64 + 128 j on the map (0-128)
    std::vector<Tile> tiles;    // by y, then x
    std::vector<uintptr_t> effects;   // the generators over it
    // its splash regions (indices of Model::regions()) by the two rules above: in play (a whole map's shared by every
    // layer of its splash) and its own in the editor
    std::vector<int> splash_play, own_regions;
    std::vector<int> fogs;      // the regions whose fog lies over it (its own 750's first)
    Box box;                    // on the screen
    bool touched = false;       // marked (ACT_LAYER): changed by a tool of the model; never yet
    bool conflict = false;      // its tiles carry another layer's mark of another kind or level (counted, kept apart)
    int off_grid = 0, duplicates = 0;
    // its cells, how many tiles each: i0.. i0 + cw - 1, j0.. j0 + ch - 1
    int i0 = 0, j0 = 0, cw = 0, ch = 0;
    std::vector<uint16_t> cells;
    std::vector<Box> off;       // the tiles off its grid on the screen, or the region's area

    int nvid() const { return KINDS[kind].nvid; }
    int cell(int i, int j) const {
        i -= i0, j -= j0;
        return i < 0 || j < 0 || i >= cw || j >= ch ? 0 : cells[static_cast<size_t>(j) * cw + i];
    }
    // Whether it covers a point of the screen (its tile or area there; not whether the ground hides it).
    bool covers(double sx, double sy) const {
        if (!box.contains(sx, sy)) return false;
        if (cw > 0 && cell(static_cast<int>(std::floor((sx - ox) / TILE)), static_cast<int>(std::floor((sy + level - oy) / TILE)))) return true;
        for (const Box& b : off)
            if (b.contains(sx, sy)) return true;
        return false;
    }
    // Whether it covers some of a rectangle of the screen.
    bool meets(const Box& q) const {
        if (!box.meets(q)) return false;
        if (cw > 0) {
            const int ia = (std::max)(i0, static_cast<int>(std::floor((q.l - ox) / TILE))),
                      ib = (std::min)(i0 + cw - 1, static_cast<int>(std::ceil((q.r - ox) / TILE)) - 1);
            const int ja = (std::max)(j0, static_cast<int>(std::floor((q.t + level - oy) / TILE))),
                      jb = (std::min)(j0 + ch - 1, static_cast<int>(std::ceil((q.b + level - oy) / TILE)) - 1);
            for (int j = ja; j <= jb; ++j)
                for (int i = ia; i <= ib; ++i)
                    if (cell(i, j)) return true;
        }
        for (const Box& b : off)
            if (b.meets(q)) return true;
        return false;
    }
    // The same for a point and a rectangle of the map: the water over it at the layer's level.
    bool covers_map(double x, double y) const { return covers(x, y - level); }
    bool meets_map(const Box& q) const { return meets({q.l, q.t - level, q.r, q.b - level}); }
};

struct Region {
    uintptr_t handle = 0;
    int nvid = 0;
    double x = 0, y = 0, z = 0, w = 0, h = 0;
    uint32_t flags = 0;
    int splash = 0, fog_low = 0, fog_high = 0, mark = 0;
    uint32_t fog_colour = 0;
    int layer = 0;                 // a 750: its own layer's id
    std::vector<int> play;         // the layers whose water it splashes (or rains on) in play
    std::vector<int> own;          // the layers it is the own region of, in the editor
    std::vector<int> fogged;       // the layers its fog lies over
    int stray_of = 0;              // a water's splash region away from it: that water's id (none of its own), 0 none

    bool whole_map() const { return (flags & REGION_WHOLE_MAP) != 0; }
    bool fog() const { return fog_high > fog_low; }
    bool loose() const { return !layer && play.empty() && own.empty() && fogged.empty(); }
    Box area() const { return {x - w / 2, y - h / 2, x + w / 2, y + h / 2}; }   // on the map (Vid_GetTerrainVariant's)
    Box screen() const { return {x - w / 2, y - z - h / 2, x + w / 2, y - z + h / 2}; }   // as drawn (Region_Draw)
};

struct Stats {
    int layers = 0, tile_layers = 0, region_layers = 0, tiles = 0, effects = 0, loose_effects = 0, regions = 0, loose_regions = 0,
        off_grid = 0, duplicates = 0, mark_conflicts = 0, touched = 0;
};

// What check() found: the invariants, each broken one said (the first few in full).
struct Check {
    int problems = 0, points = 0;
    std::string text;
    bool ok() const { return problems == 0; }
    template <typename... A> void fail(const char* format, A... a) {
        if (++problems > 12) return;
        char line[400];
        std::snprintf(line, sizeof line, format, a...);
        text += line;
        text += '\n';
    }
};

inline std::string printf_text(const char* format, ...);

// ---- the model ----

class Model {
public:
    // The extent the index covers: every layer's box, whatever lies past the frame, and besides the map's frame with a
    // margin round it - 512 px, and under the bottom edge the rows past the map's last (51 rows of 8 px, ground up to 400)
    // as well -, so a point anywhere the view can show is a bucket's, and a point outside all buckets has no water.
    static constexpr double PAST_SIDE = 512, PAST_BOTTOM = 512 + 51 * 8 + 400;

    // Everything read anew from the map's objects (tiles, generators, regions; others are passed over). `frame_w`,
    // `frame_h`: the map's size in px.
    void rebuild(const std::vector<Object>& objects, double frame_w, double frame_h);
    void clear() { *this = Model(); }

    // The highest layer covering a point of the screen (on an equal level the newer: the higher id), nullptr none.
    const Layer* top_at(double sx, double sy) const;
    // Every layer covering it, the highest first.
    std::vector<const Layer*> layers_at(double sx, double sy) const;
    // Every layer covering some of a rectangle of the screen, the highest first.
    std::vector<const Layer*> layers_in(double l, double t, double r, double b) const;
    // The level of the water shown at a point whose ground's picture is at `ground`: the highest layer's when it is
    // above the ground (it hides every lower one there), else -1.
    int level_shown_at(double sx, double sy, double ground) const {
        const Layer* top = top_at(sx, sy);
        return top && top->level > ground ? top->level : -1;
    }
    const Layer* get(int id) const {
        const auto it = by_id_.find(id);
        return it == by_id_.end() ? nullptr : &layers_[it->second];
    }
    const std::vector<Layer>& all() const { return layers_; }   // by id
    const std::vector<Region>& regions() const { return regions_; }
    // IN PLAY: the regions whose pairs turn an explosion on the layer's water into a splash, as the engine decides it
    // (the rectangle on the map or flag 8, the level under the region's + 25) - what the player sees. Not the regions
    // an editor's tool takes along with the water: that is own_regions.
    std::vector<const Region*> splash_in_play(int id) const { return pick(id, &Layer::splash_play); }
    // IN THE EDITOR: the layer's own splash regions - a 751 or 752 of its splash within 2 levels of its water, over the
    // whole map or over its tiles on the screen -, the ones a tool moves, grows and takes away with it. Not what splashes
    // in play: that is splash_in_play.
    std::vector<const Region*> own_regions(int id) const { return pick(id, &Layer::own_regions); }
    const Stats& stats() const { return stats_; }
    // The layer a tile, generator or 750 region (by its handle) belongs to, 0 none.
    int layer_of(uintptr_t handle) const {
        const auto it = owner_.find(handle);
        return it == owner_.end() ? 0 : it->second;
    }

    // The invariants against the objects the model was built of: every tile in exactly one layer; every layer one kind
    // and one level (its tiles' VID and level), its id one of its own, its unmarked tiles touching one another and no
    // other unmarked layer of its kind and level; every generator in one layer at most; and the index answering as a
    // plain scan over all the objects does, at the tiles' and areas' corners and middles and at up to `points` more
    // points over the extent.
    Check check(const std::vector<Object>& objects, int points = 4000) const;
    // The layers and regions as lines of text (the same in tools/water_layers.py).
    std::string dump() const;

private:
    std::vector<Layer> layers_;
    std::vector<Region> regions_;
    std::unordered_map<int, size_t> by_id_;
    std::unordered_map<uintptr_t, int> owner_;
    Stats stats_;
    // the index: 128 px buckets of the screen from (bx0, by0), bw x bh, each with the layers covering some of it,
    // the highest first
    int bx0_ = 0, by0_ = 0, bw_ = 0, bh_ = 0;
    std::vector<std::vector<int>> buckets_;

    void index(double frame_w, double frame_h);
    std::vector<const Region*> pick(int id, std::vector<int> Layer::*which) const {
        std::vector<const Region*> out;
        if (const Layer* l = get(id))
            for (int r : l->*which) out.push_back(&regions_[r]);
        return out;
    }
    const std::vector<int>* bucket(double sx, double sy) const {
        const int i = static_cast<int>(std::floor(sx / TILE)) - bx0_, j = static_cast<int>(std::floor(sy / TILE)) - by0_;
        return i < 0 || j < 0 || i >= bw_ || j >= bh_ ? nullptr : &buckets_[static_cast<size_t>(j) * bw_ + i];
    }
    bool higher(int a, int b) const {   // layer a over layer b
        return layers_[a].level != layers_[b].level ? layers_[a].level > layers_[b].level : layers_[a].id > layers_[b].id;
    }
};

// ---- the implementation ----

inline std::string printf_text(const char* format, ...) {
    char line[512];
    va_list a;
    va_start(a, format);
    std::vsnprintf(line, sizeof line, format, a);
    va_end(a);
    return line;
}

namespace detail {

// The phase of a place on the 128 grid (0-128), in 16ths of a pixel so that two readings of one place agree.
inline double phase(double v) {
    double p = v - TILE / 2 - TILE * std::floor((v - TILE / 2) / TILE);
    p = std::floor(p * 16 + 0.5) / 16;
    return p >= TILE ? p - TILE : p;
}

struct Union {
    std::vector<int> parent;
    explicit Union(size_t n) : parent(n) {
        for (size_t i = 0; i < n; ++i) parent[i] = static_cast<int>(i);
    }
    int find(int a) {
        while (parent[a] != a) a = parent[a] = parent[parent[a]];
        return a;
    }
    void join(int a, int b) {
        a = find(a), b = find(b);
        if (a != b) parent[(std::max)(a, b)] = (std::min)(a, b);
    }
};

inline bool touch(double ax, double ay, double bx, double by) { return std::fabs(ax - bx) <= TOUCH && std::fabs(ay - by) <= TOUCH; }

// Groups of points that touch (each with the next, 8-connected): a 256 px bucket each, its 9 around.
inline std::vector<int> touching_groups(const std::vector<std::pair<double, double>>& p) {
    Union u(p.size());
    std::unordered_map<int64_t, std::vector<int>> grid;
    auto key = [](int64_t a, int64_t b) { return (a << 32) ^ (b & 0xffffffff); };
    for (size_t k = 0; k < p.size(); ++k)
        grid[key(static_cast<int64_t>(std::floor(p[k].first / 256)), static_cast<int64_t>(std::floor(p[k].second / 256)))].push_back(static_cast<int>(k));
    for (size_t k = 0; k < p.size(); ++k) {
        const int64_t bx = static_cast<int64_t>(std::floor(p[k].first / 256)), by = static_cast<int64_t>(std::floor(p[k].second / 256));
        for (int64_t dy = -1; dy <= 1; ++dy)
            for (int64_t dx = -1; dx <= 1; ++dx) {
                const auto it = grid.find(key(bx + dx, by + dy));
                if (it == grid.end()) continue;
                for (int o : it->second)
                    if (o > static_cast<int>(k) && touch(p[k].first, p[k].second, p[o].first, p[o].second)) u.join(static_cast<int>(k), o);
            }
    }
    std::vector<int> group(p.size());
    for (size_t k = 0; k < p.size(); ++k) group[k] = u.find(static_cast<int>(k));
    return group;
}

}  // namespace detail

// The map's objects of a list: the parts of link chains left out (Object::uplink).
inline std::vector<Object> map_objects_of(const std::vector<Object>& all) {
    std::vector<Object> out;
    out.reserve(all.size());
    for (const Object& o : all)
        if (!o.uplink) out.push_back(o);
    return out;
}

inline void Model::rebuild(const std::vector<Object>& all, double frame_w, double frame_h) {
    clear();
    const std::vector<Object> objects = map_objects_of(all);
    // the regions of water first, in an order of their own (the file's and the world's differ): their indices are the dump's
    std::vector<const Object*> regions;
    for (const Object& o : objects)
        if (is_region_vid(o.nvid) && (o.nvid == VID_REGION_WATER || o.nvid == VID_REGION_RAIN || o.splash || o.fog_high > o.fog_low))
            regions.push_back(&o);
    std::sort(regions.begin(), regions.end(), [](const Object* a, const Object* b) {
        return std::tie(a->nvid, a->y, a->x, a->z, a->w, a->h, a->handle) < std::tie(b->nvid, b->y, b->x, b->z, b->w, b->h, b->handle);
    });
    for (const Object* o : regions) {
        Region r;
        r.handle = o->handle, r.nvid = o->nvid, r.x = o->x, r.y = o->y, r.z = o->z, r.w = o->w, r.h = o->h, r.flags = o->flags;
        r.splash = o->splash, r.fog_low = o->fog_low, r.fog_high = o->fog_high, r.fog_colour = o->fog_colour, r.mark = o->mark;
        regions_.push_back(r);
    }

    // the tiles: marked ones by their mark, the others by kind and level, touching
    struct Pending {
        const Object* o;
        int kind, level;
    };
    std::vector<Pending> tiles;
    for (const Object& o : objects)
        if (kind_index(o.nvid) >= 0) tiles.push_back({&o, kind_index(o.nvid), level_of(o.z)});
    stats_.tiles = static_cast<int>(tiles.size());
    std::vector<std::vector<int>> groups;   // indices into tiles
    std::vector<int> group_mark;            // a group's mark (0 none)
    std::map<std::tuple<int, int, int>, std::vector<int>> by_key;   // (mark, kind, level) -> tiles
    for (size_t k = 0; k < tiles.size(); ++k) by_key[{tiles[k].o->mark, tiles[k].kind, tiles[k].level}].push_back(static_cast<int>(k));
    for (const auto& e : by_key) {
        if (std::get<0>(e.first)) {   // marked: one group a mark, kind and level
            groups.push_back(e.second);
            group_mark.push_back(std::get<0>(e.first));
            continue;
        }
        std::vector<std::pair<double, double>> p;
        for (int k : e.second) p.push_back({tiles[k].o->x, tiles[k].o->y});
        const std::vector<int> g = detail::touching_groups(p);
        std::map<int, size_t> slot;
        for (size_t n = 0; n < g.size(); ++n) {
            const auto it = slot.find(g[n]);
            if (it == slot.end()) {
                slot[g[n]] = groups.size();
                groups.push_back({e.second[n]});
                group_mark.push_back(0);
            } else {
                groups[it->second].push_back(e.second[n]);
            }
        }
    }

    // the layers of the groups and of the 750 regions
    for (size_t g = 0; g < groups.size(); ++g) {
        Layer l;
        l.kind = tiles[groups[g][0]].kind;
        l.level = tiles[groups[g][0]].level;
        l.touched = group_mark[g] != 0;
        l.id = group_mark[g];
        std::map<std::pair<double, double>, int> phases;
        for (int k : groups[g]) {
            const Object& o = *tiles[k].o;
            ++phases[{detail::phase(o.x), detail::phase(o.y)}];
            l.tiles.push_back({o.handle, o.x, o.y, 0, 0, true});
        }
        int most = 0;   // the grid most of its tiles are on (the first of equals: the lowest origin)
        for (const auto& p : phases)
            if (p.second > most) most = p.second, l.ox = p.first.first, l.oy = p.first.second;
        std::sort(l.tiles.begin(), l.tiles.end(), [](const Tile& a, const Tile& b) { return std::tie(a.y, a.x, a.handle) < std::tie(b.y, b.x, b.handle); });
        int ia = 0, ib = -1, ja = 0, jb = -1;
        for (Tile& t : l.tiles) {
            const double fi = (t.x - TILE / 2 - l.ox) / TILE, fj = (t.y - TILE / 2 - l.oy) / TILE;
            t.i = static_cast<int>(std::floor(fi + 0.5)), t.j = static_cast<int>(std::floor(fj + 0.5));
            t.on_grid = std::fabs(t.x - (l.ox + TILE / 2 + TILE * t.i)) < 1.0 / 32 && std::fabs(t.y - (l.oy + TILE / 2 + TILE * t.j)) < 1.0 / 32;
            l.box.add(tile_box(t.x, t.y, l.level));
            if (!t.on_grid) {
                ++l.off_grid;
                l.off.push_back(tile_box(t.x, t.y, l.level));
                continue;
            }
            if (ib < ia) ia = ib = t.i, ja = jb = t.j;
            ia = (std::min)(ia, t.i), ib = (std::max)(ib, t.i), ja = (std::min)(ja, t.j), jb = (std::max)(jb, t.j);
        }
        if (ib >= ia) {
            l.i0 = ia, l.j0 = ja, l.cw = ib - ia + 1, l.ch = jb - ja + 1;
            l.cells.assign(static_cast<size_t>(l.cw) * l.ch, 0);
            for (const Tile& t : l.tiles)
                if (t.on_grid) {
                    uint16_t& c = l.cells[static_cast<size_t>(t.j - l.j0) * l.cw + (t.i - l.i0)];
                    if (c) ++l.duplicates;
                    if (c < 0xffff) ++c;
                }
        }
        layers_.push_back(std::move(l));
    }
    for (size_t r = 0; r < regions_.size(); ++r) {
        Region& g = regions_[r];
        if (g.nvid != VID_REGION_WATER) continue;
        Layer l;
        l.kind = kind_index(KINDS[0].nvid);   // its picture is the light water's
        l.level = level_of(g.z);
        l.from_region = true;
        l.region = g.handle;
        l.id = g.mark;
        l.touched = g.mark != 0;
        l.ox = detail::phase(g.x - g.w / 2 + TILE / 2), l.oy = detail::phase(g.y - g.h / 2 + TILE / 2);   // its picture's tiles start at its corner
        l.box = {g.x - g.w / 2, g.y - g.z - g.h / 2, g.x + g.w / 2, g.y - g.z + g.h / 2};
        if (!l.box.empty()) l.off.push_back(l.box);
        if (g.fog()) l.fogs.push_back(static_cast<int>(r));
        layers_.push_back(std::move(l));
    }

    // ids: a mark keeps its own; a second group of one mark (another kind or level) is a conflict and gets a new one, as do
    // the unmarked, numbered in an order of their place (kind, level, top, left) with the lowest ids no mark has - so an
    // unmarked water keeps its id while marks are given above every id in use (plan_duplicate), until the unmarked waters
    // before it change
    std::map<int, size_t> claimed;   // mark -> the layer that has it (the one with the most tiles)
    for (size_t n = 0; n < layers_.size(); ++n) {
        Layer& l = layers_[n];
        if (!l.id) continue;
        const auto it = claimed.find(l.id);
        if (it == claimed.end()) {
            claimed[l.id] = n;
        } else if (layers_[it->second].tiles.size() < l.tiles.size()) {
            layers_[it->second].conflict = true;
            it->second = n;
        } else {
            l.conflict = true;
        }
    }
    std::vector<size_t> fresh;
    for (size_t n = 0; n < layers_.size(); ++n)
        if (!layers_[n].id || layers_[n].conflict) fresh.push_back(n);
    std::sort(fresh.begin(), fresh.end(), [&](size_t a, size_t b) {
        const Layer &x = layers_[a], &y = layers_[b];
        const double xa = x.tiles.empty() ? 0 : x.tiles[0].x, ya = y.tiles.empty() ? 0 : y.tiles[0].x;
        return std::make_tuple(x.conflict, x.kind, x.level, x.from_region, x.box.t, x.box.l, xa, x.id) <
               std::make_tuple(y.conflict, y.kind, y.level, y.from_region, y.box.t, y.box.l, ya, y.id);
    });
    int next = 1;
    for (size_t n : fresh) {
        if (layers_[n].conflict) ++stats_.mark_conflicts;
        while (claimed.count(next)) ++next;
        layers_[n].id = next++;
    }
    std::sort(layers_.begin(), layers_.end(), [](const Layer& a, const Layer& b) { return a.id < b.id; });
    for (size_t n = 0; n < layers_.size(); ++n) {
        const Layer& l = layers_[n];
        by_id_[l.id] = n;
        for (const Tile& t : l.tiles) owner_[t.handle] = l.id;
        if (l.from_region) {
            owner_[l.region] = l.id;
            for (Region& r : regions_)
                if (r.handle == l.region) r.layer = l.id;
        }
    }
    index(frame_w, frame_h);

    // the generators: each over the water under its place on the map (the layer whose tile or area holds its x, y at the
    // layer's level), of those the one whose level is nearest under it (they stand a level above their water in the
    // missions, l12's lava fountains 8 under it, three of l09's 35 over it), on equal ones the kind it is a generator of,
    // then the higher
    for (const Object& o : objects) {
        if (!is_effect(o.nvid)) continue;
        ++stats_.effects;
        int best = -1;
        double distance = 0;
        bool own = false;
        for (size_t n = 0; n < layers_.size(); ++n) {
            const Layer& l = layers_[n];
            if (!l.covers_map(o.x, o.y)) continue;
            const double d = std::fabs(o.z - 1 - l.level);
            const bool mine = o.nvid == KINDS[l.kind].effect || (KINDS[l.kind].second && o.nvid == KINDS[l.kind].second);
            if (best < 0 || d < distance || (d == distance && mine && !own) || (d == distance && mine == own && higher(static_cast<int>(n), best)))
                best = static_cast<int>(n), distance = d, own = mine;
        }
        if (best < 0) {
            ++stats_.loose_effects;
            continue;
        }
        layers_[best].effects.push_back(o.handle);
        owner_[o.handle] = layers_[best].id;
    }

    // the regions over the layers, by the two rules (above, SPLASH_REACH): in play the pairs as Vid_GetTerrainVariant
    // takes them (the rectangle on the map, or the whole map with flag 8; the layer's level under the region's + 25) for
    // the layers of the pairs' kind (752 with none: rain circles, the water's kinds); in the editor the water's own (a
    // 751 or 752 of its splash within 2 levels, over the whole map or over its tiles on the screen - a 750's water too);
    // a fog over the layers it reaches whose level is under its top
    // A region marked with a layer's id (ACT_LAYER, written by the operations) is that layer's own wherever it stands; an
    // unmarked one by the rule.
    for (size_t r = 0; r < regions_.size(); ++r) {
        Region& g = regions_[r];
        const int rain = g.splash ? g.splash : g.nvid == VID_REGION_RAIN ? 1 : 0;
        const bool marked = g.mark && g.nvid != VID_REGION_WATER && get(g.mark);
        for (Layer& l : layers_) {
            const int id = l.id, n = static_cast<int>(r);
            const bool reaches = g.whole_map() || l.meets_map(g.area());
            if (rain && KINDS[l.kind].splash == rain && reaches && l.level < g.z + SPLASH_REACH) {
                l.splash_play.push_back(n);
                g.play.push_back(id);
            }
            if (marked ? g.mark == id
                       : g.splash && g.nvid != VID_REGION_WATER && KINDS[l.kind].splash == g.splash &&
                             std::fabs(g.z - l.level) < OWN_REGION_LEVELS && (g.whole_map() || l.meets(g.screen()))) {
                l.own_regions.push_back(n);
                g.own.push_back(id);
            }
            if (g.fog() && reaches && l.level <= g.fog_high && g.layer != id) {
                l.fogs.push_back(n);
                g.fogged.push_back(id);
            }
        }
        // a lake's splash region dragged off its water (the editor let it be, before stage 3): of a water's splash, within
        // 2 levels of it, over none of its tiles - the nearest such water's, to offer it back
        if (g.own.empty() && !marked && g.splash && g.nvid != VID_REGION_WATER) {
            double best = 0;
            for (const Layer& l : layers_) {
                if (KINDS[l.kind].splash != g.splash || std::fabs(g.z - l.level) >= OWN_REGION_LEVELS) continue;
                const Box s = g.screen();
                const double dx = (std::max)({0.0, l.box.l - s.r, s.l - l.box.r}), dy = (std::max)({0.0, l.box.t - s.b, s.t - l.box.b});
                const double d = dx * dx + dy * dy;
                if (!g.stray_of || d < best) g.stray_of = l.id, best = d;
            }
        }
        if (g.loose()) ++stats_.loose_regions;
    }

    stats_.layers = static_cast<int>(layers_.size());
    stats_.regions = static_cast<int>(regions_.size());
    for (const Layer& l : layers_) {
        (l.from_region ? stats_.region_layers : stats_.tile_layers) += 1;
        stats_.off_grid += l.off_grid;
        stats_.duplicates += l.duplicates;
        stats_.touched += l.touched;
    }
}

inline void Model::index(double frame_w, double frame_h) {
    Box extent{-PAST_SIDE, -PAST_SIDE, frame_w + PAST_SIDE, frame_h + PAST_BOTTOM};
    for (const Layer& l : layers_) extent.add(l.box);
    bx0_ = static_cast<int>(std::floor(extent.l / TILE)), by0_ = static_cast<int>(std::floor(extent.t / TILE));
    bw_ = static_cast<int>(std::floor(extent.r / TILE)) - bx0_ + 1, bh_ = static_cast<int>(std::floor(extent.b / TILE)) - by0_ + 1;
    buckets_.assign(static_cast<size_t>(bw_) * bh_, {});
    auto mark = [&](const Box& b, int n) {
        const int i0 = static_cast<int>(std::floor(b.l / TILE)) - bx0_, i1 = static_cast<int>(std::ceil(b.r / TILE)) - 1 - bx0_;
        const int j0 = static_cast<int>(std::floor(b.t / TILE)) - by0_, j1 = static_cast<int>(std::ceil(b.b / TILE)) - 1 - by0_;
        for (int j = (std::max)(0, j0); j <= (std::min)(bh_ - 1, j1); ++j)
            for (int i = (std::max)(0, i0); i <= (std::min)(bw_ - 1, i1); ++i) {
                std::vector<int>& v = buckets_[static_cast<size_t>(j) * bw_ + i];
                if (v.empty() || v.back() != n) v.push_back(n);   // a layer's boxes are marked one after another
            }
    };
    for (size_t n = 0; n < layers_.size(); ++n) {
        const Layer& l = layers_[n];
        for (const Tile& t : l.tiles)
            if (t.on_grid) mark(tile_box(t.x, t.y, l.level), static_cast<int>(n));
        for (const Box& b : l.off) mark(b, static_cast<int>(n));
    }
    for (std::vector<int>& v : buckets_) std::sort(v.begin(), v.end(), [this](int a, int b) { return higher(a, b); });
}

inline const Layer* Model::top_at(double sx, double sy) const {
    if (const std::vector<int>* v = bucket(sx, sy))
        for (int n : *v)
            if (layers_[n].covers(sx, sy)) return &layers_[n];
    return nullptr;
}

inline std::vector<const Layer*> Model::layers_at(double sx, double sy) const {
    std::vector<const Layer*> out;
    if (const std::vector<int>* v = bucket(sx, sy))
        for (int n : *v)
            if (layers_[n].covers(sx, sy)) out.push_back(&layers_[n]);
    return out;
}

inline std::vector<const Layer*> Model::layers_in(double l, double t, double r, double b) const {
    std::vector<const Layer*> out;
    if (layers_.empty() || !(r > l && b > t)) return out;
    const Box q{l, t, r, b};
    std::vector<char> seen(layers_.size(), 0);
    std::vector<int> found;
    const int i0 = (std::max)(0, static_cast<int>(std::floor(l / TILE)) - bx0_), i1 = (std::min)(bw_ - 1, static_cast<int>(std::ceil(r / TILE)) - 1 - bx0_);
    const int j0 = (std::max)(0, static_cast<int>(std::floor(t / TILE)) - by0_), j1 = (std::min)(bh_ - 1, static_cast<int>(std::ceil(b / TILE)) - 1 - by0_);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i)
            for (int n : buckets_[static_cast<size_t>(j) * bw_ + i])
                if (!seen[n]) {
                    seen[n] = 1;
                    if (layers_[n].meets(q)) found.push_back(n);
                }
    std::sort(found.begin(), found.end(), [this](int a, int c) { return higher(a, c); });
    for (int n : found) out.push_back(&layers_[n]);
    return out;
}

inline Check Model::check(const std::vector<Object>& all, int points) const {
    Check c;
    const std::vector<Object> objects = map_objects_of(all);
    for (const Object& o : all)
        if (o.uplink && layer_of(o.handle)) c.fail("a linked part (VID %d) in layer %d", o.nvid, layer_of(o.handle));
    std::unordered_map<uintptr_t, const Object*> object;
    std::vector<const Object*> tiles, areas;
    for (const Object& o : objects) {
        object[o.handle] = &o;
        if (kind_index(o.nvid) >= 0) tiles.push_back(&o);
        if (o.nvid == VID_REGION_WATER) areas.push_back(&o);
    }
    // every tile in exactly one layer, each layer one kind and level, ids its own
    std::unordered_map<uintptr_t, int> in;
    std::map<int, int> ids;
    for (const Layer& l : layers_) {
        if (l.id <= 0 || ++ids[l.id] > 1) c.fail("layer id %d: not a layer's own", l.id);
        if (l.kind < 0 || l.kind >= KIND_COUNT) c.fail("layer %d: no kind", l.id);
        if (l.from_region != (l.region != 0) || (l.from_region && !l.tiles.empty())) c.fail("layer %d: a region's and tiles", l.id);
        for (const Tile& t : l.tiles) {
            ++in[t.handle];
            const auto it = object.find(t.handle);
            if (it == object.end()) {
                c.fail("layer %d: a tile that is no object", l.id);
                continue;
            }
            const Object& o = *it->second;
            if (o.nvid != l.nvid() || level_of(o.z) != l.level) c.fail("layer %d (VID %d, level %d): a tile of VID %d at %d", l.id, l.nvid(), l.level, o.nvid, level_of(o.z));
            if (o.mark ? (o.mark != l.id && !l.conflict) : l.touched) c.fail("layer %d: a tile marked %d", l.id, o.mark);
        }
    }
    for (const Object* o : tiles)
        if (in[o->handle] != 1) c.fail("tile at %.1f,%.1f (VID %d): in %d layers", o->x, o->y, o->nvid, in[o->handle]);
    if (in.size() != tiles.size()) c.fail("the layers hold %d tiles, the map %d", static_cast<int>(in.size()), static_cast<int>(tiles.size()));
    for (const Object* o : areas)
        if (!layer_of(o->handle)) c.fail("region 750 at %.1f,%.1f: in no layer", o->x, o->y);
    // the unmarked: each one group of touching tiles, none touching another of its kind and level
    std::map<std::pair<int, int>, std::vector<const Layer*>> plain;
    for (const Layer& l : layers_) {
        if (l.touched || l.from_region || l.tiles.empty()) continue;
        plain[{l.kind, l.level}].push_back(&l);
        std::vector<char> reached(l.tiles.size(), 0);
        std::vector<size_t> todo{0};
        reached[0] = 1;
        size_t count = 1;
        std::map<std::pair<int64_t, int64_t>, std::vector<size_t>> around;   // by 128 px, its 25 around
        for (size_t k = 0; k < l.tiles.size(); ++k)
            around[{static_cast<int64_t>(std::floor(l.tiles[k].x / TILE)), static_cast<int64_t>(std::floor(l.tiles[k].y / TILE))}].push_back(k);
        while (!todo.empty()) {
            const size_t k = todo.back();
            todo.pop_back();
            const int64_t bx = static_cast<int64_t>(std::floor(l.tiles[k].x / TILE)), by = static_cast<int64_t>(std::floor(l.tiles[k].y / TILE));
            for (int64_t dy = -2; dy <= 2; ++dy)
                for (int64_t dx = -2; dx <= 2; ++dx) {
                    const auto it = around.find({bx + dx, by + dy});
                    if (it == around.end()) continue;
                    for (size_t o : it->second)
                        if (!reached[o] && detail::touch(l.tiles[k].x, l.tiles[k].y, l.tiles[o].x, l.tiles[o].y)) {
                            reached[o] = 1;
                            ++count;
                            todo.push_back(o);
                        }
                }
        }
        if (count != l.tiles.size()) c.fail("layer %d: %d of its %d tiles touch the first", l.id, static_cast<int>(count), static_cast<int>(l.tiles.size()));
    }
    for (const auto& e : plain)
        for (size_t a = 0; a < e.second.size(); ++a)
            for (size_t b = a + 1; b < e.second.size(); ++b) {
                const Layer &x = *e.second[a], &y = *e.second[b];
                const Box grown{x.box.l - 1, x.box.t - 1, x.box.r + 1, x.box.b + 1};
                if (!grown.meets(y.box)) continue;
                bool met = false;
                for (size_t i = 0; i < x.tiles.size() && !met; ++i)
                    for (size_t j = 0; j < y.tiles.size() && !met; ++j) met = detail::touch(x.tiles[i].x, x.tiles[i].y, y.tiles[j].x, y.tiles[j].y);
                if (met) c.fail("layers %d and %d (VID %d, level %d) touch", x.id, y.id, x.nvid(), x.level);
            }
    // the generators: one layer at most
    std::unordered_map<uintptr_t, int> effect_in;
    for (const Layer& l : layers_)
        for (uintptr_t e : l.effects) ++effect_in[e];
    for (const auto& e : effect_in)
        if (e.second > 1) c.fail("a generator in %d layers", e.second);

    // the index against a plain scan of the objects: which layers cover a point, which is on top
    std::vector<std::pair<double, double>> at;
    auto corners = [&](const Box& b) {
        for (double d : {-0.25, 0.25}) {
            at.push_back({b.l + d, b.t + d});
            at.push_back({b.r + d, b.t + d});
            at.push_back({b.l + d, b.b + d});
            at.push_back({b.r + d, b.b + d});
        }
        at.push_back({(b.l + b.r) / 2, (b.t + b.b) / 2});
    };
    // every tile's corners on a map of the missions' size; on a bigger one every n-th, about `points` in all
    const size_t stride = (std::max)(size_t(1), (tiles.size() * 9) / static_cast<size_t>((std::max)(points, 9)));
    for (size_t k = 0; k < tiles.size(); k += stride) corners(tile_box(tiles[k]->x, tiles[k]->y, level_of(tiles[k]->z)));
    for (const Object* o : areas) corners({o->x - o->w / 2, o->y - o->z - o->h / 2, o->x + o->w / 2, o->y - o->z + o->h / 2});
    if (points > 0) {
        Box extent{-Model::PAST_SIDE, -Model::PAST_SIDE, Model::PAST_SIDE, Model::PAST_SIDE};
        for (const Layer& l : layers_) extent.add(l.box);
        const double step = (std::max)(1.0, std::sqrt((extent.r - extent.l) * (extent.b - extent.t) / points));
        for (double y = extent.t + 0.37; y < extent.b; y += step)
            for (double x = extent.l + 0.61; x < extent.r; x += step) at.push_back({x, y});
    }
    for (const auto& p : at) {
        std::vector<int> scan;   // the layers of the objects that cover it
        for (const Object* o : tiles)
            if (tile_box(o->x, o->y, level_of(o->z)).contains(p.first, p.second)) scan.push_back(layer_of(o->handle));
        for (const Object* o : areas)
            if (Box{o->x - o->w / 2, o->y - o->z - o->h / 2, o->x + o->w / 2, o->y - o->z + o->h / 2}.contains(p.first, p.second))
                scan.push_back(layer_of(o->handle));
        std::sort(scan.begin(), scan.end());
        scan.erase(std::unique(scan.begin(), scan.end()), scan.end());
        std::vector<int> got;
        for (const Layer* l : layers_at(p.first, p.second)) got.push_back(l->id);
        std::vector<int> sorted = got;
        std::sort(sorted.begin(), sorted.end());
        int top = 0;
        for (int id : scan)
            if (const Layer* l = get(id))
                if (!top || l->level > get(top)->level || (l->level == get(top)->level && id > top)) top = id;
        const Layer* t = top_at(p.first, p.second);
        if (sorted != scan || (t ? t->id : 0) != top || (got.empty() ? 0 : got[0]) != top)
            c.fail("at %.2f,%.2f the index has %d layers (top %d), the objects %d (top %d)", p.first, p.second, static_cast<int>(got.size()),
                   t ? t->id : 0, static_cast<int>(scan.size()), top);
        ++c.points;
    }
    return c;
}

inline std::string Model::dump() const {
    std::string out = printf_text(
        "water model: %d layers (%d of tiles, %d of regions), %d tiles, %d effects (%d over no water), %d regions of water (%d over no "
        "water), off grid %d, duplicates %d, mark conflicts %d, touched %d\n",
        stats_.layers, stats_.tile_layers, stats_.region_layers, stats_.tiles, stats_.effects, stats_.loose_effects, stats_.regions,
        stats_.loose_regions, stats_.off_grid, stats_.duplicates, stats_.mark_conflicts, stats_.touched);
    auto list = [](const std::vector<int>& v) {
        std::string s = "[";
        for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + std::to_string(v[i]);
        return s + "]";
    };
    for (const Layer& l : layers_)
        out += printf_text("layer %d %s (VID %d) level %d from %s, %d tiles, origin %.1f,%.1f, off grid %d, box %.1f,%.1f-%.1f,%.1f, effects %d, "
                           "splash in play %s, own regions %s, fog %s, touched %d\n",
                           l.id, KINDS[l.kind].english, l.nvid(), l.level, l.from_region ? "a region" : "tiles", static_cast<int>(l.tiles.size()),
                           l.ox, l.oy, l.off_grid, l.box.l, l.box.t, l.box.r, l.box.b, static_cast<int>(l.effects.size()), list(l.splash_play).c_str(),
                           list(l.own_regions).c_str(), list(l.fogs).c_str(), l.touched ? 1 : 0);
    for (size_t r = 0; r < regions_.size(); ++r) {
        const Region& g = regions_[r];
        out += printf_text("region %d VID %d at %.1f,%.1f,%.1f size %.1fx%.1f flags %u splash %d fog %d-%d, water of layer %d, in play %s, own of %s, "
                           "fog over %s\n",
                           static_cast<int>(r), g.nvid, g.x, g.y, g.z, g.w, g.h, g.flags, g.splash, g.fog_low, g.fog_high, g.layer,
                           list(g.play).c_str(), list(g.own).c_str(), list(g.fogged).c_str());
    }
    return out;
}

// ---- the region a walker is in, as World_FindRegionAt finds it ----
//
// World_FindRegionAt (0x404060; the walkers' code calls it, ECX the walker): layer 7's objects from the last back, the
// first one whose VID's spriteType has bit 0x40 and whose class is B_REGION (0x17) and whose rectangle on the map (x, y,
// half its width and height round it, both ends in) holds the point. The same here over `count` objects that `at(i)`
// describes, with the regions `skip` says yes to left out (a water's own, marked: section 7 of the stage 3 plan) - so
// nothing a water's region is holds a walker.
struct RegionSeen {
    bool present = false;   // an object there
    bool region = false;    // spriteType & 0x40 and class 0x17
    float x = 0, y = 0, w = 0, h = 0;
    bool skip = false;
};
template <typename At> int region_index_at(int count, At at, float px, float py) {
    for (int i = count - 1; i >= 0; --i) {
        const RegionSeen r = at(i);
        if (!r.present || !r.region || r.skip) continue;
        const float hw = r.w * 0.5f, hh = r.h * 0.5f;
        if (r.x - hw <= px && px <= hw + r.x && r.y - hh <= py && py <= hh + r.y) return i;
    }
    return -1;
}

// The regions the walkers among `objects` stand in at the start, each with the walkers' VIDs: the editor's emulation of
// World_FindRegionAt with water_regions.cpp's rule (the regions in the objects' order, which is the world's and so layer
// 7's; a marked region - a water's own - holds nobody).
inline std::unordered_map<uintptr_t, std::vector<int>> regions_held(const std::vector<Object>& objects) {
    std::vector<const Object*> regions;
    for (const Object& o : objects)
        if (is_region_vid(o.nvid) && !o.walker) regions.push_back(&o);
    std::unordered_map<uintptr_t, std::vector<int>> out;
    if (regions.empty()) return out;
    for (const Object& o : objects) {
        if (!o.walker) continue;
        const int i = region_index_at(
            static_cast<int>(regions.size()),
            [&regions](int k) {
                RegionSeen r;
                const Object& g = *regions[k];
                r.present = r.region = true;
                r.x = static_cast<float>(g.x), r.y = static_cast<float>(g.y), r.w = static_cast<float>(g.w), r.h = static_cast<float>(g.h);
                r.skip = g.mark != 0;
                return r;
            },
            static_cast<float>(o.x), static_cast<float>(o.y));
        if (i >= 0) out[regions[i]->handle].push_back(o.nvid);
    }
    return out;
}

// ---- operations: their pure part, a plan ----
//
// An operation on a layer is planned here from the model and the objects it was built of, as a list of edits; the editor
// (stage 3, editor_edit.cpp) carries a plan out through its own means - Object_MoveTo, `create`, a state with present
// false, the mark pushed into or taken out of a stack - as one step of the history, then rebuilds the model. `applied`
// does the same to a list of objects, for the tests and for a preview: a plan's result is what the next rebuild reads.
// What every plan keeps:
//  - the layer it changes is marked: its tiles, its 750 and the regions that are its own alone get {ACT_LAYER, id, 0,
//    MAGIC}, so it stays apart from a water of its kind and level it comes to touch, and its own region stays its own
//    wherever it is put; the generators are not marked (they go with the water under them);
//  - a layer no plan touched keeps no mark: a map whose waters were not changed is saved as it was read;
//  - a region that is the own of other layers too is never moved or taken away with one of them: the layer that leaves
//    gets a copy of it (a rectangle; one over the whole map splashes the copy's water in play wherever it is anyway, so a
//    copy is made for its own in the editor only when the level changes);
//  - after `applied`, check() holds and the layer is found again under its id with what the plan says;
//  - a region of its own alone that a walker stands in at the start (regions_held: World_FindRegionAt holds a civilian
//    or a creature to it) is never taken over, moved or taken away: it stays where it is, unmarked, as their walking
//    area, its pairs cleared (no water's work left in it), and the water gets a new region of its own over its box with
//    the same pairs, marked (the stage 3 plan, section 3); Plan::held names the walkers for the status line.
// Undo is the editor's: the states before the step, marks with them.
struct Edit {
    enum What { Move, Remove, Create, Mark };
    What what = Move;
    uintptr_t handle = 0;   // the object (Move, Remove, Mark); Create: none
    Object object;          // Move, Create: the object as it is to be (its place, VID, mark, a region's rectangle and fog)
};
struct Plan {
    bool ok = false;
    int id = 0;               // the layer moved, raised, taken away, or the copy made
    std::vector<Edit> edits;
    std::string why;          // not ok: why, for the status line (English; the editor's text has its key)
    std::vector<int> held;    // the VIDs of the walkers (one each) whose region of this water's stays their walking area
    int tiles = 0, waters = 0;   // plan_create / plan_add_cells / plan_remove_cells: the tiles laid or taken, the waters touched
};

namespace detail {

struct Parts {   // a layer's objects as the plans take them
    const Layer* layer = nullptr;
    std::vector<const Object*> tiles, effects, alone, shared;   // alone: its own regions no other layer has; shared: the others
    std::vector<const Object*> held;                            // of its own alone, the ones a walker stands in (not in alone)
    std::vector<int> walkers;                                   // those walkers' VIDs
    const Object* area = nullptr;                               // its 750
};

inline Parts parts(const Model& m, const std::vector<Object>& objects, int id) {
    Parts p;
    p.layer = m.get(id);
    if (!p.layer) return p;
    std::unordered_map<uintptr_t, const Object*> by;
    for (const Object& o : objects) by[o.handle] = &o;
    auto of = [&](uintptr_t h) { const auto it = by.find(h); return it == by.end() ? nullptr : it->second; };
    for (const Tile& t : p.layer->tiles)
        if (const Object* o = of(t.handle)) p.tiles.push_back(o);
    for (uintptr_t e : p.layer->effects)
        if (const Object* o = of(e)) p.effects.push_back(o);
    if (p.layer->from_region) p.area = of(p.layer->region);
    const std::unordered_map<uintptr_t, std::vector<int>> held = regions_held(objects);
    for (int r : p.layer->own_regions) {
        const Object* o = of(m.regions()[r].handle);
        if (!o) continue;
        if (m.regions()[r].own.size() != 1) {
            p.shared.push_back(o);
            continue;
        }
        const auto h = o->mark ? held.end() : held.find(o->handle);
        if (h == held.end()) {
            p.alone.push_back(o);
            continue;
        }
        p.held.push_back(o);
        p.walkers.insert(p.walkers.end(), h->second.begin(), h->second.end());
    }
    return p;
}

inline Edit moved(const Object& o, double dx, double dy, double dz, int mark) {
    Edit e;
    e.what = Edit::Move;
    e.handle = o.handle;
    e.object = o;
    e.object.x += dx, e.object.y += dy, e.object.z += dz;
    if (mark >= 0) e.object.mark = mark;
    return e;
}

inline Edit made(const Object& o, double dx, double dy, double dz, int mark) {
    Edit e = moved(o, dx, dy, dz, mark);
    e.what = Edit::Create;
    e.handle = 0;
    e.object.handle = 0;
    return e;
}

inline Plan refused(const char* why) {
    Plan p;
    p.why = why;
    return p;
}

// The layer's box on the map (its tiles' and area's places, not as drawn).
inline Box map_box(const Layer& l) { return {l.box.l, l.box.t + l.level, l.box.r, l.box.b + l.level}; }

// The regions a walker holds (Parts::held): each stays where it is, unmarked, its pairs cleared - their walking area -,
// and the water gets a region of its own instead, marked, over `over` on the map (the water's box there after the plan)
// at the held one's level plus `dz`, with its pairs and flags, no fog (the fog stays where it was). `over` empty: no new
// one (the water is taken away).
inline void keep_held(Plan& plan, const Parts& p, int id, const Box& over, double dz, int splash = -1) {
    for (const Object* o : p.held) {
        Edit keep = moved(*o, 0, 0, 0, 0);
        keep.object.splash = 0;
        plan.edits.push_back(keep);
        if (over.empty()) continue;
        Edit e = made(*o, 0, 0, 0, id);
        e.object.x = (over.l + over.r) / 2, e.object.y = (over.t + over.b) / 2, e.object.z = o->z + dz;
        e.object.w = over.r - over.l, e.object.h = over.b - over.t;
        e.object.fog_low = e.object.fog_high = 0;
        e.object.fog_colour = 0;
        e.object.flags &= ~FOG_STRENGTH_BITS;
        if (splash >= 0) e.object.splash = splash;
        plan.edits.push_back(e);
    }
    plan.held.insert(plan.held.end(), p.walkers.begin(), p.walkers.end());
}

// A new id: above every id and mark in use.
inline int fresh_id(const Model& m, const std::vector<Object>& objects) {
    int fresh = 0;
    for (const Layer& l : m.all()) fresh = (std::max)(fresh, l.id);
    for (const Object& o : objects) fresh = (std::max)(fresh, o.mark);
    return fresh + 1;
}

// The layer's tiles and 750 marked with `id` (Mark edits, for those not marked so yet).
inline void mark_parts(Plan& plan, const Parts& p, int id) {
    std::vector<const Object*> v = p.tiles;
    if (p.area) v.push_back(p.area);
    for (const Object* o : v)
        if (o->mark != id) {
            Edit e;
            e.what = Edit::Mark;
            e.handle = o->handle;
            e.object = *o;
            e.object.mark = id;
            plan.edits.push_back(e);
        }
}

}  // namespace detail

// ---- making, growing and shrinking waters; their kind and fog (the Water tool's RECTANGLE, the panel) ----

// The splash region's VID a kind's own region has, as the missions have it: a 752 (rain circles too) over light water and
// swamp, a 751 over dark water and lava.
inline int splash_region_vid(int kind) {
    const int n = kind >= 0 && kind < KIND_COUNT ? KINDS[kind].nvid : 0;
    return n == 204 || n == 205 || n == 229 ? VID_REGION_RAIN : VID_REGION;
}

using Cells = std::vector<std::pair<int, int>>;   // squares of a 128 grid: i, j

// The screen's box of a cell of a grid from ox, oy at `level`.
inline Box cell_box(double ox, double oy, int i, int j, int level) { return tile_box(ox + TILE / 2 + TILE * i, oy + TILE / 2 + TILE * j, level); }

namespace detail {

inline Object splash_region_over(int kind, const Box& map, int level, bool whole, int id) {
    Object r;
    r.nvid = splash_region_vid(kind);
    r.z = level + 1;
    r.splash = KINDS[kind].splash;
    r.mark = id;
    if (whole) {   // the missions' way: a small region flagged over the whole map
        r.flags = REGION_WHOLE_MAP;
        r.w = r.h = 32;
        r.x = (map.l + map.r) / 2, r.y = (map.t + map.b) / 2 + 1;
    } else {
        r.w = map.r - map.l, r.h = map.b - map.t;
        r.x = (map.l + map.r) / 2, r.y = (map.t + map.b) / 2 + 1;
    }
    return r;
}

inline Edit create(const Object& o) {
    Edit e;
    e.what = Edit::Create;
    e.object = o;
    return e;
}

}  // namespace detail

// A new water of `kind` at `level` over `cells` (a grid from ox, oy: a tile's middle at ox + 64 + 128 i, oy + 64 + 128 j),
// with its own splash region - over its box, or (`whole`) a small one flagged over the whole map, as the missions' sheets
// have it -, all marked with a new id. No generator: a rectangle lays the surface only, as the sheets did.
inline Plan plan_create(const Model& m, const std::vector<Object>& objects, int kind, int level, const Cells& cells, double ox, double oy,
                        bool whole) {
    if (kind < 0 || kind >= KIND_COUNT) return detail::refused("no such kind");
    if (level < 0 || level > 400) return detail::refused("a level is 0-400");
    if (cells.empty()) return detail::refused("no square to lay");
    Plan plan;
    plan.ok = true, plan.id = detail::fresh_id(m, objects), plan.waters = 1;
    Box map;
    for (const auto& c : cells) {
        Object t;
        t.nvid = KINDS[kind].nvid;
        t.x = ox + TILE / 2 + TILE * c.first, t.y = oy + TILE / 2 + TILE * c.second, t.z = level;
        t.mark = plan.id;
        plan.edits.push_back(detail::create(t));
        map.add({t.x - TILE / 2, t.y - TILE / 2, t.x + TILE / 2, t.y + TILE / 2});
        ++plan.tiles;
    }
    plan.edits.push_back(detail::create(detail::splash_region_over(kind, map, level, whole, plan.id)));
    return plan;
}

// Cells added to a water of tiles, on its grid at its level; its tiles marked, its own region (alone, not over the whole
// map) grown over its new box, one made when it has none; a region of its own a walker stands in kept as their area.
inline Plan plan_add_cells(const Model& m, const std::vector<Object>& objects, int id, const Cells& cells) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    if (p.layer->from_region) return detail::refused("a region's water grows by its region");
    if (cells.empty()) return detail::refused("no square to lay");
    const Layer& l = *p.layer;
    Plan plan;
    plan.ok = true, plan.id = id, plan.waters = 1;
    detail::mark_parts(plan, p, id);
    Box map = detail::map_box(l);
    for (const auto& c : cells) {
        Object t;
        t.nvid = l.nvid();
        t.x = l.ox + TILE / 2 + TILE * c.first, t.y = l.oy + TILE / 2 + TILE * c.second, t.z = l.level;
        t.mark = id;
        plan.edits.push_back(detail::create(t));
        map.add({t.x - TILE / 2, t.y - TILE / 2, t.x + TILE / 2, t.y + TILE / 2});
        ++plan.tiles;
    }
    bool own = false;
    for (const Object* o : p.alone) {
        Edit e = detail::moved(*o, 0, 0, 0, id);
        if (!(o->flags & REGION_WHOLE_MAP)) {
            const Box s = {o->x - o->w / 2, o->y - o->h / 2, o->x + o->w / 2, o->y + o->h / 2};
            Box grown = s;
            grown.add(map);
            e.object.x = (grown.l + grown.r) / 2, e.object.y = (grown.t + grown.b) / 2;
            e.object.w = grown.r - grown.l, e.object.h = grown.b - grown.t;
        }
        own = own || o->splash;
        plan.edits.push_back(e);
    }
    for (const Object* o : p.shared) own = own || o->splash;
    detail::keep_held(plan, p, id, map, 0);
    if (!own && p.held.empty()) plan.edits.push_back(detail::create(detail::splash_region_over(l.kind, map, l.level, false, id)));
    return plan;
}

namespace detail {

// The tiles of layer `l` that `goes` says yes to taken away, with the generators standing on their squares. A water left
// with tiles is marked (it stays one water, however it is cut); one left with none goes whole, its own regions alone with
// it (one a walker stands in stays as their area, its pairs cleared). False: none of its tiles goes.
template <typename Goes> bool take_tiles(Plan& plan, const Model& m, const std::vector<Object>& objects, const Layer& l, Goes goes) {
    const Parts p = parts(m, objects, l.id);
    std::vector<const Object*> gone, left;
    for (const Object* t : p.tiles) (goes(*t) ? gone : left).push_back(t);
    if (gone.empty()) return false;
    if (!plan.ok) plan.ok = true, plan.id = l.id;
    ++plan.waters;
    plan.tiles += static_cast<int>(gone.size());
    auto remove = [&plan](const Object* o) {
        Edit e;
        e.what = Edit::Remove;
        e.handle = o->handle;
        e.object = *o;
        plan.edits.push_back(e);
    };
    for (const Object* t : gone) remove(t);
    for (const Object* e : p.effects) {
        bool on = left.empty();
        for (const Object* t : gone)
            on = on || (std::fabs(e->x - t->x) < TILE / 2 && std::fabs(e->y - t->y) < TILE / 2);
        if (on) remove(e);
    }
    if (left.empty()) {
        for (const Object* o : p.alone) remove(o);
        keep_held(plan, p, l.id, {}, 0);
        return true;
    }
    Parts rest = p;
    rest.tiles = left;
    mark_parts(plan, rest, l.id);
    Box map;
    for (const Object* t : left) map.add({t->x - TILE / 2, t->y - TILE / 2, t->x + TILE / 2, t->y + TILE / 2});
    for (const Object* o : p.alone) plan.edits.push_back(moved(*o, 0, 0, 0, l.id));
    keep_held(plan, p, l.id, map, 0);
    return true;
}

}  // namespace detail

// The tiles of the waters of `kind` (-1: any) whose square on the screen meets `rect` taken away, with the generators
// standing on those squares (detail::take_tiles); `only` (not 0): of that water alone - the Water tool's TEAR OFF
// (changes.md 546). A 750's water is not cut.
inline Plan plan_remove_cells(const Model& m, const std::vector<Object>& objects, int kind, const Box& rect, int only = 0) {
    Plan plan;
    for (const Layer* lp : m.layers_in(rect.l, rect.t, rect.r, rect.b)) {
        const Layer& l = *lp;
        if (l.from_region || (kind >= 0 && l.kind != kind) || (only && l.id != only)) continue;
        detail::take_tiles(plan, m, objects, l, [&](const Object& t) { return tile_box(t.x, t.y, l.level).meets(rect); });
    }
    if (!plan.ok) plan.why = "no tile in the rectangle";
    return plan;
}

// The tiles `handles` of water `id` taken away, as plan_remove_cells takes them - TEAR OFF's drag with the right button,
// the squares the cursor went over (changes.md 546).
inline Plan plan_remove_tiles(const Model& m, const std::vector<Object>& objects, int id, const std::vector<uintptr_t>& handles) {
    const Layer* l = m.get(id);
    if (!l || l->from_region) return detail::refused("no water of tiles");
    Plan plan;
    detail::take_tiles(plan, m, objects, *l,
                       [&](const Object& t) { return std::find(handles.begin(), handles.end(), t.handle) != handles.end(); });
    if (!plan.ok) plan.why = "no tile of it there";
    return plan;
}

// ---- a region's water made tiles (the water's panel, TO TILES; changes.md 546) ----
//
// What it lays and leaves out, for the question before it acts.
struct ToTiles {
    int laid = 0;          // tiles of light water laid
    int other_water = 0;   // squares left out: another water's tile is there (one water a square)
    int off_frame = 0;     // squares left out: not over the map's frame
    Cells cells;           // the squares laid, on the grid from ox, oy
    double ox = 0, oy = 0;
    int level = 0;
};

// The squares a 750's picture is drawn in: whole 128 px tiles from its rectangle's top-left corner, as many as its width
// and height begin (Region_Draw; up to a tile past the rectangle), each laid where its tile's middle is over the frame
// (`frame_w` x `frame_h` px: the map and the rows its level shows past the bottom, as the Water tool's RECTANGLE takes them)
// and no other water's tile has its middle in the square.
inline ToTiles region_tiles(const Model& m, int id, double frame_w, double frame_h) {
    ToTiles t;
    const Layer* l = m.get(id);
    if (!l || !l->from_region) return t;
    const Region* r = nullptr;
    for (const Region& g : m.regions())
        if (g.handle == l->region) r = &g;
    if (!r) return t;
    t.ox = r->x - r->w / 2, t.oy = r->y - r->h / 2, t.level = l->level;
    const int cw = (std::max)(1, static_cast<int>(std::ceil(r->w / TILE - 1e-6))), ch = (std::max)(1, static_cast<int>(std::ceil(r->h / TILE - 1e-6)));
    for (int j = 0; j < ch; ++j)
        for (int i = 0; i < cw; ++i) {
            const double cx = t.ox + TILE / 2 + TILE * i, cy = t.oy + TILE / 2 + TILE * j;
            if (cx < 0 || cx >= frame_w || cy < 0 || cy >= frame_h) {
                ++t.off_frame;
                continue;
            }
            bool other = false;
            for (const Layer& o : m.all()) {
                if (o.id == id || o.from_region || other) continue;
                for (const Tile& k : o.tiles)
                    if (std::fabs(k.x - cx) < TILE / 2 && std::fabs(k.y - cy) < TILE / 2) {
                        other = true;
                        break;
                    }
            }
            if (other) {
                ++t.other_water;
                continue;
            }
            t.cells.push_back({i, j});
        }
    t.laid = static_cast<int>(t.cells.size());
    return t;
}

// A 750's water made tiles of light water at its level over the squares region_tiles gives, under its own id (marked), so
// it is a water of tiles from then on - the Water tool cuts and grows it, the drowning takes it as tiles. The 750 becomes
// a 752 (the light water's own region, rain circles as the 750 had) of the same rectangle, level, flags and fog, marked
// its own, with its pairs - the light water's where it had none, as every water of tiles has. Its own regions are marked;
// one others share stays as it is. A 750 a civilian or a creature stands in at the start stays their walking area: its 752
// is left unmarked with its fog and no pairs, and the water gets a region of its own over its tiles (keep_held's rule).
inline Plan plan_region_to_tiles(const Model& m, const std::vector<Object>& objects, int id, double frame_w, double frame_h) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    if (!p.layer->from_region || !p.area) return detail::refused("it is a water of tiles already");
    const ToTiles t = region_tiles(m, id, frame_w, frame_h);
    if (t.cells.empty()) return detail::refused("no square to lay: every square is off the map or another water's");
    Plan plan;
    plan.ok = true, plan.id = id, plan.waters = 1, plan.tiles = t.laid;
    Box map;
    for (const auto& c : t.cells) {
        Object k;
        k.nvid = KINDS[0].nvid;
        k.x = t.ox + TILE / 2 + TILE * c.first, k.y = t.oy + TILE / 2 + TILE * c.second, k.z = t.level;
        k.mark = id;
        plan.edits.push_back(detail::create(k));
        map.add({k.x - TILE / 2, k.y - TILE / 2, k.x + TILE / 2, k.y + TILE / 2});
    }
    const Object& area = *p.area;
    const auto held = regions_held(objects);
    const auto h = area.mark ? held.end() : held.find(area.handle);
    Edit gone;
    gone.what = Edit::Remove;
    gone.handle = area.handle;
    gone.object = area;
    plan.edits.push_back(gone);
    Edit now = detail::made(area, 0, 0, 0, id);
    now.object.nvid = VID_REGION_RAIN;
    if (!now.object.splash) now.object.splash = KINDS[0].splash;
    if (h != held.end()) {   // their walking area: unmarked, no pairs; the water a region of its own over its tiles
        now.object.mark = 0;
        now.object.splash = 0;
        plan.edits.push_back(now);
        plan.edits.push_back(detail::create(detail::splash_region_over(0, map, t.level, false, id)));
        plan.held.insert(plan.held.end(), h->second.begin(), h->second.end());
    } else {
        plan.edits.push_back(now);
    }
    for (const Object* o : p.alone) plan.edits.push_back(detail::moved(*o, 0, 0, 0, id));
    detail::keep_held(plan, p, id, map, 0);
    return plan;
}

// The water made of another kind: its tiles laid again of the kind's VID where they are, each generator of the old kind
// one of the new kind's in its place (its second where the new has one, else none; one of another kind stays), its own
// regions' pairs the new kind's (one it shares copied for it with them; one a walker stands in kept as their area).
inline Plan plan_convert(const Model& m, const std::vector<Object>& objects, int id, int kind) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    if (p.layer->from_region) return detail::refused("a region's water is light water only");
    if (kind < 0 || kind >= KIND_COUNT) return detail::refused("no such kind");
    if (kind == p.layer->kind) return detail::refused("it is of that kind already");
    const Kind &was = KINDS[p.layer->kind], &now = KINDS[kind];
    Plan plan;
    plan.ok = true, plan.id = id;
    for (const Object* t : p.tiles) {
        Edit e = detail::moved(*t, 0, 0, 0, id);
        e.object.nvid = now.nvid;
        plan.edits.push_back(e);
    }
    for (const Object* g : p.effects) {
        const int to = g->nvid == was.effect ? now.effect : (was.second && g->nvid == was.second) ? now.second : g->nvid;
        if (to == g->nvid) continue;
        Edit e;
        e.what = Edit::Remove;
        e.handle = g->handle;
        e.object = *g;
        plan.edits.push_back(e);
        if (to) {
            Edit n = detail::made(*g, 0, 0, 0, -1);
            n.object.nvid = to;
            plan.edits.push_back(n);
        }
    }
    for (const Object* o : p.alone) {
        Edit e = detail::moved(*o, 0, 0, 0, id);
        if (e.object.splash) e.object.splash = now.splash;
        plan.edits.push_back(e);
    }
    for (const Object* o : p.shared)
        if (o->splash && o->splash != now.splash) {
            Edit e = detail::made(*o, 0, 0, 0, id);
            e.object.splash = now.splash;
            plan.edits.push_back(e);
        }
    detail::keep_held(plan, p, id, detail::map_box(*p.layer), 0, now.splash);
    return plan;
}

// A water's fog (`high` over `low`: none). It lies on the water's own region - its 750 for a region's water; else the own
// region alone that has a fog, else one not over the whole map, else a new 751 over its box, marked - between `low` and
// `high` in `colour`, darkening (flag 2) or lightening. None: every fog of its own taken away (a region made for a fog
// alone, without pairs, goes with it).
struct Fog {
    int low = 0, high = 0;
    uint32_t colour = 0;
    bool darkens = false;
    int strength = 0;   // its code, fog_strength.h (flags 0xff00; 0: 100 %) - changes.md 572
    bool none() const { return high <= low; }
};
inline Plan plan_set_fog(const Model& m, const std::vector<Object>& objects, int id, const Fog& fog) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    Plan plan;
    plan.ok = true, plan.id = id;
    detail::mark_parts(plan, p, id);
    auto with_fog = [&fog](Edit& e) {
        e.object.fog_low = fog.none() ? 0 : fog.low, e.object.fog_high = fog.none() ? 0 : fog.high;
        e.object.fog_colour = fog.none() ? 0 : fog.colour;
        e.object.flags = fog.darkens ? (e.object.flags | 2u) : (e.object.flags & ~2u);
        e.object.flags = (e.object.flags & ~FOG_STRENGTH_BITS) | (fog.none() ? 0u : static_cast<uint32_t>(fog.strength & 0xff) << 8);
    };
    const Object* on = p.area;
    if (!on)
        for (const Object* o : p.alone)
            if (o->fog_high > o->fog_low) on = o;
    if (!on && !fog.none())
        for (const Object* o : p.alone)
            if (!(o->flags & REGION_WHOLE_MAP)) on = o;
    for (const Object* o : p.alone) {   // the others: marked, and their fogs gone (one fog a water)
        if (o == on) continue;
        Edit e = detail::moved(*o, 0, 0, 0, id);
        if (e.object.fog_high > e.object.fog_low) {
            if (!o->splash) {   // made for its fog alone
                e.what = Edit::Remove;
            } else {
                e.object.fog_low = e.object.fog_high = 0;
                e.object.fog_colour = 0;
                e.object.flags &= ~FOG_STRENGTH_BITS;
            }
        }
        plan.edits.push_back(e);
    }
    if (on) {
        Edit e = detail::moved(*on, 0, 0, 0, id);
        with_fog(e);
        if (fog.none() && on != p.area && !on->splash) e.what = Edit::Remove;
        plan.edits.push_back(e);
    } else if (!fog.none()) {
        const Box map = detail::map_box(*p.layer);
        Object r;
        r.nvid = VID_REGION;
        r.x = (map.l + map.r) / 2, r.y = (map.t + map.b) / 2, r.z = p.layer->level;
        r.w = map.r - map.l, r.h = map.b - map.t;
        r.mark = id;
        Edit e = detail::create(r);
        with_fog(e);
        plan.edits.push_back(e);
    }
    return plan;
}

// The fog a water has, as plan_set_fog sets it (its 750's, else its own regions'), none when it has none.
inline Fog fog_of(const Model& m, int id) {
    Fog f;
    const Layer* l = m.get(id);
    if (!l) return f;
    auto take = [&f](const Region& r) {
        if (!r.fog()) return false;
        f.low = r.fog_low, f.high = r.fog_high, f.colour = r.fog_colour, f.darkens = (r.flags & 2u) != 0;
        f.strength = static_cast<int>((r.flags & FOG_STRENGTH_BITS) >> 8);
        return true;
    };
    for (const Region& r : m.regions())
        if (l->from_region && r.handle == l->region && take(r)) return f;
    for (const Region* r : m.own_regions(id))
        if (take(*r)) return f;
    return f;
}

// The layer moved by dx, dy on the map, at its level: its tiles (its grid's origin with them), its 750, its generators,
// the rectangles of its own regions; a rectangle it shares, copied for it there.
inline Plan plan_move(const Model& m, const std::vector<Object>& objects, int id, double dx, double dy) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    Plan plan;
    plan.ok = true, plan.id = id;
    for (const Object* o : p.tiles) plan.edits.push_back(detail::moved(*o, dx, dy, 0, id));
    if (p.area) plan.edits.push_back(detail::moved(*p.area, dx, dy, 0, id));
    for (const Object* o : p.effects) plan.edits.push_back(detail::moved(*o, dx, dy, 0, -1));
    for (const Object* o : p.alone) plan.edits.push_back(detail::moved(*o, (o->flags & REGION_WHOLE_MAP) ? 0 : dx, (o->flags & REGION_WHOLE_MAP) ? 0 : dy, 0, id));
    for (const Object* o : p.shared)
        if (!(o->flags & REGION_WHOLE_MAP)) plan.edits.push_back(detail::made(*o, dx, dy, 0, id));
    const Box b = detail::map_box(*p.layer);
    detail::keep_held(plan, p, id, {b.l + dx, b.t + dy, b.r + dx, b.b + dy}, 0);
    return plan;
}

// The layer at another level (0-400): its tiles laid at it where they are on the map (as LEVEL - + and the flood do), its
// 750, generators and own regions as many levels up or down where they are on the screen (y with z, as region_level),
// a fog with its region; a region it shares, copied for it at the new level.
inline Plan plan_set_level(const Model& m, const std::vector<Object>& objects, int id, int level) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    if (level < 0 || level > 400) return detail::refused("a level is 0-400");
    const double by = level - p.layer->level;
    Plan plan;
    plan.ok = true, plan.id = id;
    for (const Object* o : p.tiles) {
        Edit e = detail::moved(*o, 0, 0, 0, id);
        e.object.z = level;
        plan.edits.push_back(e);
    }
    auto lifted = [by](Edit e) {
        if (e.object.fog_high > e.object.fog_low) e.object.fog_low += static_cast<int>(by), e.object.fog_high += static_cast<int>(by);
        return e;
    };
    if (p.area) plan.edits.push_back(lifted(detail::moved(*p.area, 0, by, by, id)));
    for (const Object* o : p.effects) plan.edits.push_back(detail::moved(*o, 0, by, by, -1));
    for (const Object* o : p.alone) plan.edits.push_back(lifted(detail::moved(*o, 0, by, by, id)));
    for (const Object* o : p.shared) plan.edits.push_back(lifted(detail::made(*o, 0, by, by, id)));
    detail::keep_held(plan, p, id, detail::map_box(*p.layer), by);
    return plan;
}

// The layer taken away: its tiles, 750, generators and the regions that are its own alone; a shared one stays for the others.
inline Plan plan_erase(const Model& m, const std::vector<Object>& objects, int id) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    Plan plan;
    plan.ok = true, plan.id = id;
    auto gone = [&plan](const Object* o) {
        Edit e;
        e.what = Edit::Remove;
        e.handle = o->handle;
        e.object = *o;
        plan.edits.push_back(e);
    };
    for (const Object* o : p.tiles) gone(o);
    if (p.area) gone(p.area);
    for (const Object* o : p.effects) gone(o);
    for (const Object* o : p.alone) gone(o);
    detail::keep_held(plan, p, id, {}, 0);
    return plan;
}

// A water copied (Ctrl+C, Ctrl+D): what a copy of it is made of, as it was then - so a copy is pasted (plan_paste) also
// after the original changed or went. Its tiles, 750, generators and its own regions (those it shares too and those a
// walker holds, for the copy's own; one over the whole map only when marked: unmarked, it is the copy's own by the rule
// already - its kind, its level), unmarked, their handles none.
struct Copy {
    int kind = -1, level = 0, tiles = 0;
    Box box;   // the original's on the screen
    std::vector<Object> objects;
    bool empty() const { return objects.empty(); }
};

inline Copy copy_of(const Model& m, const std::vector<Object>& objects, int id) {
    const detail::Parts p = detail::parts(m, objects, id);
    Copy c;
    if (!p.layer) return c;
    c.kind = p.layer->kind, c.level = p.layer->level, c.box = p.layer->box, c.tiles = static_cast<int>(p.tiles.size());
    auto take = [&c](const Object* o) {
        Object x = *o;
        x.handle = 0;
        x.mark = 0;
        c.objects.push_back(x);
    };
    for (const Object* o : p.tiles) take(o);
    if (p.area) take(p.area);
    for (const Object* o : p.effects) take(o);
    for (const std::vector<const Object*>* v : {&p.alone, &p.shared, &p.held})
        for (const Object* o : *v)
            if (!(o->flags & REGION_WHOLE_MAP) || o->mark) take(o);
    return c;
}

// A copy put dx, dy from where its original was, on the map, under a new id (above every id and mark in use), marked
// (its tiles, 750 and regions; the generators go with the water under them). A region over the whole map stays over it.
inline Plan plan_paste(const Model& m, const std::vector<Object>& objects, const Copy& copy, double dx, double dy) {
    if (copy.empty()) return detail::refused("nothing copied");
    int fresh = 0;
    for (const Layer& l : m.all()) fresh = (std::max)(fresh, l.id);
    for (const Object& o : objects) fresh = (std::max)(fresh, o.mark);
    ++fresh;
    Plan plan;
    plan.ok = true, plan.id = fresh;
    for (const Object& o : copy.objects) {
        const bool whole = is_region_vid(o.nvid) && (o.flags & REGION_WHOLE_MAP);
        plan.edits.push_back(detail::made(o, whole ? 0 : dx, whole ? 0 : dy, 0, is_effect(o.nvid) ? 0 : fresh));
    }
    return plan;
}

// A copy of the layer dx, dy away on the map (copy_of, plan_paste); the original stays as it is.
inline Plan plan_duplicate(const Model& m, const std::vector<Object>& objects, int id, double dx, double dy) {
    if (!m.get(id)) return detail::refused("no such water");
    return plan_paste(m, objects, copy_of(m, objects, id), dx, dy);
}

// The layer's own region given back to it: a splash region left away from it (Region::stray_of) put over its water's box
// on the map, marked its own. One a walker stands in stays as their walking area, its pairs cleared, and a new one of the
// water's own is made over its box instead.
inline Plan plan_take_back(const Model& m, const std::vector<Object>& objects, int id, uintptr_t region) {
    const Layer* l = m.get(id);
    const Object* o = nullptr;
    for (const Object& x : objects)
        if (x.handle == region) o = &x;
    if (!l || !o || !is_region_vid(o->nvid)) return detail::refused("no such water or region");
    Plan plan;
    plan.ok = true, plan.id = id;
    const std::unordered_map<uintptr_t, std::vector<int>> held = regions_held(objects);
    if (const auto h = o->mark ? held.end() : held.find(o->handle); h != held.end()) {
        detail::Parts p;
        p.held.push_back(o);
        p.walkers = h->second;
        detail::keep_held(plan, p, id, detail::map_box(*l), 0);
        return plan;
    }
    Edit e = detail::moved(*o, 0, 0, 0, id);
    e.object.w = l->box.r - l->box.l, e.object.h = l->box.b - l->box.t;
    e.object.x = (l->box.l + l->box.r) / 2, e.object.y = (l->box.t + l->box.b) / 2 + o->z;   // its rectangle over the water on the screen
    plan.edits.push_back(e);
    return plan;
}

// ---- the order the waters are drawn in: the higher water wins ----
//
// The engine draws a layer list from its last object to its first: of two tiles over one place the one earlier in the list
// is drawn last, on top - the older one, as the editor appends what it lays. Lava at 58 laid over a light water at 55 was
// drawn under it, the light water's pale blue over the lava (the test rig, 2026-12-17). `tiles`: one list's water tiles in
// its order. Each tile that meets one of another level (their boxes on the screen, each at its own level) is sorted among
// the slots of such tiles by level, the highest first, the order of equal levels kept; every other tile keeps its slot, so a
// map whose waters of different levels do not overlap keeps its order. Returns, for each of those slots in order, the index
// in `tiles` of the tile it gets - or nothing when the order is right already.
inline std::vector<std::pair<size_t, size_t>> draw_order(const std::vector<Object>& tiles) {
    const size_t n = tiles.size();
    std::vector<Box> box(n);
    std::vector<int> level(n);
    std::unordered_map<int64_t, std::vector<size_t>> grid;   // by 128 px of the screen
    auto key = [](int64_t a, int64_t b) { return (a << 32) ^ (b & 0xffffffff); };
    for (size_t k = 0; k < n; ++k) {
        level[k] = level_of(tiles[k].z);
        box[k] = tile_box(tiles[k].x, tiles[k].y, level[k]);
        for (int64_t j = static_cast<int64_t>(std::floor(box[k].t / 128)); j <= static_cast<int64_t>(std::floor((box[k].b - 0.001) / 128)); ++j)
            for (int64_t i = static_cast<int64_t>(std::floor(box[k].l / 128)); i <= static_cast<int64_t>(std::floor((box[k].r - 0.001) / 128)); ++i)
                grid[key(i, j)].push_back(k);
    }
    std::vector<char> moves(n, 0);
    for (const auto& g : grid)
        for (size_t a = 0; a < g.second.size(); ++a)
            for (size_t b = a + 1; b < g.second.size(); ++b) {
                const size_t p = g.second[a], q = g.second[b];
                if (level[p] != level[q] && box[p].meets(box[q])) moves[p] = moves[q] = 1;
            }
    std::vector<size_t> slots;
    for (size_t k = 0; k < n; ++k)
        if (moves[k]) slots.push_back(k);
    std::vector<size_t> order = slots;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return level[a] > level[b]; });
    if (order == slots) return {};
    std::vector<std::pair<size_t, size_t>> out;
    for (size_t k = 0; k < slots.size(); ++k) out.push_back({slots[k], order[k]});
    return out;
}

// ---- the squares a step of the waters leaves dry ----
//
// The map squares (a tile's 128 px around its middle, on the map) whose tile a step moved elsewhere or took away, less those
// a tile of any water covers after it - a tile laid again in its place (a level, a kind) leaves none. Judged by the ground's
// point on the map: the picture's depth there follows the cells afterwards (water_left_dry in the editor). Judged first by
// the screen at the water's level, the top 20 px of every square on ground 70 under a water at 50 were missed (the load
// then put their depth down as "an older version's levelling", 1039 px), and every PgUp counted the whole water as left -
// the band of picture the brush keeps over lowered cells went down step by step and the raised water showed it as two thin
// hooks (the test rig, 2026-12-17).
struct DryMap {
    std::unordered_map<int64_t, std::vector<Box>> left, wet;
    Box all;   // the left squares' extent on the map
    static int64_t key(int64_t i, int64_t j) { return (i << 32) ^ (j & 0xffffffff); }
    static void put(std::unordered_map<int64_t, std::vector<Box>>& to, const Box& b) {
        for (int64_t j = static_cast<int64_t>(std::floor(b.t / 128)); j <= static_cast<int64_t>(std::floor((b.b - 0.001) / 128)); ++j)
            for (int64_t i = static_cast<int64_t>(std::floor(b.l / 128)); i <= static_cast<int64_t>(std::floor((b.r - 0.001) / 128)); ++i)
                to[key(i, j)].push_back(b);
    }
    static bool in(const std::unordered_map<int64_t, std::vector<Box>>& of, double x, double y) {
        const auto it = of.find(key(static_cast<int64_t>(std::floor(x / 128)), static_cast<int64_t>(std::floor(y / 128))));
        if (it == of.end()) return false;
        for (const Box& b : it->second)
            if (b.contains(x, y)) return true;
        return false;
    }
    bool empty() const { return left.empty(); }
    bool has(double x, double y) const { return in(left, x, y) && !in(wet, x, y); }
};
inline Box map_square(double x, double y) { return {x - TILE / 2, y - TILE / 2, x + TILE / 2, y + TILE / 2}; }
inline DryMap left_dry(const std::vector<Object>& before, const Plan& plan, const Model& after) {
    DryMap d;
    std::unordered_map<uintptr_t, const Object*> by;
    for (const Object& o : before) by[o.handle] = &o;
    std::set<std::pair<double, double>> now;   // the tiles' middles after it
    for (const Layer& l : after.all())
        for (const Tile& t : l.tiles) now.insert({t.x, t.y});
    for (const Edit& e : plan.edits) {
        if (e.what != Edit::Move && e.what != Edit::Remove) continue;
        const auto it = by.find(e.handle);
        if (it == by.end() || it->second->walker || kind_index(it->second->nvid) < 0) continue;
        const Object& o = *it->second;
        if (e.what == Edit::Move && e.object.x == o.x && e.object.y == o.y) continue;
        if (now.count({o.x, o.y})) continue;   // laid again in its place (a level's step, a kind's)
        DryMap::put(d.left, map_square(o.x, o.y));
        d.all.add(map_square(o.x, o.y));
    }
    if (d.left.empty()) return d;
    for (const Layer& l : after.all())
        for (const Tile& t : l.tiles) DryMap::put(d.wet, map_square(t.x, t.y));
    return d;
}

// ---- the Water tool's brush on the model (delivery 3) ----
//
// A stroke begun on a water changed in the editor (marked) paints into that water: its level, its grid, its mark. Begun on
// an unmarked one, or on none, it is today's stroke, byte for byte (the kind's level, the missions' grid from 64): an old
// map the brush paints is the same as before. The target: of the waters at the press, the highest of the brush's kind - when
// it is marked; nullptr else (also when the highest of the kind there is unmarked: it is painted as before).
inline const Layer* brush_target(const Model& m, int kind, double sx, double sy) {
    for (const Layer* l : m.layers_at(sx, sy))
        if (!l->from_region && l->kind == kind) return l->touched ? l : nullptr;
    return nullptr;
}

// A water's cell (i, j) of its grid from ox, oy under a point of the screen at `level`, and the cells a brush of radius r at
// sx, sy reaches (its box's).
inline std::pair<int, int> cell_under(double sx, double sy, int level, double ox, double oy) {
    return {static_cast<int>(std::floor((sx - ox) / TILE)), static_cast<int>(std::floor((sy + level - oy) / TILE))};
}
inline Cells brush_cells(double sx, double sy, double r, int level, double ox, double oy) {
    const auto a = cell_under(sx - r, sy - r, level, ox, oy), b = cell_under(sx + r, sy + r, level, ox, oy);
    Cells out;
    for (int j = a.second; j <= b.second; ++j)
        for (int i = a.first; i <= b.first; ++i) out.push_back({i, j});
    return out;
}
// The distance from a point to a box (0 inside): whether a brush's dab reached a tile's square.
inline double box_distance(const Box& b, double x, double y) {
    const double nx = (std::max)(b.l, (std::min)(x, b.r)), ny = (std::max)(b.t, (std::min)(y, b.b));
    return std::hypot(x - nx, y - ny);
}

// ---- the level a new water gets (the Water tool's RECTANGLE, NEW) ----
//
// `above` over the highest ground whose place on the screen (a cell's middle, cy * 8 + 4 less its level) lies in the
// rectangle of the screen - the GRID's cells `cell(cx, cy)`, gw wide and `rows` down (the rows past the map's last too).
// A rectangle that holds no cell's middle - a 1 px one under the cursor or at the view's middle, a thin one, one past the
// map's bottom edge - takes the ground seen at its middle: of the column there, the cell whose place is nearest to it (the
// test rig, 2026-12-17: a 1 px box found no middle, so NEW was 0 + 2 on ground 70, and LEVEL + went 3, 4, 5). 0-400.
template <typename Cell> int new_water_level(const Box& rect, int gw, int rows, Cell cell, int above) {
    if (gw <= 0 || rows <= 0) return (std::max)(0, (std::min)(400, above));
    int high = 0;
    bool found = false;
    const int x0 = (std::max)(0, static_cast<int>(std::floor(rect.l / 8))), x1 = (std::min)(gw - 1, static_cast<int>(std::floor(rect.r / 8)));
    const int y0 = (std::max)(0, static_cast<int>(std::floor(rect.t / 8))), y1 = (std::min)(rows - 1, static_cast<int>(std::floor((rect.b + 400) / 8)));
    // each column from the front: a middle hidden by ground in front (whose places reach over it) is not seen there - it
    // is always lower than the cell hiding it, so a big rectangle's highest ground is the same; a thin one no longer takes
    // ground it does not show (a cell in front of y1 reaches no row over the rectangle's bottom: the ground is 0-400)
    for (int cx = x0; cx <= x1; ++cx) {
        double top = 1e30;   // the highest screen row the cells in front reach
        for (int cy = y1; cy >= y0; --cy) {
            const int g = cell(cx, cy), at = cy * 8 + 4 - g;
            if (at < top && at >= rect.t && at <= rect.b) high = (std::max)(high, g), found = true;
            top = (std::min)(top, static_cast<double>(cy * 8 - g));
        }
    }
    if (!found) {   // the ground seen at the middle: of its column, the front cell whose place holds it (a cell's 8 rows less
                    // its level: ground in front hides what is behind), else (past the map's edges) the nearest one's
        const double mx = (rect.l + rect.r) / 2, my = (rect.t + rect.b) / 2;
        const int cx = (std::max)(0, (std::min)(gw - 1, static_cast<int>(std::floor(mx / 8))));
        for (int cy = rows - 1; cy >= 0 && !found; --cy) {
            const int g = cell(cx, cy);
            if (cy * 8 - g <= my && my < cy * 8 + 8 - g) high = g, found = true;
        }
        double best = 0;
        for (int cy = 0; cy < rows && !found; ++cy) {
            const int g = cell(cx, cy);
            const double d = std::fabs(cy * 8 + 4 - g - my);
            if (cy == 0 || d <= best) best = d, high = g;
        }
    }
    return (std::max)(0, (std::min)(400, high + above));
}

// ---- SPLIT: the parts of a water whose seen water does not meet ----
//
// Lakes of one kind and level whose squares touch are one water (8-connected tiles), also when the water seen of them does
// not meet (two lakes dug near each other: their squares touch, their water does not). The parts: the layer's tiles
// (indices of Layer::tiles) joined where two touching tiles' seen water meets (`meets(a, b)`, the editor's reading of the
// ground along where they touch); a part none of whose tiles shows any water (`shows(a)`) goes to the part it touches
// with the most tiles (else the largest), so hidden tiles between two lakes join neither to the other. The largest first.
template <typename Meets, typename Shows> std::vector<std::vector<int>> parts_of(const Layer& l, Meets meets, Shows shows) {
    const int n = static_cast<int>(l.tiles.size());
    detail::Union u(static_cast<size_t>(n));
    std::vector<std::pair<int, int>> touching;
    std::unordered_map<int64_t, std::vector<int>> grid;   // by 256 px, its 9 around (as touching_groups)
    auto key = [](int64_t a, int64_t b) { return (a << 32) ^ (b & 0xffffffff); };
    for (int k = 0; k < n; ++k)
        grid[key(static_cast<int64_t>(std::floor(l.tiles[k].x / 256)), static_cast<int64_t>(std::floor(l.tiles[k].y / 256)))].push_back(k);
    for (int k = 0; k < n; ++k) {
        const int64_t bx = static_cast<int64_t>(std::floor(l.tiles[k].x / 256)), by = static_cast<int64_t>(std::floor(l.tiles[k].y / 256));
        for (int64_t dy = -1; dy <= 1; ++dy)
            for (int64_t dx = -1; dx <= 1; ++dx) {
                const auto it = grid.find(key(bx + dx, by + dy));
                if (it == grid.end()) continue;
                for (int o : it->second)
                    if (o > k && detail::touch(l.tiles[k].x, l.tiles[k].y, l.tiles[o].x, l.tiles[o].y)) {
                        touching.push_back({k, o});
                        if (meets(k, o)) u.join(k, o);
                    }
            }
    }
    std::map<int, std::vector<int>> groups;
    for (int k = 0; k < n; ++k) groups[u.find(k)].push_back(k);
    // a part with no water seen: into the part it touches with the most tiles, else the largest
    std::map<int, bool> seen;
    for (const auto& g : groups) {
        bool any = false;
        for (int k : g.second) any = any || shows(k);
        seen[g.first] = any;
    }
    int largest = -1;
    for (const auto& g : groups)
        if (seen[g.first] && (largest < 0 || g.second.size() > groups[largest].size())) largest = g.first;
    if (largest < 0) {   // no water of it seen at all: one part
        std::vector<int> all(static_cast<size_t>(n));
        for (int k = 0; k < n; ++k) all[static_cast<size_t>(k)] = k;
        return {all};
    }
    std::map<int, int> into;   // a part merged into another: where its tiles went
    auto root = [&](int r) {
        while (into.count(r)) r = into[r];
        return r;
    };
    // in passes: a hidden part joins a seen one it touches (also through hidden parts joined before); what is left at the end
    // goes to the largest
    for (bool last = false, moved = true; moved || !last;) {
        if (!moved) last = true;
        moved = false;
        for (auto& g : groups) {
            if (seen[g.first] || g.second.empty()) continue;
            int to = -1;
            for (const auto& t : touching) {
                const int a = root(u.find(t.first)), b = root(u.find(t.second));
                const int other = a == g.first ? b : b == g.first ? a : -1;
                if (other >= 0 && other != g.first && seen[other] && (to < 0 || groups[other].size() > groups[to].size())) to = other;
            }
            if (to < 0 && !last) continue;
            if (to < 0) to = largest;
            groups[to].insert(groups[to].end(), g.second.begin(), g.second.end());
            g.second.clear();
            into[g.first] = to;
            moved = true;
        }
        if (last) break;
    }
    std::vector<std::vector<int>> out;
    for (auto& g : groups)
        if (!g.second.empty()) {
            std::sort(g.second.begin(), g.second.end());
            out.push_back(g.second);
        }
    std::stable_sort(out.begin(), out.end(), [](const std::vector<int>& a, const std::vector<int>& b) { return a.size() > b.size(); });
    return out;
}

// The water split into its parts (parts_of), by marks only: the largest keeps its id, each other part gets a new one (above
// every id and mark in use); no tile moves. Its own regions stay the largest part's (marked; one a walker stands in kept as
// their area), each rectangle trimmed to that part's box - kept whole, a region over both lakes went on splashing the
// other lake's place after it was moved (the test rig, 2026-12-17) -; each other part gets a splash region of its own with
// the pairs of the first of them, its rectangle trimmed to its part's box the same way. A region over the whole map is
// left as it is (it splashes every part in play anyway). The generators go with the water under them, as always.
namespace detail {
// A region's rectangle on the map trimmed to a box on the map (the box itself when they do not meet).
inline void trim_to(Object& r, const Box& map) {
    Box a{r.x - r.w / 2, r.y - r.h / 2, r.x + r.w / 2, r.y + r.h / 2};
    Box b{(std::max)(a.l, map.l), (std::max)(a.t, map.t), (std::min)(a.r, map.r), (std::min)(a.b, map.b)};
    if (b.empty()) b = map;
    r.x = (b.l + b.r) / 2, r.y = (b.t + b.b) / 2, r.w = b.r - b.l, r.h = b.b - b.t;
}
}  // namespace detail

inline Plan plan_split(const Model& m, const std::vector<Object>& objects, int id, const std::vector<std::vector<int>>& parts) {
    const detail::Parts p = detail::parts(m, objects, id);
    if (!p.layer) return detail::refused("no such water");
    if (p.layer->from_region) return detail::refused("a region's water is one rectangle");
    if (parts.size() < 2) return detail::refused("its water seen is one");
    std::unordered_map<uintptr_t, const Object*> by;
    for (const Object& o : objects) by[o.handle] = &o;
    Plan plan;
    plan.ok = true, plan.id = id, plan.waters = static_cast<int>(parts.size());
    const Object* model_region = nullptr;   // the pairs the other parts' regions take
    for (const std::vector<const Object*>* v : {&p.alone, &p.held})
        for (const Object* o : *v)
            if (!model_region && o->splash && !(o->flags & REGION_WHOLE_MAP)) model_region = o;
    int fresh = detail::fresh_id(m, objects);
    for (size_t k = 0; k < parts.size(); ++k) {
        const int part_id = k == 0 ? id : fresh++;
        Box map;
        for (int t : parts[k]) {
            if (t < 0 || t >= static_cast<int>(p.layer->tiles.size())) continue;
            const auto it = by.find(p.layer->tiles[static_cast<size_t>(t)].handle);
            if (it == by.end()) continue;
            const Object& o = *it->second;
            map.add({o.x - TILE / 2, o.y - TILE / 2, o.x + TILE / 2, o.y + TILE / 2});
            if (o.mark == part_id) continue;
            Edit e;
            e.what = Edit::Mark;
            e.handle = o.handle;
            e.object = o;
            e.object.mark = part_id;
            plan.edits.push_back(e);
        }
        if (k == 0) {
            for (const Object* o : p.alone) {
                Edit e = detail::moved(*o, 0, 0, 0, id);
                if (!(o->flags & REGION_WHOLE_MAP)) detail::trim_to(e.object, map);
                plan.edits.push_back(e);
            }
            detail::keep_held(plan, p, id, map, 0);
        } else if (model_region) {
            Edit e = detail::made(*model_region, 0, 0, 0, part_id);
            detail::trim_to(e.object, map);   // a region's rectangle is on the map
            e.object.fog_low = e.object.fog_high = 0;
            e.object.fog_colour = 0;
            e.object.flags &= ~FOG_STRENGTH_BITS;
            e.object.mark = part_id;
            plan.edits.push_back(e);
        }
    }
    return plan;
}

// ---- a water held over a change of the model ----
//
// An id is a water's only until the model is read anew: an unmarked water's id is its place among the unmarked (the
// lowest ids no mark has), so a water erased frees its id for another (the test rig, 2026-12-17: Del on l16's lake 1 left
// lake 2 selected as "water 1", and a second Del would have taken it). So what outlives a change holds a water by objects
// of it, and a plan's water after it is named by the plan's mark alone.

// The water a plan left: the plan's id when the water under it carries the plan's mark (every plan but an erase marks its
// water), else 0 - an erase's id is another, unmarked water's after it.
inline int water_after(const Model& m, const Plan& p) {
    const Layer* l = p.ok ? m.get(p.id) : nullptr;
    return l && l->touched && l->id == p.id ? p.id : 0;
}

// A water held by up to four of its objects (its first, middle and last tile, its 750): the one it is resolved by is the
// first still in the model, so a tile taken by another tool does not lose it.
struct WaterRef {
    uintptr_t o[4] = {};
    bool empty() const { return !o[0]; }
};
inline WaterRef ref_of(const Model& m, int id) {
    WaterRef r;
    const Layer* l = m.get(id);
    if (!l) return r;
    int n = 0;
    if (l->from_region) r.o[n++] = l->region;
    if (!l->tiles.empty()) {
        r.o[n++] = l->tiles.front().handle;
        if (l->tiles.size() > 2) r.o[n++] = l->tiles[l->tiles.size() / 2].handle;
        if (l->tiles.size() > 1) r.o[n++] = l->tiles.back().handle;
    }
    return r;
}
// The water a reference holds now, 0 none (every object of it gone).
inline int water_of(const Model& m, const WaterRef& r) {
    for (uintptr_t h : r.o)
        if (h)
            if (const int id = m.layer_of(h)) return id;
    return 0;
}

// ---- wet: the one rule (the ground audit of 2026-12-17, F1, section 6a) ----
//
// A point of the screen is wet when a liquid tile's 128 px square at that tile's level covers it - what the game draws
// and what Check the track, REPAIR MAP and the depth's checks take (editor_edit.cpp liquid_over_map). A 750's area is no
// tile: its picture is the region's, drawn over ground that is never lowered for it.
inline bool wet_at(const Model& m, double sx, double sy) {
    for (const Layer* l : m.layers_at(sx, sy))
        if (!l->from_region) return true;
    return false;
}

// ---- the outline of a layer, for the editor's frame ----
//
// Its edges on the screen: of each cell with a tile, the sides whose neighbour has none - joined into runs along a row or
// a column -, and the four sides of each tile off its grid and of a 750's area. A lake's frame is its shape, not a box a
// tile.
struct Segment {
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
inline std::vector<Segment> outline(const Layer& l) {
    std::vector<Segment> out;
    const double top = l.oy - l.level;   // the grid's rows on the screen
    for (int pass = 0; pass < 2; ++pass) {   // 0: the horizontal sides (a row's top and bottom), 1: the vertical ones
        const int lines = pass == 0 ? l.ch : l.cw, along = pass == 0 ? l.cw : l.ch;
        for (int a = 0; a < lines; ++a)
            for (int side = 0; side < 2; ++side) {   // the top (left) side, the bottom (right) one
                int run = -1;
                for (int b = 0; b <= along; ++b) {
                    bool edge = false;
                    if (b < along) {
                        const int i = l.i0 + (pass == 0 ? b : a), j = l.j0 + (pass == 0 ? a : b);
                        const int ni = pass == 1 ? i + (side ? 1 : -1) : i, nj = pass == 0 ? j + (side ? 1 : -1) : j;
                        edge = l.cell(i, j) && !l.cell(ni, nj);
                    }
                    if (edge && run < 0) run = b;
                    if (!edge && run >= 0) {
                        const double fixed = pass == 0 ? top + TILE * (l.j0 + a + side) : l.ox + TILE * (l.i0 + a + side);
                        const double from = pass == 0 ? l.ox + TILE * (l.i0 + run) : top + TILE * (l.j0 + run);
                        const double to = pass == 0 ? l.ox + TILE * (l.i0 + b) : top + TILE * (l.j0 + b);
                        out.push_back(pass == 0 ? Segment{from, fixed, to, fixed} : Segment{fixed, from, fixed, to});
                        run = -1;
                    }
                }
            }
    }
    for (const Box& b : l.off) {
        out.push_back({b.l, b.t, b.r, b.t});
        out.push_back({b.l, b.b, b.r, b.b});
        out.push_back({b.l, b.t, b.l, b.b});
        out.push_back({b.r, b.t, b.r, b.b});
    }
    return out;
}

// The objects after a plan: moved and marked where it says, taken away, made (with handles from `next` on).
inline std::vector<Object> applied(const std::vector<Object>& objects, const Plan& plan, uintptr_t next) {
    std::unordered_map<uintptr_t, const Edit*> edit;
    for (const Edit& e : plan.edits)
        if (e.what != Edit::Create) edit[e.handle] = &e;
    std::vector<Object> out;
    for (const Object& o : objects) {
        const auto it = edit.find(o.handle);
        if (it == edit.end()) {
            out.push_back(o);
            continue;
        }
        const Edit& e = *it->second;
        if (e.what == Edit::Remove) continue;
        Object n = e.what == Edit::Mark ? o : e.object;
        if (e.what == Edit::Mark) n.mark = e.object.mark;
        n.handle = o.handle;
        out.push_back(n);
    }
    for (const Edit& e : plan.edits)
        if (e.what == Edit::Create) {
            Object n = e.object;
            n.handle = next++;
            out.push_back(n);
        }
    return out;
}

// ---- marks in a command list (an object's stack: Command = act, var1, var2, var3) ----

// The id of the first ACT_LAYER mark among `count` commands, 0 none.
inline int mark_in(const int* items, int count) {
    for (int i = 0; items && i < count; ++i)
        if (items[4 * i] == ACT_LAYER && items[4 * i + 3] == MAGIC) return items[4 * i + 1];
    return 0;
}
// Every ACT_LAYER mark taken out of the list, the other commands kept in their order (the engine pops from the top, so
// their order is what it runs); `count` lessened. Returns the id of the first mark taken, 0 none.
inline int take_marks(int* items, int& count) {
    int id = 0, kept = 0;
    for (int i = 0; items && i < count; ++i) {
        const int* c = items + 4 * i;
        if (c[0] == ACT_LAYER && c[3] == MAGIC) {
            if (!id) id = c[1];
            continue;
        }
        if (kept != i) std::copy(c, c + 4, items + 4 * kept);
        ++kept;
    }
    if (items) count = kept;
    return id;
}

// ---- the held level's model (water_layers.cpp) ----
//
// editor_edit.cpp keeps it in step: rebuild_held when a level is held (also back from Run the level) and after every
// step of the history - done, undone, redone - that made, took away or moved a tile, a generator or a region; forget_held
// when the level goes. Outside test mode a held level's rebuild writes one short line to LocoFix.log, nothing else does.
const Model& held();
bool held_built();                   // a model of the held level is read
// Each layer list's water tiles put in the reverse order among their own slots (the other objects keep theirs). Level_Save
// writes a list from its end and a load fills it in the file's order, so the map's file had the tiles turned round: the
// higher water drawn in front in the editor (draw_order) was behind after a load and in play. Called before the save and
// again after it (twice is none), the file holds them in the list's order. Allocates nothing, throws nothing.
void reverse_tiles_for_save() noexcept;
unsigned held_generation();           // one more at every read anew (a drawing kept of the model knows it is old)
// The level of a kind's water as editor_edit.cpp water_level_of reads it - the first unmarked tile of that VID in the
// world's order, else the first marked one, -1 none - from the objects the model was read of (once a read: no scan of the
// world each frame); -2 when no model is held.
int held_kind_level(int nvid);
// Whether a point of the screen is wet (wet_at) by the held model; true when none is held (nothing is known: as before).
// Only reads: the ground's relief asks it from its worker threads while the model stands still (no step is under way).
bool held_wet(double sx, double sy);
void rebuild_held(const char* why);   // why: "held", or the step ("a step", "undo", "redo")
void forget_held();
// The test step W<tag> (editor.cpp): the model read anew and written to LocoFix.log ("water dump <tag>: " a line, as
// tools/water_layers.py dump writes it), the invariants (check), whether the kept model was the fresh one, the time of a
// rebuild and of a million top_at, and the shadow check's counts.
void dump_held(const char* tag);
// The shadow check, in test mode once a model is built: the old helpers of editor_edit.cpp hand their answers here, a
// difference from the model's is counted and the first few written; nothing they return changes.
bool shadow_on();
void shadow_level_of(int nvid, int old);
void shadow_level_at(double x, double y, double ground, bool found, double level);
void shadow_squares(const std::map<int, int>& levels, const std::map<std::pair<int, int>, std::vector<int>>& kinds);
void shadow_in_square(int i, int j, const std::vector<int>& nvids, const std::vector<uintptr_t>& found);
int shadow_liquid(double sx, double sy, int old);   // returns `old`

// ---- carrying a plan out on the held level (water_layers.cpp) ----

// The objects of the map a plan changes or takes away (its Move, Remove and Mark edits), for the history's states before it
// is carried out. A Move of a tile is carried out as the tile laid again where the plan puts it (the old one taken away, a
// new one made, marked), as LEVEL - + lays a sheet's tiles: a tile moved with Object_MoveTo on the held level was drawn at
// its old level now and then for some seconds.
inline std::vector<uintptr_t> plan_touches(const Plan& plan) {
    std::vector<uintptr_t> out;
    for (const Edit& e : plan.edits)
        if (e.what != Edit::Create && e.handle && std::find(out.begin(), out.end(), e.handle) == out.end()) out.push_back(e.handle);
    return out;
}
// The editor's history for a plan: `touched` the objects before it, `run` carries it out and returns the objects it made;
// the history keeps both as one step (states before and after; undo and redo as for any step). editor_edit.cpp registers
// it (the stage 3 plan's patch proposal); until it does, a plan is carried out with no step of the history.
using History = std::function<bool(const char* what, const std::vector<uintptr_t>& touched, const std::function<std::vector<uintptr_t>()>& run)>;
void set_history(History history);
// Carries a plan out on the held level's objects through the engine's own calls - Object_MoveTo (an object and its link
// chain: a bubbles' ripples 337 go with it), World CreateObject, ACT_UNDO_REMOVE (its chain with it), the region's fields
// and Region_InitFog, the mark pushed into or taken out of the stack - as one step of the history when one is registered;
// the model read anew after it. False for a plan not ok or a level not held.
bool carry_out(const Plan& plan, const char* what);
// The water's mark of an object of the held level (its stack): read, put on (`id`) or taken away (0). The history's
// State keeps it (the proposal), so an undo puts the marks back too.
int object_mark(void* object);
void set_object_mark(void* object, int id);
// The objects the held model was read from (the plans' second argument).
const std::vector<Object>& held_objects();

}  // namespace water
