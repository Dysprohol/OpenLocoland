// The host side of tools/test_mods.py: src/LocoFix/mods_merge.h alone, on files.
//
//     test_mods.exe <objects.res> <mods folder> <output objects.res> [<numbers.tsv in> <numbers.tsv out>] [--maps <maps folder>]
//
// With --maps, the mods the maps of that folder bring along too (mods_merge.h mod_sources), and a "note: ..." line for
// each copy of a mod left out.
// Prints the report, one "<folder>: <line>" per mod folder, then "added <folder>: <name>=<number> ..." for each mod
// applied in the order applied; writes the output only when a mod was applied, and the number table when asked.
// Exit code 2 when objects.res cannot be read.
#include "../src/LocoFix/mods_merge.h"

#include <cstdio>

int main(int argc, char** argv) {
    std::string maps;
    if (argc >= 6 && std::string(argv[argc - 2]) == "--maps") {
        maps = argv[argc - 1];
        argc -= 2;
    }
    if (argc != 4 && argc != 6) {
        std::fprintf(stderr, "usage: test_mods <objects.res> <mods folder> <output> [<numbers in> <numbers out>]\n");
        return 2;
    }
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(argv[1], data) || !mods_merge::read_res(data, res, why)) {
        std::fprintf(stderr, "objects.res: %s\n", why.c_str());
        return 2;
    }
    std::vector<std::pair<std::string, int>> numbers;
    if (argc == 6) numbers = mods_merge::read_numbers(argv[4]);
    std::vector<std::string> order;
    std::vector<std::string> notes;
    const std::vector<mods_merge::ModSource> sources = mods_merge::mod_sources(argv[2], maps, notes);
    const std::vector<mods_merge::ModResult> results = mods_merge::apply_mods(res, sources, numbers, &order);
    for (const auto& r : results) std::printf("%s: %s\n", r.folder.c_str(), r.line.c_str());
    for (const std::string& n : notes) std::printf("note: %s\n", n.c_str());
    for (const std::string& folder : order)
        for (const auto& r : results)
            if (r.folder == folder) {
                std::printf("added %s:", r.folder.c_str());
                for (const auto& [name, n] : r.objects) std::printf(" %s=%d", name.c_str(), n);
                std::printf("\n");
            }
    if (!order.empty()) {
        const std::string out = mods_merge::write_res(res);
        FILE* f = std::fopen(argv[3], "wb");
        if (!f) return 2;
        std::fwrite(out.data(), 1, out.size(), f);
        std::fclose(f);
    }
    if (argc == 6) {
        const std::string text = mods_merge::numbers_text(numbers);
        FILE* f = std::fopen(argv[5], "wb");
        if (!f) return 2;
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
    return 0;
}
