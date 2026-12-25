// The types the editor gives its own trains (src/LocoFix/train_types.h, changes.md 580): built and run by
// tools\test_train_types.py. Fails when a change lets the editor give a number kept for the maps' authors, a 4x (the
// AI's helpers) or a type the game declares itself, or gives one twice.
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <set>
#include <vector>

#include "../src/LocoFix/train_types.h"

int failures = 0;
void check(bool ok, const char* what, int a = 0, int b = 0) {
    if (ok) return;
    ++failures;
    std::printf("FAILED: %s (%d, %d)\n", what, a, b);
}

int main(int argc, char** argv) {
    // the types TrainsTactDeclares.lgc and the missions declare: these, read from the game of 2003, and the test's
    // arguments (the numbers the Python side read from the scripts at hand)
    std::set<int> game;
    for (int i = 1; i < argc; ++i) game.insert(std::atoi(argv[i]));
    for (int t : {0, 1, 2, 3, 5, 9, 10, 11, 12, 13, 15, 19, 20, 21, 22, 23, 25, 29, 30, 31, 32, 33, 35, 39, 40, 41, 42, 43, 46, 50, 51,
                      52, 53, 55, 59, 60, 61, 62, 63, 65, 69, 70, 71, 79})
            game.insert(t);
    // the list itself: the 14 numbers promised to the map makers
    const std::set<int> promised{81, 82, 83, 84, 86, 87, 88, 91, 92, 93, 94, 96, 97, 98};
    std::set<int> listed(std::begin(train_types::AUTHORS), std::end(train_types::AUTHORS));
    check(listed == promised, "the authors' list is not the 14 numbers promised", static_cast<int>(listed.size()));
    for (int t : promised) check(train_types::for_authors(t), "a promised number not kept for the authors", t);
    // every kind the cars can give, every ten as a start: the editor's numbers until none is left
    std::set<int> kinds;
    for (int vid = 0; vid < 1200; ++vid) kinds.insert(train_types::kind_of({vid}));
    kinds.insert(train_types::kind_of({}));
    for (int k : kinds) check(k >= 0 && k <= 9 && k != 4 && k != 8 && k != 9, "a kind the editor's cars give", k);
    for (int start = 0; start < 10; ++start) {
        std::set<int> used;
        int n = 0, first = -1;
        for (;;) {
            const int t = train_types::editor_type(start, used);
            if (t < 0) break;
            check(t >= 0 && t < 100, "a type out of 0-99", start, t);
            check(!train_types::for_authors(t), "an authors' number given", start, t);
            check(t / 10 != 4, "a 4x type given (the AI's helpers)", start, t);
            check(!game.count(t), "a type the game declares given", start, t);
            check(!used.count(t), "a type given twice", start, t);
            if (first < 0) first = t;
            used.insert(t);
            if (++n > 100) break;
        }
        check(n == 28, "the editor's own types are not 28", start, n);
        if (start != 4 && start < 8) check(first / 10 == start, "the kind's own ten not first", start, first);
        for (int t : used) check(train_types::editor_gives(t), "a type given that editor_gives does not know", start, t);
    }
    int gives = 0;
    for (int t = -1; t <= 100; ++t) gives += train_types::editor_gives(t);
    check(gives == 28, "editor_gives knows not 28 types", gives);
    // the numbers a script declares itself are taken before the first train (the save's `used`, seeded): an author's
    // 74 (kuro74: int this_train74[] above "// <editor>") - the editor's first heavy trains (7x) get 76, 77, 78, then 4 (8x and 9x are the authors')
    {
        std::set<int> used{74};
        int got[4];
        for (int& g : got) used.insert(g = train_types::editor_type(7, used));
        check(got[0] == 76 && got[1] == 77 && got[2] == 78 && got[3] == 4, "the seeded 74 not passed by", got[0], got[3]);
        std::set<int> all{74, 81, 99};   // an author's numbers of the authors' own (and 99, none of the editor's) take none
        int n = 0;
        while (train_types::editor_type(1, all) >= 0 && n < 100) all.insert(train_types::editor_type(1, all)), ++n;
        check(n == 27, "an author's 74 does not leave 27 of the editor's", n);
    }
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
