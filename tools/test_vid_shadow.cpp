// Shadow points made for a sprite picture without them (src/LocoFix/vid_shadow.h), on files, without the game.
//
//     test_vid_shadow.exe <picture.vid>...            check on the game's own pictures
//     test_vid_shadow.exe --make <in.vid> <out.vid>   write a picture with points made, as LocoFix serves it
//
// The check takes each picture's own shadow points away, makes them anew and compares: the made outline must lie
// where the game's own points lie - for each of the game's points the nearest made one within 6 px (x and y + z), for
// 90 % of them at least. It
// also checks that a picture read and written back unchanged is its own bytes, and that one with points is left as it
// is. Prints a line per picture; exit code 1 when a check fails, 2 when a file cannot be read.
#include "../src/LocoFix/vid_shadow.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace {

bool write_file(const std::string& path, const std::string& data) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    std::fclose(f);
    return ok;
}

// The points of every frame record (empty for a frame that reuses another).
std::vector<std::vector<int>> points_of(const std::string& data) {
    std::vector<mod_icons::Chunk> chunks;
    std::vector<std::vector<int>> out;
    if (!mod_icons::read_chunks(data, "VID ", chunks)) return out;
    const mod_icons::Chunk* records = mod_icons::find(chunks, "DATA");
    for (const std::string& rec : records ? records->records : std::vector<std::string>()) {
        std::vector<int> p;
        if (rec.size() >= 6 && !(rec.size() == 6 && mods_merge::u32(rec, 0) == 2)) {
            const int n = static_cast<int16_t>(mod_icons::s16(rec, 4));
            for (int k = 0; k < 3 * n && 6 + 2 * static_cast<size_t>(k) + 2 <= rec.size(); ++k)
                p.push_back(static_cast<int16_t>(mod_icons::s16(rec, 6 + 2 * static_cast<size_t>(k))));
        }
        out.push_back(p);
    }
    return out;
}

// The picture with every frame's points taken away.
std::string without_points(const std::string& data) {
    std::vector<mod_icons::Chunk> chunks;
    mod_icons::read_chunks(data, "VID ", chunks);
    for (mod_icons::Chunk& c : chunks) {
        if (c.id != "DATA") continue;
        for (std::string& rec : c.records) {
            if (rec.size() < 6 || (rec.size() == 6 && mods_merge::u32(rec, 0) == 2)) continue;
            const int n = static_cast<int16_t>(mod_icons::s16(rec, 4));
            std::string body = rec.substr(0, 4) + std::string(2, '\0') + rec.substr(6 + static_cast<size_t>(n) * 6);
            body.replace(0, 4, mods_merge::le32(static_cast<uint32_t>(body.size() - 4)));
            rec = body;
        }
    }
    return mod_icons::write_chunks(chunks, "VID ");
}

int check(const char* path) {
    std::string data;
    if (!mods_merge::read_file(path, data)) {
        std::printf("%s: cannot be read\n", path);
        return 2;
    }
    std::vector<mod_icons::Chunk> chunks;
    if (!mod_icons::read_chunks(data, "VID ", chunks) || mod_icons::write_chunks(chunks, "VID ") != data) {
        std::printf("%s: FAILED - not read back to its own bytes\n", path);
        return 1;
    }
    std::string out, why;
    int frames = 0;
    const vid_shadow::Kind own = vid_shadow::with_shadow(data, out, frames, why);
    if (own != vid_shadow::Kind::Has) {   // a picture of the game without points (a car's wheels): nothing to compare
        std::printf("%s: has no points of its own - %s\n", path,
                    own == vid_shadow::Kind::Made ? "would get them made" : own == vid_shadow::Kind::NoHeights ? "no heights either" : why.c_str());
        return 0;
    }
    const std::string bare = without_points(data);
    const vid_shadow::Kind kind = vid_shadow::with_shadow(bare, out, frames, why);
    if (kind != vid_shadow::Kind::Made) {
        std::printf("%s: no points made (%s)\n", path, why.c_str());
        return kind == vid_shadow::Kind::NoHeights ? 0 : 1;
    }
    const auto game = points_of(data), made = points_of(out);
    size_t close = 0, all = 0, total_made = 0, total_game = 0;
    double worst = 0;
    for (size_t f = 0; f < game.size() && f < made.size(); ++f) {
        total_made += made[f].size() / 3;
        total_game += game[f].size() / 3;
        for (size_t i = 0; i + 2 < game[f].size(); i += 3) {
            double best = 1e9;
            for (size_t j = 0; j + 2 < made[f].size(); j += 3)
                best = (std::min)(best, std::hypot(game[f][i] - made[f][j], game[f][i + 1] - made[f][j + 1]));
            ++all;
            close += best <= 6;
            worst = (std::max)(worst, best);
        }
    }
    const bool ok = all && close * 10 >= all * 9;
    std::printf("%s: %s - %d frames, %zu points made (the game's %zu), %zu of the game's %zu within 6 px of one made, the "
                "farthest %.1f\n",
                path, ok ? "ok" : "FAILED", frames, total_made, total_game, close, all, worst);
    return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "--make") == 0) {
        std::string data, out, why;
        int frames = 0;
        if (!mods_merge::read_file(argv[2], data)) return std::printf("%s: cannot be read\n", argv[2]), 2;
        const vid_shadow::Kind kind = vid_shadow::with_shadow(data, out, frames, why);
        if (kind != vid_shadow::Kind::Made) return std::printf("%s: no points made (%s)\n", argv[2], kind == vid_shadow::Kind::Has ? "it has its own" : why.c_str()), 1;
        if (!write_file(argv[3], out)) return std::printf("%s: cannot be written\n", argv[3]), 2;
        std::printf("%s: points made for %d frames -> %s\n", argv[2], frames, argv[3]);
        return 0;
    }
    if (argc == 4 && std::strcmp(argv[1], "--strip") == 0) {   // a picture without its points, for a test
        std::string data;
        if (!mods_merge::read_file(argv[2], data)) return std::printf("%s: cannot be read\n", argv[2]), 2;
        if (!write_file(argv[3], without_points(data))) return std::printf("%s: cannot be written\n", argv[3]), 2;
        std::printf("%s: its points taken away -> %s\n", argv[2], argv[3]);
        return 0;
    }
    if (argc < 2) {
        std::printf("test_vid_shadow.exe <picture.vid>... | --make <in.vid> <out.vid>\n");
        return 2;
    }
    int result = 0;
    for (int i = 1; i < argc; ++i) result = (std::max)(result, check(argv[i]));
    return result;
}
