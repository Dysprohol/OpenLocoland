// The place of a car to bring, shown to the player (Mission settings' TRANSPORT, SHOW THE PLACE YES; editor-mission.md
// "A car to bring"). On a map whose script has `#define DELIVERY 1` and `#define DELIVERY_SHOW 1`, the place - the point,
// or the exit's end on the map where its lights stand (DELIVERY_X, DELIVERY_Y, screen coordinates) - is shown in two
// ways the player already reads:
//  - on the minimap, a dot of a building's size (Minimap_PutBigDot's 4 x 4) that blinks white over a dark ring, put
//    with the minimap's own dots (minimap.cpp calls delivery_mark_minimap);
//  - on the map, the player's flag - the flag the fort and the mining plant fly (VID 175), in the player's colours,
//    waving through its standing frames - planted 56 px beside the track at the place, on the side above it on the
//    screen, so it covers neither the track nor the lights, drawn after the world (Graphics_DrawScene) while the view
//    shows it.
// Only drawn: nothing here is an object of the world, nothing is read by the simulation or written to it, and the time
// it blinks and waves by is the real clock (GetTickCount), not the game's - so a network match is the same with it on
// either side or not (docs/dev/determinism-rules.md). The rule itself is the script's (editor_mission.cpp
// delivery_tact); the mark stays while the level runs.
#include "patch.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unordered_map>

std::unordered_map<std::string, std::string> map_script_defines(const char* map);   // red_lights.cpp
bool editor_mode_on();                    // editor.cpp
bool editor_level_held();                 // editor.cpp: the editor holds the level (not Run the level)
int draw_vid_army(int army);              // army_colours.cpp: the army whose colours Graphics_DrawVid draws in
void delivery_mark_scene();               // below

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t DRAW_SCENE = 0x40f0c0;   // Graphics_DrawScene (thiscall, one argument)
constexpr uintptr_t DRAW_VID = 0x411a00;     // Graphics_DrawVid
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;   // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c;
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, DOT_LINK_SIZE = 0x14, DOT_X = 0xe0, DOT_Y = 0xe4, DOT_Z = 0xe8;
constexpr size_t W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48, W_MAP_W = 0x28, W_MAP_H = 0x2c, W_VID_COUNT = 0x290, W_VIDS = 0x294;
constexpr size_t G_VIEW = 0x220;   // Graphics' view rectangle: left, top, right, bottom (floats)
constexpr size_t V_ND_DIR = 0x64, V_DIR_HALF_STEP = 0x340, V_ANIM_FIRST = 0x2ac, V_ANIM_COUNT = 0x2f0;
constexpr int VID_FLAG = 175;      // the flag of the fort and the mining plant
constexpr float BESIDE = 56;       // the flag's foot this far from the track (the lights stand 24 px from it)
using DrawVid_t = void(__fastcall*)(void* g, void* edx, void* vid, int frame, float x, float y, float z);
using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

struct Mark {
    bool on = false;
    int x = 0, y = 0;         // the place, screen coordinates
    bool exit = false;
    int lx = 0, ly = 0;       // an exit's end past the edge
    bool placed = false;      // the rail point read (at the first frame: the level's track is there by then)
    float mx = 0, my = 0, z = 0;   // the place on the map (x, y + z) and its height
    float fx = 0, fy = 0;     // the flag's foot, map coordinates
} g_mark;

DrawScene_t g_draw_scene = nullptr;

uint8_t* vid_by_number(int nvid) {   // World.vids, as army_colours.cpp reads it
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

// The place's rail point (the nearest by its screen position, as the script's points are taken) and the track's way
// there: the flag goes BESIDE px off it, on the side that is up on the screen.
void place() {
    g_mark.placed = true;
    g_mark.mx = static_cast<float>(g_mark.x);
    g_mark.my = static_cast<float>(g_mark.y);
    float wx = 1, wy = 0;   // the track's way at the place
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
        const void* o = at<const void*>(best, DOT_LINKS);   // its first link
        if (o) {
            wx = static_cast<float>(at<int>(o, DOT_X) - at<int>(best, DOT_X));
            wy = static_cast<float>((at<int>(o, DOT_Y) - at<int>(o, DOT_Z)) - (at<int>(best, DOT_Y) - at<int>(best, DOT_Z)));
        }
    }
    if (g_mark.exit) {   // an exit: along its line
        wx = static_cast<float>(g_mark.lx - g_mark.x);
        wy = static_cast<float>(g_mark.ly - g_mark.y);
    }
    const float len = std::hypot(wx, wy);
    if (len > 0) wx /= len, wy /= len;
    else wx = 1, wy = 0;
    float nx = -wy, ny = wx;   // across the track, the side up on the screen
    if (ny > 0 || (ny == 0 && nx > 0)) nx = -nx, ny = -ny;
    g_mark.my = static_cast<float>(g_mark.y) + g_mark.z;
    g_mark.fx = g_mark.mx + nx * BESIDE;
    g_mark.fy = g_mark.my + ny * BESIDE;
    patch::log("delivery mark: the place %d,%d (height %.0f) - the flag at %.0f,%.0f, a dot on the minimap", g_mark.x, g_mark.y,
               g_mark.z, g_mark.fx, g_mark.fy - g_mark.z);
}

bool showing() {
    if (!g_mark.on) return false;
    if (editor_mode_on() && editor_level_held()) return false;   // the held editor shows its own marks
    if (!g_mark.placed) place();
    return true;
}

// The flag, after the world (both ways of drawing the scene: ours below, the editor's DrawScene_editor).
void draw_flag() {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    void* g = *reinterpret_cast<void**>(G_GRAPHICS);
    uint8_t* v = vid_by_number(VID_FLAG);
    if (!w || !g || !v) return;
    const float* view = reinterpret_cast<const float*>(static_cast<uint8_t*>(g) + G_VIEW);
    const float x = g_mark.fx - at<float>(w, W_CAMERA_X), y = g_mark.fy - at<float>(w, W_CAMERA_Y);
    if (x < view[0] - 64 || x > view[2] + 64 || y - g_mark.z < view[1] - 16 || y - g_mark.z > view[3] + 160) return;
    const int dirs = (std::max)(1, at<int>(v, V_ND_DIR));
    const int index = ((64 + at<int>(v, V_DIR_HALF_STEP)) & 255) * dirs >> 8;   // turned to the east
    const int frames = (std::max)(1, at<int>(v, V_ANIM_COUNT));
    const int frame = at<int>(v, V_ANIM_FIRST) + index * frames + static_cast<int>(GetTickCount() / 100 % frames);
    const int before = draw_vid_army(0);
    reinterpret_cast<DrawVid_t>(DRAW_VID)(g, nullptr, v, frame, x, y, g_mark.z);
    draw_vid_army(before);
}

void __fastcall draw_scene(void* g, void* edx, int draw) {
    g_draw_scene(g, edx, draw);
    if (draw) delivery_mark_scene();
}

}  // namespace

// The scene is drawn: the flag over the world (editor_edit.cpp's DrawScene_editor calls it in editor mode).
void delivery_mark_scene() {
    if (showing()) draw_flag();
}

// minimap.cpp, after the engine's dots: the place's dot, `put(x, y, w, h, colour)` a block of the minimap's pixels at its
// scaled place (x, y the top left), `scale` the minimap's step. Lit 600 ms of each 900.
void delivery_mark_minimap(float left, float top, float width, float height, int scale,
                           void (*put)(float x, float y, int w, int h, uint32_t colour)) {
    if (!showing()) return;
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
    g_mark.lx = value("DELIVERY_LX");
    g_mark.ly = value("DELIVERY_LY");
    if (g_mark.on && !g_mark.x && !g_mark.y) g_mark.on = false;
    if (g_mark.on)
        patch::log("delivery mark: %s - the %s at %d,%d is shown", map ? map : "?", g_mark.exit ? "exit" : "place", g_mark.x, g_mark.y);
}

// After the editor (locofix.cpp): out of editor mode the scene gets a wrapper of its own; in editor mode the editor's
// DrawScene_editor wraps it and calls delivery_mark_scene.
void install_delivery_mark() {
    if (editor_mode_on()) return;
    // sub esp,0x10 / push ebx / push ebp / push esi / mov esi,ecx
    const uint8_t start[] = {0x83, 0xEC, 0x10, 0x53, 0x55, 0x56, 0x8B, 0xF1};
    g_draw_scene = reinterpret_cast<DrawScene_t>(
        patch::hook(DRAW_SCENE, start, sizeof start, reinterpret_cast<void*>(&draw_scene), "Graphics_DrawScene (delivery mark)"));
}
