// Shadow points for a sprite picture that has none (docs/dev/mods.md "Turning, shadow and where the object stands").
//
// The engine draws an object's shadow from points stored at the start of each frame of its .vid (SpriteVid_DrawShadow,
// 0x451df0: short n, then n x (x, y, z) shorts; formats.md "objects.res"): a strip from each point at its height down to
// the ground, x + 0.35 z, y - 0.7 z. A frame with n = 0 casts no shadow, and that is what a picture made by a tool that
// does not know the points has. The game's own sprites hold the outline of each frame's picture there: about every
// third pixel of the outline, each as (x, y + z, z) with z the pixel's height (depth / 8 - 128) - measured on the game's
// trees and bushes (VIDs 122, 123, 134, 936: 38-56 of their 50-58 points are outline pixels so, the rest within a few
// pixels), the rule the example mod's to_vid.py writes them by. A picture with the pixels' heights (imageFlags 1 | 4 | 8,
// as the game's own) gets points made by that rule here: the outline of the frame's largest piece (8-connected),
// traced clockwise from its top-left pixel, every third pixel, at most 255 points (SpriteVid_DrawShadow's buffer on
// the stack holds 2 n + 2 vertices of 24 bytes in 0x3000 bytes). A picture without heights has no height for a point,
// so nothing is made for it: its shadow would be a guess. Nothing of the game is in here (tools/test_vid_shadow.cpp
// uses it alone); mods.cpp serves the made copy in place of the mod's own file.
#pragma once

#include "mod_icons.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace vid_shadow {

constexpr int MOST_POINTS = 255;

struct Frame {
    int top = 0, rows = 0, width = 0;   // the drawn rows' place and the grid's width
    std::vector<int> height;            // rows x width: a pixel's height + 1, 0 where nothing is drawn
};

// The pixels of a frame record (after its container length: int size, short n, n points, short top, short rows, the
// rows' runs) with 2 bytes of height and 1 of colour a pixel; false when it does not read so.
inline bool read_frame(const std::string& rec, Frame& f, size_t& points_at, int& points) {
    if (rec.size() < 10) return false;
    points = static_cast<int16_t>(mod_icons::s16(rec, 4));
    if (points < 0) return false;
    points_at = 6;
    size_t o = 6 + static_cast<size_t>(points) * 6;
    if (o + 4 > rec.size()) return false;
    f.top = static_cast<int16_t>(mod_icons::s16(rec, o));
    f.rows = static_cast<int16_t>(mod_icons::s16(rec, o + 2));
    o += 4;
    if (f.top < 0 || f.rows < 0) return false;
    struct Run {
        int y, x, count;
        size_t at;
    };
    std::vector<Run> runs;
    for (int y = 0; y < f.rows; ++y)
        for (int x = 0;;) {
            if (o + 2 > rec.size()) return false;
            const int skip = static_cast<uint8_t>(rec[o]), count = static_cast<uint8_t>(rec[o + 1]);
            o += 2;
            if (!skip && !count) break;
            x += skip;
            if (o + static_cast<size_t>(count) * 3 > rec.size()) return false;
            if (count) runs.push_back({y, x, count, o});
            o += static_cast<size_t>(count) * 3;
            x += count;
        }
    if (o != rec.size()) return false;
    f.width = 0;
    for (const Run& r : runs) f.width = (std::max)(f.width, r.x + r.count);
    f.height.assign(static_cast<size_t>(f.width) * f.rows, 0);
    for (const Run& r : runs)
        for (int k = 0; k < r.count; ++k)
            f.height[static_cast<size_t>(r.y) * f.width + r.x + k] = (std::max)(0, mod_icons::s16(rec, r.at + 2 * k) / 8 - 128) + 1;
    return true;
}

// The shadow points of a frame: (x, y + z, z) of every third pixel of its largest piece's outline (y counted from the
// picture's top, as the engine reads them).
inline std::vector<int> outline_points(const Frame& f) {
    const int w = f.width, h = f.rows;
    const auto inside = [&](int x, int y) { return x >= 0 && x < w && y >= 0 && y < h && f.height[static_cast<size_t>(y) * w + x]; };
    // the largest 8-connected piece
    std::vector<int> piece(static_cast<size_t>(w) * h, -1);
    int best = -1, best_size = 0, start = -1;
    std::vector<int> stack;
    for (int i = 0, id = 0; i < w * h; ++i) {
        if (!f.height[static_cast<size_t>(i)] || piece[static_cast<size_t>(i)] >= 0) continue;
        int size = 0;
        stack.assign(1, i);
        piece[static_cast<size_t>(i)] = id;
        while (!stack.empty()) {
            const int p = stack.back();
            stack.pop_back();
            ++size;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int x = p % w + dx, y = p / w + dy;
                    if (inside(x, y) && piece[static_cast<size_t>(y) * w + x] < 0) {
                        piece[static_cast<size_t>(y) * w + x] = id;
                        stack.push_back(y * w + x);
                    }
                }
        }
        if (size > best_size) best = id, best_size = size, start = i;   // its first pixel in row order: top-left
        ++id;
    }
    if (best < 0) return {};
    const auto mine = [&](int x, int y) { return inside(x, y) && piece[static_cast<size_t>(y) * w + x] == best; };
    // Moore-neighbour trace, clockwise (on the screen, y down), entered from the west; it ends where it leaves the start
    // pixel the way it first left it (Jacob's rule: a thin spur goes back through the start without closing the outline)
    static const int NX[8] = {-1, -1, 0, 1, 1, 1, 0, -1}, NY[8] = {0, -1, -1, -1, 0, 1, 1, 1};
    std::vector<std::pair<int, int>> path{{start % w, start / w}};
    int cx = start % w, cy = start / w, back = 0, first = -1;
    for (size_t guard = 0; guard < static_cast<size_t>(8) * w * h + 8; ++guard) {
        int d = -1;
        for (int s = 0; s < 8 && d < 0; ++s)
            if (mine(cx + NX[(back + 1 + s) % 8], cy + NY[(back + 1 + s) % 8])) d = (back + 1 + s) % 8;
        if (d < 0) break;   // a single pixel
        const bool at_start = cx == path[0].first && cy == path[0].second;
        if (at_start && d == first) break;
        if (at_start && first < 0) first = d;
        back = (d + 4) % 8;
        cx += NX[d];
        cy += NY[d];
        path.emplace_back(cx, cy);
    }
    if (path.size() > 1 && path.back() == path.front()) path.pop_back();
    std::vector<std::pair<int, int>> pts;
    for (size_t i = 0; i < path.size(); i += 3) pts.push_back(path[i]);
    while (pts.size() > static_cast<size_t>(MOST_POINTS)) {
        std::vector<std::pair<int, int>> half;
        for (size_t i = 0; i < pts.size(); i += 2) half.push_back(pts[i]);
        pts.swap(half);
    }
    std::vector<int> out;
    for (const auto& [x, y] : pts) {
        const int z = f.height[static_cast<size_t>(y) * w + x] - 1, row = f.top + y;
        out.insert(out.end(), {x, row + z, z});
    }
    return out;
}

// What a picture's bytes are for its shadow.
enum class Kind {
    Has,        // its frames hold shadow points (its author's, or the game's): kept as it is
    Made,       // none, with heights: `out` is the picture with points made
    NoHeights,  // none, and a sprite without its pixels' heights: nothing to make them from
    NotSprite,  // not a sprite picture this reads (a texture, compressed frames, another layout): kept as it is
};

// The picture's bytes with shadow points made for every frame that has none, when no frame has any (a picture with
// some points is its author's choice); `frames` the frames given points.
inline Kind with_shadow(const std::string& data, std::string& out, int& frames, std::string& why) {
    frames = 0;
    std::vector<mod_icons::Chunk> chunks;
    if (!mod_icons::read_chunks(data, "VID ", chunks)) return why = "not a picture file", Kind::NotSprite;
    const mod_icons::Chunk* head = mod_icons::find(chunks, "HEAD");
    mod_icons::Chunk* records = nullptr;
    for (mod_icons::Chunk& c : chunks)
        if (c.id == "DATA") records = &c;
    if (!head || head->records.empty() || head->records[0].size() < 10 || !records) return why = "no HEAD or DATA", Kind::NotSprite;
    const uint16_t flags = mod_icons::s16(head->records[0], 0);
    if (flags & (0x20 | 0x80)) return why = "a texture picture", Kind::NotSprite;
    if (flags & 0x100) return why = "compressed frames", Kind::NotSprite;
    // its frames' points: any at all, and whether every frame reads
    bool any = false, heights = (flags & 0xf) == 0xd;
    for (const std::string& rec : records->records) {
        if (rec.size() == 6 && mods_merge::u32(rec, 0) == 2) continue;   // a frame that reuses another
        if (rec.size() < 6) return why = "a short frame", Kind::NotSprite;
        any = any || static_cast<int16_t>(mod_icons::s16(rec, 4)) != 0;
    }
    if (any) return Kind::Has;
    if (!heights) {
        char hex[16];
        std::snprintf(hex, sizeof hex, "%x", flags);
        why = std::string("no heights of its pixels (imageFlags 0x") + hex + ", not 0xd: 1 | 4 | 8)";
        return Kind::NoHeights;
    }
    for (std::string& rec : records->records) {
        if (rec.size() == 6 && mods_merge::u32(rec, 0) == 2) continue;
        Frame f;
        size_t at = 0;
        int points = 0;
        if (!read_frame(rec, f, at, points)) return why = "a frame that does not read as a sprite's with heights", Kind::NotSprite;
        const std::vector<int> p = outline_points(f);
        if (p.empty()) continue;
        std::string body = rec.substr(0, 4);
        const int16_t n = static_cast<int16_t>(p.size() / 3);
        body.append(reinterpret_cast<const char*>(&n), 2);
        for (int v : p) {
            const int16_t s = static_cast<int16_t>(v);
            body.append(reinterpret_cast<const char*>(&s), 2);
        }
        body += rec.substr(at + static_cast<size_t>(points) * 6);
        const uint32_t size = static_cast<uint32_t>(body.size() - 4);
        body.replace(0, 4, mods_merge::le32(size));
        rec = body;
        ++frames;
    }
    if (!frames) return why = "no drawn pixels", Kind::NotSprite;
    out = mod_icons::write_chunks(chunks, "VID ");
    return Kind::Made;
}

}  // namespace vid_shadow
