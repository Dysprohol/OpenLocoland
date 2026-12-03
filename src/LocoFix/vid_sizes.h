// The sizes a picture gives a type whose row has none (docs/dev/mods.md "Sizes from the picture").
//
// An object type's sizeX, sizeY and sizeZ are pixels: the box the engine picks it by in play (GetSpriteScr, 0x41fe80:
// x within half sizeX of the object's x, the screen y from (y - z) - sizeZ - half sizeY to (y - z) + half sizeY) and the
// box shells and blasts hit. A new type of a mod that leaves them out gets them from its picture at the merge
// (mods_merge.h apply_mod, res_tool.py the same rule): the looks it stands in - the first frame of each of its nDir
// directions, as the engine picks them (Object_SetDirection: direction * the frames a direction of its first animation
// with frames) -, each measured around the object's place, the middle of the picture's box (SpriteVid_Draw):
//
//   sizeX  the drawn pixels' width,
//   sizeY  two thirds of sizeX - the ground under a round thing seen at the game's camera pitch (about 40 degrees:
//          sin 40.5 = 0.65) is that much shallower on the screen than wide, and the authors gave most types so,
//   sizeZ  the tallest pixel's height (depth / 8 - 128, imageFlags 1 | 4 | 8 as the game's sprites); a picture without
//          its pixels' heights: how far its drawn rows reach above its middle,
//
// each the lower median over the looks (a tree whose looks are different trees gets a typical one's, a car turning
// through 32 a middle one's), at least 1. Measured on the game's own 338 placeable types with pictures and heights
// against their authors' sizes: the middle error 16-31 % for trees, bushes and decorations, 21-22 % for the cars' sizeX
// and sizeY (docs/dev/mods.md "Sizes from the picture" has the table). Nothing of the game here: only the .vid layout
// (formats.md "objects.res"); tools/test_mods.py checks that the C++ and res_tool.py give the same.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace vid_sizes {

constexpr int DEFAULT_X = 30, DEFAULT_Y = 20, DEFAULT_Z = 30;   // a picture that cannot be read: the game's bushes' (936)

struct Sizes {
    int x = DEFAULT_X, y = DEFAULT_Y, z = DEFAULT_Z;
    bool heights = false;   // sizeZ from the pixels' heights (else from the rows above the middle)
};

inline uint32_t rd32(const std::string& s, size_t o) {
    uint32_t v;
    std::memcpy(&v, s.data() + o, 4);
    return v;
}
inline int rd16(const std::string& s, size_t o) { return static_cast<int16_t>(static_cast<uint8_t>(s[o]) | static_cast<uint8_t>(s[o + 1]) << 8); }
inline int rdu16(const std::string& s, size_t o) { return static_cast<uint8_t>(s[o]) | static_cast<uint8_t>(s[o + 1]) << 8; }

// The records of the chunks HEAD and DATA of a .vid's bytes (the RES container, as mod_icons.h read_chunks walks it);
// false when the container does not read.
inline bool vid_records(const std::string& data, std::string& head, std::vector<std::string>& frames, bool& has_head, bool& has_data) {
    has_head = has_data = false;
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "VID ") != 0) return false;
    size_t o = 12;
    while (o + 12 <= data.size()) {
        const std::string id = data.substr(o, 4);
        const uint32_t size = rd32(data, o + 4), flags = rd32(data, o + 8);
        if (size > data.size() - o - 8) return false;
        const size_t end = o + 8 + size;
        uint32_t count = flags;
        size_t r = o + 12;
        if (flags & 0x80000000u) {
            if (o + 20 > data.size()) return false;
            count = rd32(data, o + 16);
            r = o + 20;
        }
        std::vector<std::string> records;
        for (uint32_t i = 0; i < count; ++i) {
            if (r + 4 > end || rd32(data, r) > end - r - 4) return false;
            const uint32_t n = rd32(data, r);
            records.push_back(data.substr(r + 4, n));
            r += 4 + n;
        }
        if (id == "HEAD" && !has_head && !records.empty()) {
            head = records[0];
            has_head = true;
        } else if (id == "DATA" && !has_data) {
            frames = std::move(records);
            has_data = true;
        }
        o = end + (size & 1);
    }
    return true;
}

// One look's frame measured: its drawn width, its tallest pixel, how far it reaches above the middle. False when the
// frame does not read or draws nothing.
inline bool look(const std::vector<std::string>& frames, int frame, int pixel, bool heights, int h, int& width, int& top_z, int& above) {
    for (int hops = 0; hops < 8; ++hops) {   // a frame of size 2 reuses another (its number after the size)
        if (frame < 0 || frame >= static_cast<int>(frames.size())) return false;
        const std::string& rec = frames[static_cast<size_t>(frame)];
        if (rec.size() == 6 && rd32(rec, 0) == 2) {
            frame = rd16(rec, 4);
            continue;
        }
        if (rec.size() < 6) return false;
        const int points = rd16(rec, 4);
        if (points < 0) return false;
        size_t o = 6 + static_cast<size_t>(points) * 6;
        if (o + 4 > rec.size()) return false;
        const int first = rd16(rec, o), rows = rd16(rec, o + 2);
        o += 4;
        if (rows < 0) return false;
        int x0 = 0, x1 = -1, y0 = 0, z = 0;
        for (int y = 0; y < rows; ++y)
            for (int x = 0;;) {
                if (o + 2 > rec.size()) return false;
                const int skip = static_cast<uint8_t>(rec[o]), count = static_cast<uint8_t>(rec[o + 1]);
                o += 2;
                if (!skip && !count) break;
                x += skip;
                if (o + static_cast<size_t>(count) * pixel > rec.size()) return false;
                if (count) {
                    if (x1 < x0) {
                        x0 = x, x1 = x + count - 1, y0 = first + y;
                    } else {
                        x0 = (std::min)(x0, x), x1 = (std::max)(x1, x + count - 1), y0 = (std::min)(y0, first + y);
                    }
                    if (heights)
                        for (int k = 0; k < count; ++k) z = (std::max)(z, rdu16(rec, o + 2 * static_cast<size_t>(k)) / 8 - 128);
                }
                o += static_cast<size_t>(count) * pixel;
                x += count;
            }
        if (x1 < x0) return false;
        width = x1 - x0 + 1;
        top_z = z;
        above = (std::max)(0, h / 2 - y0);
        return true;
    }
    return false;
}

inline int lower_median(std::vector<int> v) {
    std::sort(v.begin(), v.end());
    return v[(v.size() - 1) / 2];
}

// The sizes of a picture's bytes for a type of `n_dir` directions whose looks are `step` frames apart (the frames a
// direction of its first animation with frames); false and `why` when it cannot tell (then `out` keeps the default).
inline bool measure(const std::string& data, int n_dir, int step, Sizes& out, std::string& why) {
    out = Sizes();
    std::string head;
    std::vector<std::string> frames;
    bool has_head = false, has_data = false;
    if (!vid_records(data, head, frames, has_head, has_data)) return why = "not a picture file", false;
    if (!has_head || !has_data || head.size() < 10) return why = "no HEAD or DATA", false;
    const int flags = rdu16(head, 0), h = rd16(head, 8);
    if (flags & (0x20 | 0x80)) return why = "a texture picture, not a sprite", false;
    if (flags & 0x100) return why = "compressed frames", false;
    const bool heights = (flags & 0xf) == 0xd;
    const int pixel = ((flags & 8) ? 1 : 2) + ((flags & 4) ? 2 : 0);
    const int looks = (std::min)((std::max)(n_dir, 1), static_cast<int>(frames.size()));
    std::vector<int> widths, tops;
    for (int k = 0; k < looks; ++k) {
        const long long frame = static_cast<long long>(k) * step;
        int width = 0, top_z = 0, above = 0;
        if (frame >= 0 && frame < static_cast<long long>(frames.size()) &&
            look(frames, static_cast<int>(frame), pixel, heights, h, width, top_z, above)) {
            widths.push_back(width);
            tops.push_back(heights ? top_z : above);
        }
    }
    if (widths.empty()) return why = "no drawn pixels in its frames", false;
    out.x = (std::max)(1, lower_median(widths));
    out.y = (std::max)(1, (2 * out.x + 1) / 3);
    out.z = (std::max)(1, lower_median(tops));
    out.heights = heights;
    return true;
}

}  // namespace vid_sizes
