// Objects' shadows baked into the ground's picture (the editor's Bake, editor_ground.cpp; engine.md "Shadows").
//
// SpriteVid_DrawShadow (0x451df0) draws an object's shadow as a volume: for each of its frame's shadow points (x, y in
// the image, a height dh; the frame's data, as mirrored.cpp reads it) a vertex at the point's height H = dh + the
// object's z - on the screen (X, Y - H), depth 8 H + 1024 in the z-buffer's 16 bits - and one on the ground beside it,
// (X + 0.35 H, Y - 0.7 H) at height 0 (depth 1024), where X, Y are the point's place (the object's x and y less half
// the image, plus the point's). The pairs make a closed strip; its faces toward the viewer (drawn clockwise) darken
// where they are not behind what the z-buffer holds, its faces away lighten the same way: ground inside the volume
// keeps one darkening. Here the same strip is laid over the ground's picture in software against the picture's own
// depth (the z-buffer's ground is that depth): a pixel is under the shadow where more faces toward the viewer than
// away from it pass there. The plants have one still frame (no plant or stone of objects.res sways or bobs; VID
// flag 0x10000, bobbing, is on none of them): the baked shadow is the live one.
//
// The mark is a command of the object's own stack, as mirrored.cpp's: {ACT_SHADOW_BAKED 172, 0, 0, MAGIC}, saved
// with the map; in play it goes out of the stack into a list here before the engine can see it. A marked object's
// own shadow is not drawn (mirrored.cpp's wrapper of SpriteVid's shadow asks shadow_bake::is): its shadow is in the
// picture. The original game, without LocoFix, drops the act it does not know and draws the shadow too - there the
// ground under it is darkened twice.
#include "shadow_bake.h"
#include "mirrored.h"
#include "patch.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace {

constexpr uintptr_t SPRITE_VID_VTABLE = 0x4755c8;
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom

// GameObject, Vid, SpriteVid (re/types.txt)
constexpr size_t O_CREATE_TIME = 0x18, O_VID = 0x1c, O_COMMANDS = 0x58, O_X = 0x30, O_Y = 0x34, O_Z = 0x38;
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16;
constexpr size_t V_FLAGS = 0x14, V_IMAGE_WIDTH = 0x2a6, V_IMAGE_HEIGHT = 0x2a8;
constexpr uint32_t V_NO_SHADOW = 0x400;   // SpriteVid_DrawShadow draws nothing for a VID with this flag

// the engine's constants (0x475afc, 0x475af8; the depth 0x475430, 0x475434 as 16 bits)
constexpr float SHADOW_X = 0.35f, SHADOW_Y = 0.7f;
constexpr float DEPTH_PER_LEVEL = 8, DEPTH_GROUND = 1024;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);

int mark_index(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    if (count <= 0) return -1;
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (!items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == shadow_bake::ACT_SHADOW_BAKED && items[4 * i + 3] == shadow_bake::MAGIC) return i;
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

// The marked objects of a level that is played (their commands are out of their stacks), as mirrored.cpp's.
struct Played {
    uint8_t* vid;
    uint32_t created;
};
std::unordered_map<uint8_t*, Played> g_played;

using Vertex = shadow_bake::Point;

int get16(const uint8_t* p) {
    short v;
    std::memcpy(&v, p, 2);
    return v;
}

}  // namespace

namespace shadow_bake {

bool casts(uint8_t* o) {
    uint8_t* vid = o ? at<uint8_t*>(o, O_VID) : nullptr;
    if (!vid || at<uintptr_t>(vid, 0) != SPRITE_VID_VTABLE || (at<uint32_t>(vid, V_FLAGS) & V_NO_SHADOW)) return false;
    const uint8_t* end = nullptr;
    const uint8_t* f = mirrored::frame(o, &end);
    return f && f + 2 <= end && get16(f) > 0;
}

}  // namespace shadow_bake

namespace {

// The strip of the object's shadow on the picture (its top left corner at left, top): per point the vertex at its height,
// then the one on the ground; closed by the first two again. Empty for an object that casts none. With `at` the object
// stands there (x, y, z) instead of where it is.
std::vector<Vertex> strip(uint8_t* o, float left, float top, const float* at_place = nullptr) {
    std::vector<Vertex> v;
    if (!shadow_bake::casts(o)) return v;
    uint8_t* vid = at<uint8_t*>(o, O_VID);
    const uint8_t* end = nullptr;
    const uint8_t* f = mirrored::frame(o, &end);   // as it is drawn: turned over for an object marked so
    const int n = get16(f);
    if (n <= 0 || f + 2 + 6 * n > end) return v;
    const float ox = at_place ? at_place[0] : at<float>(o, O_X), oy = at_place ? at_place[1] : at<float>(o, O_Y),
                oz = at_place ? at_place[2] : at<float>(o, O_Z);
    const float bx = ox - at<short>(vid, V_IMAGE_WIDTH) / 2 - left;   // the engine halves the size as an int
    const float by = oy - at<short>(vid, V_IMAGE_HEIGHT) / 2 - top;
    v.reserve(static_cast<size_t>(2 * n + 2));
    for (int k = 0; k < n; ++k) {
        const uint8_t* q = f + 2 + 6 * k;
        const float x = bx + get16(q), y = by + get16(q + 2), height = get16(q + 4) + oz;
        v.push_back({x, y - height, height * DEPTH_PER_LEVEL + DEPTH_GROUND});
        v.push_back({x + height * SHADOW_X, y - height * SHADOW_Y, DEPTH_GROUND});
    }
    v.push_back(v[0]);
    v.push_back(v[1]);
    return v;
}

bool strip_box(const std::vector<Vertex>& v, int& x0, int& y0, int& x1, int& y1) {
    if (v.empty()) return false;
    float fx0 = v[0].x, fy0 = v[0].y, fx1 = fx0, fy1 = fy0;
    for (const Vertex& p : v) {
        fx0 = (std::min)(fx0, p.x);
        fy0 = (std::min)(fy0, p.y);
        fx1 = (std::max)(fx1, p.x);
        fy1 = (std::max)(fy1, p.y);
    }
    x0 = static_cast<int>(std::floor(fx0));
    y0 = static_cast<int>(std::floor(fy0));
    x1 = static_cast<int>(std::ceil(fx1));
    y1 = static_cast<int>(std::ceil(fy1));
    return true;
}

}  // namespace

namespace shadow_bake {

bool box(uint8_t* o, float left, float top, int& x0, int& y0, int& x1, int& y1, const float* place) {
    return strip_box(strip(o, left, top, place), x0, y0, x1, y1);
}

std::vector<Point> strip_of(uint8_t* o, float left, float top) { return strip(o, left, top); }

bool strip_box(const std::vector<Point>& v, int& x0, int& y0, int& x1, int& y1) { return ::strip_box(v, x0, y0, x1, y1); }

int lay(const std::vector<Point>& v, const uint16_t* depth, int w, int h, int cx0, int cy0, int cx1, int cy1, int rows_from, int rows_to,
        uint8_t* mask) {
    if (!depth || !mask || w <= 0 || h <= 0) return 0;
    int sx0, sy0, sx1, sy1;
    if (!::strip_box(v, sx0, sy0, sx1, sy1)) return 0;
    // the strip's box on the picture, within the clip and its rows rows_from..rows_to (a part of the pool's: what a pixel
    // gets depends on the strip and the depth alone, so the rows may be laid apart)
    const int bx0 = (std::max)({0, cx0, sx0}), by0 = (std::max)({0, cy0, sy0, rows_from});
    const int bx1 = (std::min)({w - 1, cx1, sx1}), by1 = (std::min)({h - 1, cy1, sy1, rows_to});
    if (bx1 < bx0 || by1 < by0) return 0;
    const int bw = bx1 - bx0 + 1, bh = by1 - by0 + 1, mw = cx1 - cx0 + 1;
    std::vector<signed char> count(static_cast<size_t>(bw) * bh, 0);
    // each triangle of the strip (every second one the other way round, as Direct3D takes a strip): its pixels whose
    // centre (the pixel's integer point: Direct3D 7) it covers, where the face is not behind the ground's depth
    for (size_t i = 0; i + 2 < v.size(); ++i) {
        Vertex a = v[i], b = v[i + 1], c = v[i + 2];
        if (i & 1) std::swap(a, b);
        const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (area == 0) continue;
        const signed char step = area > 0 ? 1 : -1;   // clockwise on the screen: a face toward the viewer
        if (area < 0) std::swap(b, c);                 // the edge tests below for one winding
        const float inv = 1.0f / std::fabs(area);
        const int tx0 = (std::max)(bx0, static_cast<int>(std::ceil((std::min)({a.x, b.x, c.x}))));
        const int tx1 = (std::min)(bx1, static_cast<int>(std::floor((std::max)({a.x, b.x, c.x}))));
        const int ty0 = (std::max)(by0, static_cast<int>(std::ceil((std::min)({a.y, b.y, c.y}))));
        const int ty1 = (std::min)(by1, static_cast<int>(std::floor((std::max)({a.y, b.y, c.y}))));
        for (int py = ty0; py <= ty1; ++py)
            for (int px = tx0; px <= tx1; ++px) {
                const float sx = static_cast<float>(px), sy = static_cast<float>(py);
                const float wa = (c.x - b.x) * (sy - b.y) - (c.y - b.y) * (sx - b.x);
                const float wb = (a.x - c.x) * (sy - c.y) - (a.y - c.y) * (sx - c.x);
                const float wc = (b.x - a.x) * (sy - a.y) - (b.y - a.y) * (sx - a.x);
                if (wa < 0 || wb < 0 || wc < 0) continue;
                const float d = (wa * a.depth + wb * b.depth + wc * c.depth) * inv;
                if (d < depth[static_cast<size_t>(py) * w + px]) continue;   // behind the ground: GREATEREQUAL fails
                count[static_cast<size_t>(py - by0) * bw + (px - bx0)] += step;
            }
    }
    int added = 0;
    for (int py = 0; py < bh; ++py)
        for (int px = 0; px < bw; ++px)
            if (count[static_cast<size_t>(py) * bw + px] > 0) {
                uint8_t& m = mask[static_cast<size_t>(by0 + py - cy0) * mw + (bx0 + px - cx0)];
                if (!m) ++added;
                m = 1;
            }
    return added;
}

int add(uint8_t* o, const uint16_t* depth, int w, int h, float left, float top, int cx0, int cy0, int cx1, int cy1, uint8_t* mask) {
    return lay(strip(o, left, top), depth, w, h, cx0, cy0, cx1, cy1, cy0, cy1, mask);
}

bool is(uint8_t* o) {
    if (!o) return false;
    if (mark_index(o) >= 0) return true;
    if (g_played.empty()) return false;
    const auto it = g_played.find(o);
    return it != g_played.end() && it->second.vid == at<uint8_t*>(o, O_VID) && it->second.created == at<uint32_t>(o, O_CREATE_TIME);
}

void set(uint8_t* o, bool on) {
    if (!o) return;
    take_mark(o);
    g_played.erase(o);
    if (on) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_SHADOW_BAKED, 0, 0, MAGIC);
}

}  // namespace shadow_bake

void shadow_bake_level_loaded(void* w, bool held) {
    g_played.clear();
    if (!w) return;
    int count = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* o = items[i];
            if (!o || mark_index(o) < 0) continue;
            ++count;
            if (held) continue;
            g_played[o] = {at<uint8_t*>(o, O_VID), at<uint32_t>(o, O_CREATE_TIME)};
            take_mark(o);
        }
    }
    if (count) patch::log("shadow bake: %d objects of the map have their shadows in the ground's picture%s", count,
                          held ? "" : " (their marks kept out of the engine's way while it plays)");
}
