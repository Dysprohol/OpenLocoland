// The targets of WIN CONDITIONS' DESTROY THE TARGETS and DEFEND THE TARGETS (editor_mission_panel.cpp; editor-mission.md
// "The targets").
//
// A target is an object of the map marked by a command of its own stack, saved with the map as mirrored.cpp's mark is:
// {ACT_TARGET 173, kind, 0, MAGIC} - kind 1 to destroy, 2 to defend. So the mark goes with the object wherever the
// editor moves it, is saved and loaded with it, and goes with it when it is deleted: the editor's delete only flags an
// object as removed and its undo takes the flag away, the stack untouched (the history's state of an object keeps the
// mark too, editor_edit.cpp, for an undo that makes it anew). A copy does not carry it - the editor's copy, paste and
// duplicate give the new object its state field by field, and the mark is none of them.
//
// In play the script finds its targets by their type and place (editor_mission.cpp writes them when the map is saved),
// so the marks are taken out of the stacks as the level is loaded to be played: the engine never sees the command (it
// would log an act it does not have and drop it).
//
// In the held editor each target has a small mark at its foot, just over the square left of its health bar (a car's
// activity point): a red crosshair to destroy, a small blue shield to defend. In play the player sees the same at each
// target of a condition the map's script has, while it stands - the crosshair with the object's bars (the key I or
// the cursor), the shield always. Drawn over the scene (the held editor: editor_edit.cpp's DrawScene_editor; in play:
// after the scene's layer 9, the units and their bars), pulsing by the real clock. A ring of dots round the foot was
// tried first: a train's targets ran into one red chain and the maintainer wanted something quieter (2026-12-11). Only
// drawn: nothing here is read by the simulation.
#include "target_mark.h"
#include "army_roles.h"
#include "patch.h"
#include "local_army.h"
#include "editor_text.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <windows.h>

std::unordered_map<std::string, std::string> map_script_defines(const char* map);   // red_lights.cpp
bool editor_mode_on();      // editor.cpp
bool editor_level_held();   // editor.cpp: the editor holds the level (not Run the level)
void edit_message_line(const std::string& text);   // editor_edit.cpp: a line of the status line

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom
constexpr uintptr_t FILL_RECT = 0x412cd0;             // Graphics_FillRect (thiscall: left, top, right, bottom, colour)
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_COMMANDS = 0x58;
constexpr uint32_t REMOVED = 0x100;   // the editor's delete (editor_edit.cpp)
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10, W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48;
constexpr int LAYERS = 16;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_MAX_HP = 0x28;
constexpr int CLASS_DECAL = 8;
constexpr size_t G_VIEW = 0x220;   // Graphics' view rectangle: left, right, top, bottom (floats)
// The crosshair: a plus of 5 x 5 px without its middle, the size of a car's activity point, with a dark edge (7 x 7);
// the shield 5 x 6 px, round the same middle.
// Where it stands, from the object's foot (its x, y - z on the screen): a car's just over its activity point, the small
// square left of the health bar (editor_edit.cpp draw_activity_points; the square measured 5 px, its middle 15 px left
// of the foot and 5 px under it - rig tgt12, 1920x1080), and anything else the engine draws so (Unit_Draw 0x44c240: a
// narrow bar with the point before it); the factory and the repair point beside their wide bar, left of it with a 2 px
// gap, at its height - Unit_Draw draws that bar with no point, centred at the foot (60 x 4 px: its left end 30 px left
// of the foot, its top at the foot, measured in play with the key I, rig bar1), after this: at its end the bar covered it.
constexpr float SIGHT_DX = -14, SIGHT_DY = -2, SIGHT_WIDE_DX = -35, SIGHT_WIDE_DY = 2;

int g_seen[3] = {-1, -1, -1};
// In play: the targets the player is shown (the map's script has the condition: WIN_TARGETS, LOSE_TARGETS), taken as
// the level loaded - the object, its type and its army then. Read only to draw; an object no longer in the world's
// lists (or another object in its place: another type) is left out.
struct Shown {
    uint8_t* o;
    int nvid, kind, army;
};
std::vector<Shown> g_shown;
bool g_drawn_logged = false;   // the first frame's count in play written to the log (once a level)
bool g_show[3] = {false, false, false};   // the conditions of the level loading (its script's defines)
constexpr uintptr_t OBJECT_GET_HP255 = 0x449800;   // Object_GetHp255 (thiscall): 0 dead
constexpr uintptr_t DRAW_LAYER = 0x41fa70;          // World_DrawLayer (thiscall: layer)
constexpr uintptr_t SCENE_CALL_LAYER_9 = 0x40f5ac;  // Graphics_DrawScene: call World_DrawLayer(g_world, 9), before the 10th
using DrawLayer_t = void(__fastcall*)(void* w, void* edx, int layer);
constexpr uintptr_t WORLD_SHOWS_UNIT_INFO = 0x41e8b0;   // World_ShowsUnitInfo (thiscall: object): its bars shown
using ShowsInfo_t = int(__fastcall*)(void* w, void* edx, uint8_t* o);
using ObjInt_t = int(__fastcall*)(uint8_t* o, void* edx);   // the targets of each kind the last frame counted (-1: not yet, a level loaded)

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
int army_of(void* o) { return static_cast<int>((at<uint32_t>(o, O_FLAGS) >> 10) & (ARMY_COUNT - 1)); }

using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
using FillRect_t = void(__fastcall*)(void* g, void* edx, float l, float t, float r, float b, uint32_t colour);

int mark_index(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    if (count <= 0) return -1;
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (!items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == target_mark::ACT_TARGET && items[4 * i + 3] == target_mark::MAGIC) return i;
    return -1;
}

void take_mark(uint8_t* o) {
    for (int i = mark_index(o); i >= 0; i = mark_index(o)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
}

template <typename F> void each_object(void* w, F f) {
    for (int layer = 0; w && layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i)
            if (items[i]) f(items[i]);
    }
}

}  // namespace

namespace target_mark {

bool can(uint8_t* o) {
    if (!o) return false;
    uint8_t* v = at<uint8_t*>(o, O_VID);
    return v && at<int>(v, V_MAX_HP) > 0 && at<int>(v, V_CLASS) != CLASS_DECAL;
}

int kind(uint8_t* o) {
    if (!o) return 0;
    const int i = mark_index(o);
    return i < 0 ? 0 : at<int*>(o + O_COMMANDS, LIST_ITEMS)[4 * i + 1];
}

void set(uint8_t* o, int k) {
    if (!o || kind(o) == k) return;
    take_mark(o);
    if (k) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_TARGET, k, 0, MAGIC);
}

std::vector<Target> list(int k) {
    std::vector<Target> out;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        if ((at<uint32_t>(o, O_FLAGS) & REMOVED) || kind(o) != k) return;
        uint8_t* v = at<uint8_t*>(o, O_VID);
        out.push_back({o, v ? at<int>(v, V_NVID) : 0, at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z)});
    });
    return out;
}

void counted_now() {
    g_seen[DESTROY] = static_cast<int>(list(DESTROY).size());
    g_seen[DEFEND] = static_cast<int>(list(DEFEND).size());
}

int buildings_not_players() {
    int n = 0;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        uint8_t* v = at<uint8_t*>(o, O_VID);
        if (!v || (at<uint32_t>(o, O_FLAGS) & REMOVED)) return;
        const int nvid = at<int>(v, V_NVID);
        if ((nvid == 102 || nvid == 104 || nvid == 162 || nvid == 165) && army_of(o) != local_army()) ++n;
    });
    return n;
}

}  // namespace target_mark

void target_mark_level_loading(const char* map) {
    const auto d = map_script_defines(map);
    g_show[target_mark::DESTROY] = d.count("WIN_TARGETS") != 0;
    g_show[target_mark::DEFEND] = d.count("LOSE_TARGETS") != 0;
}
void target_mark_level_loaded(void* w, bool held) {
    int marked[3] = {0, 0, 0};
    g_shown.clear();
    each_object(w, [&](uint8_t* o) {
        const int k = target_mark::kind(o);
        if (!k) return;
        ++marked[(std::min)(k, 2)];
        if (held) return;
        take_mark(o);
        uint8_t* v = at<uint8_t*>(o, O_VID);
        if (v && k <= 2 && g_show[k] && !(at<uint32_t>(o, O_FLAGS) & REMOVED))
            g_shown.push_back({o, at<int>(v, V_NVID), k, army_of(o)});
    });
    g_seen[1] = g_seen[2] = -1;
    g_drawn_logged = false;
    if (!held && (g_show[1] || g_show[2]))
        patch::log("targets: %u shown to the player in play (the conditions: to destroy %s, to defend %s)",
                   static_cast<unsigned>(g_shown.size()), g_show[1] ? "yes" : "no", g_show[2] ? "yes" : "no");
    if (marked[1] || marked[2])
        patch::log("targets: %d to destroy, %d to defend marked on the map%s", marked[1], marked[2],
                   held ? "" : " (the marks taken out of the stacks: the script finds them by type and place)");
}

// Graphics_DrawScene's call of World_DrawLayer(g_world, 9): the units, their bars and the effects drawn, the marks
// over them (out of the held editor: there DrawScene_editor draws them, after the whole scene).
void __fastcall draw_layer_9(void* w, void* edx, int layer) {
    reinterpret_cast<DrawLayer_t>(DRAW_LAYER)(w, edx, layer);
    if (!g_shown.empty() && !(editor_mode_on() && editor_level_held())) target_mark_draw();
}
void install_target_mark() {
    const uint8_t call_layer[] = {0xE8, 0xBF, 0x04, 0x01, 0x00};   // call World_DrawLayer (layer 9)
    if (patch::check(SCENE_CALL_LAYER_9, call_layer, sizeof call_layer))
        patch::write_call(SCENE_CALL_LAYER_9, nullptr, 0, reinterpret_cast<void*>(&draw_layer_9), 5);
    else
        patch::log("targets: Graphics_DrawScene's call of layer 9 is not as expected - the targets not shown in play");
}

void target_mark_draw() {
    void* w = *reinterpret_cast<void**>(G_WORLD);
    void* g = *reinterpret_cast<void**>(G_GRAPHICS);
    if (!w || !g) return;
    const bool held = editor_mode_on() && editor_level_held();
    if (!held && g_shown.empty()) return;
    const float* view = reinterpret_cast<const float*>(static_cast<uint8_t*>(g) + G_VIEW);
    const float cx = at<float>(w, W_CAMERA_X), cy = at<float>(w, W_CAMERA_Y);
    const float pulse = 0.5f + 0.5f * std::sin(GetTickCount() % 1200 * 6.2831853f / 1200);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    // what is drawn: in the held editor the map's marks; in play the targets shown, while they stand - not dead, not
    // taken by the side they count for (one to destroy by the player, one to defend by the enemy: then it is gone) -
    // one to destroy when the engine shows the object's bars (World_ShowsUnitInfo: every one with the key I, else the
    // one under the cursor), as the health bar and the activity point are shown; one to defend always (the
    // maintainer's word, 2026-12-11: the player must always see what to keep)
    std::vector<std::pair<uint8_t*, int>> drawn;
    if (!held) {
        std::unordered_set<uint8_t*> in_world;
        each_object(w, [&](uint8_t* o) { in_world.insert(o); });
        for (const Shown& t : g_shown) {
            if (!in_world.count(t.o)) continue;
            uint8_t* v = at<uint8_t*>(t.o, O_VID);
            if (!v || at<int>(v, V_NVID) != t.nvid) continue;
            if (reinterpret_cast<ObjInt_t>(OBJECT_GET_HP255)(t.o, nullptr) <= 0) continue;
            if (t.kind == target_mark::DESTROY && !reinterpret_cast<ShowsInfo_t>(WORLD_SHOWS_UNIT_INFO)(w, nullptr, t.o)) continue;
            // taken by the side it counts for: one to destroy by the player (the marks are this screen's: the local
            // player's army, local_army.h), one to defend by the player's enemy in the goals (the roles' foes)
            const int army = army_of(t.o), player = local_army();
            if (t.kind == target_mark::DESTROY ? army == player && t.army != player
                                               : army_foe_of(player, army) && !army_foe_of(player, t.army))
                continue;
            drawn.push_back({t.o, t.kind});
        }
    }
    if (!held && !g_drawn_logged) {
        g_drawn_logged = true;
        patch::log("targets: the first frame in play draws %u of %u (the camera %.0f,%.0f)", static_cast<unsigned>(drawn.size()),
                   static_cast<unsigned>(g_shown.size()), at<float>(w, W_CAMERA_X), at<float>(w, W_CAMERA_Y));
    }
    for (int k : {target_mark::DESTROY, target_mark::DEFEND})
        if (held)
            for (const target_mark::Target& t : target_mark::list(k)) drawn.push_back({t.o, k});
    // a target gone from the map - deleted, or its kind taken away by an undo: the status line says how many are left
    const size_t destroy = target_mark::list(target_mark::DESTROY).size(), defend = target_mark::list(target_mark::DEFEND).size();
    const bool fewer = held && (g_seen[1] >= 0 && static_cast<int>(destroy) < g_seen[1]) || (g_seen[2] >= 0 && static_cast<int>(defend) < g_seen[2]);
    if (fewer) {
        patch::log("targets: one gone from the map - %u to destroy, %u to defend left", static_cast<unsigned>(destroy),
                   static_cast<unsigned>(defend));
        edit_message_line(ui_printf(ui_format("MsgTargetGone", "a target is gone from the list - %u to destroy, %u to defend left "
                                                               "(Ctrl+Z brings a deleted one back)"),
                                    static_cast<unsigned>(destroy), static_cast<unsigned>(defend)));
    }
    if (held) g_seen[1] = static_cast<int>(destroy);
    if (held) g_seen[2] = static_cast<int>(defend);
    for (int k : {target_mark::DESTROY, target_mark::DEFEND}) {
        // full red to destroy, full blue to defend, pulsing only a little lighter (a pale pink read too weak)
        const int from[3] = {k == target_mark::DESTROY ? 0xff : 0x10, k == target_mark::DESTROY ? 0x00 : 0x40, k == target_mark::DESTROY ? 0x00 : 0xff};
        const int to[3] = {k == target_mark::DESTROY ? 0xff : 0x40, k == target_mark::DESTROY ? 0x30 : 0x80, k == target_mark::DESTROY ? 0x30 : 0xff};
        uint32_t middle = 0xff000000;
        for (int c = 0; c < 3; ++c) middle |= (static_cast<uint32_t>(from[c] + (to[c] - from[c]) * pulse) & 255) << (16 - 8 * c);
        for (const auto& [o, kind] : drawn) {
            if (kind != k) continue;
            uint8_t* v = at<uint8_t*>(o, O_VID);
            const bool wide = v && (at<int>(v, V_NVID) == 102 || at<int>(v, V_NVID) == 104);
            const float ox = at<float>(o, O_X), oy = at<float>(o, O_Y), oz = at<float>(o, O_Z);   // where it stands now
            const float mx = std::floor(ox - cx) + (wide ? SIGHT_WIDE_DX : SIGHT_DX), my = std::floor(oy - oz - cy) + (wide ? SIGHT_WIDE_DY : SIGHT_DY);   // its middle
            if (mx < view[0] - 4 || mx > view[1] + 4 || my < view[2] - 4 || my > view[3] + 4) continue;
            if (k == target_mark::DEFEND) {
                // to defend: a small shield, 5 px wide and 6 high (rows of 5, 5, 5, 5, 3, 1 px), a dark edge round it
                static const int HALF[6] = {2, 2, 2, 2, 1, 0};
                for (int pass = 0; pass < 2; ++pass)
                    for (int r = 0; r < 6; ++r) {
                        const float e = pass ? 0.0f : 1.0f, y = my - 3 + r;
                        fill(g, nullptr, mx - HALF[r] - e, y - e, mx + HALF[r] + 1 + e, y + 1 + e, pass ? middle : 0xff1a1408);
                    }
                continue;
            }
            // to destroy: the plus's four arms, 2 px each round the empty middle: first a dark edge round each, then the colour
            for (int pass = 0; pass < 2; ++pass) {
                const float e = pass ? 0.0f : 1.0f;
                const uint32_t c = pass ? middle : 0xff1a1408;
                fill(g, nullptr, mx - 2 - e, my - e, mx - 1 + 1 + e, my + 1 + e, c);
                fill(g, nullptr, mx + 1 - e, my - e, mx + 2 + 1 + e, my + 1 + e, c);
                fill(g, nullptr, mx - e, my - 2 - e, mx + 1 + e, my - 1 + 1 + e, c);
                fill(g, nullptr, mx - e, my + 1 - e, mx + 1 + e, my + 2 + 1 + e, c);
            }
        }
    }
}
