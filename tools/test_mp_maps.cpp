// Tests of the match maps' rules (src/LocoFix/mp_maps.h); built and run by tools/test_mp_maps.py.
#include "../src/LocoFix/mp_maps.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace mp_maps;

static int g_failed = 0, g_checks = 0;
#define CHECK(c)                                             \
    do {                                                     \
        ++g_checks;                                          \
        if (!(c)) {                                          \
            ++g_failed;                                      \
            std::printf("FAIL line %d: %s\n", __LINE__, #c); \
        }                                                    \
    } while (0)

static void marks() {
    const std::string head = "// title: MY MAP\r\n// <editor>\r\n#define LEVEL 0\r\n#define CUSTOM_MAP \"maps\\\\my\\\\my.map\"\r\n";
    CHECK(marked(head + "#define PVP_MAP 1\r\n#define PVP_MONEY 1000\r\n// </editor>\r\n"));
    CHECK(!marked(head + "#define PVP_MONEY 1000\r\n"));                       // no switch
    CHECK(!marked(head + "#define PVP_MAP 0\r\n"));                             // off
    CHECK(!marked(head + "//#define PVP_MAP 1\r\n"));                           // commented out
    CHECK(!marked(head + "// #define PVP_MAP 1\r\n"));
    CHECK(!marked(head + "/* old\r\n#define PVP_MAP 1\r\n*/\r\n"));            // in a block comment
    CHECK(marked(head + "/* a note */ #define PVP_MAP 1\r\n"));                // after one on the line
    CHECK(marked(head + "#define PVP_MAP 1   // the editor's comment\r\n"));
    CHECK(marked("\t #define\tPVP_MAP\t2"));                                  // tabs, no line end at the end
    CHECK(!marked("#define PVP_MAPS 1\n"));                                    // another name
    CHECK(!marked("#define PVP_MAP_X 1\n"));
    CHECK(!marked("#define PVP_MAP\n"));                                       // no value
    CHECK(!marked("#define PVP_MAP yes\n"));
    CHECK(!marked("#define PVP_MAP 1 2\n"));
    CHECK(!marked("#define PVP_MAP -1\n"));
    CHECK(!marked("#define PVP_MAP 0\n#define PVP_MAP 1\n"));                 // the first decides
    CHECK(marked("#define PVP_MAP 007\n"));
    CHECK(!marked("int x; // #define PVP_MAP 1\n"));
    CHECK(!marked("x = \"#define PVP_MAP 1\";\n"));                            // not at the line's start
    // line ends: LF, CR alone, CRLF, mixed
    CHECK(marked("#define LEVEL 0\n#define PVP_MAP 1\n"));
    CHECK(marked("#define LEVEL 0\r#define PVP_MAP 1\r"));
    CHECK(marked("#define LEVEL 0\r\n\r\n\n\r#define PVP_MAP 1"));
    CHECK(!marked("#define LEVEL 0 // a comment that ends the line\r#define PVP_MAP 0\r"));
    // a big file: only the first MARK_BYTES are read
    std::string big = "#define LEVEL 0\n";
    while (big.size() < MARK_BYTES + 100) big += "// filler line of a long script, nothing in it\n";
    CHECK(!marked(big + "#define PVP_MAP 1\n"));                               // beyond the part read
    CHECK(marked("#define PVP_MAP 1\n" + big));
    std::string unclosed = "/* never closed\n";
    while (unclosed.size() < 200000) unclosed += "#define PVP_MAP 1\n";
    CHECK(!marked(unclosed));
    // odd bytes
    CHECK(!marked(std::string("\0\0#define PVP_MAP 1\n", 19)));                // a NUL before it on its line
    CHECK(marked(std::string("\xef\xbb\xbf\n#define PVP_MAP 1\n")));           // a byte order mark on the first line
    CHECK(!marked(""));
    CHECK(!marked("#"));
}

static void paths() {
    CHECK(!*path_problem("maps\\my\\my.map"));
    CHECK(!*path_problem("maps\\PERMAFROST\\PERMAFROST.map"));
    CHECK(*path_problem("maps\\my map\\my map.map"));                          // a space: the lines split there
    CHECK(*path_problem(std::string("maps\\caf\xe9\\caf\xe9.map")));           // not ASCII
    CHECK(*path_problem("maps\\" + std::string(60, 'a') + "\\a.map"));         // too long
    CHECK(*path_problem("maps\\..\\..\\Windows\\win.map"));
    CHECK(*path_problem("C:\\maps\\my\\my.map"));
    CHECK(*path_problem("\\maps\\my\\my.map"));
    CHECK(*path_problem("maps/my/my.map"));
    CHECK(*path_problem("maps\\my\\my.lgc"));
    CHECK(*path_problem(""));
}

static void lookups() {
    const std::vector<Map> list = {{"maps\\PERMAFROST\\PERMAFROST.map", "PERMAFROST"},
                                   {"maps\\CLIFFWOOD\\CLIFFWOOD.map", "CLIFFWOOD"},
                                   {"maps\\mine\\mine.map", "MINE"}};
    CHECK(find(list, "maps\\mine\\mine.map") == 2);
    CHECK(find(list, "maps\\PERMAFROST\\PERMAFROST.map") == 0);
    // a host of v0.2.15-beta.4 names the map as its list spelled it: the same map
    CHECK(find(list, "maps\\permafrost\\permafrost.map") == 0);
    CHECK(find(list, "maps\\cliffwood\\cliffwood.map") == 1);
    // another case is the same folder to Windows: found - and the entry returned is ours, with our own spelling
    const std::vector<Map> mixed = {{"maps\\MyMatch\\MyMatch.map", "MYMATCH"}};
    CHECK(find(mixed, "maps\\mymatch\\mymatch.map") == 0);
    CHECK(find(mixed, "maps\\MYMATCH\\MYMATCH.MAP") == 0);
    CHECK(mixed[find(mixed, "maps\\mymatch\\mymatch.map")].path == "maps\\MyMatch\\MyMatch.map");
    CHECK(find(list, "MAPS\\Mine\\Mine.MAP") == 2);                              // "maps\" and ".map" in any case too
    CHECK(find(list, "maps\\Mine\\Mine.map") == 2);
    CHECK(find(list, std::string("maps\\min\xc9\\mine.map")) == -1);          // a non-ASCII letter: no case folding
    CHECK(!same_path("maps\\a\\a.map", "maps\\b\\b.map") && same_path("maps\\A\\a.MAP", "maps\\a\\A.map"));
    CHECK(find(list, "maps\\mine\\..\\mine\\mine.map") == -1);                  // ".."
    CHECK(find(list, "maps\\..\\maps\\mine\\mine.map") == -1);
    CHECK(find(list, "C:\\Games\\maps\\mine\\mine.map") == -1);                // absolute
    CHECK(find(list, "\\\\server\\share\\mine.map") == -1);
    CHECK(find(list, "maps\\_run\\_run.map") == -1);                            // a marked scratch map is never listed
    CHECK(find(list, "maps\\other\\other.map") == -1);                          // not in the list
    CHECK(find(list, "maps\\mine\\mine.map ") == -1);
    CHECK(find(list, std::string("maps\\mine\\mine.map\0x", 20)) == -1);
    CHECK(find({}, "maps\\mine\\mine.map") == -1);
}

int main() {
    marks();
    paths();
    lookups();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
