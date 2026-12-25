// tools/test_mod_lists.py's host: src/LocoFix/mod_lists.h's rule of the difficulty's hit points (608), one line a case.
//   last <most> <hard> <hp_last>
//   fits <maxHp> <most> <hard> <0|1>
//   out <the types left out of the difficulty's list, by number> - for the set below
//   lines <the lines of logs\mods.txt for that set>
#include "../src/LocoFix/mod_lists.h"

#include <cstdio>

int main() {
    const int pairs[][2] = {{200, 100}, {150, 100}, {100, 100}, {300, 150}, {50, 50}};
    for (const auto& p : pairs) std::printf("last %d %d %lld\n", p[0], p[1], mod_lists::hp_last(p[0], p[1]));
    const long long hps[] = {1, 100, 5792, 5793, 8191, 8192, 11585, 11586, 99999, 10737418, 10737419, 2147483647};
    for (const auto& p : pairs)
        for (long long m : hps) std::printf("fits %lld %d %d %d\n", m, p[0], p[1], mod_lists::hp_fits(m, p[0], p[1]) ? 1 : 0);
    // a car on 20 and a tower on 115 (both in the difficulty's list) at the limit, past it and at 99999; a car of no
    // base at 99999 (never in that list); a type on 40 (not a car, in the list) at 8192
    const std::map<int, int> base = {{1300, 20}, {1301, 20}, {1302, 20}, {1303, 115}, {1304, 0}, {1305, 40}, {1306, 115}};
    const std::map<int, int> max_hp = {{1300, 8191}, {1301, 8192}, {1302, 99999}, {1303, 99999},
                                       {1304, 99999}, {1305, 8192}, {1306, 8191}};
    const std::set<int> out = mod_lists::hp_left_out(base, max_hp, 200, 100);
    std::printf("out");
    for (int v : out) std::printf(" %d", v);
    std::printf("\n");
    for (const std::string& s : mod_lists::hp_lines(out, max_hp, 200, 100)) std::printf("lines %s\n", s.c_str());
    // the game's own types a mod raised: 20 to 9000 (in the list, past it), 21 to 8191 (at it), 613 to 99999 (not in it)
    for (const std::string& s : mod_lists::game_hp_lines({{20, 9000}, {21, 8191}, {613, 99999}}, 200, 100))
        std::printf("game %s\n", s.c_str());
    // constants.lgc: a #define inside a comment first must not count; one missing gives false
    const std::string text = "// was: #define DIFF_EASY_ARMY0 900\r\n#define DIFF_EASY_ARMY0 200   // x\r\n#define DIFF_EASY_ARMY1 100\r\n"
                             "  #define DIFF_NORMAL_ARMY0 150\r\n#define DIFF_NORMAL_ARMY1 100\r\n#define DIFF_HARD_ARMY0 100\r\n"
                             "\t#define DIFF_HARD_ARMY1 120\r\n";
    int most = 0, hard = 0;
    const bool ok = mod_lists::difficulty_percents(text, most, hard);
    std::printf("percents %d %d %d\n", ok ? 1 : 0, most, hard);
    const bool none = mod_lists::difficulty_percents("#define DIFF_EASY_ARMY0 200\r\n", most, hard);
    std::printf("percents_missing %d\n", none ? 1 : 0);
    return 0;
}
