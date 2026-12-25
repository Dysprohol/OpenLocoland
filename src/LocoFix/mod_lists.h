// The game's lists of constants.lgc that a mod's new types go into (armies.lgc ModLists, 578; docs/dev/mods.md "What a
// new type counts as"): the same numbers as game/maps/script/constants.lgc.patch and every pack's own constants.lgc
// (tools/test_mod_lists.py). Each list has room for 96 under #ifdef MOD_BASES and the last one stays 0, so 95 entries:
// the game's own and after them the new types, in their numbers' order. ModLists stops at that end; logs\mods.txt says
// which types it leaves out (mod_lists_left_out, the same rule).
#pragma once
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mod_lists {

constexpr int ROOM = 95;   // int X[96], the last one 0
constexpr int ARMY0[] = {5, 10, 20, 25, 30, 35, 45, 62, 75, 80, 82, 85, 90, 97, 110, 115};
constexpr int ARMY1[] = {5, 10, 20, 25, 30, 35, 45, 62, 75, 80, 82, 85, 90, 97, 102, 110, 115, 117, 140};
constexpr int SCORE[] = {5, 10, 20, 25, 30, 35, 40, 45, 50, 55, 56, 60, 62, 70, 72, 75,
                         77, 80, 82, 85, 90, 95, 102, 104, 110, 115, 117, 140, 256, 262, 263, 265};
constexpr int DIFF[] = {5, 10, 20, 21, 25, 26, 30, 31, 35, 40, 45, 62, 63, 70, 75, 76,
                        80, 81, 82, 83, 85, 90, 91, 97, 102, 104, 110, 115};

template <size_t N>
bool in(const int (&list)[N], int v) {
    for (int x : list)
        if (x == v) return true;
    return false;
}

// The hit points by difficulty (608). InitDefault, and a match's PvpInit after it, give DIFF_NVID_ARRAY's types
// SetHpCoeff (armies.lgc ArmiesHpCoeff); the game's Vid_SetHpCoeff (0x44e4c0) sets maxHpArmy = maxHp * percent / 100
// (imul, 32 bits, signed) and rescales the hit points of every object of the type and army already there - the
// map's - as hp * maxHpArmy (the new one) * 16 / maxHpArmy (the one before): imul, shl 4, idiv, all in one signed
// 32-bit number. A map's object starts with hp = maxHp; a match rescales it twice (the difficulty's percent, then
// PvpInit's hard one). Past 2^31 the hit points come out broken (below 0: the object is gone in the level's first
// second). Whether a type of `max_hp` goes through both: `most` the largest of constants.lgc's six DIFF_* percents,
// `hard` the larger of DIFF_HARD_ARMY0 / DIFF_HARD_ARMY1 - the same test as armies.lgc ModHpRescaleFits.
constexpr long long INT_TOP = 2147483647;
inline bool rescale_fits(long long max_hp, long long before, long long after) {   // the percents: the hp then, the new maxHpArmy
    if (max_hp <= 0 || before <= 0 || after <= 0) return true;
    if (max_hp * before > INT_TOP || max_hp * after > INT_TOP) return false;
    return (max_hp * before / 100) * (max_hp * after / 100) * 16 <= INT_TOP;
}
inline bool hp_fits(long long max_hp, int most, int hard) {
    return rescale_fits(max_hp, 100, most) && rescale_fits(max_hp, most, hard);
}
// The largest maxHp that goes through (8191 with the game's 200 / 150 / 100).
inline long long hp_last(int most, int hard) {
    long long lo = 0, hi = INT_TOP;
    while (lo < hi) {
        const long long mid = lo + (hi - lo + 1) / 2;
        if (hp_fits(mid, most, hard)) lo = mid;
        else hi = mid - 1;
    }
    return lo;
}

// From constants.lgc's text: the largest of the six DIFF_* percents and the larger of the two hard ones (the
// difficulty's hit points, 608); false when one of them is not there.
inline bool difficulty_percents(const std::string& text, int& most, int& hard) {
    static const char* const names[] = {"DIFF_EASY_ARMY0",   "DIFF_EASY_ARMY1", "DIFF_NORMAL_ARMY0",
                                        "DIFF_NORMAL_ARMY1", "DIFF_HARD_ARMY0", "DIFF_HARD_ARMY1"};
    most = hard = 0;
    for (int i = 0; i < 6; ++i) {
        const std::string key = std::string("#define ") + names[i];
        size_t at = 0;
        bool found = false;
        while ((at = text.find(key, at)) != std::string::npos) {
            size_t b = at;   // only a #define at a line's start (after blanks): not one inside a comment
            while (b > 0 && (text[b - 1] == ' ' || text[b - 1] == '\t')) --b;
            at += key.size();
            if ((b == 0 || text[b - 1] == '\n' || text[b - 1] == '\r') && at < text.size() && (text[at] == ' ' || text[at] == '\t')) {
                found = true;
                break;
            }
        }
        if (!found) return false;
        char* end = nullptr;
        const long v = std::strtol(text.c_str() + at, &end, 10);
        if (end == text.c_str() + at) return false;
        most = (std::max)(most, static_cast<int>(v));
        if (i >= 4) hard = (std::max)(hard, static_cast<int>(v));
    }
    return true;
}

// The lines for logs\mods.txt of the new types that do not fit in a list. `base`: each new type -> what
// GetVid(nvid, VID_BASE) gives (its role, else its countsAs, 0 none); `cars`: the new types that are cars (B_Engine) -
// a car of no base goes into both sides' lists; `no_diff`: the types left out of the difficulty's list for their hit
// points (608), which take no room in it. As ModLists: the types in their numbers' order.
inline std::vector<std::string> left_out(const std::map<int, int>& base, const std::set<int>& cars,
                                         const std::set<int>& no_diff = {}) {
    struct List { const char* name; int used; std::vector<int> out; };
    List lists[] = {{"the player's units (ARMY0_NVID_ARRAY)", static_cast<int>(std::size(ARMY0)), {}},
                    {"the enemy's units (ARMY1_NVID_ARRAY)", static_cast<int>(std::size(ARMY1)), {}},
                    {"the hit points by difficulty (DIFF_NVID_ARRAY)", static_cast<int>(std::size(DIFF)), {}},
                    {"the points (SCORE_NVID_ARRAY)", static_cast<int>(std::size(SCORE)), {}}};
    for (const auto& [nvid, b] : base) {
        const bool none = b == 0 && cars.count(nvid);
        const bool has = b > 0;   // a base of the game's (b is a type's number)
        const bool takes[] = {none || (has && in(ARMY0, b)), none || (has && in(ARMY1, b)), has && in(DIFF, b) && !no_diff.count(nvid),   // not a role: lists of types, not armies
                              has && in(SCORE, b)};
        for (int i = 0; i < 4; ++i) {
            if (!takes[i]) continue;
            if (lists[i].used < ROOM) ++lists[i].used;
            else lists[i].out.push_back(nvid);
        }
    }
    std::vector<std::string> lines;
    for (const List& l : lists) {
        if (l.out.empty()) continue;
        std::string s = std::to_string(l.out.size()) + " new type(s) left out of the game's list of " + l.name +
                        " - it has room for " + std::to_string(ROOM) + ", the game's own and the first new types fill it:";
        for (int v : l.out) s += " VID " + std::to_string(v);
        lines.push_back(s);
    }
    return lines;
}

// The new types whose hit points the difficulty's rescale cannot take (608): those that would go into
// DIFF_NVID_ARRAY (a base in it) with a maxHp above hp_last. `max_hp`: each new type's maxHp.
inline std::set<int> hp_left_out(const std::map<int, int>& base, const std::map<int, int>& max_hp, int most, int hard) {
    std::set<int> out;
    for (const auto& [nvid, b] : base) {
        const auto m = max_hp.find(nvid);
        if (b > 0 && in(DIFF, b) && m != max_hp.end() && !hp_fits(m->second, most, hard)) out.insert(nvid);
    }
    return out;
}
inline std::vector<std::string> hp_lines(const std::set<int>& out, const std::map<int, int>& max_hp, int most, int hard) {
    std::vector<std::string> lines;
    for (int nvid : out)
        lines.push_back("VID " + std::to_string(nvid) + " is left out of the game's list of the hit points by difficulty "
                        "(DIFF_NVID_ARRAY) and keeps its maxHp " + std::to_string(max_hp.at(nvid)) +
                        " at every difficulty: above " + std::to_string(hp_last(most, hard)) +
                        " the game's rescale of a map's objects to the difficulty's hit points (up to " + std::to_string(most) +
                        " %) runs past a 32-bit number and they would be destroyed at the start");
    return lines;
}
// A game's own type of DIFF_NVID_ARRAY that a mod gives more hit points than the rescale takes (older than 578: there
// is no list to leave it out of - the objects of it a map places are destroyed at the start; only said). `max_hp`:
// the merged maxHp of each type below the mods' room.
inline std::vector<std::string> game_hp_lines(const std::map<int, int>& max_hp, int most, int hard) {
    std::vector<std::string> lines;
    for (const auto& [nvid, m] : max_hp)
        if (in(DIFF, nvid) && !hp_fits(m, most, hard))
            lines.push_back("VID " + std::to_string(nvid) + ", a game's type of the list of the hit points by difficulty "
                            "(DIFF_NVID_ARRAY), has maxHp " + std::to_string(m) + ": above " + std::to_string(hp_last(most, hard)) +
                            " the game's rescale to the difficulty's hit points (up to " + std::to_string(most) +
                            " %) runs past a 32-bit number - its objects placed on a map are destroyed at the start; keep "
                            "maxHp at " + std::to_string(hp_last(most, hard)) + " or less");
    return lines;
}

}  // namespace mod_lists
