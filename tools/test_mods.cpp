// The host side of tools/test_mods.py: src/LocoFix/mods_merge.h alone, on files.
//
//     test_mods.exe <objects.res> <mods folder> <output objects.res>
//
// Prints the report, one "<folder>: <line>" per mod folder, then "added <folder>: <nvid> ..." for each
// mod applied; writes the output only when a mod was applied. Exit code 2 when objects.res cannot be read.
#include "../src/LocoFix/mods_merge.h"

#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: test_mods <objects.res> <mods folder> <output>\n");
        return 2;
    }
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(argv[1], data) || !mods_merge::read_res(data, res, why)) {
        std::fprintf(stderr, "objects.res: %s\n", why.c_str());
        return 2;
    }
    const std::vector<mods_merge::ModResult> results = mods_merge::apply_mods(res, argv[2]);
    bool any = false;
    for (const auto& r : results) {
        std::printf("%s: %s\n", r.folder.c_str(), r.line.c_str());
        any = any || r.applied;
    }
    for (const auto& r : results)
        if (r.applied) {
            std::printf("added %s:", r.folder.c_str());
            for (int n : r.objects) std::printf(" %d", n);
            std::printf("\n");
        }
    if (any) {
        const std::string out = mods_merge::write_res(res);
        FILE* f = std::fopen(argv[3], "wb");
        if (!f) return 2;
        std::fwrite(out.data(), 1, out.size(), f);
        std::fclose(f);
    }
    return 0;
}
