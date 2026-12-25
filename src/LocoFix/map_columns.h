// The columns of a map's script the editor reads back (editor_mission.cpp read_orders, read_arrivals: int name[]={...};
// of settings_block). A map is another player's file, so every index the editor takes from it is held here: a value
// below 0 or past a column's end is "0", a count is held to the column it counts, and a route's way points to the
// way_x[] there is - an order_way of 2147483647 made first + k overflow into a negative index, read before 611.
// No game in here: tools/test_map_columns.cpp builds it alone.
#pragma once

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace map_columns {

using Arrays = std::map<std::string, std::vector<std::string>>;

// The column's value at i, "0" when there is no such column or i is not one of its places.
inline std::string at(const Arrays& arrays, const std::string& name, int i) {
    auto it = arrays.find(name);
    return it == arrays.end() || i < 0 || i >= static_cast<int>(it->second.size()) ? "0" : it->second[i];
}

// The column's values, 0 when it is not there.
inline int size(const Arrays& arrays, const std::string& name) {
    auto it = arrays.find(name);
    return it == arrays.end() ? 0 : static_cast<int>((std::min)(it->second.size(), static_cast<size_t>(0x7fffffff)));
}

// How many entries a count of the script (#define ORDERS / PLANS / ARRIVALS) names that the editor reads: each entry
// is one value of `column_size`, so never more than it has (a count of 2147483647 was that many turns of the loop).
inline int count(int defined, int column_size) { return (std::max)(0, (std::min)(defined, column_size)); }

// A route's way points: order_way (its first, counted from 1) and order_ways (how many) as the places [from, to) of
// way_x[] (way_size values), at most `most` - none when the first is not one of them.
struct Range {
    int from = 0, to = 0;
};
inline Range ways(int first_from_1, int how_many, int way_size, int most) {
    if (first_from_1 < 1 || first_from_1 > way_size || how_many <= 0 || most <= 0) return {};
    const int from = first_from_1 - 1;
    return {from, from + (std::min)({how_many, way_size - from, most})};
}

}  // namespace map_columns
