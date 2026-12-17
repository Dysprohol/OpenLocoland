// Tests of src/LocoFix/water_layers.h, the waters' model, without the game: how tiles group into layers (touching,
// overlapping, on other grids, levels 1 apart, other kinds, marked ones), the 750 region's layer, the generators and
// regions over the layers, the index's answers against a plain scan (check()), hundreds of layers, an empty map, tiles
// past the frame, and a 4096 x 3072 map full with 50 layers: the time of a rebuild and of a million point queries.
// Built and run by tools\test_water_layers.py.
#include "../src/LocoFix/water_layers.h"

#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

using water::Object;

uintptr_t g_next = 1;

Object tile(int nvid, double x, double y, double z, int mark = 0) {
    Object o;
    o.handle = g_next++;
    o.nvid = nvid;
    o.x = x, o.y = y, o.z = z;
    o.mark = mark;
    return o;
}
// a tile on the missions' grid, cell i, j
Object cell(int nvid, int i, int j, double z, int mark = 0) { return tile(nvid, 64.0 + 128 * i, 64.0 + 128 * j, z, mark); }

Object region(int nvid, double x, double y, double z, double w, double h, uint32_t flags, int splash, int low = 0, int high = 0) {
    Object o = tile(nvid, x, y, z);
    o.w = w, o.h = h, o.flags = flags, o.splash = splash, o.fog_low = low, o.fog_high = high;
    return o;
}

water::Model built(const std::vector<Object>& objects, double w = 1024, double h = 768) {
    water::Model m;
    m.rebuild(objects, w, h);
    return m;
}

bool checked(const water::Model& m, const std::vector<Object>& objects, const char* what) {
    const water::Check c = m.check(objects);
    if (!c.ok()) std::printf("%s", c.text.c_str());
    char line[200];
    std::snprintf(line, sizeof line, "%s: the invariants hold (%d points against the plain scan)", what, c.points);
    expect(c.ok(), line);
    return c.ok();
}

double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace

int main() {
    const int LIGHT = 204, DARK = 199, SWAMP = 205, LAVA = 293;

    {   // an empty map
        const std::vector<Object> none;
        const water::Model m = built(none);
        expect(m.all().empty() && !m.top_at(100, 100) && m.layers_in(0, 0, 1024, 768).empty() && m.level_shown_at(10, 10, 0) == -1,
               "an empty map: no layer, nothing anywhere");
        checked(m, none, "an empty map");
    }
    {   // touching side by side, at a corner, a square apart
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), cell(LIGHT, 2, 1, 40), cell(LIGHT, 5, 1, 40)};
        const water::Model m = built(o);
        expect(m.all().size() == 2, "side by side and at a corner one layer, a square apart another");
        expect(m.all()[0].tiles.size() == 3 && m.all()[1].tiles.size() == 1, "... of 3 tiles and of 1");
        const water::Layer* l = m.top_at(64, 64 - 40);
        expect(l && l->level == 40 && l->nvid() == LIGHT, "top_at on a tile's middle (drawn its level higher)");
        expect(!m.top_at(64, 64 - 40 + 64) && m.top_at(64, 64 - 40 + 63.9), "its square drawn its level higher: from its top down 128 px");
        expect(m.level_shown_at(64, 24, 30) == 40 && m.level_shown_at(64, 24, 45) == -1, "level_shown_at: over the ground 30, not over 45");
        checked(m, o, "touching");
    }
    {   // overlapping by half, and touching from another grid
        const std::vector<Object> o = {cell(DARK, 0, 0, 60), tile(DARK, 64 + 64, 64, 60), tile(DARK, 64 + 64 + 100, 64 + 22, 60), cell(DARK, 4, 0, 60)};
        const water::Model m = built(o);
        expect(m.all().size() == 2, "overlapping and on another grid but touching: one layer (the 4th square apart: another)");
        const water::Layer& a = m.all()[0];
        expect(a.tiles.size() == 3 && a.off_grid == 2 && a.ox == 0 && a.oy == 0, "... its grid the one most of its tiles are on, 2 off it");
        expect(m.stats().off_grid == 2, "... counted off the grid");
        checked(m, o, "overlapping and other grids");
    }
    {   // a tie of grids: the lower origin
        const std::vector<Object> o = {cell(DARK, 0, 0, 60), tile(DARK, 64 + 100, 64, 60)};
        const water::Model m = built(o);
        expect(m.all().size() == 1 && m.all()[0].ox == 0 && m.all()[0].off_grid == 1, "two tiles on two grids: one layer on the lower origin");
        checked(m, o, "two grids");
    }
    {   // levels 1 apart, other kinds: never one layer; the higher on top, on an equal level the newer
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 41), cell(SWAMP, 2, 0, 41), cell(LAVA, 0, 0, 40)};
        const water::Model m = built(o);
        expect(m.all().size() == 4, "levels 1 apart and other kinds touching: 4 layers");
        const water::Layer* top = m.top_at(64, 24);
        expect(top && top->nvid() == LAVA, "two kinds over one square at one level: the newer (higher id) on top");
        expect(m.layers_at(64, 24).size() == 2, "... both cover it");
        const auto in = m.layers_in(0, -100, 400, 200);
        expect(in.size() == 4 && in[0]->level == 41 && in.back()->level == 40, "layers_in: all four, the highest first");
        expect(m.layers_in(0, 300, 400, 400).empty(), "layers_in: none under them");
        checked(m, o, "levels and kinds");
    }
    {   // marked tiles: their own layer whatever touches them; a mark of another level: a conflict, kept apart
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 40, 7), cell(LIGHT, 6, 0, 40, 7), cell(LIGHT, 1, 0, 40), cell(LIGHT, 3, 3, 30, 7),
                                       cell(DARK, 9, 9, 50, 3)};
        const water::Model m = built(o);
        const water::Layer* seven = m.get(7);
        expect(seven && seven->tiles.size() == 2 && seven->touched, "two tiles marked 7 far apart: layer 7");
        expect(m.get(3) && m.get(3)->nvid() == DARK, "a mark keeps its id (3)");
        expect(m.all().size() == 4 && m.stats().mark_conflicts == 1, "the unmarked one touching it apart; the 7 at level 30 a conflict");
        const water::Layer* plain = m.top_at(64 + 128, 24);
        expect(plain && plain->id == 1 && !plain->touched, "... the unmarked one numbered with the lowest id no mark has");
        checked(m, o, "marks");
    }
    {   // a 750 region, generators, splash regions (a whole map's shared, a rectangle's only where it reaches), a fog
        std::vector<Object> o = {region(750, 1000, 800, 40, 400, 300, 0, 0, 5, 35), cell(LIGHT, 0, 0, 20), cell(LAVA, 3, 0, 14)};
        o.push_back(region(751, 1235, 1553, 41, 32, 32, 8, 1));        // whole map, water
        o.push_back(region(751, 64 + 3 * 128, 64, 17, 128, 128, 0, 2));  // over the lava
        o.push_back(region(751, 3000, 3000, 17, 64, 64, 0, 2));         // lava's, over no lava
        o.push_back(tile(504, 1000, 800, 42));   // over the 750's water
        o.push_back(tile(504, 64, 64, 21));      // over the light water's tile
        o.push_back(tile(441, 64 + 3 * 128, 64, 6));   // a lava fountain 8 under its lava
        o.push_back(tile(206, 64, 64, 21));      // a swamp's bubbles over light water: still that water's
        o.push_back(tile(504, 2000, 2000, 50));  // over no water
        const water::Model m = built(o, 2048, 2048);
        expect(m.all().size() == 3 && m.stats().region_layers == 1, "a 750 region is a layer of its own");
        const water::Layer* lake = m.top_at(1000, 800 - 40);
        expect(lake && lake->from_region && lake->level == 40 && lake->nvid() == LIGHT, "... light water at its level over its area");
        expect(lake && lake->effects.size() == 1, "... the circles over it its own");
        expect(m.stats().effects == 5 && m.stats().loose_effects == 1, "5 generators, 1 over no water");
        const water::Layer* small = m.top_at(64, 64 - 20);
        expect(small && small->effects.size() == 2, "the light water's tile: its circles and the bubbles over it");
        const water::Layer* lava = m.top_at(64 + 3 * 128, 64 - 14);
        expect(lava && lava->effects.size() == 1 && m.splash_in_play(lava->id).size() == 1,
               "the lava: its fountain, its rectangle's splash region in play");
        expect(lava && m.own_regions(lava->id).empty(), "... which is not its own in the editor (3 levels over it, as l12's)");
        int shared = -1;
        for (size_t r = 0; r < m.regions().size(); ++r)
            if (m.regions()[r].whole_map()) shared = static_cast<int>(r);
        expect(shared >= 0 && m.regions()[shared].play.size() == 2, "the whole map's water splashes in play: shared by both waters, not the lava");
        expect(shared >= 0 && m.regions()[shared].own.size() == 1 && lake && m.regions()[shared].own[0] == lake->id,
               "... and in the editor the own region of the water within 2 levels only");
        expect(lake && lake->fogs.size() == 1 && m.regions()[lake->fogs[0]].fog(), "the 750's mist is its own fog");
        expect(m.stats().loose_regions == 1, "the lava's region over no lava: over no water");
        checked(m, o, "regions and generators");
    }
    {   // l17's: two 751s at 45 over dark water at 63 - its splashes in play, no water's own in the editor; one at 64 is
        const std::vector<Object> o = {cell(DARK, 2, 2, 63), cell(DARK, 3, 2, 63), region(751, 64 + 256, 64 + 256, 45, 300, 300, 0, 1),
                                       region(751, 64 + 384, 64 + 256, 64, 64, 64, 0, 1), region(751, 3000, 3000, 64, 64, 64, 0, 1)};
        const water::Model m = built(o, 4096, 4096);
        const water::Layer& l = m.all()[0];
        expect(m.splash_in_play(l.id).size() == 2 && m.own_regions(l.id).size() == 1 && m.own_regions(l.id)[0]->z == 64,
               "a region 18 under the water splashes it in play, the one a level over it on its tiles is its own");
        expect(m.stats().loose_regions == 1, "... the one far away at that level neither");
        checked(m, o, "in play and own");
    }
    {   // hundreds of layers
        std::vector<Object> o;
        for (int j = 0; j < 20; ++j)
            for (int i = 0; i < 15; ++i) o.push_back(cell(water::KINDS[(i + j) % water::KIND_COUNT].nvid, 2 * i, 2 * j, 10 + (i * 7 + j) % 30));
        const water::Model m = built(o, 4096, 6144);
        expect(m.all().size() == 300, "300 tiles a square apart: 300 layers");
        checked(m, o, "300 layers");
    }
    {   // past the frame: left of it, over it, under it with the band
        const std::vector<Object> o = {cell(LIGHT, -3, 2, 30), cell(LIGHT, 2, -2, 30), cell(DARK, 4, 8, 10), cell(DARK, 4, 9, 10)};
        const water::Model m = built(o, 1024, 1024);
        expect(m.top_at(64 - 3 * 128, 64 + 256 - 30) && m.top_at(64 + 256, 64 - 256 - 30) && m.top_at(64 + 512, 64 + 9 * 128 - 10),
               "tiles past the frame: in the index");
        checked(m, o, "past the frame");
    }

    // ---- the operations' plans, carried out with applied() and read again ----
    // a lake of 3 light-water tiles at 40 with its own region (a 751 at 41 over it) and two circles; another lake of the
    // kind and level 2 squares right of it; a whole-map region at 41 the own of both
    auto lakes = [&] {
        std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), cell(LIGHT, 0, 1, 40), cell(LIGHT, 4, 0, 40)};
        o.push_back(region(751, 128, 128 + 41, 41, 256, 256, 0, 1));    // over the first lake on the screen
        o.push_back(region(752, 2000, 2000, 41, 32, 32, 8, 1));         // the whole map's
        o.push_back(tile(504, 64, 64, 41));
        o.push_back(tile(510, 192, 64, 41));
        return o;
    };
    auto first = [](const water::Model& m) { return m.top_at(64, 64 - 40); };
    auto replay = [](const std::vector<Object>& o, const water::Plan& p) { return water::applied(o, p, 100000); };
    {
        const std::vector<Object> o = lakes();
        const water::Model m = built(o, 2048, 2048);
        const water::Layer* a = first(m);
        expect(a && a->tiles.size() == 3 && m.own_regions(a->id).size() == 2 && a->effects.size() == 2, "a lake with its region, the whole map's and its circles");
        const int id = a ? a->id : 0;
        // moved right next to the other lake: marked, it stays apart from it
        const water::Plan mv = water::plan_move(m, o, id, 256, 0);
        const std::vector<Object> o2 = replay(o, mv);
        const water::Model m2 = built(o2, 2048, 2048);
        const water::Layer* b = m2.get(id);
        expect(mv.ok && b && b->tiles.size() == 3 && b->touched && b->effects.size() == 2 && m2.all().size() == 2,
               "move: the lake under its id, marked, with its circles, apart from the lake it now touches");
        expect(b && m2.own_regions(id).size() == 2 && m2.regions()[b->own_regions[0]].mark == id, "move: its region went with it, marked its own");
        expect(!m2.top_at(64, 64 - 40), "move: nothing left where it was");
        checked(m2, o2, "move");
        // a level up: its tiles at 50, its region and circles a level up on the screen where they were; the whole map's
        // region, shared, stays for the other lake and is copied for this one
        const water::Plan lv = water::plan_set_level(m, o, id, 50);
        const std::vector<Object> o3 = replay(o, lv);
        const water::Model m3 = built(o3, 2048, 2048);
        const water::Layer* c = m3.get(id);
        const water::Layer* other = m3.top_at(64 + 4 * 128, 64 - 40);
        expect(lv.ok && c && c->level == 50 && c->effects.size() == 2 && m3.own_regions(id).size() == 2,
               "set_level: at 50 with its circles and its two regions (the shared one copied)");
        expect(other && other->level == 40 && m3.own_regions(other->id).size() == 1, "set_level: the other lake keeps the whole map's region");
        expect(!water::plan_set_level(m, o, id, 401).ok, "set_level: not over 400");
        checked(m3, o3, "set level");
        // taken away: its tiles, circles and own region; the shared one stays
        const std::vector<Object> o4 = replay(o, water::plan_erase(m, o, id));
        const water::Model m4 = built(o4, 2048, 2048);
        expect(m4.all().size() == 1 && m4.stats().effects == 0 && m4.regions().size() == 1 && m4.regions()[0].whole_map(),
               "erase: the lake, its circles and its own region gone, the shared region kept");
        checked(m4, o4, "erase");
        // a copy 1024 down: a new id above every one in use, marked, with circles and regions of its own
        const water::Plan dp = water::plan_duplicate(m, o, id, 0, 1024);
        const std::vector<Object> o5 = replay(o, dp);
        const water::Model m5 = built(o5, 2048, 2048);
        const water::Layer* d = m5.get(dp.id);
        expect(dp.ok && d && dp.id > id && d->tiles.size() == 3 && d->effects.size() == 2 && m5.own_regions(dp.id).size() == 2 && m5.get(id),
               "duplicate: a marked copy with its circles and regions, the original as it was");
        checked(m5, o5, "duplicate");
        // the copy moved onto the original: two layers on one place, the newer on top
        const water::Model m6 = built(replay(o5, water::plan_move(m5, o5, dp.id, 0, -1024)), 2048, 2048);
        const water::Layer* t6 = m6.top_at(64, 64 - 40);
        expect(t6 && t6->id == dp.id && m6.layers_at(64, 64 - 40).size() == 2, "a copy over its original: two layers, the newer on top");
        expect(!water::plan_move(m, o, 999, 1, 1).ok, "a plan for no such water: refused");
    }
    {   // a generator's linked part (bubbles 206 -> ripples 337, made by the engine, never saved): no map object - left out
        // of the model and of every plan; the engine moves it with its parent and takes it away and back with it
        std::vector<Object> o = {cell(SWAMP, 0, 0, 30), cell(SWAMP, 1, 0, 30), tile(206, 64, 64, 31)};
        Object child = tile(337, 64, 64, 31);
        child.uplink = o.back().handle;
        o.push_back(child);
        const water::Model m = built(o);
        const water::Layer& l = m.all()[0];
        expect(m.stats().effects == 1 && l.effects.size() == 1 && !m.layer_of(child.handle),
               "a linked part (337 on a 206): not counted, in no layer");
        bool touched = false;
        for (const water::Plan& p : {water::plan_move(m, o, l.id, 128, 0), water::plan_erase(m, o, l.id), water::plan_duplicate(m, o, l.id, 0, 512)})
            for (const water::Edit& e : p.edits) touched = touched || e.handle == child.handle || e.object.nvid == 337;
        expect(!touched, "... no plan moves, takes or copies it (its parent's chain does)");
        checked(m, o, "linked parts");
    }
    {   // the marks in a stack: read; taken out at a level's load in play, the other commands kept in their order
        const int MAGIC_T = 0x67726154;   // target_mark.h's "Targ" on act 173: not a water's
        std::vector<int> stack = {33, 1, 2, 3, water::ACT_LAYER, 7, 0, water::MAGIC, 173, 1, 0, MAGIC_T, water::ACT_LAYER, 9, 0, water::MAGIC, 40, 0, 3000, 0,
                                  water::ACT_LAYER, 5, 0, 12345};
        int count = static_cast<int>(stack.size() / 4);
        expect(water::mark_in(stack.data(), count) == 7, "a stack's mark: the first one's id");
        const int id = water::take_marks(stack.data(), count);
        const std::vector<int> left(stack.begin(), stack.begin() + 4 * count);
        expect(id == 7 && count == 4 && left == std::vector<int>({33, 1, 2, 3, 173, 1, 0, MAGIC_T, 40, 0, 3000, 0, water::ACT_LAYER, 5, 0, 12345}),
               "taken out: both marks, the move, the target's mark, the wait and a 174 of another magic kept in their order");
        int none = 0;
        expect(water::take_marks(nullptr, none) == 0 && water::mark_in(stack.data(), count) == 0, "a stack without marks: nothing");
    }
    {   // the region a walker is in: layer 7 from the last back, the first region holding the point - a water's left out
        std::vector<water::RegionSeen> seven(6);
        auto region = [](float x, float y, float w, float h, bool skip) {
            water::RegionSeen r;
            r.present = r.region = true;
            r.x = x, r.y = y, r.w = w, r.h = h, r.skip = skip;
            return r;
        };
        seven[0] = region(100, 100, 300, 300, false);   // a walking area, -50..250
        seven[1].present = true;                        // a decal: no region
        seven[3] = region(150, 150, 100, 100, true);    // a lake's own region over it, later in the list
        seven[5] = region(1000, 1000, 50, 50, false);
        auto at = [&seven](int i) { return seven[i]; };
        expect(water::region_index_at(6, at, 150, 150) == 0, "a water's region left out: the walking area under it holds");
        seven[3].skip = false;
        expect(water::region_index_at(6, at, 150, 150) == 3, "... the same region not a water's: the later one, as the engine takes it");
        expect(water::region_index_at(6, at, 200, 200) == 3 && water::region_index_at(6, at, 200.5f, 150) == 0, "the rectangle's edges in");
        expect(water::region_index_at(6, at, 500, 500) == -1 && water::region_index_at(0, at, 150, 150) == -1, "none: free");
    }
    {   // what a plan touches: the objects it moves, takes away or marks, once each; not what it makes
        water::Plan p;
        p.ok = true;
        water::Edit e;
        e.what = water::Edit::Move, e.handle = 5;
        p.edits.push_back(e);
        e.what = water::Edit::Mark;
        p.edits.push_back(e);
        e.what = water::Edit::Remove, e.handle = 6;
        p.edits.push_back(e);
        e.what = water::Edit::Create, e.handle = 0;
        p.edits.push_back(e);
        expect(water::plan_touches(p) == std::vector<uintptr_t>({5, 6}), "plan_touches: 5 and 6, each once, nothing made");
    }
    {   // a lake's region dragged off it (as before stage 3): no water's own, offered back to the nearest
        std::vector<Object> o = {cell(DARK, 0, 0, 30), cell(DARK, 1, 0, 30), region(751, 1500, 1500, 31, 200, 200, 0, 1)};
        const water::Model m = built(o, 2048, 2048);
        const water::Layer& l = m.all()[0];
        expect(m.own_regions(l.id).empty() && m.regions()[0].stray_of == l.id, "a region dragged off its lake: none's own, its lake's to offer back");
        const water::Plan back = water::plan_take_back(m, o, l.id, m.regions()[0].handle);
        const water::Model m2 = built(replay(o, back), 2048, 2048);
        expect(back.ok && m2.own_regions(l.id).size() == 1 && m2.regions()[0].stray_of == 0, "taken back: over its water, marked its own");
        // a marked region is its layer's own wherever it stands
        std::vector<Object> marked = replay(o, back);
        for (Object& x : marked)
            if (x.nvid == 751) x.x += 1000;
        const water::Model m3 = built(marked, 4096, 4096);
        expect(m3.own_regions(l.id).size() == 1, "a marked region far from its lake: still its own");
    }

    {   // 4096 x 3072 full with 50 layers (and the rows under its bottom edge): the time
        std::vector<Object> o;
        const int qw = 4096 / 128, qh = 3072 / 128 + 4;
        for (int k = 0; k < 50; ++k)
            for (int j = 0; j < qh; ++j)
                for (int i = 0; i < qw; ++i) o.push_back(cell(water::KINDS[k % water::KIND_COUNT].nvid, i, j, 10 + k));
        for (int k = 0; k < 500; ++k) o.push_back(tile(504, 64.0 + (k * 97) % 4096, 64.0 + (k * 61) % 3072, 11 + k % 50));
        water::Model m;
        auto t0 = std::chrono::steady_clock::now();
        const int rounds = 5;
        for (int r = 0; r < rounds; ++r) m.rebuild(o, 4096, 3072);
        const double rebuild = ms_since(t0) / rounds;
        expect(m.all().size() == 50, "4096 x 3072 full with 50 layers: 50");
        std::mt19937 rng(7);
        std::uniform_real_distribution<double> rx(-600, 4700), ry(-600, 3700);
        std::vector<std::pair<double, double>> at(1000000);
        for (auto& p : at) p = {rx(rng), ry(rng)};
        long long sum = 0;
        t0 = std::chrono::steady_clock::now();
        for (const auto& p : at)
            if (const water::Layer* l = m.top_at(p.first, p.second)) sum += l->id;
        const double top = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        size_t all = 0;
        for (size_t n = 0; n < 100000; ++n) all += m.layers_at(at[n].first, at[n].second).size();
        const double every = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        const water::Check c = m.check(o, 4000);
        const double check = ms_since(t0);
        if (!c.ok()) std::printf("%s", c.text.c_str());
        std::printf("     %d tiles: a rebuild %.1f ms; a million top_at %.1f ms (%.0f ns each, sum %lld); 100,000 layers_at %.1f ms (%u layers); "
                    "check %.0f ms (%d points)\n",
                    m.stats().tiles, rebuild, top, top * 1e6 / 1e6, sum, every, static_cast<unsigned>(all), check, c.points);
        expect(c.ok(), "... the invariants hold");
        expect(rebuild < 500 && top < 1000, "... a rebuild under 500 ms, a million point queries under a second");
    }

    std::printf(failures ? "FAILED: %d\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
