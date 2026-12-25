// The ground height grid (World.grid: a short per 8 x 8 px cell): flattening the ground under a
// building, as map_tool.py place does it (_flatten_footprint) - for the editor (editor_edit.cpp)
// and the script function 81 ReCalcGridZ (ground.cpp).
#pragma once
#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

namespace ground {

constexpr int CELL = 8;

struct Height {
    int cx, cy;
    short z;
};

// map_tool.py _cell_range: the cells covered by [centre - half, centre + half].
inline std::pair<int, int> cell_range(double centre, double half) {
    return {static_cast<int>(std::floor((centre - half) / CELL)), static_cast<int>(std::floor((centre + half) / CELL))};
}

// The new heights of the cells under a footprint (size_x x size_y around x, y) and of the one-cell
// ring around it: the footprint gets z, the ring half way toward z from its height
// (`grid` has `width` x `height` cells, row by row).
inline std::vector<Height> footprint(const short* grid, int width, int height, double x, double y, double size_x,
                                     double size_y, int z) {
    std::vector<Height> out;
    std::set<std::pair<int, int>> cells;
    const auto xs = cell_range(x, size_x / 2), ys = cell_range(y, size_y / 2);
    for (int cy = ys.first; cy <= ys.second; ++cy)
        for (int cx = xs.first; cx <= xs.second; ++cx)
            if (cx >= 0 && cx < width && cy >= 0 && cy < height) cells.insert({cx, cy});
    std::set<std::pair<int, int>> ring;
    for (const auto& c : cells)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const std::pair<int, int> n = {c.first + dx, c.second + dy};
                if (n.first >= 0 && n.first < width && n.second >= 0 && n.second < height && !cells.count(n))
                    ring.insert(n);
            }
    for (const auto& c : cells) out.push_back({c.first, c.second, static_cast<short>(z)});
    for (const auto& c : ring) {
        const int original = grid[c.second * width + c.first];
        const int d = z - original;   // Python's floor division by 2
        out.push_back({c.first, c.second, static_cast<short>(original + (d >= 0 ? d / 2 : -((-d + 1) / 2)))});
    }
    return out;
}

// The ground a point of the screen shows. A ground point x, y at level z is drawn at x, y - z (MAP_RULES.md 1), so
// several points of a column can lie under one screen point; the one drawn there is the nearest to the viewer (the
// largest y) whose y - z reaches up to it - raised ground hides what is behind it. The editor's cursor
// (editor_edit.cpp map_point) and a shot at a point (point_attack.cpp) take it so.
// The highest ground of column cells rows that could show at screen_y (the ground is 0-400): `cell(cy)` its height.
template <typename Cell> int highest_under(float screen_y, int rows, Cell cell) {
    int highest = 0;
    const int last = (std::min)(rows - 1, static_cast<int>((screen_y + 400) / CELL) + 1);
    for (int cy = (std::max)(0, static_cast<int>(screen_y / CELL)); cy <= last; ++cy)
        highest = (std::max)(highest, static_cast<int>(cell(cy)));
    return highest;
}
// The height z of the ground shown at screen_y, searched from below the point up a pixel at a time as far as `highest`
// allows (`ground_z(y)`: the height at the column's y); false when no point of the column shows there. The steps are
// counted: from 2^24 up a float's y less 1 is the same y, and the search never ended (a script's ACT_COOR_ATTACK at
// such a y hung the game, changes.md 526).
template <typename GroundZ> bool shown_at(float screen_y, int highest, GroundZ ground_z, float& z) {
    const float top = screen_y + highest + 8;
    for (int step = 0; step <= highest + 16; ++step) {
        const float wy = top - static_cast<float>(step);
        if (!(wy >= screen_y - 8)) break;
        const float gz = ground_z(wy);
        if (wy - gz <= screen_y) {
            z = gz;
            return true;
        }
    }
    return false;
}

}  // namespace ground
