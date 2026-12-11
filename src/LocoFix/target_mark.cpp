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
// In the held editor each target has a small crosshair over it - red to destroy, blue to defend - drawn over the
// scene (editor_edit.cpp's DrawScene_editor), pulsing by the real clock. A ring of dots round the foot was tried
// first: a train's targets ran into one red chain and the maintainer wanted something quieter (2026-12-11). Only
// drawn: nothing here is read by the simulation.
#include "target_mark.h"
#include "patch.h"
#include "editor_text.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <windows.h>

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
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_SIZE_Y = 0x20, V_SIZE_Z = 0x24, V_MAX_HP = 0x28;
constexpr int CLASS_DECAL = 8;
constexpr size_t G_VIEW = 0x220;   // Graphics' view rectangle: left, right, top, bottom (floats)
constexpr float SIGHT_R = 4;       // the crosshair's circle; its four ticks reach 3 px beyond it (13 px in all)
constexpr int CLASS_ENGINE = 21;   // a train's car: its activity point (editor_edit.cpp) is ACTIVITY_UP over its foot
constexpr float ACTIVITY_UP = 29;  // measured on the screen (rig tgt9): the point's middle above the car's foot

int g_seen[3] = {-1, -1, -1};   // the targets of each kind the last frame counted (-1: not yet, a level loaded)

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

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
        if ((nvid == 102 || nvid == 104 || nvid == 162 || nvid == 165) && ((at<uint32_t>(o, O_FLAGS) >> 10) & 3) != 0) ++n;
    });
    return n;
}

}  // namespace target_mark

void target_mark_level_loaded(void* w, bool held) {
    int marked[3] = {0, 0, 0};
    each_object(w, [&](uint8_t* o) {
        const int k = target_mark::kind(o);
        if (!k) return;
        ++marked[(std::min)(k, 2)];
        if (!held) take_mark(o);
    });
    g_seen[1] = g_seen[2] = -1;
    if (marked[1] || marked[2])
        patch::log("targets: %d to destroy, %d to defend marked on the map%s", marked[1], marked[2],
                   held ? "" : " (the marks taken out of the stacks: the script finds them by type and place)");
}

void target_mark_draw() {
    if (!editor_mode_on() || !editor_level_held()) return;
    void* w = *reinterpret_cast<void**>(G_WORLD);
    void* g = *reinterpret_cast<void**>(G_GRAPHICS);
    if (!w || !g) return;
    const float* view = reinterpret_cast<const float*>(static_cast<uint8_t*>(g) + G_VIEW);
    const float cx = at<float>(w, W_CAMERA_X), cy = at<float>(w, W_CAMERA_Y);
    const float pulse = 0.5f + 0.5f * std::sin(GetTickCount() % 1200 * 6.2831853f / 1200);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    // a target gone from the map - deleted, or its kind taken away by an undo: the status line says how many are left
    const size_t destroy = target_mark::list(target_mark::DESTROY).size(), defend = target_mark::list(target_mark::DEFEND).size();
    const bool fewer = (g_seen[1] >= 0 && static_cast<int>(destroy) < g_seen[1]) || (g_seen[2] >= 0 && static_cast<int>(defend) < g_seen[2]);
    if (fewer) {
        patch::log("targets: one gone from the map - %u to destroy, %u to defend left", static_cast<unsigned>(destroy),
                   static_cast<unsigned>(defend));
        edit_message_line(ui_printf(ui_format("MsgTargetGone", "a target is gone from the list - %u to destroy, %u to defend left "
                                                               "(Ctrl+Z brings a deleted one back)"),
                                    static_cast<unsigned>(destroy), static_cast<unsigned>(defend)));
    }
    g_seen[1] = static_cast<int>(destroy);
    g_seen[2] = static_cast<int>(defend);
    for (int k : {target_mark::DESTROY, target_mark::DEFEND}) {
        // red to destroy, blue to defend: the middle pulses between the colour and a paler one
        const int from[3] = {k == target_mark::DESTROY ? 0xe0 : 0x30, k == target_mark::DESTROY ? 0x20 : 0x80, k == target_mark::DESTROY ? 0x20 : 0xf0};
        const int to[3] = {0xff, k == target_mark::DESTROY ? 0x90 : 0xc8, k == target_mark::DESTROY ? 0x90 : 0xff};
        uint32_t middle = 0xff000000;
        for (int c = 0; c < 3; ++c) middle |= (static_cast<uint32_t>(from[c] + (to[c] - from[c]) * pulse) & 255) << (16 - 8 * c);
        for (const target_mark::Target& t : target_mark::list(k)) {
            uint8_t* v = at<uint8_t*>(t.o, O_VID);
            // a car's just over its activity point; anything else over its top (its height and half its depth)
            const bool car = v && at<int>(v, V_CLASS) == CLASS_ENGINE;
            const float h = car ? ACTIVITY_UP + 5 + 2 : v ? (std::min)(140.0f, at<float>(v, V_SIZE_Z) + at<float>(v, V_SIZE_Y) / 2) : 20.0f;
            const float mx = std::floor(t.x - cx), my = std::floor(t.y - t.z - cy - h - SIGHT_R - 3);   // its middle on the screen
            const float out = SIGHT_R + 4;
            if (mx < view[0] - out || mx > view[1] + out || my < view[2] - out || my > view[3] + out) continue;
            // the parts, one pixel wide: the circle's points and the four ticks, first a dark edge round each, then the colour
            for (int pass = 0; pass < 2; ++pass) {
                const float e = pass ? 0.0f : 1.0f;
                const uint32_t c = pass ? middle : 0xff1a1408;
                for (int d = 0; d < 16; ++d) {
                    const float a = d * 6.2831853f / 16;
                    const float x = std::floor(mx + SIGHT_R * std::cos(a) + 0.5f), y = std::floor(my + SIGHT_R * std::sin(a) + 0.5f);
                    fill(g, nullptr, x - e, y - e, x + 1 + e, y + 1 + e, c);
                }
                const float a = SIGHT_R - 1, b = SIGHT_R + 3;   // a tick from inside the circle to beyond it
                fill(g, nullptr, mx - b - e, my - e, mx - a + 1 + e, my + 1 + e, c);
                fill(g, nullptr, mx + a - e, my - e, mx + b + 1 + e, my + 1 + e, c);
                fill(g, nullptr, mx - e, my - b - e, mx + 1 + e, my - a + 1 + e, c);
                fill(g, nullptr, mx - e, my + a - e, mx + 1 + e, my + b + 1 + e, c);
            }
        }
    }
}
