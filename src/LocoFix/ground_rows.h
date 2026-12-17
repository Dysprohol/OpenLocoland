// The rows of ground past a map's last GRID row (editor_edit.cpp "the rows past the GRID's last"): how many the editor
// keeps, and their file next to the map, <map>.band (docs/dev/formats.md "Map files"). Header-only: editor_edit.cpp
// reads and writes it with the map, editor_newmap.cpp's Map size carries it over, tools/test_ground_rows.cpp tests it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace past_rows {

// The ground is 0-400 (the editor's MAX_Z): ground at 400 in the 51st row past the edge (its middle 404 px past it) is
// drawn under the frame, so no ground of a row further on is ever seen.
constexpr int ROWS = 51;
constexpr int LOWEST = 0, HIGHEST = 400;

constexpr char MAGIC[8] = {'O', 'L', 'B', 'A', 'N', 'D', '1', '\0'};
constexpr size_t HEAD = 24;   // magic, width, rows, the GRID's hash

// <map>.band for a map file (game path or full path).
inline std::string file_of(const std::string& map) {
    const size_t dot = map.find_last_of('.'), slash = map.find_last_of('\\');
    return (dot == std::string::npos || (slash != std::string::npos && dot < slash) ? map : map.substr(0, dot)) + ".band";
}

// The GRID's hash, as <map>.lakes holds it (editor_edit.cpp grid_hash): from 1469598103934665603, for its width, its
// height and every cell, each value whole, hash = (hash ^ value) * 1099511628211.
inline uint64_t grid_hash(const short* grid, int w, int h) {
    uint64_t hash = 1469598103934665603ULL;
    auto add = [&](uint32_t v) {
        hash ^= v;
        hash *= 1099511628211ULL;
    };
    add(static_cast<uint32_t>(w));
    add(static_cast<uint32_t>(h));
    if (grid)
        for (int i = 0; i < w * h; ++i) add(static_cast<uint16_t>(grid[i]));
    return hash;
}

// The file: the magic "OLBAND1\0", the GRID's width (u32), the rows (u32), the hash of the map's GRID it was written with
// (u64), then rows x width heights (i16), a row at a time from the one next to the map's last; little endian.
inline std::string pack(const short* rows, int w, int n, uint64_t hash) {
    std::string out(MAGIC, sizeof MAGIC);
    auto put = [&](uint64_t v, int bytes) {
        for (int k = 0; k < bytes; ++k) out += static_cast<char>((v >> (8 * k)) & 255);
    };
    put(static_cast<uint32_t>(w), 4);
    put(static_cast<uint32_t>(n), 4);
    put(hash, 8);
    for (size_t i = 0; i < static_cast<size_t>(w) * static_cast<size_t>(n); ++i) put(static_cast<uint16_t>(rows[i]), 2);
    return out;
}

enum class Read { Ok, BadMagic, BadSize, BadHash, Truncated, BadValue };

inline const char* name(Read r) {
    switch (r) {
    case Read::Ok: return "read";
    case Read::BadMagic: return "not a file of rows past the map";
    case Read::BadSize: return "of another map's size";
    case Read::BadHash: return "written for another GRID (the map changed since)";
    case Read::Truncated: return "cut short";
    case Read::BadValue: return "holding heights out of 0-400";
    }
    return "?";
}

// The rows of `data` for a GRID `w` cells wide with the hash `hash`: on Ok `out` holds `rows` x w heights (1 to ROWS rows,
// the ones next to the edge; the caller has the rest from the map's last row). Anything else leaves `out` empty.
inline Read unpack(const std::string& data, int w, uint64_t hash, std::vector<short>& out, int& rows) {
    out.clear();
    rows = 0;
    if (data.size() < HEAD) return data.size() >= sizeof MAGIC && data.compare(0, sizeof MAGIC, std::string(MAGIC, sizeof MAGIC)) != 0
                                       ? Read::BadMagic
                                       : Read::Truncated;
    if (data.compare(0, sizeof MAGIC, std::string(MAGIC, sizeof MAGIC)) != 0) return Read::BadMagic;
    auto get = [&](size_t at, int bytes) {
        uint64_t v = 0;
        for (int k = 0; k < bytes; ++k) v |= static_cast<uint64_t>(static_cast<uint8_t>(data[at + k])) << (8 * k);
        return v;
    };
    const uint64_t fw = get(8, 4), fn = get(12, 4), fh = get(16, 8);
    if (w <= 0 || fw != static_cast<uint64_t>(w) || fn < 1 || fn > static_cast<uint64_t>(ROWS)) return Read::BadSize;
    const size_t need = HEAD + static_cast<size_t>(fw) * static_cast<size_t>(fn) * 2;
    if (data.size() < need) return Read::Truncated;
    if (data.size() > need) return Read::BadSize;
    if (fh != hash) return Read::BadHash;
    std::vector<short> v(static_cast<size_t>(fw) * static_cast<size_t>(fn));
    for (size_t i = 0; i < v.size(); ++i) {
        v[i] = static_cast<short>(static_cast<int16_t>(static_cast<uint16_t>(get(HEAD + 2 * i, 2))));
        if (v[i] < LOWEST || v[i] > HIGHEST) return Read::BadValue;
    }
    out.swap(v);
    rows = static_cast<int>(fn);
    return Read::Ok;
}

}  // namespace past_rows
