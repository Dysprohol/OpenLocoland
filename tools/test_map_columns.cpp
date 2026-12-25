// The map's script columns the editor reads back (src/LocoFix/map_columns.h) without the game: a route's way points,
// a column's value at any index, a count held to its column - with the numbers of a map made to break the reading
// (order_way 2147483647, order_ways 8; PLANS and ARRIVALS of 2147483647). tools/test_map_columns.py builds and runs it.
#include "../src/LocoFix/map_columns.h"

#include <climits>
#include <cstdint>
#include <cstdio>

using namespace map_columns;

namespace {

int g_failed = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        ++g_failed;
        std::printf("FAIL %s\n", what);
    }
}

// The reading before 611 (editor_mission.cpp read_orders): first = order_way - 1, then way_x[first + k] for k below
// order_ways and ROUTE_POINTS, an index only tested against the column's end. Counted in 64 bits here, as the int's
// sum wrapped: the lowest index it would have read.
int64_t old_lowest_index(int order_way, int order_ways, int most) {
    const int first = order_way - 1;
    int64_t lowest = INT64_MAX;
    for (int k = 0; first >= 0 && k < order_ways && k < most; ++k) {
        const int64_t sum = static_cast<int64_t>(first) + k;
        const int64_t wrapped = static_cast<int32_t>(static_cast<uint32_t>(sum));   // the int's wrap
        if (wrapped < lowest) lowest = wrapped;
    }
    return lowest;
}

}  // namespace

int main() {
    const Arrays arrays = {{"way_x", {"904", "798", "1011"}}, {"plan_when", {"3", "0"}}, {"arrival_x", {"100"}}};

    // the fault: order_way 2147483647, order_ways 8, a way_x[] of 3 values
    const int64_t lowest = old_lowest_index(INT_MAX, 8, 8);
    std::printf("before: order_way 2147483647, order_ways 8 -> the lowest way_x index read %lld\n", static_cast<long long>(lowest));
    expect(lowest < 0, "the reading before 611 reaches a negative index (the crash shown)");

    // now: no way point read at all, and never an index outside the column
    Range r = ways(INT_MAX, 8, size(arrays, "way_x"), 8);
    expect(r.from == 0 && r.to == 0, "order_way 2147483647: no way point");
    std::printf("now: order_way 2147483647, order_ways 8 -> places [%d, %d)\n", r.from, r.to);
    r = ways(INT_MIN, 8, 3, 8);
    expect(r.to == r.from, "order_way below 1: none");
    r = ways(0, 8, 3, 8);
    expect(r.to == r.from, "order_way 0 (no route): none");
    r = ways(1, 2, 3, 8);
    expect(r.from == 0 && r.to == 2, "a route of 2 from 1: places 0, 1");
    r = ways(2, INT_MAX, 3, 8);
    expect(r.from == 1 && r.to == 3, "order_ways 2147483647: held to the column's end");
    r = ways(1, 100, 1000, 8);
    expect(r.to - r.from == 8, "held to ROUTE_POINTS");
    r = ways(3, 1, 3, 8);
    expect(r.from == 2 && r.to == 3, "the last value");
    r = ways(4, 1, 3, 8);
    expect(r.to == r.from, "past the column: none");
    r = ways(1, -5, 3, 8);
    expect(r.to == r.from, "a negative count: none");
    for (int first = -3; first <= 6; ++first)
        for (int n = -2; n <= 12; ++n) {
            const Range q = ways(first, n, 3, 8);
            expect(q.from >= 0 && q.to <= 3 && q.from <= q.to, "every place inside the column");
        }

    // a column's value at any index
    expect(at(arrays, "way_x", 0) == "904" && at(arrays, "way_x", 2) == "1011", "a value");
    expect(at(arrays, "way_x", -1) == "0" && at(arrays, "way_x", INT_MIN) == "0", "below 0: \"0\"");
    expect(at(arrays, "way_x", 3) == "0" && at(arrays, "way_x", INT_MAX) == "0", "past the end: \"0\"");
    expect(at(arrays, "no_such", 0) == "0" && size(arrays, "no_such") == 0, "no column");

    // a count held to its column: PLANS / ARRIVALS of 2147483647 read as many entries as there are
    expect(count(INT_MAX, size(arrays, "plan_when")) == 2, "PLANS 2147483647: 2");
    expect(count(INT_MAX, size(arrays, "arrival_x")) == 1, "ARRIVALS 2147483647: 1");
    expect(count(-7, 5) == 0 && count(3, 5) == 3, "a count below 0, a count inside");

    std::printf(g_failed ? "FAILED: %d\n" : "all passed\n", g_failed);
    return g_failed ? 1 : 0;
}
