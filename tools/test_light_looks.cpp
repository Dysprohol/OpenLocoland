// The reader of the light's looks (src/LocoFix/light_looks.cpp) without the game: the pairs of a script's
// `if (GetGammaIntensive(GetGamma()) op N) ReplaceUnit(a, b) else ...` are read, and a file the reader cannot take - a
// number past an int's range in the test or behind a name - is left out with its pairs and ends nothing (changes.md
// 524: std::stoi threw, and the editor ended as it held the level). Built and run by tools\test_light_looks.py, in a
// folder of its own (the files are written there).
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>

// what light_looks.cpp asks of the rest of LocoFix
namespace patch {
void log(const char*, ...) {}
}  // namespace patch
bool editor_mode_on() { return false; }
bool editor_level_held() { return false; }
bool kind_light_value(uint32_t&) { return false; }
int mods_number_of(const std::string&) { return -1; }
void edit_draw_links(uint8_t*, int, float, float, float, int) {}

#include "../src/LocoFix/light_looks.cpp"

static int g_failed = 0;

static void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failed;
}

static void write(const char* name, const char* text) {
    if (FILE* f = std::fopen(name, "wb")) {
        std::fputs(text, f);
        std::fclose(f);
    }
}

int main() {
    write("lamps.lgc",
          "#define LIT 158\n"
          "if (GetGammaIntensive(GetGamma()) >= 10000) ReplaceUnit(157, LIT); else { ReplaceUnit(LIT, 157); }\n");
    write("big_test.lgc", "if (GetGammaIntensive(GetGamma()) >= 99999999999) ReplaceUnit(157, 158);\n");
    write("big_name.lgc",
          "#define LAMP 99999999999\n"
          "if (GetGammaIntensive(GetGamma()) < 500) ReplaceUnit(LAMP, 158);\n");
    write("big_set.lgc",
          "LAMP = 99999999999;\n"
          "if (GetGammaIntensive(GetGamma()) < 500) ReplaceUnit(151, 157); else ReplaceUnit(LAMP, 158);\n");

    g_looks.clear();
    read_file_or_skip("lamps.lgc");
    expect(g_looks.size() == 2, "a lamp's pair and its else: two looks");
    expect(g_looks.size() == 2 && g_looks[0].from == 157 && g_looks[0].to == 158 && g_looks[0].op == 'g' && g_looks[0].n == 10000,
           "157 as 158 when the light >= 10000");
    expect(g_looks.size() == 2 && g_looks[1].from == 158 && g_looks[1].to == 157 && g_looks[1].op == '<' && g_looks[1].n == 10000,
           "158 as 157 when the light < 10000 (the else)");

    read_file_or_skip("big_test.lgc");
    expect(g_looks.size() == 2, "a test's number past an int: the file left out, the looks before it kept");
    read_file_or_skip("big_name.lgc");
    expect(g_looks.size() == 2, "a #define past an int behind a ReplaceUnit's name: the file left out");
    read_file_or_skip("big_set.lgc");
    expect(g_looks.size() == 2, "a name set past an int in an else: the file left out with the pair read before it");

    read_file_or_skip("lamps.lgc");
    expect(g_looks.size() == 4, "a file read after one left out is read");

    return g_failed ? 1 : 0;
}
