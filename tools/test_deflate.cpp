// The program of tools/test_deflate.py (which builds it with tools/build_test_program.py and drives it): the map
// exchange's zip writer (src/LocoFix/zip_write.cpp) against the zip reader (zip_read.cpp) of the game.
//
//   test_deflate stream <cases> <out>       every case of <cases> (u32 size + bytes, again and again) deflated, inflated
//                                           again with zip_read's inflate and compared; the streams to <out> (u32 + bytes)
//   test_deflate picture <out> <w> <h> <seed>   a stand-in of a map's ground picture (as an editor's .vid lays it out:
//                                           256 x 256 textures, a colour one then a height one, 2 bytes a pixel)
//   test_deflate file <in> <out>            <in> deflated into <out>, inflated again and compared; prints the time
//   test_deflate zip <out> <name> <file> ...    the files as a zip (write_zip), read back with read_zip and compared
//
// Exits with 1 when anything read back differs.
#include "../src/LocoFix/zip_read.cpp"
#include "../src/LocoFix/zip_write.cpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

static std::string load(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

static bool save(const char* path, const std::string& d) {
    std::ofstream f(path, std::ios::binary);
    f.write(d.data(), static_cast<std::streamsize>(d.size()));
    return static_cast<bool>(f);
}

static void put32(std::string& d, uint32_t v) {
    for (int k = 0; k < 4; ++k) d += static_cast<char>(v >> (8 * k));
}

// deflate, then inflate with the game's reader: true when the same bytes come back
static bool round_trip(const std::string& in, std::string& packed) {
    packed = zipfile::deflate(in);
    std::string back;
    return zipfile::inflate(packed, back, in.size(), in.size()) && back == in;
}

static int stream(const char* cases, const char* out) {
    const std::string all = load(cases);
    std::string result;
    int count = 0, failed = 0;
    for (size_t at = 0; at + 4 <= all.size(); ++count) {
        const uint32_t n = zipfile::u32(all, at);
        const std::string in = all.substr(at + 4, n);
        at += 4 + n;
        std::string packed;
        if (!round_trip(in, packed)) {
            ++failed;
            std::printf("FAIL case %d (%u bytes): inflate does not give it back\n", count, n);
        }
        put32(result, static_cast<uint32_t>(packed.size()));
        result += packed;
    }
    save(out, result);
    std::printf("%d cases, %d failed\n", count, failed);
    return failed ? 1 : 0;
}

// A smooth field of values 0..1 over the map (value noise of a few octaves) and a small random texture
struct Noise {
    uint32_t seed;
    static uint32_t mix(uint32_t x) {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        return x ^ (x >> 16);
    }
    double at(int x, int y) const { return (mix(seed ^ mix(static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u)) & 0xffff) / 65535.0; }
    double smooth(double x, double y, int cell) const {
        const int x0 = static_cast<int>(x / cell), y0 = static_cast<int>(y / cell);
        const double fx = x / cell - x0, fy = y / cell - y0;
        const double a = at(x0, y0), b = at(x0 + 1, y0), c = at(x0, y0 + 1), d = at(x0 + 1, y0 + 1);
        return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
    }
    double field(double x, double y) const { return 0.55 * smooth(x, y, 512) + 0.3 * smooth(x, y, 128) + 0.15 * smooth(x, y, 32); }
};

static int picture(const char* out, int w, int h, uint32_t seed) {
    const Noise n{seed};
    std::string d;
    d.reserve(static_cast<size_t>(w) * h * 4 + 1024);
    // the textures column by column (tile 1 below tile 0), each texture's size before it
    for (int tx = 0; tx < w; tx += 256)
        for (int ty = 0; ty < h; ty += 256) {
            put32(d, 256 * 256 * 2);
            for (int y = ty; y < ty + 256; ++y)
                for (int x = tx; x < tx + 256; ++x) {   // painted ground: a kind of ground by the field, its grain, its light
                    const double f = n.field(x, y);
                    const uint32_t grain = Noise::mix(seed + 7 + static_cast<uint32_t>((x & 63) | (y & 63) << 6));
                    const uint32_t speck = Noise::mix(seed + 11 + static_cast<uint32_t>(x) * 4099u + static_cast<uint32_t>(y) * 131u);
                    const int kind = f < 0.35 ? 0 : f < 0.6 ? 1 : 2;
                    static const int base[3][3] = {{10, 30, 6}, {18, 40, 8}, {20, 34, 14}};
                    const double light = 0.75 + 0.5 * n.smooth(x, y, 64);
                    const int r = std::min(31, static_cast<int>((base[kind][0] + (grain & 3) + (speck & 1)) * light));
                    const int g = std::min(63, static_cast<int>((base[kind][1] + (grain >> 4 & 7) + (speck >> 3 & 1)) * light));
                    const int b = std::min(31, static_cast<int>((base[kind][2] + (grain >> 8 & 3)) * light));
                    const uint16_t c = static_cast<uint16_t>(r << 11 | g << 5 | b);
                    d += static_cast<char>(c);
                    d += static_cast<char>(c >> 8);
                }
            put32(d, 256 * 256 * 2);
            for (int y = ty; y < ty + 256; ++y)
                for (int x = tx; x < tx + 256; ++x) {   // heights: 1024 + 8 a level, the screen row's own depth
                    const int level = static_cast<int>(n.smooth(x, y, 256) * 6);
                    const uint16_t z = static_cast<uint16_t>(1024 + 8 * level + (y & 7));
                    d += static_cast<char>(z);
                    d += static_cast<char>(z >> 8);
                }
        }
    return save(out, d) ? 0 : 1;
}

static int file(const char* in_path, const char* out_path) {
    const std::string in = load(in_path);
    const auto start = std::chrono::steady_clock::now();
    const std::string packed = zipfile::deflate(in);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::string back;
    const bool same = zipfile::inflate(packed, back, in.size(), in.size()) && back == in;
    save(out_path, packed);
    std::printf("%zu bytes -> %zu in %.2f s, %s\n", in.size(), packed.size(), s, same ? "inflated back the same" : "FAIL: inflated back different");
    return same ? 0 : 1;
}

static int zip(int argc, char** argv) {
    std::vector<zipfile::Entry> entries;
    for (int k = 3; k + 1 < argc; k += 2) entries.push_back({argv[k], load(argv[k + 1])});
    const std::string z = zipfile::write_zip(entries, 12 << 11 | 34 << 5 | 28, (2026 - 1980) << 9 | 12 << 5 | 23);
    std::vector<zipfile::Entry> back;
    std::string error;
    bool same = zipfile::read_zip(z, back, error) && back.size() == entries.size();
    for (size_t k = 0; same && k < back.size(); ++k) same = back[k].name == entries[k].name && back[k].data == entries[k].data;
    save(argv[2], z);
    std::printf("%zu files, %zu bytes, %s%s\n", entries.size(), z.size(), same ? "read back the same" : "FAIL: read back different ", error.c_str());
    return same ? 0 : 1;
}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "stream" && argc == 4) return stream(argv[2], argv[3]);
    if (mode == "picture" && argc == 6) return picture(argv[2], std::atoi(argv[3]), std::atoi(argv[4]), static_cast<uint32_t>(std::atoi(argv[5])));
    if (mode == "file" && argc == 4) return file(argv[2], argv[3]);
    if (mode == "zip" && argc >= 3 && argc % 2 == 1) return zip(argc, argv);
    std::printf("usage: see the head of tools/test_deflate.cpp\n");
    return 2;
}
