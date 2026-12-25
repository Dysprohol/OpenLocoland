// The icons of mods' types (src/LocoFix/mod_icons.h) on files, without the game: what LocoFix does when the game
// opens objects.res, written to a folder to look at.
//
//     test_mod_icons.exe <game folder> <output folder> [<type number> <direction>:<gun's>,... | cutout]
//
// Applies the mods of <game folder>\mods to its objects.res, gives their types icons as LocoFix does, and writes to
// the output folder the three atlases with them (as the game would open them) and each icon at every size as a BMP
// (<id>_<size>.bmp); prints a line per icon. Checks first that an atlas written back with nothing added is the same
// bytes as the file. Exit code 1 when a check fails, 2 when a file cannot be read.
#include "../src/LocoFix/mod_icons.h"

#include <cstdio>
#include <cstdlib>
#include <set>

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

std::string bmp(const mod_icons::Picture& p) {
    const uint32_t row = static_cast<uint32_t>(p.w) * 3 + 3 & ~3u, size = 54 + row * p.h;
    std::string out = "BM" + mods_merge::le32(size) + mods_merge::le32(0) + mods_merge::le32(54) + mods_merge::le32(40) +
                      mods_merge::le32(p.w) + mods_merge::le32(p.h) + std::string("\x01\x00\x18\x00", 4) + mods_merge::le32(0) +
                      mods_merge::le32(row * p.h) + std::string(16, '\0');
    for (int y = p.h - 1; y >= 0; --y) {
        std::string line;
        for (int x = 0; x < p.w; ++x) {
            const uint32_t c = p.at(x, y);
            line += static_cast<char>(c & 255);
            line += static_cast<char>((c >> 8) & 255);
            line += static_cast<char>((c >> 16) & 255);
        }
        line.resize(row, '\0');
        out += line;
    }
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: test_mod_icons <game folder> <output folder> [<type number> <direction>:<gun's>,...]\n");
        return 2;
    }
    const std::string game = std::string(argv[1]) + "\\", out = std::string(argv[2]) + "\\";
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(game + "objects.res", data) || !mods_merge::read_res(data, res, why)) {
        std::fprintf(stderr, "objects.res: %s\n", why.c_str());
        return 2;
    }
    const size_t game_weapons = res.weapons.size();
    std::vector<std::pair<std::string, int>> numbers;
    std::vector<std::string> order;
    const auto results = mods_merge::apply_mods(res, game + "mods", numbers, &order, game);
    std::vector<std::tuple<std::string, std::string, int>> added;
    for (const std::string& folder : order)
        for (const auto& r : results)
            if (r.folder == folder)
                for (const auto& [id, nvid] : r.objects) added.emplace_back(folder, id, nvid);

    const auto read = [&](const std::string& rel, std::string& bytes) { return mods_merge::read_file(game + rel, bytes); };
    int failed = 0, first = -1;
    std::vector<std::pair<std::string, std::string>> atlases;   // image name, bytes
    for (int nvid : mod_icons::ICON_ATLASES) {
        const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
        std::string bytes;
        int frames = 0, size = 0;
        if (!ob || !read(ob->image, bytes) || !mod_icons::atlas_info(bytes, frames, size)) {
            std::printf("atlas %d: not there or not an atlas\n", nvid);
            continue;
        }
        const bool same = mod_icons::atlas_with(bytes, {}) == bytes;
        std::printf("atlas %d %s: %d frames of %d px, written back %s\n", nvid, ob->image.c_str(), frames, size,
                    same ? "the same" : "DIFFERENT");
        failed += !same;
        if (first < 0) first = frames;
        if (frames != first) {
            std::printf("atlas %d has %d frames, not %d\n", nvid, frames, first);
            ++failed;
        }
        atlases.emplace_back(ob->image, bytes);
    }
    if (atlases.empty()) return 2;
    if (argc == 5 && std::string(argv[4]) == "cutout") {   // the made icon without its cell, 120 px: <number>.tga
        CreateDirectoryA(argv[2], nullptr);
        std::vector<mod_icons::Layer> layers;
        if (!mod_icons::icon_layers(res, std::atoi(argv[3]), read, layers, why)) {
            std::printf("%s: %s\n", argv[3], why.c_str());
            return 2;
        }
        const mod_icons::Picture p = mod_icons::made_icon(layers, 120, true);
        std::string tga("\0\0\x02\0\0\0\0\0\0\0\0\0", 12);   // uncompressed true colour, from the top left
        tga += static_cast<char>(p.w & 255);
        tga += static_cast<char>(p.w >> 8);
        tga += static_cast<char>(p.h & 255);
        tga += static_cast<char>(p.h >> 8);
        tga += "\x20\x28";   // 32 bits, 8 of them alpha, the first row on top
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w; ++x) {
                const uint32_t c = p.at(x, y);
                for (int k = 0; k < 4; ++k) tga += static_cast<char>((c >> (8 * k)) & 255);   // B G R A
            }
        write_file(out + argv[3] + ".tga", tga);
        std::printf("%s.tga: %d x %d\n", argv[3], p.w, p.h);
        return 0;
    }
    if (argc == 5) {   // one type's made icon in other directions, to compare: <number>_<direction>_<gun's>.bmp
        CreateDirectoryA(argv[2], nullptr);
        for (const std::string& pair : mods_merge::split_list(argv[4])) {
            int d = mod_icons::ICON_DIRECTION, g = mod_icons::ICON_GUN_DIRECTION;
            std::sscanf(pair.c_str(), "%d:%d", &d, &g);
            std::vector<mod_icons::Layer> layers;
            if (!mod_icons::icon_layers(res, std::atoi(argv[3]), read, layers, why, d, g)) {
                std::printf("%s: %s\n", pair.c_str(), why.c_str());
                continue;
            }
            write_file(out + argv[3] + "_" + std::to_string(d) + "_" + std::to_string(g) + ".bmp", bmp(mod_icons::made_icon(layers, 40)));
        }
        return 0;
    }
    const auto exists = [&](const std::string& rel) { return mods_merge::is_file(game + rel); };
    const auto readable = [&](int nvid) {
        std::vector<mod_icons::Layer> layers;
        std::string w;
        return mod_icons::icon_layers(res, nvid, read, layers, w);
    };
    // what the editor's palette offers, as mods.cpp read_palette decides it: a palette.tsv row, else a JSON thing's
    // "palette", "-" leaving it out; with neither, the flag P_SkipMapEd leaves it out
    std::set<int> palette;
    for (const auto& r : results) {
        if (!r.applied) continue;
        std::map<std::string, std::string> rows;
        mods_merge::Tsv tsv;
        std::string w;
        const std::string file = game + "mods\\" + r.folder + "\\palette.tsv";
        if (mods_merge::is_file(file) && mods_merge::read_tsv(file, "palette.tsv", tsv, w)) {
            const auto at = [&](const char* c) { return static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin()); };
            for (const auto& [line, cells] : tsv.rows)
                if (at("nvid") < cells.size()) rows[mods_merge::trim(cells[at("nvid")])] = at("group") < cells.size() ? mods_merge::trim(cells[at("group")]) : "";
        }
        for (const auto& p : r.palette) rows.emplace(p.id, p.group);
        for (const auto& [id, nvid] : r.objects) {
            const auto row = rows.find(id);
            const mods_merge::Object* ob = mod_icons::object_of(res, nvid);
            if (row != rows.end() ? row->second != "-" : !(ob && ob->fixed.size() >= 12 && (mods_merge::u32(ob->fixed, 0x08) & 0x2000)))
                palette.insert(nvid);
        }
    }
    std::vector<mod_icons::IconPlan> shared;
    const auto plans = mod_icons::plan_icons(res, game_weapons, added, first, mod_icons::MOST_FRAMES - first, exists, readable,
                                             [&](int nvid) { return palette.count(nvid) > 0; }, &shared);
    for (const auto& s : shared) std::printf("%s:%s = %d: shows frame %d, of %s\n", s.folder.c_str(), s.id.c_str(), s.nvid, s.frame, s.own.c_str());
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IWICImagingFactory* wic = nullptr;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    const auto load = [&](const std::string& rel, mod_icons::Picture& p, std::string& w) {
        const std::string path = game + rel;
        return mod_icons::load_picture(wic, std::wstring(path.begin(), path.end()), p, w);
    };
    CreateDirectoryA(argv[2], nullptr);
    for (const auto& [image, bytes] : atlases) {
        int frames = 0, size = 0;
        mod_icons::atlas_info(bytes, frames, size);
        std::vector<mod_icons::Picture> icons;
        for (const auto& p : plans) {
            std::string note;
            icons.push_back(mod_icons::icon_of(res, p, size, read, load, note));
            std::printf("%s:%s = %d: frame %d, %d px, %s\n", p.folder.c_str(), p.id.c_str(), p.nvid, p.frame, size, note.c_str());
            write_file(out + p.id + "_" + std::to_string(size) + ".bmp", bmp(icons.back()));
        }
        const std::string merged = mod_icons::atlas_with(bytes, icons);
        int now = 0, now_size = 0;
        const bool ok = mod_icons::atlas_info(merged, now, now_size) && now == frames + static_cast<int>(icons.size());
        std::printf("%s with the icons: %s (%d frames)\n", image.c_str(), ok ? "reads back" : "BROKEN", now);
        failed += !ok;
        write_file(out + image.substr(image.rfind('\\') + 1), merged);
    }
    if (wic) wic->Release();
    std::printf("weapons: %u of the game, %u now\n", static_cast<unsigned>(game_weapons), static_cast<unsigned>(res.weapons.size()));
    return failed ? 1 : 0;
}
