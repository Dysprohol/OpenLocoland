// The numbers of the trains' types the editor gives its own trains (int this_trainNN[] of a map's script; changes.md 580,
// editor-mission.md "The trains' types"). Header only: editor_mission.cpp and tools\test_train_types.cpp use it.
//
// The game knows the types 0-99 (trainstactfunctions.lgc arr_gettype: #ifdef this_trainNN, read as the script compiles).
// TrainsTactDeclares.lgc declares x0-x3 (light to very hard), x5 (by the game's level) and x9 (defence) of the tens
// 0-3 and 5-6, 40-43, 46 (the AI's helpers) and 70, 71; the missions add 79. A type the editor makes for a train of its
// own takes the units 4, 6, 7, 8 of a ten - its kind's first (kind_of: its cars' weapons), then the next ones - never a
// ten of 4 (4x: the AI's helpers) and never a number kept for the maps' authors.
#pragma once
#include <map>
#include <set>
#include <vector>

namespace train_types {

// The numbers kept for the authors of maps (the maintainer's word to the map makers, 2026-12-22): the editor never
// gives them, so a list an author declares in his own part of the script (above "// <editor>") never meets one of the
// editor's. Before 580 the editor could give 84, 86-88, 94 and 96-98 to a fifth train of one kind.
constexpr int AUTHORS[] = {81, 82, 83, 84, 86, 87, 88, 91, 92, 93, 94, 96, 97, 98};

inline bool for_authors(int type) {
    for (int t : AUTHORS)
        if (t == type) return true;
    return false;
}

// The tens of a train's type: the kind the AI treats it as (its cars' weapons, most of them) - 0 guns (VID 20),
// 1 mortars (25), 2 rockets (80), 3 anti-air (35), 5 flame (90), 6 landing (82), 7 heavy (75, 62); 0 when none.
inline int kind_of(const std::vector<int>& cars) {
    std::map<int, int> count;
    for (int c : cars) {
        const int kind = c == 25 ? 1 : c == 80 ? 2 : c == 35 ? 3 : c == 90 ? 5 : c == 82 ? 6 : c == 75 || c == 62 ? 7 : c == 20 ? 0 : -1;
        if (kind >= 0) ++count[kind];
    }
    int best = 0, most = 0;
    for (const auto& k : count)
        if (k.second > most) {
            most = k.second;
            best = k.first;
        }
    return best;
}

// The type for a new train of the editor's own of the kind `tens`, none of `used`: the units 4, 6, 7, 8 of its ten, then
// of the next tens round; -1 when every one is taken (28 of them: 7 tens of 4 - the 8x and 9x ones are the authors').
inline int editor_type(int tens, const std::set<int>& used) {
    for (int k = 0; k < 10; ++k)
        for (int ones : {4, 6, 7, 8}) {
            const int ten = (tens + k) % 10;
            const int t = ten * 10 + ones;
            if (ten == 4 || for_authors(t) || used.count(t)) continue;   // 4x: the AI's helpers
            return t;
        }
    return -1;
}

// A number editor_type can give: an author's own list of one is left alone by this editor (the save takes the numbers
// the script declares itself as used), but an older editor's save declares it a second time (Check the track says so).
inline bool editor_gives(int type) {
    const int ones = type % 10;
    return type >= 0 && type < 100 && type / 10 != 4 && !for_authors(type) && (ones == 4 || ones == 6 || ones == 7 || ones == 8);
}

}  // namespace train_types
