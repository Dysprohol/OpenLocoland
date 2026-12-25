// Icons of the mods' object types (docs/dev/mods.md "Icons"): the state bar, a factory's panel, a train's window and the
// editor show a unit by a frame of the game's icon atlas (VID 455, vid\455icon.vid, 40 x 40 cells; its copies for the
// interface at two and three times, VIDs 1102 and 1152, 80 and 120), the frame its weapon's iconFrame names (of the
// gun on a car when it has one). A mod's type gets a frame of its own there: the mod's own picture
// (icons\<name>.png) or one made from the type's own picture - its standing frame, a car with its gun on it - in the
// game's look: grey on the dark cell with the gold edge. This header holds the pictures' side, nothing of the game
// running: reading a sprite .vid's frame, making the icon, adding frames to an atlas file (tools/test_mod_icons.cpp
// uses it alone); mods.cpp gives the types their frames and serves the atlases.
#pragma once

#include "mods_merge.h"

#include <wincodec.h>

#include <cmath>
#include <functional>
#include <map>
#include <tuple>

namespace mod_icons {

// A picture, 0xAARRGGBB a pixel, row by row.
struct Picture {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    uint32_t& at(int x, int y) { return px[static_cast<size_t>(y) * w + x]; }
    uint32_t at(int x, int y) const { return px[static_cast<size_t>(y) * w + x]; }
};

inline Picture blank(int w, int h) {
    Picture p;
    p.w = w;
    p.h = h;
    p.px.assign(static_cast<size_t>(w) * h, 0);
    return p;
}

// ---- the RES container of a .vid (formats.md "Container"): chunks of records ----

struct Chunk {
    std::string id;
    uint32_t flags = 0x80000000u, extra = 0;
    std::vector<std::string> records;
};

inline bool read_chunks(const std::string& data, const char* kind, std::vector<Chunk>& out) {
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, kind) != 0) return false;
    size_t o = 12;
    while (o + 12 <= data.size()) {
        Chunk c;
        c.id = data.substr(o, 4);
        const uint32_t size = mods_merge::u32(data, o + 4), flags = mods_merge::u32(data, o + 8);
        const size_t end = o + 8 + size;
        if (end > data.size()) return false;
        uint32_t count = flags;
        size_t r = o + 12;
        if (flags & 0x80000000u) {
            c.flags = flags;
            c.extra = mods_merge::u32(data, o + 12);
            count = mods_merge::u32(data, o + 16);
            r = o + 20;
        } else {
            c.flags = 0;
        }
        for (uint32_t i = 0; i < count; ++i) {
            if (r + 4 > end || r + 4 + mods_merge::u32(data, r) > end) return false;
            const uint32_t n = mods_merge::u32(data, r);
            c.records.push_back(data.substr(r + 4, n));
            r += 4 + n;
        }
        out.push_back(std::move(c));
        o = end + (size & 1);
    }
    return true;
}

inline std::string write_chunks(const std::vector<Chunk>& chunks, const char* kind) {
    std::string body;
    uint32_t unpadded = 4;
    for (size_t i = 0; i < chunks.size(); ++i) {
        const Chunk& c = chunks[i];
        std::string payload = c.flags & 0x80000000u ? mods_merge::le32(c.flags) + mods_merge::le32(c.extra) +
                                                          mods_merge::le32(static_cast<uint32_t>(c.records.size()))
                                                    : mods_merge::le32(static_cast<uint32_t>(c.records.size()));
        for (const std::string& r : c.records) payload += mods_merge::le32(static_cast<uint32_t>(r.size())) + r;
        body += c.id + mods_merge::le32(static_cast<uint32_t>(payload.size())) + payload;
        unpadded += 8 + static_cast<uint32_t>(payload.size());
        if ((payload.size() & 1) && i + 1 < chunks.size()) body += '\0';
    }
    return std::string("RES ") + mods_merge::le32(unpadded) + kind + body;
}

inline const Chunk* find(const std::vector<Chunk>& chunks, const char* id) {
    for (const Chunk& c : chunks)
        if (c.id == id) return &c;
    return nullptr;
}

inline uint16_t s16(const std::string& s, size_t o) { return static_cast<uint16_t>(static_cast<uint8_t>(s[o]) | static_cast<uint8_t>(s[o + 1]) << 8); }

inline uint32_t from_565(uint16_t v) {
    const uint32_t r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    return 0xff000000u | ((r * 255 + 15) / 31) << 16 | ((g * 255 + 31) / 63) << 8 | (b * 255 + 15) / 31;
}
inline uint16_t to_565(uint32_t c) {
    const uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    return static_cast<uint16_t>(((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | (b * 31 + 127) / 255);
}

// ---- a sprite .vid's frame (formats.md "objects.res": the image) ----

// Frame `frame` of a sprite picture file's bytes; false and `why` when it is not one this reads (a texture picture,
// compressed frames, a short record). The second form takes the file's chunks read once (642: a picture's average reads
// many frames of one file).
inline bool sprite_frame(const std::vector<Chunk>& chunks, int frame, Picture& out, std::string& why);
inline bool sprite_frame(const std::string& data, int frame, Picture& out, std::string& why) {
    std::vector<Chunk> chunks;
    if (!read_chunks(data, "VID ", chunks)) {
        why = "not a picture file";
        return false;
    }
    return sprite_frame(chunks, frame, out, why);
}
inline bool sprite_frame(const std::vector<Chunk>& chunks, int frame, Picture& out, std::string& why) {
    const Chunk* head = find(chunks, "HEAD");
    const Chunk* frames = find(chunks, "DATA");
    if (!head || head->records.empty() || head->records[0].size() < 10 || !frames) {
        why = "no HEAD or DATA";
        return false;
    }
    const std::string& h = head->records[0];
    const uint16_t flags = s16(h, 0);
    const int w = static_cast<int16_t>(s16(h, 6)), ht = static_cast<int16_t>(s16(h, 8));
    if (flags & (0x20 | 0x80)) {
        why = "a texture picture, not a sprite";
        return false;
    }
    if (flags & 0x100) {
        why = "compressed frames";
        return false;
    }
    uint32_t palette[256] = {};
    const bool indexed = (flags & 8) != 0, heights = (flags & 4) != 0;
    if (indexed) {
        const Chunk* pal = find(chunks, "PAL ");
        if (!pal || pal->records.empty()) {
            why = "no palette";
            return false;
        }
        const std::string& p = pal->records[0];
        const bool bgra = (flags & 0x10) != 0;
        for (int i = 0; i < 256; ++i) {
            if (bgra && p.size() >= 1024) {
                palette[i] = 0xff000000u | static_cast<uint8_t>(p[i * 4 + 2]) << 16 | static_cast<uint8_t>(p[i * 4 + 1]) << 8 |
                             static_cast<uint8_t>(p[i * 4]);
            } else if (p.size() >= 768) {
                palette[i] = 0xff000000u | static_cast<uint8_t>(p[i * 3]) << 16 | static_cast<uint8_t>(p[i * 3 + 1]) << 8 |
                             static_cast<uint8_t>(p[i * 3 + 2]);
            }
        }
    }
    for (int hops = 0; hops < 8; ++hops) {   // a record of 2 bytes reuses an earlier frame
        if (frame < 0 || frame >= static_cast<int>(frames->records.size())) {
            why = "no frame " + std::to_string(frame);
            return false;
        }
        const std::string& rec = frames->records[frame];
        if (rec.size() == 2) {
            frame = static_cast<int16_t>(s16(rec, 0));
            continue;
        }
        out = blank(w, ht);
        if (rec.size() < 6) {
            why = "a short frame";
            return false;
        }
        size_t o = 4;
        const int points = static_cast<int16_t>(s16(rec, o));
        o += 2 + static_cast<size_t>(points) * 6;
        if (o + 4 > rec.size()) {
            why = "a short frame";
            return false;
        }
        const int top = static_cast<int16_t>(s16(rec, o)), rows = static_cast<int16_t>(s16(rec, o + 2));
        o += 4;
        for (int y = top; y < top + rows; ++y) {
            int x = 0;
            for (;;) {
                if (o + 2 > rec.size()) {
                    why = "a short frame";
                    return false;
                }
                const int skip = static_cast<uint8_t>(rec[o]), count = static_cast<uint8_t>(rec[o + 1]);
                o += 2;
                if (skip == 0 && count == 0) break;
                x += skip;
                if (heights) o += static_cast<size_t>(count) * 2;
                for (int k = 0; k < count; ++k, ++x) {
                    uint32_t c;
                    if (indexed) {
                        if (o >= rec.size()) return why = "a short frame", false;
                        c = palette[static_cast<uint8_t>(rec[o++])];
                    } else {
                        if (o + 2 > rec.size()) return why = "a short frame", false;
                        c = from_565(s16(rec, o));
                        o += 2;
                    }
                    if (x >= 0 && x < w && y >= 0 && y < ht) out.at(x, y) = c;
                }
            }
        }
        return true;
    }
    why = "frames that reuse each other in a circle";
    return false;
}

// ---- the icon ----

// A layer of the made icon: a sprite frame drawn with its middle at (dx, dy) from the type's place.
struct Layer {
    Picture picture;
    float dx = 0, dy = 0;
};

// The bilinear colour of a picture at (x, y), premultiplied (0..255 each) into `c`.
inline void sample(const Picture& p, float x, float y, float c[4]) {
    c[0] = c[1] = c[2] = c[3] = 0;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const int xi = x0 + i, yi = y0 + j;
            if (xi < 0 || yi < 0 || xi >= p.w || yi >= p.h) continue;
            const float wgt = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
            const uint32_t v = p.at(xi, yi);
            const float a = (v >> 24) / 255.0f;
            c[0] += wgt * a * ((v >> 16) & 255);
            c[1] += wgt * a * ((v >> 8) & 255);
            c[2] += wgt * a * (v & 255);
            c[3] += wgt * a;
        }
}

// The cell every icon stands on, `size` px, as the atlas's are: near black with darker lines along its edges, a gold
// frame on its four sides as thick as the size is times 40 (neighbouring cells show it twice as wide).
inline Picture cell(int size) {
    Picture c = blank(size, size);
    const int line = (std::max)(1, size / 40);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const int edge = (std::min)((std::min)(x, y), (std::min)(size - 1 - x, size - 1 - y)) / line;
            const uint32_t v = edge < 5 && (y / line) % 2 == 1 ? 8 : 16;
            c.at(x, y) = 0xff000000u | v << 16 | v << 8 | v;
        }
    for (int i = 0; i < size; ++i)
        for (int t = 0; t < line; ++t) c.at(i, t) = c.at(t, i) = c.at(i, size - 1 - t) = c.at(size - 1 - t, i) = 0xffe7d38cu;
    for (int t = 0; t < line; ++t)
        for (int u = 0; u < line; ++u) c.at(t, u) = c.at(size - 1 - t, u) = c.at(t, size - 1 - u) = c.at(size - 1 - t, size - 1 - u) = 0xffd6c394u;
    return c;
}

// The icon made from a type's own picture, `size` px: the layers (its standing frame, the gun of a car over it) put
// together, cut to what is drawn, fitted inside the cell's frame, in grey (the state bar colours its icons) a little
// sharpened and stretched from the picture's darkest to its lightest - as the game's icons are, light metal grey on
// the dark cell. `cutout`: the type alone on a see-through ground, without the cell (test_mod_icons writes it as the
// start of an icon picture of a mod's own).
inline Picture made_icon(const std::vector<Layer>& layers, int size, bool cutout = false) {
    // the layers' bounds, from the type's place
    float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
    for (const Layer& ly : layers)
        for (int y = 0; y < ly.picture.h; ++y)
            for (int x = 0; x < ly.picture.w; ++x)
                if (ly.picture.at(x, y) >> 24) {
                    const float px = ly.dx + x - ly.picture.w / 2.0f, py = ly.dy + y - ly.picture.h / 2.0f;
                    l = (std::min)(l, px), t = (std::min)(t, py), r = (std::max)(r, px + 1), b = (std::max)(b, py + 1);
                }
    Picture icon = cutout ? blank(size, size) : cell(size);
    if (r <= l || b <= t) return icon;
    const float scale = (size - 2.0f * (std::max)(1, size / 40)) / (std::max)(r - l, b - t);
    const float ox = (size - (r - l) * scale) / 2, oy = (size - (b - t) * scale) / 2;
    // the grey of every drawn pixel (4 x 4 samples a pixel), and its darkest and lightest
    std::vector<float> grey(static_cast<size_t>(size) * size, -1), cover(static_cast<size_t>(size) * size, 0);
    std::vector<float> seen;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float sum[4] = {};
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i) {
                    const float mx = l + (x + (i + 0.5f) / 4 - ox) / scale, my = t + (y + (j + 0.5f) / 4 - oy) / scale;
                    float top[4] = {};
                    for (const Layer& ly : layers) {   // the later layer over the earlier
                        float c[4];
                        sample(ly.picture, mx - ly.dx + ly.picture.w / 2.0f - 0.5f, my - ly.dy + ly.picture.h / 2.0f - 0.5f, c);
                        for (int k = 0; k < 3; ++k) top[k] = c[k] + top[k] * (1 - c[3]);
                        top[3] = c[3] + top[3] * (1 - c[3]);
                    }
                    for (int k = 0; k < 4; ++k) sum[k] += top[k] / 16;
                }
            if (sum[3] < 0.02f) continue;
            const float g = (0.30f * sum[0] + 0.59f * sum[1] + 0.11f * sum[2]) / sum[3];
            grey[static_cast<size_t>(y) * size + x] = g;
            cover[static_cast<size_t>(y) * size + x] = (std::min)(1.0f, sum[3]);
            seen.push_back(g);
        }
    if (seen.empty()) return icon;
    // a little sharper, as the game's icons are drawn: each grey away from its neighbours' mean
    std::vector<float> sharp = grey;
    for (int y = 1; y + 1 < size; ++y)
        for (int x = 1; x + 1 < size; ++x) {
            const float g = grey[static_cast<size_t>(y) * size + x];
            if (g < 0) continue;
            float sum = 0;
            int n = 0;
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i) {
                    const float v = grey[static_cast<size_t>(y + j) * size + x + i];
                    if (v >= 0) sum += v, ++n;
                }
            sharp[static_cast<size_t>(y) * size + x] = g + 0.8f * (g - sum / n);
        }
    grey = sharp;
    seen.clear();
    for (float g : grey)
        if (g >= 0) seen.push_back(g);
    std::sort(seen.begin(), seen.end());
    const float lo = seen[seen.size() * 2 / 100], hi = seen[seen.size() * 98 / 100];
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            const float g = grey[static_cast<size_t>(y) * size + x];
            if (g < 0) continue;
            const float n = (std::max)(0.0f, (std::min)(1.0f, (g - lo) / (std::max)(1.0f, hi - lo)));
            const float v = 40 + 215 * std::pow(n, 0.85f), a = cover[static_cast<size_t>(y) * size + x];
            const uint32_t under = icon.at(x, y) & 255;
            const uint32_t o = static_cast<uint32_t>(v * a + under * (1 - a) + 0.5f);
            const int line = (std::max)(1, size / 40);
            if (cutout) {
                const uint32_t grey_v = static_cast<uint32_t>(v + 0.5f);
                icon.at(x, y) = static_cast<uint32_t>(a * 255 + 0.5f) << 24 | grey_v << 16 | grey_v << 8 | grey_v;
            } else if (y >= line && x >= line && y < size - line && x < size - line) icon.at(x, y) = 0xff000000u | o << 16 | o << 8 | o;
        }
    return icon;
}

// A mod's own icon picture (any size) fitted inside the cell's frame, `size` px: drawn over the cell's ground where it
// is not opaque, its colours as they are.
inline Picture own_icon(const Picture& own, int size) {
    Picture icon = cell(size);
    if (own.w <= 0 || own.h <= 0) return icon;
    const int line = (std::max)(1, size / 40);
    const float scale = static_cast<float>(size - 2 * line) / (std::max)(own.w, own.h);
    const float ox = (size - own.w * scale) / 2, oy = (size - own.h * scale) / 2;
    for (int y = line; y < size - line; ++y)
        for (int x = line; x < size - line; ++x) {
            float c[4] = {};
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i) {
                    float s[4];
                    sample(own, (x + (i + 0.5f) / 4 - ox) / scale - 0.5f, (y + (j + 0.5f) / 4 - oy) / scale - 0.5f, s);
                    for (int k = 0; k < 4; ++k) c[k] += s[k] / 16;
                }
            const uint32_t u = icon.at(x, y);
            uint32_t rgb[3];
            for (int k = 0; k < 3; ++k) {
                const float under = static_cast<float>((u >> (16 - 8 * k)) & 255);
                rgb[k] = static_cast<uint32_t>((std::min)(255.0f, c[k] + under * (1 - c[3])) + 0.5f);
            }
            icon.at(x, y) = 0xff000000u | rgb[0] << 16 | rgb[1] << 8 | rgb[2];
        }
    return icon;
}

// The editor palette's look of a type that is not a car, `size` px: as the build draws the game's objects there
// (patch_data.py make_editor_palette cell_of) - its own first picture in colour, cut to what is drawn, fitted into
// the cell's middle 34 of 40 (enlarged at most twice), centred on the cell. A car shows its state bar icon there.
constexpr int PALETTE_ART = 34;
inline Picture palette_cell(const Picture& picture, int size) {
    Picture icon = cell(size);
    int l = picture.w, t = picture.h, r = -1, b = -1;
    for (int y = 0; y < picture.h; ++y)
        for (int x = 0; x < picture.w; ++x)
            if (picture.at(x, y) >> 24) l = (std::min)(l, x), t = (std::min)(t, y), r = (std::max)(r, x), b = (std::max)(b, y);
    if (r < l) return icon;
    const float k = size / 40.0f, w = static_cast<float>(r + 1 - l), h = static_cast<float>(b + 1 - t);
    const float scale = (std::min)((std::min)(PALETTE_ART * k / w, PALETTE_ART * k / h), 2 * k);
    const float ox = (size - w * scale) / 2, oy = (size - h * scale) / 2;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float c[4] = {};
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i) {
                    float s[4];
                    sample(picture, l + (x + (i + 0.5f) / 4 - ox) / scale - 0.5f, t + (y + (j + 0.5f) / 4 - oy) / scale - 0.5f, s);
                    for (int m = 0; m < 4; ++m) c[m] += s[m] / 16;
                }
            if (c[3] <= 0) continue;
            const uint32_t u = icon.at(x, y);
            uint32_t rgb[3];
            for (int m = 0; m < 3; ++m) {
                const float under = static_cast<float>((u >> (16 - 8 * m)) & 255);
                rgb[m] = static_cast<uint32_t>((std::min)(255.0f, c[m] + under * (1 - c[3])) + 0.5f);
            }
            icon.at(x, y) = 0xff000000u | rgb[0] << 16 | rgb[1] << 8 | rgb[2];
        }
    return icon;
}

// The same for a type with what is linked on it (palette_layers): the layers put together at their places, the later
// over the earlier, and the whole cut to what is drawn and fitted into the cell's middle as above - so a linked part
// sits where it sits on the object, its offset scaled with the picture, and nothing reaches out of the cell. A type
// with nothing linked is drawn exactly as palette_cell of its picture.
inline Picture palette_cell(const std::vector<Layer>& layers, int size) {
    if (layers.empty()) return cell(size);
    if (layers.size() == 1 && layers[0].dx == 0 && layers[0].dy == 0) return palette_cell(layers[0].picture, size);
    Picture icon = cell(size);
    float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
    for (const Layer& ly : layers)
        for (int y = 0; y < ly.picture.h; ++y)
            for (int x = 0; x < ly.picture.w; ++x)
                if (ly.picture.at(x, y) >> 24) {
                    const float px = ly.dx + x - ly.picture.w / 2.0f, py = ly.dy + y - ly.picture.h / 2.0f;
                    l = (std::min)(l, px), t = (std::min)(t, py), r = (std::max)(r, px + 1), b = (std::max)(b, py + 1);
                }
    if (r <= l || b <= t) return icon;
    const float k = size / 40.0f, w = r - l, h = b - t;
    const float scale = (std::min)((std::min)(PALETTE_ART * k / w, PALETTE_ART * k / h), 2 * k);
    const float ox = (size - w * scale) / 2, oy = (size - h * scale) / 2;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float c[4] = {};
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i) {
                    const float mx = l + (x + (i + 0.5f) / 4 - ox) / scale, my = t + (y + (j + 0.5f) / 4 - oy) / scale;
                    float top[4] = {};
                    for (const Layer& ly : layers) {
                        float s[4];
                        sample(ly.picture, mx - ly.dx + ly.picture.w / 2.0f - 0.5f, my - ly.dy + ly.picture.h / 2.0f - 0.5f, s);
                        for (int m = 0; m < 3; ++m) top[m] = s[m] + top[m] * (1 - s[3]);
                        top[3] = s[3] + top[3] * (1 - s[3]);
                    }
                    for (int m = 0; m < 4; ++m) c[m] += top[m] / 16;
                }
            if (c[3] <= 0) continue;
            const uint32_t u = icon.at(x, y);
            uint32_t rgb[3];
            for (int m = 0; m < 3; ++m) {
                const float under = static_cast<float>((u >> (16 - 8 * m)) & 255);
                rgb[m] = static_cast<uint32_t>((std::min)(255.0f, c[m] + under * (1 - c[3])) + 0.5f);
            }
            icon.at(x, y) = 0xff000000u | rgb[0] << 16 | rgb[1] << 8 | rgb[2];
        }
    return icon;
}

// ---- the atlas ----

// The frame count and the cell size of an icon atlas's bytes (a texture picture whose every frame is one tile); false
// for another kind of picture.
inline bool atlas_info(const std::string& data, int& frames, int& cell_size) {
    std::vector<Chunk> chunks;
    if (!read_chunks(data, "VID ", chunks)) return false;
    const Chunk* head = find(chunks, "HEAD");
    const Chunk* tiles = find(chunks, "DATA");
    if (!head || head->records.empty() || !tiles || tiles->records.size() != 1) return false;
    const uint16_t flags = s16(head->records[0], 0);
    if (!(flags & 0x20) || (flags & (4 | 8))) return false;
    const size_t tile = flags & 0x10 ? 36 : 20;
    frames = static_cast<int16_t>(s16(head->records[0], 4));
    if (tiles->records[0].size() != static_cast<size_t>(frames) * tile || frames <= 0) return false;   // one tile a frame
    cell_size = flags & 0x10 ? static_cast<int>(mods_merge::u32(tiles->records[0], 16)) : static_cast<int16_t>(s16(tiles->records[0], 12));
    return cell_size > 0;
}

// The atlas's bytes with `icons` (each cell_size square) added as its next frames, each on a texture of its own - the
// smallest power of two that holds it, 16-bit as the atlas's are; empty when the atlas is not one atlas_info reads.
inline std::string atlas_with(const std::string& data, const std::vector<Picture>& icons) {
    int frames = 0, size = 0;
    if (!atlas_info(data, frames, size)) return {};
    std::vector<Chunk> chunks;
    read_chunks(data, "VID ", chunks);
    Chunk* head = nullptr;
    Chunk* surf = nullptr;
    Chunk* tiles = nullptr;
    for (Chunk& c : chunks) {
        if (c.id == "HEAD") head = &c;
        if (c.id == "SURF") surf = &c;
        if (c.id == "DATA") tiles = &c;
    }
    if (!surf || surf->records.size() != 1) return {};
    const uint16_t flags = s16(head->records[0], 0);
    std::string& s = surf->records[0];
    int textures = static_cast<int16_t>(s16(s, 0));
    int side = 1;
    while (side < size) side *= 2;
    for (const Picture& icon : icons) {
        std::string pixels(static_cast<size_t>(side) * side * 2, '\0');
        for (int y = 0; y < size && y < icon.h; ++y)
            for (int x = 0; x < size && x < icon.w; ++x) {
                const uint16_t c = to_565(icon.at(x, y)), v = c ? c : 0x0841;   // black (0) would be see-through
                pixels[(static_cast<size_t>(y) * side + x) * 2] = static_cast<char>(v & 255);
                pixels[(static_cast<size_t>(y) * side + x) * 2 + 1] = static_cast<char>(v >> 8);
            }
        const uint16_t wh = static_cast<uint16_t>(side);
        s += std::string(reinterpret_cast<const char*>(&wh), 2) + std::string(reinterpret_cast<const char*>(&wh), 2) +
             mods_merge::le32(static_cast<uint32_t>(pixels.size())) + pixels;
        if (flags & 0x10) {
            tiles->records[0] += mods_merge::le32(0) + mods_merge::le32(static_cast<uint32_t>(textures)) + mods_merge::le32(0) +
                                 mods_merge::le32(0) + mods_merge::le32(static_cast<uint32_t>(size)) +
                                 mods_merge::le32(static_cast<uint32_t>(size)) + mods_merge::le32(0) + mods_merge::le32(0) +
                                 mods_merge::le32(0);
        } else {
            const uint16_t v[8] = {static_cast<uint16_t>(textures), 0, 0, static_cast<uint16_t>(size), static_cast<uint16_t>(size), 0, 0, 0};
            tiles->records[0] += mods_merge::le32(0) + std::string(reinterpret_cast<const char*>(v), 16);
        }
        ++textures;
    }
    const uint16_t count = static_cast<uint16_t>(textures);
    s.replace(0, 2, reinterpret_cast<const char*>(&count), 2);
    const uint16_t total = static_cast<uint16_t>(frames + icons.size());
    head->records[0].replace(4, 2, reinterpret_cast<const char*>(&total), 2);
    return write_chunks(chunks, "VID ");
}

// ---- which types get an icon, and from what ----

// The direction (of 256) the made icon shows a type in, as the game's own icons show its units: turned toward the
// viewer, its front to the lower left, and the gun on a car turned the same way, its barrel looking out of the icon
// at the viewer - the icon the maintainer chose for the example's car (2026-12-02; a gun turned an eighth further, its
// barrel up to the left across the car, was not what he asked for).
constexpr int ICON_DIRECTION = 160;
constexpr int ICON_GUN_DIRECTION = 160;
const int ICON_ATLASES[] = {455, 1102, 1152};   // the atlas and its copies at two and three times (patch_data.py)
// The editor's palette atlas (VID 944, vid\944pal.vid, patch_data.py make_editor_palette) and its copies: the editor draws
// the game's objects from it - a car's cell there is its state bar cell, copied - so a mod's type gets the same icon there
// too, drawn as the game's (from VID 455 the editor drew it in other colours). Its frames are drawn by number (nDir 1).
const int PALETTE_ATLASES[] = {944, 1126, 1176};
// The state bar turns an icon's frame into a direction of the atlas's type (frame * 256 / nDir) and back (with the
// rounding 128 / nDir), so the types' nDir grows with the frames: up to 128 that comes back as the same frame, above
// it not - 128 frames at most, 74 for the mods after the game's 54.
constexpr int MOST_FRAMES = 128;

// A mod's type that gets an icon of its own: frame `frame` of every atlas.
struct IconPlan {
    int nvid = 0;
    std::string folder, id;   // the mod's folder and its name of the type
    int frame = 0;
    std::string own;          // the mod's own icon picture (relative to the game folder), when it has one
};

inline int fixed_int(const mods_merge::Object& ob, int offset) { return static_cast<int>(mods_merge::u32(ob.fixed, offset)); }
inline void set_fixed_int(mods_merge::Object& ob, int offset, int v) { mods_merge::put32(ob.fixed, offset, static_cast<uint32_t>(v)); }
inline mods_merge::Object* object_of(mods_merge::Res& res, int nvid) {
    for (mods_merge::Object& ob : res.objects)
        if (ob.nvid == nvid) return &ob;
    return nullptr;
}
inline const mods_merge::Object* object_of(const mods_merge::Res& res, int nvid) {
    for (const mods_merge::Object& ob : res.objects)
        if (ob.nvid == nvid) return &ob;
    return nullptr;
}

// The frame of a type's picture that its icon is made of: its standing frame (STAND is the first animation, its
// frames per direction first) turned to ICON_DIRECTION.
inline int icon_frame_of(const mods_merge::Object& ob, int direction = ICON_DIRECTION) {
    const int dirs = (std::max)(1, fixed_int(ob, 0x70)), stand = (std::max)(1, fixed_int(ob, static_cast<int>(mods_merge::OBJ_ANIMS)));
    return ((direction + 128 / dirs) & 255) * dirs / 256 * stand;
}

// The layers of a type's made icon: its own picture and, over it, the one linked on it (a car's gun), each read
// through `read` (a picture's name in objects.res -> its bytes). False with `why` when a picture cannot be read.
inline bool icon_layers(const mods_merge::Res& res, int nvid, const std::function<bool(const std::string&, std::string&)>& read,
                        std::vector<Layer>& layers, std::string& why, int direction = ICON_DIRECTION, int gun_direction = ICON_GUN_DIRECTION) {
    const mods_merge::Object* ob = object_of(res, nvid);
    if (!ob) return why = "no such type", false;
    std::string data;
    Layer base;
    if (!read(ob->image, data)) return why = ob->image + " cannot be read", false;
    if (!sprite_frame(data, icon_frame_of(*ob, direction), base.picture, why)) return why = ob->image + ": " + why, false;
    layers.push_back(std::move(base));
    const int link = fixed_int(*ob, 0x4c);
    const mods_merge::Object* gun = link > 0 ? object_of(res, link) : nullptr;
    if (gun && read(gun->image, data)) {
        Layer top;
        std::string gun_why;
        if (sprite_frame(data, icon_frame_of(*gun, gun_direction), top.picture, gun_why)) {
            // the link's place on the type: aside to its right, ahead, up (linkOffsetX/Y/Z), turned with it (direction
            // 0 up the screen, 64 to the right) and seen from the game's camera - the screen's height shortened to
            // three quarters. Until 579 ahead was taken the other way round: a gun linked ahead of the middle was drawn
            // behind it (checked against the editor's drawing of a car with its gun 25 px ahead and one 25 px aside)
            float lx, ly, lz;
            std::memcpy(&lx, &ob->fixed[0x40], 4);
            std::memcpy(&ly, &ob->fixed[0x44], 4);
            std::memcpy(&lz, &ob->fixed[0x48], 4);
            const float a = direction * 6.2831853f / 256;
            top.dx = lx * std::cos(a) + ly * std::sin(a);
            top.dy = (lx * std::sin(a) - ly * std::cos(a)) * 0.75f - lz;
            layers.push_back(std::move(top));
        }
    }
    return true;
}

// ---- a type's colour of its own on its palette cell (641) ----
//
// A type a mod gives a colour (591, the field colour; the merge keeps it as 4 bytes in its own "colour": the levels of
// red, green and blue, or a ready colour's number + 1 in the fourth) is painted in play by the engine's shift - the
// script's value (editor_vid_colour.cpp with_channel: a level's byte) through Gamma_FromScriptInt (0x442300, as
// army_colours.cpp army_gamma_from_script) and per channel c x (256 - darken) / 256 + brighten (Color_ApplyGamma).
// Its palette cell gets the same shift on the picture's own pixels before the cell is made, so two types of one
// picture in two colours look apart there. Integers only, from the picture file's bytes (its PAL, not the screen's
// 16-bit format): the atlases are among the files a match compares (mp_files.cpp), so every machine makes the same.
// A ready colour is the levels that bring the picture's average to the colour's target (editor_vid_colour.cpp
// ready_value: the pixels of every (frames / 16)-th frame - all of a picture of up to 31 frames, else 16 to 24 of
// them); the editor averages the loaded picture's 16-bit palette, so the cell may be a step or two off the play's
// colour, never another colour. While the atlases are made (ColourCache, 642) the file is read once for a picture and colour:
// every later type of that picture and colour, and every later atlas, takes the value found.
constexpr uint32_t READY_TARGETS[] = {0x5A5C64, 0x8E8E8A, 0xC8A878, 0x8C4A2C, 0x5E6E3E};   // mod_fields.h COLOURS' order

// A level -127 .. 127 as the script's byte (editor_vid_colour.cpp byte_of).
inline uint32_t colour_level_byte(int level) {
    level = (std::max)(-127, (std::min)(127, level));
    return level == 0 ? 0u : level < 0 ? static_cast<uint32_t>(-level) : static_cast<uint32_t>(255 - level);
}

// The level from a channel's average `from` to `to` (editor_vid_colour.cpp level_to, its rounding in integers).
inline int colour_level_to(int from, int to) {
    if (from < 1) from = 1;
    if (to < from) return -((256 * (from - to) + from) / (2 * from));
    return (to - from + 1) / 2;
}

// The script's value's darkening and brightening (Gamma_FromScriptInt, army_colours.cpp army_gamma_from_script).
inline void colour_gamma(uint32_t v, uint32_t& darken, uint32_t& brighten) {
    static const uint32_t MASK[4] = {0x7f, 0x7f80, 0x7f8000, 0xff800000};
    darken = brighten = 0;
    for (int k = 0; k < 4; ++k) {
        if (v & (0x80u << (8 * k))) brighten |= (~v & MASK[k]) << 1;
        else darken |= (v & MASK[k]) << 1;
    }
}

// One pixel (0xAARRGGBB) through the shift, its alpha kept (Color_ApplyGamma).
inline uint32_t colour_pixel(uint32_t c, uint32_t darken, uint32_t brighten) {
    uint32_t out = c & 0xff000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const uint32_t v = (c >> shift) & 0xff, d = (darken >> shift) & 0xff, b = (brighten >> shift) & 0xff;
        out |= (std::min)(255u, v * (256 - d) / 256 + b) << shift;
    }
    return out;
}

// The average colour (0xRRGGBB) of a sprite picture's drawn pixels, of every (frames / 16)-th frame, from its chunks read
// once; false when none reads.
inline bool picture_average(const std::vector<Chunk>& chunks, uint32_t& rgb) {
    const Chunk* frames = find(chunks, "DATA");
    if (!frames || frames->records.empty()) return false;
    const int n = static_cast<int>(frames->records.size()), step = (std::max)(1, n / 16);
    uint64_t sum[3] = {}, total = 0;
    for (int f = 0; f < n; f += step) {
        Picture p;
        std::string why;
        if (!sprite_frame(chunks, f, p, why)) continue;
        for (const uint32_t c : p.px)
            if (c >> 24) {
                sum[0] += (c >> 16) & 255, sum[1] += (c >> 8) & 255, sum[2] += c & 255;
                ++total;
            }
    }
    if (!total) return false;
    rgb = static_cast<uint32_t>(sum[0] / total) << 16 | static_cast<uint32_t>(sum[1] / total) << 8 | static_cast<uint32_t>(sum[2] / total);
    return true;
}
inline bool picture_average(const std::string& data, uint32_t& rgb) {
    std::vector<Chunk> chunks;
    return read_chunks(data, "VID ", chunks) && picture_average(chunks, rgb);
}

// The script's value of the colour `raw` (4 bytes, as the merge keeps it) on the picture of chunks `chunks`; false when
// it is none, or a ready colour of a picture that does not average.
inline bool colour_value(const std::string& raw, const std::vector<Chunk>& chunks, uint32_t& value) {
    if (raw.size() != 4) return false;
    int level[3];
    if (const int ready = static_cast<unsigned char>(raw[3])) {
        uint32_t avg = 0;
        if (ready > static_cast<int>(std::size(READY_TARGETS)) || !picture_average(chunks, avg)) return false;
        for (int c = 0; c < 3; ++c)
            level[c] = colour_level_to(static_cast<int>((avg >> (16 - 8 * c)) & 255),
                                       static_cast<int>((READY_TARGETS[ready - 1] >> (16 - 8 * c)) & 255));
    } else {
        for (int c = 0; c < 3; ++c) level[c] = static_cast<signed char>(raw[c]);
    }
    value = 0;
    for (int c = 0; c < 3; ++c) value |= colour_level_byte(level[c]) << (16 - 8 * c);
    return true;
}

// The values found while the atlases are made (642): a picture's name in objects.res and the colour's 4 bytes -> whether
// it is painted, and the script's value. One ColourCache::Scope (mods.cpp, around the making) holds it; outside one
// nothing is kept (the tests paint other bytes under one empty name).
struct ColourCache {
    std::map<std::pair<std::string, std::string>, std::pair<bool, uint32_t>> found;
    static ColourCache*& now() {
        static ColourCache* c = nullptr;
        return c;
    }
    struct Scope;
};
struct ColourCache::Scope {
    ColourCache cache;
    ColourCache* before;
    Scope() : before(now()) {
        if (!before) now() = &cache;
    }
    ~Scope() {
        if (now() == &cache) now() = before;
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};

// Picture `p` (read from `data`, the picture of type `ob`) in `ob`'s colour of its own, when it has one the merge kept
// and the picture has a palette (the engine paints only those). True when it was painted.
inline bool colour_own(const mods_merge::Object& ob, const std::string& data, Picture& p) {
    const auto raw = ob.own.find("colour");
    if (raw == ob.own.end() || raw->second.size() != 4) return false;
    ColourCache* cache = ColourCache::now();
    const auto key = std::make_pair(ob.image, raw->second);
    std::pair<bool, uint32_t> found{false, 0};
    bool kept = false;
    if (cache) {
        const auto had = cache->found.find(key);
        kept = had != cache->found.end();
        if (kept) found = had->second;
    }
    if (!kept) {
        std::vector<Chunk> chunks;
        const Chunk* head = read_chunks(data, "VID ", chunks) ? find(chunks, "HEAD") : nullptr;
        found.first = head && !head->records.empty() && head->records[0].size() >= 2 && (s16(head->records[0], 0) & 8) &&
                      colour_value(raw->second, chunks, found.second);
        if (cache) cache->found[key] = found;
    }
    if (!found.first) return false;
    uint32_t darken = 0, brighten = 0;
    colour_gamma(found.second, darken, brighten);
    for (uint32_t& c : p.px)
        if (c >> 24) c = colour_pixel(c, darken, brighten);
    return true;
}

// The layers of a type's look in the editor's palette (a type that is not a car): its first picture and, over it, what
// the engine links to it on the map (Object_CreateLinked: the type's link at linkOffsetX/Y/Z, and that one's own link
// the same way, up to four deep as the editor's preview draws them, editor_edit.cpp draw_linked_in) - each its first
// picture too, the look of the direction 0 the palette shows, placed as icon_layers places a car's gun at that
// direction: forward across the screen, aside shortened to three quarters on the screen's height, up raised. A link
// the engine does not draw (its flag 0x400, the scripts' VID_HIDE) or whose picture this does not read is left out;
// what is linked on it is still drawn. False with `why` when the type's own picture cannot be read.
inline bool palette_layers(const mods_merge::Res& res, int nvid, const std::function<bool(const std::string&, std::string&)>& read,
                           std::vector<Layer>& layers, std::string& why) {
    const mods_merge::Object* ob = object_of(res, nvid);
    if (!ob) return why = "no such type", false;
    std::string data;
    Layer base;
    if (!read(ob->image, data)) return why = ob->image + " cannot be read", false;
    if (!sprite_frame(data, 0, base.picture, why)) return why = ob->image + ": " + why, false;
    colour_own(*ob, data, base.picture);   // its colour of its own (641), each linked one's below too
    layers.push_back(std::move(base));
    float dx = 0, dy = 0;
    for (int depth = 0; depth < 4; ++depth) {
        const int link = fixed_int(*ob, 0x4c);
        const mods_merge::Object* next = link > 0 ? object_of(res, link) : nullptr;
        if (!next || next == ob) break;
        float lx, ly, lz;
        std::memcpy(&lx, &ob->fixed[0x40], 4);
        std::memcpy(&ly, &ob->fixed[0x44], 4);
        std::memcpy(&lz, &ob->fixed[0x48], 4);
        dx += lx;
        dy += -ly * 0.75f - lz;   // a positive side offset goes up the screen, behind its host, as on the map
        ob = next;
        Layer top;
        std::string skipped;
        if (!(fixed_int(*ob, 0x08) & 0x400) && read(ob->image, data) && sprite_frame(data, 0, top.picture, skipped)) {
            colour_own(*ob, data, top.picture);
            top.dx = dx;
            top.dy = dy;
            if (ly > 0) layers.insert(layers.begin(), std::move(top));   // behind: under what is drawn already
            else layers.push_back(std::move(top));
        }
    }
    return true;
}

// The types the applied mods added (`added`: folder, the mod's name of the type, its number, in the mods' order) that
// get an icon of their own, frames `first`, `first` + 1, ... of the atlases, and their weapons' iconFrame set to it.
// A type shows the icon of its link's weapon (a car's gun) when the link has one, else its own weapon's - the engine's
// rule; a type with neither has no icon to show (none of the game's does), and a type linked on another of the mod's
// types (the car's gun) is shown as that one. The icon's weapon gets a copy of its own, added after the others, when
// it is a weapon of the game or of another type that gets another icon; a car whose gun is the game's gets none (it
// shows that gun's icon). `exists` says whether a file (relative to the game folder) is there: a mod's own icon is
// icons\<name>.png in its folder. `readable` says whether the made icon's picture can be read (a picture this reads
// - a type whose picture is not gets no icon of its own, unless the mod gives one). At most `most` types get one.
// `offered` (when given) says whether the editor's palette offers a type (the factory's lists are taken from it): only
// such a type takes a frame. One it leaves out (a car's extra gun, its damaged look, its wreck, a lamp's lit form) shows
// the frame of the first of its mod's types that takes one and leads to it - by linkNvid, nextGun, damagedPicture or an
// animation's childNvid, at any depth - through its weapon set to that frame (a copy, as above); those go to `shared`.
// One no such type leads to keeps the icon of the weapon it has. `over` (when given) gets the types that would have
// taken a frame but found all `most` taken (599: said in logs\mods.txt and the launcher's window), frame -1.
inline std::vector<IconPlan> plan_icons(mods_merge::Res& res, size_t game_weapons,
                                        const std::vector<std::tuple<std::string, std::string, int>>& added, int first,
                                        int most, const std::function<bool(const std::string&)>& exists,
                                        const std::function<bool(int)>& readable,
                                        const std::function<bool(int)>& offered = nullptr, std::vector<IconPlan>* shared = nullptr,
                                        std::vector<IconPlan>* over = nullptr) {
    std::vector<IconPlan> plans;
    std::vector<int> links;   // the types linked on the mods' types
    for (const auto& [folder, id, nvid] : added) {
        const mods_merge::Object* ob = object_of(res, nvid);
        if (ob && fixed_int(*ob, 0x4c) > 0) links.push_back(fixed_int(*ob, 0x4c));
    }
    std::map<int, int> weapon_frame;   // a weapon index -> the frame given to it
    for (const auto& [folder, id, nvid] : added) {
        mods_merge::Object* ob = object_of(res, nvid);
        const bool full = static_cast<int>(plans.size()) >= most;
        if (!ob || std::find(links.begin(), links.end(), nvid) != links.end() || (full && !over)) continue;
        if (offered && !offered(nvid)) continue;
        mods_merge::Object* holder = ob;   // the type whose weapon carries the icon
        const int link = fixed_int(*ob, 0x4c);
        mods_merge::Object* gun = link > 0 ? object_of(res, link) : nullptr;
        // the link's weapon only when it has one (weaponIndex not 0), as Vid_GetBuildTimeSec and the state bar take it:
        // a link with weapon 0 (the gear on the gear platform) given a copy here made the engine take the car's build
        // time and price from that copy, 0, in place of the car's own (BUGS.md F40)
        if (gun && fixed_int(*gun, 0x34) > 0 && fixed_int(*gun, 0x34) < static_cast<int>(res.weapons.size())) holder = gun;
        int weapon = fixed_int(*holder, 0x34);
        if (weapon < 0 || weapon >= static_cast<int>(res.weapons.size())) continue;
        bool holder_is_mods = false;
        for (const auto& a : added) holder_is_mods = holder_is_mods || std::get<2>(a) == holder->nvid;
        IconPlan p;
        p.nvid = nvid;
        p.folder = folder;
        p.id = id;
        p.frame = first + static_cast<int>(plans.size());
        const std::string own = "mods\\" + folder + "\\icons\\" + id + ".png";
        if (exists(own)) p.own = own;
        if (p.own.empty() && !readable(nvid)) continue;
        const bool copy = static_cast<size_t>(weapon) < game_weapons || weapon_frame.count(weapon);
        if (copy && !holder_is_mods) continue;   // the game's gun on a mod's car: its icon stays
        if (full) {   // it would have one: the places are all taken
            p.frame = -1;
            over->push_back(p);
            continue;
        }
        if (copy) {
            res.weapons.push_back(res.weapons[weapon]);
            weapon = static_cast<int>(res.weapons.size()) - 1;
            set_fixed_int(*holder, 0x34, weapon);
        }
        mods_merge::put32(res.weapons[weapon], 0x38, static_cast<uint32_t>(p.frame));
        weapon_frame[weapon] = p.frame;
        // a car that shows its gun's icon shows its own weapon's below half its life (579: the game's platform, VID
        // 25's weapon 3, on a damaged mod car), so that one gets the frame too - a copy, the same bytes
        if (offered && holder != ob) {
            int own_weapon = fixed_int(*ob, 0x34);
            const auto had = weapon_frame.find(own_weapon);
            if (own_weapon > 0 && own_weapon < static_cast<int>(res.weapons.size()) && (had == weapon_frame.end() || had->second != p.frame)) {
                if (static_cast<size_t>(own_weapon) < game_weapons || had != weapon_frame.end()) {
                    res.weapons.push_back(res.weapons[own_weapon]);
                    own_weapon = static_cast<int>(res.weapons.size()) - 1;
                    set_fixed_int(*ob, 0x34, own_weapon);
                }
                mods_merge::put32(res.weapons[own_weapon], 0x38, static_cast<uint32_t>(p.frame));
                weapon_frame[own_weapon] = p.frame;
            }
        }
        plans.push_back(p);
    }
    if (!offered) return plans;
    // the types left out, each to the first type with a frame (in the mods' order) of its own mod that leads to it
    std::map<int, const IconPlan*> owner;
    for (const IconPlan& p : plans) {
        std::vector<int> todo{p.nvid};
        for (size_t k = 0; k < todo.size() && k < 256; ++k) {
            const mods_merge::Object* ob = object_of(res, todo[k]);
            if (!ob) continue;
            std::vector<int> next{fixed_int(*ob, 0x4c), static_cast<int>(mods_merge::own_u32(*ob, "nextGun")),
                                  static_cast<int>(mods_merge::own_u32(*ob, "damagedPicture"))};
            for (int a = 0; a < 17 && ob->fixed.size() >= mods_merge::OBJ_ANIMS + (5 * 17 + 17) * 4; ++a)
                next.push_back(static_cast<int>(mods_merge::u32(ob->fixed, mods_merge::OBJ_ANIMS + (5 * 17 + a) * 4)));   // childNvid
            for (int n : next) {
                bool same_mod = false;
                for (const auto& a : added) same_mod = same_mod || (std::get<2>(a) == n && std::get<0>(a) == p.folder);
                if (n <= 0 || !same_mod || owner.count(n) || std::find(todo.begin(), todo.end(), n) != todo.end()) continue;
                todo.push_back(n);
                if (!offered(n)) owner[n] = &p;
            }
        }
    }
    for (const auto& [folder, id, nvid] : added) {
        const auto o = owner.find(nvid);
        mods_merge::Object* ob = object_of(res, nvid);
        if (o == owner.end() || !ob || offered(nvid)) continue;
        mods_merge::Object* holder = ob;
        const int link = fixed_int(*ob, 0x4c);
        mods_merge::Object* gun = link > 0 ? object_of(res, link) : nullptr;
        if (gun && fixed_int(*gun, 0x34) > 0 && fixed_int(*gun, 0x34) < static_cast<int>(res.weapons.size())) holder = gun;
        int weapon = fixed_int(*holder, 0x34);
        if (weapon <= 0 || weapon >= static_cast<int>(res.weapons.size())) continue;   // 0: none to show (a light, a star)
        const int frame = o->second->frame;
        const auto had = weapon_frame.find(weapon);
        if (had == weapon_frame.end() || had->second != frame) {
            bool holder_is_mods = false;
            for (const auto& a : added) holder_is_mods = holder_is_mods || std::get<2>(a) == holder->nvid;
            // the game's gun, or a gun another type shows the icon of (changing its weapon would change that one's)
            if (!holder_is_mods || (holder != ob && had != weapon_frame.end())) continue;
            if (static_cast<size_t>(weapon) < game_weapons || had != weapon_frame.end()) {
                res.weapons.push_back(res.weapons[weapon]);
                weapon = static_cast<int>(res.weapons.size()) - 1;
                set_fixed_int(*holder, 0x34, weapon);
            }
            mods_merge::put32(res.weapons[weapon], 0x38, static_cast<uint32_t>(frame));
            weapon_frame[weapon] = frame;
        }
        if (shared) {
            IconPlan s;
            s.nvid = nvid;
            s.folder = folder;
            s.id = id;
            s.frame = frame;
            s.own = o->second->folder + ":" + o->second->id;   // here: whose frame it shows
            shared->push_back(s);
        }
    }
    return plans;
}

// The icon of a planned type, `size` px - the one place every icon of a mod's type is made, for every atlas: the
// mod's own picture (`load` reads it: a PNG with its alpha) or, without one or when it cannot be read, the one made
// from the type's picture; `note` says what was used and why. `palette`: for the editor palette's atlas, where a type
// that is not a car (`car` false) shows its own first picture in colour instead of the made icon, as the game's do,
// with what the engine links to it drawn at its place (palette_layers).
inline Picture icon_of(const mods_merge::Res& res, const IconPlan& plan, int size,
                       const std::function<bool(const std::string&, std::string&)>& read,
                       const std::function<bool(const std::string&, Picture&, std::string&)>& load, std::string& note,
                       bool palette = false, bool car = true) {
    std::string why;
    if (!plan.own.empty()) {
        Picture own;
        if (load(plan.own, own, why)) {
            note = "its own picture " + plan.own;
            return own_icon(own, size);
        }
        note = plan.own + " cannot be used (" + why + "), ";
    }
    if (palette && !car) {
        std::vector<Layer> first;
        if (palette_layers(res, plan.nvid, read, first, why)) {
            note += first.size() > 1 ? "its first picture with what is linked on it, in colour" : "its first picture, in colour";
            return palette_cell(first, size);
        }
    }
    std::vector<Layer> layers;
    if (!icon_layers(res, plan.nvid, read, layers, why)) {
        note += "no picture: " + why;
        return cell(size);
    }
    note += layers.size() > 1 ? "made from its picture and its link's" : "made from its picture";
    return made_icon(layers, size);
}

// ---- a mod's own picture ----

constexpr int OWN_MIN = 8, OWN_MAX = 1024;   // the sides an own icon picture may have, px

// A picture file (PNG with its alpha, BMP...: whatever Windows' WIC reads; its first frame), through `wic` (the caller
// has COM started). False with `why`; the size is checked before the pixels are decoded.
// `bytes`: the file's bytes, read by the caller (so a key of what the pictures are made of sees the read: mods_key.h);
// `path` when there are none.
inline bool load_picture(IWICImagingFactory* wic, const std::wstring& path, Picture& out, std::string& why,
                         const std::string* bytes = nullptr) {
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    IWICStream* stream = nullptr;
    UINT w = 0, h = 0;
    bool ok = false;
    const bool opened =
        wic && (bytes ? !bytes->empty() && SUCCEEDED(wic->CreateStream(&stream)) &&
                            SUCCEEDED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(bytes->data())),
                                                                   static_cast<DWORD>(bytes->size()))) &&
                            SUCCEEDED(wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnDemand, &decoder))
                      : SUCCEEDED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)));
    if (!opened)
        why = "not a picture Windows can read";
    else if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)))
        why = "no picture in it";
    else if (w < static_cast<UINT>(OWN_MIN) || h < static_cast<UINT>(OWN_MIN) || w > static_cast<UINT>(OWN_MAX) || h > static_cast<UINT>(OWN_MAX))
        why = std::to_string(w) + " x " + std::to_string(h) + " px, not " + std::to_string(OWN_MIN) + " to " + std::to_string(OWN_MAX);
    else if (FAILED(wic->CreateFormatConverter(&converter)) ||
             FAILED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        why = "its colours cannot be read";
    else {
        out = blank(static_cast<int>(w), static_cast<int>(h));
        ok = SUCCEEDED(converter->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE*>(out.px.data())));   // BGRA = 0xAARRGGBB
        if (!ok) why = "its pixels cannot be decoded";
    }
    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();
    return ok;
}

}  // namespace mod_icons
