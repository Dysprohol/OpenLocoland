// The falling snow over the whole view, at any size and zoom (changes.md 646).
//
// Graphics_DrawSnow (0x411280) keeps 1000 flakes in the view's pixels, each three short white lines (6 vertices of
// TLVertex, a star of size 2-4: a line across and two slanted ones), source-alpha blended, z-tested like the rain: a
// flake's depth is 1024 + 8 x the fall it has left, so it goes behind a hill or a roof as it comes down to it, and
// at the bottom of its fall it is made again. Each step a flake falls by (size - 1) x the step's game time x 150
// eighths of a depth unit (18-53 px a second), drifts by the wind's slant and a random step of -1..+1 px, and moves
// by minus the camera's change since the last frame - so it keeps its place on the map while the camera moves - and
// it is put back by the view's width or height when it is more than 30 px outside. One in five a frame is turned
// over (its lines mirrored on the diagonal through its middle): the twinkle. What was wrong with it (measured in the
// test rig on a dark stand-in map, notes of 2026-12-23):
// - a flake made again started in the top 40 px of the view (the first 50 a frame; steady snow makes about 1.4 a
//   frame), and falls a random 0..height + 50 px: two and a half times as many flakes at the top of the view as at
//   its bottom, always; scrolling up or down slid that dense band across the view (an empty strip at one edge for
//   about a second);
// - only the first 333 flakes were drawn (DrawPrimitive was given 2 vertices for each flake of 6);
// - the 1000 were for the view's pixels whatever its size: a 1920x1080 window had the same 270-odd flakes seen as
//   1024x768, 2.6 times thinner; a zoom out (zoom.cpp: the view grows) left them in the old smaller rectangle at its
//   top left for ten seconds and more, a zoom in folded them in, and coming back left the right side empty;
//
// This draws it instead, the same flakes the same way, but kept on the map: each flake's place is a map point, the
// flakes fill the view (and 30 px round it) as a field that wraps round it, so the camera moving by any amount -
// scrolling, a jump - finds them as even as before, and a flake made again is made anywhere in that field, so the
// field stays even from top to bottom. Their number follows the field's map area: 333 on each 1024x768 map pixels
// (the flakes the original drew, all within its view, at the level's own zoom in its window, as players know it;
// 380 for that view's field), more for a bigger window or a zoom out, fewer for a zoom in - the same flakes on each
// map pixel at every size. A view that changes its size (a zoom, a new window size) keeps each flake at its place in
// the view, stretched with it, and gets the flakes the new size needs at once. At most MOST flakes: the biggest view
// a zoom shows (3072x2304 map pixels) needs 3134.
// The flakes are drawn in the map's pixels, as everything on the map is (the depth test with them, so they still go
// behind hills and roofs), and stretched with the map by a zoom in; where a map pixel is less than a window pixel (a
// zoom out) a line one map pixel wide would blink between the picture's pixels, so a flake is drawn there as a small
// square, half its star's span but at least 1.5 window pixels wide, three quarters opaque.
//
// The start and the end are the original's: the level (the engine's g_snowFlakeCount, 0..1000) goes up by one a
// frame while it starts and sets ENV_SNOW at 1000, down by one while it stops and clears it at 0; the flakes shown
// are the field's number times min(level, 333) / 333 - what the original showed while its count grew. While the world
// is held - paused, the editor's held level, a network match held - nothing is drawn, as the original and the rain
// (rain.cpp) do, and the flakes wait where they are. Every random number is the drawing's own (draw_rand,
// draw_random.cpp), never the simulation's, and nothing here writes the game's state but the level and the
// environment's start and stop bits, as the original did - so two machines with other windows and zooms draw other
// flakes and play the same game.
#include "patch.h"
#include <algorithm>
#include <cmath>
#include <vector>

int __cdecl draw_rand();   // draw_random.cpp: the drawing's own random numbers
bool mp_world_held();      // mp.cpp: a network match is paused (its world held)
double zoom_view_room();   // zoom_view.cpp: map pixels per window pixel (1 without a zoom's view)

namespace {

constexpr uintptr_t DRAW_SNOW = 0x411280;
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t SET_ENVIRONMENT = 0x410270;
constexpr uintptr_t SET_BLEND = 0x40f000;
constexpr uintptr_t DRAW_PRIMITIVE = 0x415e40;
constexpr uintptr_t G_SIN_TABLE = 0x47c894;
constexpr uintptr_t G_GAME_TIME = 0x4a9d64, G_PREV_GAME_TIME = 0x4a9d60;
// the engine's state of the snow
constexpr uintptr_t G_SNOW_LEVEL = 0x4a9a38;                       // g_snowFlakeCount, 0..1000
constexpr uintptr_t G_LAST_WIND_DIRECTION = 0x47a5f4, G_LAST_WIND = 0x47a5f8;
constexpr uintptr_t G_SNOW_SLANT = 0x4a9598;                       // sin(wind direction) * wind * 1000

// Graphics (re/types.txt)
constexpr int G_FLAGS = 0, G_VIEW = 0x220, G_ENVIRONMENT = 0xba8, G_WIND_DIRECTION = 0xbac, G_WIND = 0xbb0,
              G_D3D_DEVICE = 0xbf4;
constexpr int W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48, W_FLAGS = 4;
constexpr uint32_t ENV_SNOW = 0xc000, ENV_SNOW_STARTING = 0x8000, ENV_SNOW_STOPPING = 0x4000;

constexpr int LEVEL_FULL = 1000, SHOWN_FULL = 333;   // the original's count and the flakes it drew of it
constexpr float MARGIN = 30;                          // the field reaches this far past the view on each side
constexpr float BASE_AREA = 1024.0f * 768;          // the original's view: its 333 flakes stayed in it
constexpr int MOST = 3200;
constexpr float FALL = 768 + 50;                      // the longest fall: the original's for its 768 px view
constexpr float DEPTH = 0.00012207031f;               // one pixel of fall in the depth (8 / 65536)
constexpr float GROUND = 0.015625f;                   // the depth of the fall's end (1024 / 65536)
constexpr uint32_t WHITE = 0xffffffff;
constexpr uint32_t DOT = 0xc0ffffff;                  // a flake seen as a dot: white, three quarters opaque

struct TLVertex {
    float x, y, z, rhw;
    uint32_t color;
};
struct Flake {
    float x, y;      // its middle, a map point
    float size;      // 2, 3 or 4
    float left;      // the fall it has left, px
    bool turned;     // mirrored on the diagonal (the twinkle)
};

std::vector<Flake> g_flakes;
std::vector<TLVertex> g_vertices;
float g_field_x = 0, g_field_y = 0, g_field_w = 0, g_field_h = 0;   // last frame's field (map pixels)
bool g_made = false;

template <typename T>
T& at(void* base, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}
template <typename T>
T& global(uintptr_t address) {
    return *reinterpret_cast<T*>(address);
}

float unit() { return static_cast<float>(draw_rand()) * 3.0518509e-05f; }   // 0..1 as the original's (rand / 32767)

// A flake made (again) anywhere in the field: the original's size and fall, a place of the whole field.
Flake make_flake() {
    Flake f;
    f.size = static_cast<float>(draw_rand() % 3) + 2.0f;
    f.x = g_field_x + unit() * g_field_w;
    f.y = g_field_y + unit() * g_field_h;
    f.left = unit() * FALL;
    f.turned = false;
    return f;
}

// The flake's three lines (the original's star), its middle at x, y of the view, s its size in the view's pixels.
void star(TLVertex* v, float x, float y, float s, float z, bool turned) {
    const float h = s * 0.5f;
    float p[6][2] = {{x - s, y}, {x + s, y}, {x - h, y - s}, {x + h, y + s}, {x + h, y - s}, {x - h, y + s}};
    for (int i = 0; i < 6; ++i) {
        float px = p[i][0], py = p[i][1];
        if (turned) {   // mirrored on the diagonal through the middle
            const float dx = px - x, dy = py - y;
            px = x + dy;
            py = y + dx;
        }
        v[i] = {px, py, i == 1 ? z + s * DEPTH : z, 1.0f, WHITE};
    }
}

void __fastcall draw_snow(uint8_t* g, void*) {
    int& level = global<int>(G_SNOW_LEVEL);
    uint32_t& environment = at<uint32_t>(g, G_ENVIRONMENT);
    if ((environment & ENV_SNOW) == 0) {
        level = 0;
        g_flakes.clear();
        g_made = false;
        return;
    }
    if (at<uint32_t>(g, G_FLAGS) & 0x20) return;
    uint8_t* world = global<uint8_t*>(G_WORLD);
    // held (World_Pause: the pause, the editor's held level; or a match held): not drawn, the flakes kept
    if ((at<uint32_t>(world, W_FLAGS) & 0x10) || mp_world_held()) return;

    // a new wind turns the drift (the original's slant, its own globals)
    float& slant = global<float>(G_SNOW_SLANT);
    const int direction = at<int>(g, G_WIND_DIRECTION);
    const float wind = at<float>(g, G_WIND);
    if (global<int>(G_LAST_WIND_DIRECTION) != direction || global<float>(G_LAST_WIND) != wind) {
        slant = reinterpret_cast<const float*>(G_SIN_TABLE)[direction] * wind * 1000.0f;
        global<int>(G_LAST_WIND_DIRECTION) = direction;
        global<float>(G_LAST_WIND) = wind;
    }

    {   // the start and the end, a frame at a time as the original
        switch (environment & ENV_SNOW) {
        case ENV_SNOW:
            level = LEVEL_FULL;
            break;
        case ENV_SNOW_STARTING:
            if (level < LEVEL_FULL)
                ++level;
            else
                reinterpret_cast<void(__fastcall*)(void*, void*, uint32_t)>(SET_ENVIRONMENT)(g, nullptr, ENV_SNOW);
            break;
        case ENV_SNOW_STOPPING:
            if (level > 0)
                --level;
            else
                environment &= ~ENV_SNOW;
            break;
        }
    }

    // the field: the view and MARGIN round it, in map pixels (the view's pixels are the map's, at any zoom)
    const float* view = &at<float>(g, G_VIEW);   // left, right, top, bottom
    const float cam_x = at<float>(world, W_CAMERA_X), cam_y = at<float>(world, W_CAMERA_Y);
    const float fx = cam_x + view[0] - MARGIN, fy = cam_y + view[2] - MARGIN;
    const float fw = view[1] - view[0] + 2 * MARGIN, fh = view[3] - view[2] + 2 * MARGIN;
    if (fw <= 2 * MARGIN || fh <= 2 * MARGIN) return;
    if (g_made && (fw != g_field_w || fh != g_field_h)) {
        // the view grew or shrank: each flake keeps its place in the view, stretched with it
        for (Flake& f : g_flakes) {
            f.x = fx + (f.x - g_field_x) * fw / g_field_w;
            f.y = fy + (f.y - g_field_y) * fh / g_field_h;
        }
    }
    g_field_x = fx, g_field_y = fy, g_field_w = fw, g_field_h = fh;
    g_made = true;

    // as many as the field's area needs (333 for a 1024x768 view), shown as the level has come
    const int full = (std::min)(MOST, static_cast<int>(SHOWN_FULL * fw * fh / BASE_AREA + 0.5f));   // 380 there
    const int count = full * (std::min)(level, SHOWN_FULL) / SHOWN_FULL;
    while (static_cast<int>(g_flakes.size()) < count) g_flakes.push_back(make_flake());   // at once, anywhere
    if (static_cast<int>(g_flakes.size()) > count) g_flakes.resize(count);

    {
        const int dt = global<int>(G_GAME_TIME) - global<int>(G_PREV_GAME_TIME);
        for (Flake& f : g_flakes) {
            const float fall = (f.size - 1.0f) * static_cast<float>(dt) * 150.0f * DEPTH;   // px this step
            f.x += (slant * fall + 50.0f - static_cast<float>(draw_rand() % 101)) * 0.02f;
            f.y += fall;
            f.left -= fall;
            if (f.left < 0) f = make_flake();
        }
        for (Flake& f : g_flakes)   // the twinkle
            if (draw_rand() % 5 == 0) f.turned = !f.turned;
    }

    // drawn: the original's three lines a flake; where a map pixel is less than a window pixel (a zoom out) a line
    // would be thinner than the picture's pixels and blink, so a flake is a small square instead, as wide as its star
    // would be seen but at least 1.5 window pixels, a little less bright (two triangles: 6 vertices, as the lines)
    const float room = static_cast<float>(zoom_view_room());   // map pixels per window pixel
    const bool dots = room > 1.05f;
    const float least = room * 0.75f;                           // half the square's side at its least
    g_vertices.resize(g_flakes.size() * 6);
    TLVertex* v = g_vertices.data();
    for (Flake& f : g_flakes) {
        while (f.x < fx) f.x += fw;   // round the field (a flake leaves it by little a frame; a jump by much)
        while (f.x >= fx + fw) f.x -= fw;
        while (f.y < fy) f.y += fh;
        while (f.y >= fy + fh) f.y -= fh;
        const float x = f.x - cam_x, y = f.y - cam_y;
        const float z = GROUND + f.left * DEPTH;
        if (!dots) {
            star(v, x, y, f.size, z, f.turned);
        } else {
            const float h = (std::max)(f.size * 0.5f, least);
            const TLVertex a = {x - h, y - h, z, 1.0f, DOT}, b = {x + h, y - h, z, 1.0f, DOT},
                           c = {x - h, y + h, z, 1.0f, DOT}, d = {x + h, y + h, z, 1.0f, DOT};
            v[0] = a, v[1] = b, v[2] = c, v[3] = c, v[4] = b, v[5] = d;   // clockwise on the screen: not culled
        }
        v += 6;
    }
    if (g_vertices.empty()) return;

    void* device = at<void*>(g, G_D3D_DEVICE);
    using SetTexture_t = HRESULT(__stdcall*)(void*, DWORD, void*);
    reinterpret_cast<SetTexture_t>((*reinterpret_cast<void***>(device))[0x8c / 4])(device, 0, nullptr);
    reinterpret_cast<void(__fastcall*)(void*, void*, int, int)>(SET_BLEND)(g, nullptr, 5, 6);
    using DrawPrimitive_t = void(__fastcall*)(void*, void*, int, int, void*, int, int);
    reinterpret_cast<DrawPrimitive_t>(DRAW_PRIMITIVE)(g, nullptr, dots ? 4 : 2, 0x44, g_vertices.data(), 0x14,
                                                       static_cast<int>(g_vertices.size()));
}

}  // namespace

void install_snow() {
    // sub esp,0x34 / mov eax,[ecx+0xba8]
    const uint8_t start[] = {0x83, 0xEC, 0x34, 0x8B, 0x81, 0xA8, 0x0B, 0x00, 0x00};
    patch::redirect(DRAW_SNOW, start, sizeof start, reinterpret_cast<void*>(&draw_snow), "Graphics_DrawSnow");
}
