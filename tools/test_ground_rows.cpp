// Tests of src/LocoFix/ground_rows.h, the file of the rows past a map's last GRID row (<map>.band): the writer and the
// reader, a file cut short, of another GRID, of another size, damaged, with heights out of range. Built and run by
// tools\test_ground_rows.py; with a path it also writes a sample file there for the Python reader to check.
#include "../src/LocoFix/ground_rows.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

std::vector<short> sample(int w, int n) {
    std::vector<short> v(static_cast<size_t>(w) * n);
    for (size_t i = 0; i < v.size(); ++i) v[i] = static_cast<short>((i * 37 + 11) % 401);
    return v;
}

}  // namespace

int main(int argc, char** argv) {
    using namespace past_rows;
    const int w = 128, gh = 96;
    std::vector<short> grid(static_cast<size_t>(w) * gh, 70);
    grid[5] = 71;
    const uint64_t hash = grid_hash(grid.data(), w, gh);
    const std::vector<short> rows = sample(w, ROWS);
    const std::string file = pack(rows.data(), w, ROWS, hash);
    std::vector<short> out;
    int n = 0;

    expect(file.size() == HEAD + static_cast<size_t>(w) * ROWS * 2, "the size: 24 + rows x width x 2");
    expect(file.compare(0, 8, std::string("OLBAND1\0", 8)) == 0, "the magic");
    expect(unpack(file, w, hash, out, n) == Read::Ok && n == ROWS && out == rows, "written and read back the same");

    // the GRID's hash is the one <map>.lakes has (FNV-1a 64 over the width, the height and each cell, whole values)
    uint64_t h = 1469598103934665603ULL;
    for (uint32_t v : {static_cast<uint32_t>(w), static_cast<uint32_t>(gh)}) h = (h ^ v) * 1099511628211ULL;
    for (short c : grid) h = (h ^ static_cast<uint16_t>(c)) * 1099511628211ULL;
    expect(h == hash, "the GRID's hash as the lakes file's");
    expect(grid_hash(grid.data(), w, gh) != grid_hash(grid.data(), w, gh - 1), "another size, another hash");

    for (size_t cut : {size_t(0), size_t(7), size_t(8), size_t(23), size_t(24), size_t(25), file.size() - 1}) {
        const Read r = unpack(file.substr(0, cut), w, hash, out, n);
        char what[64];
        std::snprintf(what, sizeof what, "cut short at %u bytes: not read", static_cast<unsigned>(cut));
        expect(r == Read::Truncated && out.empty() && n == 0, what);
    }
    expect(unpack(file + std::string(1, '\0'), w, hash, out, n) == Read::BadSize && out.empty(), "a byte too many: not read");
    expect(unpack(file, w, hash + 1, out, n) == Read::BadHash && out.empty(), "another GRID's (the hash): not read");
    expect(unpack(file, w + 1, hash, out, n) == Read::BadSize && out.empty(), "another width: not read");
    {
        std::string bad = file;
        bad[0] = 'X';
        expect(unpack(bad, w, hash, out, n) == Read::BadMagic && out.empty(), "another magic: not read");
        expect(unpack(std::string("OLLAKES1") + std::string(40, '\0'), w, hash, out, n) == Read::BadMagic, "a lakes file: not read");
    }
    {
        std::string bad = file;
        bad[12] = 0;   // rows 0
        bad[13] = bad[14] = bad[15] = 0;
        expect(unpack(bad, w, hash, out, n) == Read::BadSize, "no rows: not read");
        bad[12] = static_cast<char>(ROWS + 1);
        expect(unpack(bad, w, hash, out, n) == Read::BadSize, "more rows than the editor keeps: not read");
    }
    {
        const std::vector<short> few = sample(w, 3);
        expect(unpack(pack(few.data(), w, 3, hash), w, hash, out, n) == Read::Ok && n == 3 && out == few, "fewer rows: read, those alone");
    }
    for (short v : {short(-1), short(401), short(-32768)}) {
        std::vector<short> odd = rows;
        odd[1000] = v;
        char what[64];
        std::snprintf(what, sizeof what, "a height of %d: not read", v);
        expect(unpack(pack(odd.data(), w, ROWS, hash), w, hash, out, n) == Read::BadValue && out.empty(), what);
    }
    {
        std::vector<short> edge = rows;
        edge[0] = 0;
        edge[1] = 400;
        expect(unpack(pack(edge.data(), w, ROWS, hash), w, hash, out, n) == Read::Ok && out == edge, "0 and 400: read");
    }
    expect(file_of("maps\\x\\x.map") == "maps\\x\\x.band", "the file's name: <map>.band");
    expect(file_of("maps\\a.b\\x") == "maps\\a.b\\x.band", "a dot in the folder only");
    if (argc > 1) {   // a sample for the Python reader (tools/ground_fuzz.py read_band)
        FILE* f = nullptr;
        if (fopen_s(&f, argv[1], "wb") == 0 && f) {
            std::fwrite(file.data(), 1, file.size(), f);
            std::fclose(f);
        }
    }
    std::printf("%s: %d failed\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
