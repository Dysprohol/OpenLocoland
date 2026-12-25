// The lines that say how full the limits all mods share are (599; docs/dev/mods.md "The limits all mods share"): the
// object numbers (numbers.tsv: 1300-2047, kept for every name ever given one) and the icon places (74 frames of the
// state bar's atlases, given in the order the mods are applied). Text only, without the game: tools\test_mods_limits.py.
#pragma once

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace mods_limits {

// How many names a line lists before "and n more".
constexpr size_t NAMES_SHOWN = 20;
// The launcher's window says the object numbers once more than this many tenths of the pool are taken.
constexpr int NUMBERS_NEARLY_FULL_TENTHS = 9;

// The numbers of numbers.tsv: how many are taken, and how many of those by names of mods not in use now.
struct NumbersUse {
    int taken = 0, unused = 0, pool = 0;
};

inline NumbersUse numbers_use(const std::vector<std::pair<std::string, int>>& numbers, const std::set<std::string>& in_use, int pool) {
    NumbersUse u;
    u.pool = pool;
    for (const auto& [name, n] : numbers) {
        (void)n;
        ++u.taken;
        const std::string folder = name.substr(0, name.find(':'));
        if (!in_use.count(folder)) ++u.unused;
    }
    return u;
}

inline bool nearly_full(const NumbersUse& u) { return u.pool > 0 && u.taken * 10 > u.pool * NUMBERS_NEARLY_FULL_TENTHS; }

// logs\mods.txt and LocoFix.log, at every start with mods.
inline std::string numbers_line(const NumbersUse& u) {
    std::string s = "object numbers: " + std::to_string(u.taken) + " of " + std::to_string(u.pool) + " taken";
    if (u.unused)
        s += ", " + std::to_string(u.unused) + " of them held by mods not in use (numbers.tsv keeps a number for every name once given "
             "one, so a map saved with that mod finds its objects again)";
    if (u.taken >= u.pool) s += " - none left: a mod with a new type is not loaded";
    else if (nearly_full(u)) s += " - " + std::to_string(u.pool - u.taken) + " left";
    return s;
}

// "a, b, c and 4 more" - the first NAMES_SHOWN of `names`.
inline std::string some_of(const std::vector<std::string>& names, size_t shown = NAMES_SHOWN) {
    std::string s;
    for (size_t i = 0; i < names.size() && i < shown; ++i) s += (i ? ", " : "") + names[i];
    if (names.size() > shown) s += " and " + std::to_string(names.size() - shown) + " more";
    return s;
}

// logs\mods.txt, when any mod's type has an icon: the places taken, and when they ran out, the types left without one
// (mod:type, in the order they came).
inline std::string icon_places_line(int taken, int places, const std::vector<std::string>& left_out) {
    std::string s = "icon places: " + std::to_string(taken) + " of " + std::to_string(places) + " taken";
    if (!left_out.empty())
        s += " - " + some_of(left_out) + (left_out.size() == 1 ? " keeps its" : " keep their") +
             " weapon's icon (the places go to the types the editor's palette offers, in the order the mods are applied)";
    return s;
}

// logs\mods.txt, when any mod's type has a colour (591): the pictures loaded again for the mods' colours, all mods
// together, of the most they may take (mods_merge.h APART_MOST) - in MB to a tenth, the last tenth rounded up - and the
// most colours of one picture (COLOURS_MOST, 636).
inline std::string coloured_pictures_line(size_t bytes, size_t most, size_t colours_most) {
    const auto tenths = [](size_t b) { return std::to_string((b * 10 + (size_t{1} << 20) - 1) >> 20); };
    const std::string t = tenths(bytes);
    return "coloured pictures: " + (t.size() > 1 ? t.substr(0, t.size() - 1) : "0") + "." + t.back() + " MB of " +
           std::to_string(most >> 20) + " (the pictures loaded apart for the mods' colours, all mods; " +
           std::to_string(colours_most) + " colours of one picture at most)";
}

// Under a mod's line in logs\mods.txt: what its offered types got.
inline std::string mod_icons_line(const std::string& folder, int got, int offered) {
    return folder + ": icons: " + std::to_string(got) + " of its " + std::to_string(offered) + " offered type" + (offered == 1 ? "" : "s") +
           (got == 0 ? " - all keep their weapon's icon (icon places, below)"
            : got < offered ? " - the others keep their weapon's icon (icon places, below)" : "");
}

// Why a type the palette offers has a palette cell of its own (logs\mods.txt "palette icon n"): `linked_on` the mod's
// type it is linked on, empty when none; `no_place` when it found the icon places taken.
inline std::string palette_reason(const std::string& linked_on, bool no_place) {
    if (no_place) return "no icon place left";
    if (!linked_on.empty()) return "linked on " + linked_on + ", whose icon it shows on the state bar";
    return "no icon of its own";
}

}  // namespace mods_limits
