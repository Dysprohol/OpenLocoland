// Tests of src/LocoFix/water_layers.h, the waters' model, without the game: how tiles group into layers (touching,
// overlapping, on other grids, levels 1 apart, other kinds, marked ones), the 750 region's layer, the generators and
// regions over the layers, the index's answers against a plain scan (check()), hundreds of layers, an empty map, tiles
// past the frame, and a 4096 x 3072 map full with 50 layers: the time of a rebuild and of a million point queries.
// Built and run by tools\test_water_layers.py.
#include "../src/LocoFix/water_layers.h"
#include "../src/LocoFix/fog_strength.h"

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
    {   // a walker in a lake's own region (the stage 3 plan, section 3): the region is never taken over - it stays where it
        // is, unmarked, its pairs cleared, as the walker's area - and the water gets a region of its own, marked
        auto walker = [](int nvid, double x, double y) {
            Object w = tile(nvid, x, y, 30);
            w.walker = true;
            return w;
        };
        // a lake of 2 tiles at 30 (screen 0..256, -30..98), its own region over it and the shore round it (map 0..512, 0..256)
        const std::vector<Object> o = {cell(DARK, 0, 0, 30), cell(DARK, 1, 0, 30), region(751, 256, 128, 30, 512, 256, 0, 1),
                                       walker(72, 400, 100), walker(418, 100, 60)};
        const water::Model m = built(o, 2048, 2048);
        const water::Layer& l = m.all()[0];
        const uintptr_t area = o[2].handle;
        const auto held = water::regions_held(o);
        expect(held.size() == 1 && held.count(area) && held.at(area).size() == 2, "regions_held: the civilian and the fish in the lake's region");
        expect(m.own_regions(l.id).size() == 1, "... which is the lake's own by the rule");
        // moved: the region stays as their area, the lake has a new one over its box where it went
        const water::Plan mv = water::plan_move(m, o, l.id, 1024, 0);
        const std::vector<Object> o2 = replay(o, mv);
        const water::Model m2 = built(o2, 4096, 2048);
        const Object* kept = nullptr;
        const Object* own = nullptr;
        for (const Object& x : o2)
            if (x.nvid == 751) (x.handle == area ? kept : own) = &x;
        expect(mv.ok && mv.held == std::vector<int>({72, 418}), "move: the plan names the walkers held (a civilian and a fish)");
        expect(kept && kept->x == 256 && kept->y == 128 && kept->w == 512 && kept->splash == 0 && kept->mark == 0,
               "... their region stays where it was, unmarked, its pairs cleared");
        expect(own && own->mark == l.id && own->splash == 1 && own->x == 1024 + 128 && own->w == 256 && own->h == 128 && own->y == 64,
               "... the lake has a region of its own over its box where it went, marked, with the pairs");
        expect(m2.own_regions(l.id).size() == 1 && m2.own_regions(l.id)[0]->mark == l.id, "... and that one is its own");
        const auto held2 = water::regions_held(o2);
        expect(held2.size() == 1 && held2.count(area), "... the walkers still stand in their area (the marked one holds nobody)");
        checked(m2, o2, "a walker's region kept (move)");
        // a level up: the area stays, the new region at its level plus the change
        const water::Plan lv = water::plan_set_level(m, o, l.id, 40);
        bool lifted = false;
        for (const water::Edit& e : lv.edits) lifted = lifted || (e.what == water::Edit::Create && e.object.nvid == 751 && e.object.z == 40);
        expect(lv.ok && lv.held.size() == 2 && lifted, "set_level: the area stays, a region of its own at the new level");
        checked(built(replay(o, lv), 2048, 2048), replay(o, lv), "a walker's region kept (level)");
        // taken away: the area stays, pairs cleared; nothing new
        const std::vector<Object> o4 = replay(o, water::plan_erase(m, o, l.id));
        bool stays = false;
        int regions = 0;
        for (const Object& x : o4)
            if (x.nvid == 751) ++regions, stays = x.handle == area && x.splash == 0;
        expect(regions == 1 && stays, "erase: the area stays without its pairs, no region made");
        // nobody in it: taken with the water as before
        const std::vector<Object> free = {cell(DARK, 0, 0, 30), cell(DARK, 1, 0, 30), region(751, 256, 128, 30, 512, 256, 0, 1), walker(72, 900, 900)};
        const water::Model mf = built(free, 2048, 2048);
        const water::Plan fm = water::plan_move(mf, free, mf.all()[0].id, 128, 0);
        bool taken = false;
        for (const water::Edit& e : fm.edits) taken = taken || (e.handle == free[2].handle && e.what == water::Edit::Move && e.object.mark == mf.all()[0].id);
        expect(fm.held.empty() && taken, "a walker elsewhere: the region taken with the water, marked");
        // a marked region in front of an unmarked one: the walker is the unmarked one's (water_regions.cpp's rule)
        std::vector<Object> two = {region(751, 100, 100, 0, 300, 300, 0, 0), region(751, 100, 100, 0, 100, 100, 0, 1), walker(72, 100, 100)};
        two[1].mark = 3;
        const auto h2 = water::regions_held(two);
        expect(h2.size() == 1 && h2.count(two[0].handle), "a marked water's region before a walking area: the area holds");
    }
    {   // copied, then the original taken away: the copy is pasted as it was
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), region(751, 128, 104, 40, 256, 128, 0, 1), tile(504, 64, 64, 41)};
        const water::Model m = built(o, 2048, 2048);
        const int id = m.all()[0].id;
        const water::Copy copy = water::copy_of(m, o, id);
        expect(copy.objects.size() == 4 && copy.tiles == 2 && copy.level == 40, "copy_of: 2 tiles, its region and its circles");
        const std::vector<Object> gone = replay(o, water::plan_erase(m, o, id));
        const water::Model mg = built(gone, 2048, 2048);
        const water::Plan p = water::plan_paste(mg, gone, copy, 512, 256);
        const std::vector<Object> back = replay(gone, p);
        const water::Model mb = built(back, 2048, 2048);
        const water::Layer* l = mb.get(p.id);
        expect(p.ok && l && l->tiles.size() == 2 && l->touched && l->effects.size() == 1 && mb.own_regions(p.id).size() == 1 &&
                   l->tiles[0].x == 64 + 512 && l->tiles[0].y == 64 + 256,
               "plan_paste: after the original went, a marked water of 2 tiles with its circles and region where it was put");
        checked(mb, back, "paste");
        expect(!water::plan_paste(mg, gone, water::Copy(), 0, 0).ok, "nothing copied: refused");
    }
    {   // RECTANGLE: a new water over cells, cells added, cells taken away; THE WHOLE MAP's region; KIND; FOG
        std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), region(752, 128, 105, 41, 256, 128, 0, 1)};
        const water::Model m = built(o, 4096, 4096);
        // a new dark water of 2 x 2 at 30 far from it: marked, with its own 751 over its box
        const water::Plan cp = water::plan_create(m, o, 1, 30, {{10, 10}, {11, 10}, {10, 11}, {11, 11}}, 0, 0, false);
        const std::vector<Object> o2 = replay(o, cp);
        const water::Model m2 = built(o2, 4096, 4096);
        const water::Layer* n = m2.get(cp.id);
        expect(cp.ok && cp.tiles == 4 && n && n->tiles.size() == 4 && n->level == 30 && n->touched && n->nvid() == DARK &&
                   m2.own_regions(cp.id).size() == 1 && m2.own_regions(cp.id)[0]->nvid == 751 && m2.own_regions(cp.id)[0]->splash == 1,
               "plan_create: a marked water of 4 tiles at 30 with its own 751 over its box");
        expect(n && m2.own_regions(cp.id)[0]->screen().meets(n->box) && m2.all().size() == 2, "... the region over it on the screen, the other water as it was");
        const water::Plan whole = water::plan_create(m, o, 4, 5, {{3, 3}}, 0, 0, true);
        bool flagged = false;
        for (const water::Edit& e : whole.edits) flagged = flagged || (e.object.nvid == 751 && (e.object.flags & water::REGION_WHOLE_MAP) && e.object.splash == 2);
        expect(whole.ok && flagged, "plan_create over the whole map: lava with a small region flagged over the whole map");
        checked(m2, o2, "create");
        // two cells added to the light lake: one water of 4, marked, its region grown over them
        const int id = m.all()[0].id;
        const water::Plan ap = water::plan_add_cells(m, o, id, {{2, 0}, {3, 0}});
        const std::vector<Object> o3 = replay(o, ap);
        const water::Model m3 = built(o3, 4096, 4096);
        const water::Layer* a = m3.get(id);
        const water::Region* grown = a && !a->own_regions.empty() ? &m3.regions()[a->own_regions[0]] : nullptr;
        expect(ap.ok && a && a->tiles.size() == 4 && a->touched && m3.all().size() == 1 && grown && grown->w == 512 && grown->mark == id,
               "plan_add_cells: 2 cells on its grid at its level, the water marked, its region grown to 512 px");
        checked(m3, o3, "add cells");
        // cells taken away: the middle of a 4 x 1 lake - it stays one water, cut in two, marked
        const water::Plan rp = water::plan_remove_cells(m3, o3, -1, water::cell_box(0, 0, 1, 0, 40));
        const std::vector<Object> o4 = replay(o3, rp);
        const water::Model m4 = built(o4, 4096, 4096);
        expect(rp.ok && rp.tiles == 1 && rp.waters == 1 && m4.all().size() == 1 && m4.get(id) && m4.get(id)->tiles.size() == 3,
               "plan_remove_cells: one square taken, the water cut in two stays one");
        checked(m4, o4, "remove cells");
        const water::Plan all = water::plan_remove_cells(m, o, -1, {-1000, -1000, 5000, 5000});
        const std::vector<Object> o5 = replay(o, all);
        expect(all.ok && all.tiles == 2 && built(o5, 4096, 4096).all().empty() && built(o5, 4096, 4096).regions().empty(),
               "... every square of it: the water and its own region gone");
        expect(!water::plan_remove_cells(m, o, 4, {-1000, -1000, 5000, 5000}).ok, "... of another kind: nothing taken");
        // KIND: the light lake made lava - its tiles, its circles, its region's pairs
        std::vector<Object> k = o;
        k.push_back(tile(504, 64, 64, 41));
        k.push_back(tile(510, 192, 64, 41));
        const water::Model mk = built(k, 4096, 4096);
        const water::Plan kp = water::plan_convert(mk, k, id, 4);
        const std::vector<Object> k2 = replay(k, kp);
        const water::Model mk2 = built(k2, 4096, 4096);
        const water::Layer* lava = mk2.get(id);
        int fountains = 0, bubbles = 0;
        for (const Object& x : k2) fountains += x.nvid == 441, bubbles += x.nvid == 206;
        expect(kp.ok && lava && lava->nvid() == LAVA && lava->tiles.size() == 2 && lava->effects.size() == 2 && fountains == 1 && bubbles == 1 &&
                   mk2.own_regions(id).size() == 1 && mk2.own_regions(id)[0]->splash == 2,
               "plan_convert: light water made lava - tiles, a fountain and bubbles for its circles, the region's pairs lava's");
        expect(!water::plan_convert(mk, k, id, 0).ok, "... to its own kind: refused");
        checked(mk2, k2, "convert");
        // TEAR OFF (changes.md 546): a water's own squares only, by the rectangle and by the tiles the cursor went over
        {
            std::vector<Object> two = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), cell(LIGHT, 2, 0, 40), cell(LIGHT, 0, 1, 50)};
            const water::Model mt = built(two, 4096, 4096);
            const water::Layer* low = mt.top_at(64, 64 - 40);
            const water::Layer* high = mt.top_at(64, 192 - 50);
            const int lid = low ? low->id : 0, hid = high ? high->id : 0;
            const water::Box both{0, -100, 400, 400};
            const water::Plan any = water::plan_remove_cells(mt, two, 0, both);
            const water::Plan only = water::plan_remove_cells(mt, two, 0, both, lid);
            expect(any.ok && any.waters == 2 && only.ok && only.waters == 1 && only.tiles == 3,
                   "plan_remove_cells with `only`: the rectangle takes that water's tiles alone, the other water's stay");
            const water::Plan tp = water::plan_remove_tiles(mt, two, lid, {low->tiles[1].handle});
            const std::vector<Object> t2 = replay(two, tp);
            const water::Model mt2 = built(t2, 4096, 4096);
            expect(tp.ok && tp.tiles == 1 && mt2.get(lid) && mt2.get(lid)->tiles.size() == 2 && mt2.get(lid)->touched && mt2.get(hid) &&
                       mt2.get(hid)->tiles.size() == 1,
                   "plan_remove_tiles: the middle tile torn off, the water stays one of 2 (marked), the other water as it was");
            checked(mt2, t2, "tear off");
            expect(!water::plan_remove_tiles(mt, two, lid, {high->tiles[0].handle}).ok, "... another water's tile: nothing torn");
        }
        // TO TILES (changes.md 546): a 750 at level 84 over 256 x 128 px - 2 tiles of light water at its level from its
        // corner, marked under its id; the 750 a 752 of its rectangle with its fog, marked its own, with the light water's pairs
        {
            std::vector<Object> r = {region(750, 1100, 225, 84, 256, 128, 2, 0, 60, 90)};
            const water::Model mr = built(r, 2048, 2048);
            const int rid = mr.all()[0].id;
            const water::ToTiles tt = water::region_tiles(mr, rid, 2048, 2048);
            const water::Plan rp2 = water::plan_region_to_tiles(mr, r, rid, 2048, 2048);
            const std::vector<Object> r2 = replay(r, rp2);
            const water::Model mr2 = built(r2, 2048, 2048);
            const water::Layer* w = mr2.get(rid);
            bool at = w && w->tiles.size() == 2;
            if (at) at = std::fabs(w->tiles[0].x - 1036) < 0.01 && std::fabs(w->tiles[1].x - 1164) < 0.01 && std::fabs(w->tiles[0].y - 225) < 0.01;
            expect(rp2.ok && tt.laid == 2 && tt.other_water == 0 && tt.off_frame == 0 && w && !w->from_region && w->level == 84 &&
                       w->nvid() == LIGHT && w->touched && at,
                   "plan_region_to_tiles: 2 light-water tiles at 84 from the 750's corner, marked under its id");
            const std::vector<const water::Region*> own = mr2.own_regions(rid);
            expect(own.size() == 1 && own[0]->nvid == 752 && own[0]->w == 256 && own[0]->h == 128 && own[0]->fog_low == 60 && own[0]->fog_high == 90 &&
                       (own[0]->flags & 2u) && own[0]->splash == 1 && own[0]->mark == rid,
                   "... the 750 a 752 of its rectangle with its fog and flags, its own, with the light water's pairs");
            expect(water::fog_of(mr2, rid).high == 90, "... the water's fog is the same");
            int regions750 = 0;
            for (const Object& x : r2) regions750 += x.nvid == 750;
            expect(regions750 == 0 && mr2.all().size() == 1, "... no 750 left, one water");
            checked(mr2, r2, "to tiles");
            expect(!water::plan_region_to_tiles(mr2, r2, rid, 2048, 2048).ok, "... a water of tiles: refused");
            // its picture's width begun: 300 px draws 3 tiles; one square another water's (skipped, counted); one past the frame
            std::vector<Object> s = {region(750, 214, 300, 40, 300, 128, 0, 1), tile(DARK, 256, 300, 30)};   // tiles from x 64: 128, 256, 384
            const water::Model ms = built(s, 300, 2048);
            const int sid = ms.top_at(100, 300 - 40) ? ms.top_at(100, 300 - 40)->id : 0;
            const water::ToTiles ts = water::region_tiles(ms, sid, 300, 2048);
            expect(ts.laid == 1 && ts.other_water == 1 && ts.off_frame == 1, "region_tiles: 3 squares - 1 laid, 1 another water's, 1 off the frame");
            // a 750 a creature stands in: its 752 stays their walking area, unmarked and without pairs; the water a region of its own
            std::vector<Object> c = {region(750, 1100, 225, 84, 256, 128, 0, 0)};
            Object fish = tile(418, 1100, 225, 80);
            fish.walker = true;
            c.push_back(fish);
            const water::Model mc = built(c, 2048, 2048);
            const int cid = mc.all()[0].id;
            const water::Plan cp2 = water::plan_region_to_tiles(mc, c, cid, 2048, 2048);
            const std::vector<Object> c2 = replay(c, cp2);
            const water::Model mc2 = built(c2, 2048, 2048);
            int kept = 0, own_new = 0;
            for (const Object& x : c2)
                if (x.nvid == 752) (x.mark ? own_new : kept) += 1;
            expect(cp2.ok && cp2.held.size() == 1 && kept == 1 && own_new == 1 && mc2.get(cid) && mc2.get(cid)->tiles.size() == 2,
                   "... a 750 a fish stands in: kept as its walking area (a 752 unmarked), the water's own region made over its tiles");
            checked(mc2, c2, "to tiles, held");
        }
        // FOG: UNDER WATER on the lake - on its own region; then none
        const water::Plan fp = water::plan_set_fog(m, o, id, {5, 35, 0xff006478u, false});
        const std::vector<Object> f2 = replay(o, fp);
        const water::Model mf = built(f2, 4096, 4096);
        const water::Fog got = water::fog_of(mf, id);
        expect(fp.ok && got.low == 5 && got.high == 35 && got.colour == 0xff006478u && mf.get(id)->touched && mf.regions().size() == 1,
               "plan_set_fog: the fog on its own region, the water marked");
        const water::Plan np = water::plan_set_fog(mf, f2, id, water::Fog());
        expect(np.ok && water::fog_of(built(replay(f2, np), 4096, 4096), id).none(), "... none: the fog gone");
        {   // changes.md 572: every value 0 .. 100 its own code and back, 100 no bits (every map before; a fog set back to
            // 100 saves as before), the other bits of the flags kept, every other code (101..255: 101..200 the unreleased
            // builds' 101..200 %) read as 100, the drawn percent never falling as the value rises and at each ten DRAWN
            bool fine = fog_strength::code_of_value(100) == 0 && fog_strength::with(0x0bu, fog_strength::code_of_value(100)) == 0x0bu &&
                        fog_strength::value(0) == 100 && fog_strength::drawn_percent(0) == 100.0;
            double last = -1;
            bool seen[256] = {};
            for (int v = fog_strength::MIN; v <= fog_strength::MAX; ++v) {
                const int c = fog_strength::code_of_value(v);
                const uint32_t f = fog_strength::with(0xffff000bu, c);
                fine = fine && c >= 0 && c <= 0xff && !seen[c] && fog_strength::value_of_code(c) == v && fog_strength::value(f) == v &&
                       (f & ~fog_strength::MASK) == 0xffff000bu && fog_strength::drawn_of_value(v) >= last;
                seen[c] = true;
                last = fog_strength::drawn_of_value(v);
                if (v % 10 == 0) fine = fine && fog_strength::drawn_of_value(v) == fog_strength::DRAWN[v / 10];
            }
            for (int c = 0; c <= 0xff; ++c) fine = fine && (seen[c] || fog_strength::value_of_code(c) == 100);
            fine = fine && fog_strength::code_of_value(-5) == fog_strength::code_of_value(0) &&
                   fog_strength::code_of_value(250) == 0 && fog_strength::code_of_value(101) == 0;
            for (int c = 101; c <= 200; ++c) fine = fine && fog_strength::value_of_code(c) == 100 && fog_strength::drawn_percent(fog_strength::with(0u, c)) == 100.0;
            expect(fine && fog_strength::DRAWN[0] == 0 && fog_strength::DRAWN[10] == 100 && fog_strength::MASK == water::FOG_STRENGTH_BITS,
                   "fog strength: every value 0 .. 100 to its code and back, 100 no bits, 101..255 read as 100, the drawing never falling, the tens DRAWN");
        }
        {   // changes.md 572: a strength (the panel's 37) kept by the fog, cleared with it
            water::Fog strong{5, 35, 0xff006478u, false};
            strong.strength = fog_strength::code_of_value(37);
            const std::vector<Object> s2 = replay(o, water::plan_set_fog(m, o, id, strong));
            const water::Model ms = built(s2, 4096, 4096);
            const water::Plan sn = water::plan_set_fog(ms, s2, id, water::Fog());
            bool left = false;
            for (const Object& x : replay(s2, sn)) left |= (x.nvid >= 750 && x.nvid <= 752 && (x.flags & water::FOG_STRENGTH_BITS));
            expect(water::fog_of(ms, id).strength == fog_strength::code_of_value(37) && sn.ok && !left, "... its strength kept with the fog, and cleared when it goes");
            // two regions of its own with pairs, each a fog at 37 %: one fog kept, the other's taken - its strength too
            const uint32_t at37 = fog_strength::with(0u, fog_strength::code_of_value(37));
            const std::vector<Object> two = {cell(LIGHT, 0, 0, 20), cell(LIGHT, 1, 0, 20), region(751, 64, 64, 20, 128, 128, at37, 1, 0, 30),
                                             region(751, 192, 64, 20, 128, 128, at37, 1, 0, 30)};
            const water::Model mt = built(two, 4096, 4096);
            const water::Plan tp = water::plan_set_fog(mt, two, mt.all()[0].id, strong);
            int fogs = 0, stale = 0;
            for (const Object& x : replay(two, tp))
                if (x.nvid == 751) fogs += x.fog_high > x.fog_low, stale += x.fog_high <= x.fog_low && (x.flags & water::FOG_STRENGTH_BITS);
            expect(tp.ok && fogs == 1 && stale == 0, "... a second fog of its own taken away: no strength left on that region");
        }
        // a water without its own region: a 751 made for the fog
        const std::vector<Object> bare = {cell(SWAMP, 0, 0, 20)};
        const water::Model mb = built(bare, 4096, 4096);
        const water::Plan bp = water::plan_set_fog(mb, bare, mb.all()[0].id, {0, 30, 0xff966400u, true});
        const std::vector<Object> b2 = replay(bare, bp);
        const water::Model mb2 = built(b2, 4096, 4096);
        expect(bp.ok && mb2.regions().size() == 1 && mb2.regions()[0].nvid == 751 && (mb2.regions()[0].flags & 2u) &&
                   water::fog_of(mb2, mb.all()[0].id).high == 30,
               "... with no region of its own: a 751 over its box made for it, darkening");
        const water::Plan bn = water::plan_set_fog(mb2, b2, mb.all()[0].id, water::Fog());
        expect(built(replay(b2, bn), 4096, 4096).regions().empty(), "... its fog taken away: that region with it");
    }
    {   // the higher water wins: lava at 58 laid after a light water at 55 over the same square (the test rig, brush_24)
        const std::vector<Object> t = {cell(LIGHT, 0, 0, 55), cell(LIGHT, 5, 0, 55), cell(LAVA, 0, 0, 58), cell(LAVA, 9, 0, 58)};
        const auto d = water::draw_order(t);
        expect(d.size() == 2 && d[0] == std::make_pair(size_t(0), size_t(2)) && d[1] == std::make_pair(size_t(2), size_t(0)),
               "draw_order: the lava over the light water goes before it in the list (drawn last, on top); the others keep their slots");
        expect(water::draw_order({t[2], t[1], t[0], t[3]}).empty(), "... in that order already: nothing");
        expect(water::draw_order({cell(LIGHT, 0, 0, 55), cell(DARK, 0, 0, 55)}).empty(), "... two kinds at one level: the order kept");
        expect(water::draw_order({cell(LIGHT, 0, 0, 55), cell(LAVA, 3, 0, 58)}).empty(), "... not over each other: the order kept");
        // a tile 40 px off the grid at 55 meets the lava's square at 58 in part (the moved lake of the test rig)
        const auto m = water::draw_order({tile(LIGHT, 104, 64, 55, 1), cell(LAVA, 1, 0, 58)});
        expect(m.size() == 2 && m[0].second == 1, "... a moved lake's tile meeting the lava's in part: the lava first");
    }
    {   // the squares a step leaves dry: judged on the map, a level's step none (the test rig's hooks and 1039 px)
        const std::vector<Object> o = {cell(LIGHT, 2, 2, 50), cell(LIGHT, 3, 2, 50), cell(LIGHT, 4, 2, 50)};
        const water::Model m = built(o, 2048, 1536);
        const int id = m.all()[0].id;
        const water::Plan mv = water::plan_move(m, o, id, 40, 0);
        const water::DryMap d = water::left_dry(o, mv, built(replay(o, mv), 2048, 1536));
        expect(!d.empty() && d.has(256 + 10, 300) && d.has(256 + 39, 260) && !d.has(256 + 41, 300) && !d.has(600, 300),
               "left_dry: a lake moved 40 px right leaves only the 40 px strip at its left");
        expect(d.has(256 + 20, 256 + 5), "... the top of a square too (on the map: its top 20 px were missed on the screen at level 50)");
        const water::Plan up = water::plan_set_level(m, o, id, 55);
        expect(water::left_dry(o, up, built(replay(o, up), 2048, 1536)).empty(), "... a level's step: no square left dry");
        const water::Plan down = water::plan_move(m, o, id, 0, 182);
        const water::DryMap dd = water::left_dry(o, down, built(replay(o, down), 2048, 1536));
        expect(dd.has(300, 260) && dd.has(300, 383) && !dd.has(300, 440) && !dd.has(100, 300), "... dragged 182 px down: the squares above its new place");
        const water::Plan gone = water::plan_erase(m, o, id);
        const water::DryMap dg = water::left_dry(o, gone, built(replay(o, gone), 2048, 1536));
        expect(dg.has(256, 256) && dg.has(639, 383) && !dg.has(640, 300), "... erased: all of its squares");
    }
    {   // the brush's target and cells: a marked water moved off the missions' grid, an unmarked one beside it
        std::vector<Object> o = {cell(DARK, 0, 0, 30), cell(DARK, 1, 0, 30), cell(DARK, 8, 0, 50), cell(LIGHT, 8, 0, 60)};
        const water::Model m0 = built(o, 4096, 4096);
        const int lake = m0.top_at(64, 64 - 30)->id;
        // the first lake moved 40 px right and 10 down: marked, its grid from 40, 10
        const water::Plan mv = water::plan_move(m0, o, lake, 40, 10);
        const std::vector<Object> o2 = replay(o, mv);
        const water::Model m = built(o2, 4096, 4096);
        const water::Layer* t = water::brush_target(m, 1, 40 + 64, 10 + 64 - 30);
        expect(t && t->id == lake && t->level == 30 && t->ox == 40 && t->oy == 10, "brush_target: the moved lake, marked - its level 30, its grid from 40,10");
        expect(!water::brush_target(m, 1, 8 * 128 + 64, 64 - 50), "... on an unmarked dark water: none (painted as before)");
        expect(!water::brush_target(m, 1, 8 * 128 + 64, 64 - 60 + 5) && !water::brush_target(m, 1, 3000, 3000), "... under the light water on top there, or on dry ground: none");
        expect(!water::brush_target(m, 0, 40 + 64, 10 + 64 - 30), "... of another kind than the brush's: none");
        const auto c = water::cell_under(40 + 128 + 5, 10 + 5 - 30, 30, 40, 10);
        expect(c.first == 1 && c.second == 0, "cell_under: the cell of the lake's own grid");
        const water::Cells cs = water::brush_cells(40 + 128, 10 + 64 - 30, 20, 30, 40, 10);
        expect(cs.size() == 2 && cs[0] == std::make_pair(0, 0) && cs[1] == std::make_pair(1, 0), "brush_cells: a brush on the edge of two cells reaches both");
        expect(water::box_distance({0, 0, 10, 10}, 5, 5) == 0 && water::box_distance({0, 0, 10, 10}, 13, 14) == 5, "box_distance");
    }
    {   // NEW's level: ground 70 everywhere (128 x 146 cells: 96 rows and 50 past the last), a hill of 120 at cells 60-63, 40-43
        const int gw = 128, rows = 146;
        auto ground = [](int cx, int cy) { return cx >= 60 && cx <= 63 && cy >= 40 && cy <= 43 ? 120 : 70; };
        expect(water::new_water_level({500, 300, 501, 301}, gw, rows, ground, 2) == 72,
               "new_water_level: a 1 px box (no cell's middle in it) - the ground seen there, 72 on ground 70 (was 2)");
        expect(water::new_water_level({100, 300, 900, 302}, gw, rows, ground, 2) == 72, "... a thin box: 72");
        expect(water::new_water_level({500, rows * 8.0 + 300, 501, rows * 8.0 + 301}, gw, rows, ground, 2) == 72,
               "... a box past the map's bottom edge: the last row's ground, 72");
        expect(water::new_water_level({0, 0, 1024, 700}, gw, rows, ground, 2) == 122, "... a box over the hill: over the hill, 122");
        expect(water::new_water_level({490, 205, 491, 206}, gw, rows, ground, 2) == 122, "... a 1 px box on the hill's face: the hill's ground, 122");
    }
    {   // SPLIT: two lakes whose squares touch at a corner and whose water does not meet; a hidden tile between two lakes
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 30), cell(LIGHT, 1, 0, 30), cell(LIGHT, 2, 1, 30), cell(LIGHT, 3, 1, 30),
                                       region(752, 256, 128, 31, 512, 256, 0, 1)};
        const water::Model m = built(o, 4096, 4096);
        const water::Layer& l = m.all()[0];
        expect(m.all().size() == 1 && l.tiles.size() == 4, "two lakes whose squares touch at a corner: one water");
        // tiles by y then x: 0 (0,0), 1 (1,0), 2 (2,1), 3 (3,1); the water meets within each lake, not across the corner
        auto lake = [&](int k) { return l.tiles[static_cast<size_t>(k)].y < 128 ? 0 : 1; };
        const auto parts = water::parts_of(l, [&](int a, int b) { return lake(a) == lake(b); }, [](int) { return true; });
        expect(parts.size() == 2 && parts[0].size() == 2 && parts[1].size() == 2, "parts_of: two parts of 2");
        const water::Plan sp = water::plan_split(m, o, l.id, parts);
        const std::vector<Object> o2 = replay(o, sp);
        const water::Model m2 = built(o2, 4096, 4096);
        int moved = 0;
        for (const water::Edit& e : sp.edits) moved += e.what == water::Edit::Move && water::kind_index(e.object.nvid) >= 0;
        expect(sp.ok && moved == 0 && m2.all().size() == 2 && m2.all()[0].touched && m2.all()[1].touched && m2.get(l.id) && m2.get(l.id)->tiles.size() == 2,
               "plan_split: two waters by marks alone, no tile laid again, the largest keeps its id");
        expect(m2.own_regions(m2.all()[0].id).size() == 1 && m2.own_regions(m2.all()[1].id).size() == 1, "... each with a splash region of its own");
        {   // each region trimmed to its part: the old 512 x 256 over both lakes is now 256 x 128 over the first
            const water::Region* r0 = m2.own_regions(l.id)[0];
            const water::Layer* other = m2.all()[0].id == l.id ? &m2.all()[1] : &m2.all()[0];
            const water::Region* r1 = m2.own_regions(other->id)[0];
            expect(r0->w == 256 && r0->h == 128 && r0->x == 128 && r1->w == 256 && r1->h == 128 && r1->x == 384 && r1->y == 192,
                   "... each region trimmed to its part's box (the old one spanned both lakes)");
        }
        checked(m2, o2, "split");
        expect(!water::plan_split(m, o, l.id, {parts[0]}).ok, "... one part: refused");
        // a hidden tile between: joins the lake it touches with more tiles, never both into one
        const std::vector<Object> h = {cell(DARK, 0, 0, 30), cell(DARK, 1, 0, 30), cell(DARK, 2, 0, 30), cell(DARK, 3, 0, 30), cell(DARK, 4, 0, 30)};
        const water::Model mh = built(h, 4096, 4096);
        const auto hp = water::parts_of(mh.all()[0], [](int a, int b) { return (a <= 1 && b <= 1) || (a >= 3 && b >= 3); }, [](int k) { return k != 2; });
        expect(hp.size() == 2 && hp[0].size() + hp[1].size() == 5, "a hidden tile between two lakes: two parts still, the hidden one in one of them");
        const auto none = water::parts_of(mh.all()[0], [](int, int) { return false; }, [](int) { return false; });
        expect(none.size() == 1 && none[0].size() == 5, "no water seen at all: one part");
    }
    {   // a water held over a change of the model (the test rig, 2026-12-17: l16's lake 1 marked and erased, lake 2 then "water 1")
        const std::vector<Object> o = {cell(LIGHT, 2, 2, 16), cell(LIGHT, 3, 2, 16), cell(LIGHT, 12, 12, 16), cell(LIGHT, 13, 12, 16)};
        const water::Model m = built(o, 4096, 4096);
        const water::WaterRef second = water::ref_of(m, 2);
        const water::Plan lv = water::plan_set_level(m, o, 1, 20);   // lake 1 marked: its id 1 kept
        const std::vector<Object> o2 = replay(o, lv);
        const water::Model m2 = built(o2, 4096, 4096);
        expect(water::water_after(m2, lv) == 1 && water::water_of(m2, second) == 2, "a level: the plan's water by its mark, the other by its tiles");
        const water::Plan er = water::plan_erase(m2, o2, 1);
        const std::vector<Object> o3 = replay(o2, er);
        const water::Model m3 = built(o3, 4096, 4096);
        expect(m3.get(er.id) && m3.get(er.id)->tiles[0].x == 64 + 128 * 12, "an erase frees its id: lake 2 is 'water 1' now");
        expect(water::water_after(m3, er) == 0, "... so after an erase no water is the plan's");
        expect(water::water_of(m3, second) == 1 && m3.get(water::water_of(m3, second))->tiles[0].x == 64 + 128 * 12,
               "... and lake 2, held by its tiles, is found under its new id");
        expect(water::water_of(m3, water::ref_of(m2, 1)) == 0, "... lake 1, held by its tiles, is none");
    }
    {   // wet: inside a tile's square at its level (an off-grid tile's own square too), not a 750's area, not between squares
        const std::vector<Object> o = {cell(DARK, 6, 4, 50), cell(SWAMP, 6, 3, 54), tile(LAVA, 1000, 1000, 40),
                                       region(750, 300, 300, 20, 256, 256, 0, 0)};
        const water::Model m = built(o, 2048, 2048);
        expect(water::wet_at(m, 800, 4 * 128 - 50) && water::wet_at(m, 800, 5 * 128 - 50 - 1) && !water::wet_at(m, 800, 4 * 128 - 50 - 1),
               "wet_at: the dark square's rows at its level, not the row over it");
        // the swamp square at 54 ends at screen row 4 * 128 - 54 = 458, the dark one begins at 462: rows 458-461 are dry
        // (the audit's seed 43)
        expect(!water::wet_at(m, 800, 459) && !water::wet_at(m, 800, 461) && water::wet_at(m, 800, 457), "... the rows between two squares of two levels dry");
        expect(water::wet_at(m, 1000, 1000 - 40) && !water::wet_at(m, 300, 280), "... an off-grid tile's square wet, a 750's area not");
    }
    {   // the outline: an L of 3 tiles has 6 sides, 8 tiles long; a tile off the grid its own 4
        const std::vector<Object> o = {cell(LIGHT, 0, 0, 40), cell(LIGHT, 1, 0, 40), cell(LIGHT, 0, 1, 40), tile(LIGHT, 1000, 1000, 40)};
        const water::Model m = built(o, 2048, 2048);
        const water::Layer* l = m.get(1);
        const water::Layer* far = m.get(2);
        const std::vector<water::Segment> s = l ? water::outline(*l) : std::vector<water::Segment>();
        double length = 0;
        bool on_tiles = true;
        for (const water::Segment& g : s) {
            length += std::fabs(g.x1 - g.x0) + std::fabs(g.y1 - g.y0);
            on_tiles = on_tiles && g.x0 >= 0 && g.x1 <= 256 && g.y0 >= -40 && g.y1 <= 216;
        }
        expect(s.size() == 6 && length == 8 * 128 && on_tiles, "outline: an L of 3 tiles - 6 sides, 8 tiles long, on the screen at its level");
        expect(far && water::outline(*far).size() == 4, "... a tile alone: its 4 sides");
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
        // what the editor does a press of a key or a drop: a plan of one water of 896 tiles, its outline (once a change)
        t0 = std::chrono::steady_clock::now();
        const water::Plan mv = water::plan_move(m, o, 25, 128, 0);
        const double move = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        const water::Plan lv = water::plan_set_level(m, o, 25, 100);
        const double level = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        const water::Copy cp = water::copy_of(m, o, 25);
        const double copy = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        const std::vector<water::Segment> edge = water::outline(*m.get(25));
        const double frame = ms_since(t0);
        t0 = std::chrono::steady_clock::now();
        const water::Layer* picked = nullptr;
        for (int k = 0; k < 1000; ++k) picked = m.layers_at(at[k].first, at[k].second).empty() ? picked : m.top_at(at[k].first, at[k].second);
        const double pick = ms_since(t0);
        std::printf("     water 25 (%u tiles): plan_move %.1f ms (%u edits), plan_set_level %.1f ms, copy_of %.1f ms, outline %.2f ms (%u sides), "
                    "1000 clicks (layers_at + top_at) %.2f ms\n",
                    static_cast<unsigned>(m.get(25)->tiles.size()), move, static_cast<unsigned>(mv.edits.size()), level, copy, frame,
                    static_cast<unsigned>(edge.size()), pick);
        expect(mv.ok && lv.ok && !cp.empty() && picked && move < 100 && level < 100 && copy < 100 && frame < 20,
               "... a plan of a water on it under 100 ms, its outline under 20 ms");
    }

    std::printf(failures ? "FAILED: %d\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
