// The place of a car to bring, shown to the player (Mission settings' TRANSPORT, SHOW THE PLACE YES; editor-mission.md
// "A car to bring"). On a map whose script has `#define DELIVERY 1` and `#define DELIVERY_SHOW 1`, the place - the point,
// or the exit's end on the map where its lights stand (DELIVERY_X, DELIVERY_Y, screen coordinates) - is shown in two
// ways:
//  - on the ground, a ring of dots round the place - its WITHIN (DELIVERY_R) for a point, RING_EXIT px round the exit's
//    lights - each dot dark-edged with a golden middle that pulses, so it reads on grass, snow, sand and lava alike;
//    every dot at the ground's height under it (drawn at y - z), drawn right after the ground (World_DrawLayer 1,
//    Direct3D) and before the units (layers 2-4, drawn in software over it), so the trains pass over the ring;
//  - on the minimap, a dot of a building's size (Minimap_PutBigDot's 4 x 4) that blinks white over a dark ring, put
//    with the minimap's own dots (minimap.cpp calls delivery_mark_minimap).
// (Before the ring the player's flag stood beside the track there; it was dropped once the ring read well on its own.)
// The ring is in the map's own pixels, so the zoom scales it as it scales the ground.
// Only drawn: nothing here is an object of the world, nothing is read by the simulation or written to it, and the time
// it pulses and blinks by is the real clock (GetTickCount), not the game's - so a network match is the same with it on
// either side or not (docs/dev/determinism-rules.md). The rule itself is the script's (editor_mission.cpp
// delivery_tact); the mark stays while the level runs.
// In the held editor the ring and the minimap's dot are drawn from Mission settings as they are now (mission_delivery(),
// not the saved script): a car to bring with a place shows it to the author whether SHOW THE PLACE is on or not, and the
// ring follows a new place, radius or exit and the ground under it (read again every half second); not on a picture of
// the whole map (map_picture.cpp: no editor marks there). Until 2026-12-19 the held editor showed nothing of it (the
// maintainer: "in the game it is there, not in the editor").
#include "editor_mission.h"
#include "patch.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

std::unordered_map<std::string, std::string> map_script_defines(const char* map);   // red_lights.cpp
bool editor_mode_on();                    // editor.cpp
bool editor_level_held();                 // editor.cpp: the editor holds the level (not Run the level)
bool map_picture_busy();                  // map_picture.cpp: a picture of the whole map is being taken

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;   // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c;
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_X = 0xe0, DOT_Y = 0xe4, DOT_Z = 0xe8;
constexpr size_t W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48, W_MAP_W = 0x28, W_MAP_H = 0x2c;
constexpr size_t G_VIEW = 0x220;   // Graphics' view rectangle: left, right, top, bottom (floats; camera.cpp)
constexpr uintptr_t DRAW_LAYER = 0x41fa70;           // World_DrawLayer (thiscall: layer)
constexpr uintptr_t SCENE_CALL_LAYER_1 = 0x40f271;   // Graphics_DrawScene: call World_DrawLayer(g_world, 1), the ground's last
constexpr uintptr_t FILL_RECT = 0x412cd0;            // Graphics_FillRect (thiscall: left, top, right, bottom, colour)
constexpr uintptr_t GET_GROUND_Z = 0x420ec0;         // GetGroundZ (thiscall: x, y; reads the GRID without bounds)
constexpr float RING_EXIT = 40;    // the ring round an exit's lights
constexpr float RING_STEP = 12;    // px between the ring's dots (24 at least)
using DrawLayer_t = void(__fastcall*)(void* w, void* edx, int layer);
using FillRect_t = void(__fastcall*)(void* g, void* edx, float l, float t, float r, float b, uint32_t colour);
using GroundZ_t = float(__fastcall*)(void* w, void* edx, float x, float y);

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

struct Mark {
    bool on = false;
    int x = 0, y = 0;         // the place, screen coordinates
    bool exit = false;
    bool placed = false;      // the rail point read (at the first frame: the level's track is there by then)
    float mx = 0, my = 0, z = 0;   // the place on the map (x, y + z) and its height
    int radius = 0;           // the point's WITHIN (DELIVERY_R)
    std::vector<float> ring;  // the ring's dots: x, y - z (map coordinates, as drawn), in pairs
};
Mark g_mark;   // the level's, from its script (delivery_mark_level_loading)
Mark g_edit;   // the held editor's, from Mission settings
Delivery g_edit_from;   // what g_edit was made of
DWORD g_edit_at = 0;    // when its ring was last made (the real clock)

// The place's rail point (the nearest by its screen position, as the script's points are taken): its height; and the
// ring round it.
void place(Mark& g_mark, bool quiet) {
    g_mark.placed = true;
    g_mark.mx = static_cast<float>(g_mark.x);
    g_mark.my = static_cast<float>(g_mark.y);
    const uint8_t* map = reinterpret_cast<const uint8_t*>(G_RAIL_MAP);
    const int count = at<int>(map, RAIL_MAP_COUNT);
    const void* const* items = at<const void* const*>(map, RAIL_MAP_ITEMS);
    const void* best = nullptr;
    int best_d = 0xfffffff;
    for (int i = 0; items && i < count; ++i) {
        const void* d = items[i];
        if (!d || at<int>(d, DOT_LINK_COUNT) < 1) continue;
        const int dx = at<int>(d, DOT_X) - g_mark.x, dy = at<int>(d, DOT_Y) - at<int>(d, DOT_Z) - g_mark.y;
        if (dx * dx + dy * dy < best_d) best_d = dx * dx + dy * dy, best = d;
    }
    if (best && best_d < 40 * 40) {
        g_mark.z = static_cast<float>(at<int>(best, DOT_Z));
    }
    g_mark.my = static_cast<float>(g_mark.y) + g_mark.z;
    // the ring on the ground: its dots round the place in the map's plane, each at the ground's height there
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    const float r = g_mark.exit ? RING_EXIT : static_cast<float>((std::max)(8, g_mark.radius));
    const int dots = (std::max)(24, static_cast<int>(6.2831853f * r / RING_STEP));
    const float map_w = w ? at<float>(w, W_MAP_W) : 0, map_h = w ? at<float>(w, W_MAP_H) : 0;
    g_mark.ring.clear();
    for (int k = 0; w && map_w > 0 && map_h > 0 && k < dots; ++k) {
        const float a = k * 6.2831853f / dots, px = g_mark.mx + r * std::cos(a), py = g_mark.my + r * std::sin(a);
        const float gx = (std::max)(0.0f, (std::min)(map_w - 1, px)), gy = (std::max)(0.0f, (std::min)(map_h - 1, py));
        const float gz = reinterpret_cast<GroundZ_t>(GET_GROUND_Z)(w, nullptr, gx, gy);
        g_mark.ring.push_back(px);
        g_mark.ring.push_back(py - gz);
    }
    if (!quiet) patch::log("delivery mark: the place %d,%d (height %.0f) - a ring of %u dots, %.0f px round it, a dot on the minimap", g_mark.x,
               g_mark.y, g_mark.z, static_cast<unsigned>(g_mark.ring.size() / 2), r);
}

// The mark to draw now, or null: the level's while it runs; in the held editor the one of Mission settings.
const Mark* showing() {
    if (editor_mode_on() && editor_level_held()) {
        if (map_picture_busy()) return nullptr;
        const Delivery& d = mission_delivery();
        if (!d.on || (!d.x && !d.y)) return nullptr;
        const DWORD now = GetTickCount();
        if (!(d == g_edit_from) || !g_edit.placed || now - g_edit_at > 500) {
            const bool moved = !(d == g_edit_from) || !g_edit.placed;
            g_edit_from = d;
            g_edit = Mark{};
            g_edit.on = true;
            g_edit.x = d.x, g_edit.y = d.y, g_edit.exit = d.exit, g_edit.radius = d.radius;
            place(g_edit, !moved);
            g_edit_at = now;
        }
        return &g_edit;
    }
    if (!g_mark.on) return nullptr;
    if (!g_mark.placed) place(g_mark, false);
    return &g_mark;
}

// The ring, over the ground and under the units: dark 6 x 6 dots with a 4 x 4 middle that pulses between gold and pale
// yellow once in 1.2 s (the real clock: only drawn).
void draw_ring(const Mark& g_mark) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    void* g = *reinterpret_cast<void**>(G_GRAPHICS);
    if (!w || !g || g_mark.ring.empty()) return;
    const float* view = reinterpret_cast<const float*>(static_cast<uint8_t*>(g) + G_VIEW);
    const float cx = at<float>(w, W_CAMERA_X), cy = at<float>(w, W_CAMERA_Y);
    const float k = 0.5f + 0.5f * std::sin(GetTickCount() % 1200 * 6.2831853f / 1200);
    auto mix = [k](int from, int to) { return static_cast<uint32_t>(from + (to - from) * k) & 255; };
    const uint32_t middle = 0xff000000 | mix(0xe0, 0xff) << 16 | mix(0xa8, 0xf4) << 8 | mix(0x20, 0x90);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    for (size_t i = 0; i + 1 < g_mark.ring.size(); i += 2) {
        const float x = g_mark.ring[i] - cx, y = g_mark.ring[i + 1] - cy;
        if (x < view[0] - 4 || x > view[1] + 4 || y < view[2] - 4 || y > view[3] + 4) continue;
        fill(g, nullptr, x - 3, y - 3, x + 3, y + 3, 0xff1a1408);
        fill(g, nullptr, x - 2, y - 2, x + 2, y + 2, middle);
    }
}

// Graphics_DrawScene's call of World_DrawLayer(g_world, 1): the ground drawn, the ring over it.
void __fastcall draw_ground_layer(void* w, void* edx, int layer) {
    reinterpret_cast<DrawLayer_t>(DRAW_LAYER)(w, edx, layer);
    if (const Mark* m = showing()) draw_ring(*m);
}

}  // namespace

// The scene is drawn (editor_edit.cpp's DrawScene_editor calls it in editor mode): nothing more since the flag went -
// the ring is drawn with the ground (draw_ground_layer).
void delivery_mark_scene() {}

// minimap.cpp, after the engine's dots: the place's dot, `put(x, y, w, h, colour)` a block of the minimap's pixels at its
// scaled place (x, y the top left), `scale` the minimap's step. Lit 600 ms of each 900.
void delivery_mark_minimap(float left, float top, float width, float height, int scale,
                           void (*put)(float x, float y, int w, int h, uint32_t colour)) {
    const Mark* shown = showing();
    if (!shown) return;
    const Mark& g_mark = *shown;
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w || at<float>(w, W_MAP_W) <= 0 || at<float>(w, W_MAP_H) <= 0) return;
    const float sx = g_mark.mx * width / at<float>(w, W_MAP_W) + left, sy = g_mark.my * height / at<float>(w, W_MAP_H) + top;
    put(sx - 3 * scale, sy - 3 * scale, 6 * scale, 6 * scale, 0xff101010);
    if (GetTickCount() % 900 < 600) put(sx - 2 * scale, sy - 2 * scale, 4 * scale, 4 * scale, 0xffffffff);
}

// frame_limit.cpp's Level_Load wrapper, before a level loads: the map script's DELIVERY_SHOW and its place.
void delivery_mark_level_loading(const char* map) {
    const auto d = map_script_defines(map);
    auto value = [&](const char* name) {
        const auto it = d.find(name);
        return it == d.end() ? 0 : static_cast<int>(std::strtol(it->second.c_str(), nullptr, 0));
    };
    g_mark = Mark{};
    g_mark.on = value("DELIVERY") != 0 && value("DELIVERY_SHOW") != 0;
    g_mark.x = value("DELIVERY_X");
    g_mark.y = value("DELIVERY_Y");
    g_mark.exit = value("DELIVERY_EXIT") != 0;
    g_mark.radius = value("DELIVERY_R");
    if (g_mark.on && !g_mark.x && !g_mark.y) g_mark.on = false;
    if (g_mark.on)
        patch::log("delivery mark: %s - the %s at %d,%d is shown", map ? map : "?", g_mark.exit ? "exit" : "place", g_mark.x, g_mark.y);
}

// After the editor (locofix.cpp): Graphics_DrawScene's call of the ground's last layer, in every mode (the held editor
// shows Mission settings' place: showing()).
void install_delivery_mark() {
    const uint8_t call_layer[] = {0xE8, 0xFA, 0x07, 0x01, 0x00};   // call World_DrawLayer (layer 1)
    if (patch::check(SCENE_CALL_LAYER_1, call_layer, sizeof call_layer))
        patch::write_call(SCENE_CALL_LAYER_1, nullptr, 0, reinterpret_cast<void*>(&draw_ground_layer), 5);
    else
        patch::log("delivery mark: Graphics_DrawScene's call of the ground's layer 1 is not as expected - no ring");
}
