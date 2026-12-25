// The view walls' geometry (src/LocoFix/view_walls.h) without the game: the rules of a sight line against a wall, a
// wall's reading from its define, the rounding of a place. tools/test_view_walls.py builds and runs it.
//
//   test_view_walls.exe              the fixed cases, then a timing
//   test_view_walls.exe <file>       also: each line "ax ay bx by px py qx qy" -> "0" / "1" (the segment blocks)
#include "../src/LocoFix/view_walls.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>

using namespace view_walls;

namespace {

int g_failed = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        ++g_failed;
        std::printf("FAIL %s\n", what);
    }
}

Wall wall_of(const char* text) {
    Wall w;
    std::string why;
    if (!read_wall(text, w, why)) std::printf("FAIL the wall %s: %s\n", text, why.c_str()), ++g_failed;
    return w;
}

bool see(const std::vector<Wall>& walls, int px, int py, int qx, int qy) {
    const bool a = sees(walls, {px, py}, {qx, qy}), b = sees(walls, {qx, qy}, {px, py});
    if (a != b) std::printf("FAIL not the same both ways: %d,%d - %d,%d\n", px, py, qx, qy), ++g_failed;
    return a;
}

void fixed_cases() {
    const std::vector<Wall> one = {wall_of("\"0,0;100,0\"")};
    expect(!see(one, 50, -20, 50, 20), "a crossing blocks");
    expect(see(one, 50, 10, 60, 20), "both on one side see");
    expect(see(one, -50, -20, -50, 20), "past the wall's end sees");
    expect(!see(one, 100, -5, 100, 5), "through the wall's end blocks");
    expect(see(one, 101, -5, 101, 5), "a pixel past the end sees");
    expect(see(one, 50, 0, 50, 30), "standing on the wall sees one side");
    expect(see(one, 50, 0, 50, -30), "standing on the wall sees the other side");
    expect(see(one, 50, 0, 20, 0), "both on the wall see each other");
    expect(see(one, 150, 0, 100, -40), "on the wall's line past its end, away from it, sees");
    expect(!see(one, -10, 0, 110, 0), "along the wall from beyond one end to beyond the other blocks");
    expect(see(one, -10, 0, 50, 0), "along the wall to a place on it sees");
    expect(see(one, -10, 0, -2, 0), "along the wall's line, short of it, sees");
    expect(see(one, 7, 7, 7, 7), "the same place sees itself");
    const std::vector<Wall> vee = {wall_of("0,10; 10,0; 20,10")};
    expect(!see(vee, 10, -10, 10, 5), "through the joint of two segments blocks");
    expect(!see(vee, 0, 0, 20, 0), "along the joint's own level, past the joint, blocks");
    expect(see(vee, 0, 20, 20, 20), "above the vee sees");
    expect(!see(vee, 5, 5, 15, -5), "standing on one segment, across the other: blocked by it");
    expect(see(vee, 5, 5, 5, 30), "standing on one segment, its side free, sees");
    const std::vector<Wall> two = {wall_of("0,0;100,0"), wall_of("0,50;100,50")};
    expect(!see(two, 50, 25, 50, 80), "the second wall blocks");
    expect(see(two, 10, 25, 90, 25), "between the two walls sees");
    std::vector<Wall> none;
    expect(see(none, 0, 0, 1000, 1000), "no wall: sees");

    Wall w;
    std::string why;
    expect(read_wall("\"-5,7 ; 3, -9;3,-9; 40,40\" // a comment", w, why) && w.segments.size() == 2, "spaces, a repeated point, a comment");
    expect(w.min_x == -5 && w.max_x == 40 && w.min_y == -9 && w.max_y == 40, "the wall's box");
    expect(!read_wall("\"5,5\"", w, why), "one point is no wall");
    expect(!read_wall("\"5,5;5,5\"", w, why), "one place twice is no wall");
    expect(!read_wall("\"5,5;x,6\"", w, why), "a letter");
    expect(!read_wall("\"5,5 6,6\"", w, why), "a ; missing");
    expect(!read_wall("\"5;6,6\"", w, why), "a comma missing");
    expect(!read_wall("", w, why), "empty");
    std::string many = "\"";
    for (int i = 0; i < 257; ++i) many += std::to_string(i) + "," + std::to_string(i % 2) + ";";
    many.back() = '"';
    expect(!read_wall(many, w, why), "257 points");
    many = "\"";
    for (int i = 0; i < 64; ++i) many += std::to_string(10000 + i * 97) + "," + std::to_string(-10000 - i * 13) + ";";
    many.back() = '"';
    expect(read_wall(many, w, why) && w.segments.size() == 63, "64 points of five-digit places");
    std::printf("a wall of 64 points of five-digit places: %u characters (the compiler's define line takes 4095)\n",
                static_cast<unsigned>(many.size()));
    expect(read_wall("\"99999999,0;0,-99999999\"", w, why) && w.segments[0].a.x == COORD_LIMIT && w.segments[0].b.y == -COORD_LIMIT, "clamped");

    expect(whole_pixel(1.5f) == 2 && whole_pixel(1.49f) == 1 && whole_pixel(-1.5f) == -1 && whole_pixel(-1.51f) == -2, "rounding half up");
    expect(whole_pixel(0.0f) == 0 && whole_pixel(-0.4f) == 0 && whole_pixel(2047.5f) == 2048, "rounding");
    expect(whole_pixel(std::numeric_limits<float>::quiet_NaN()) == 0, "NaN");
    expect(whole_pixel(1e30f) == COORD_LIMIT && whole_pixel(-1e30f) == -COORD_LIMIT, "far places clamped");

    // the defines' names the engine and the editor read as walls, and a wall's points back (the editor's)
    long index = -1;
    expect(wall_define("VIEW_WALL0", index) && index == 0, "VIEW_WALL0");
    expect(wall_define("VIEW_WALL12", index) && index == 12, "VIEW_WALL12");
    expect(!wall_define("VIEW_WALLS", index) && !wall_define("VIEW_WALL", index) && !wall_define("VIEW_WALL1X", index) &&
               !wall_define("VIEW_WALL-1", index) && !wall_define("XVIEW_WALL1", index),
           "not walls: VIEW_WALLS, VIEW_WALL, VIEW_WALL1X, VIEW_WALL-1, XVIEW_WALL1");
    expect(read_wall("\"10,20;30,40;30,40;50,-60\"", w, why), "a wall to give its points back");
    const std::vector<Point> points = wall_points(w);
    expect(points.size() == 3 && points[0].x == 10 && points[0].y == 20 && points[1].x == 30 && points[1].y == 40 && points[2].x == 50 &&
               points[2].y == -60,
           "its points in order, the repeated one once");
}

// A goal point's needs (train_needs' arithmetic) and the goal's cell (the kept answers' key).
void needs_cases() {
    const TrainNeeds first = needs_of(160, 0, 300), last = needs_of(160, 160, 300), middle = needs_of(160, 80, 300);
    expect(first.radius == 176 && first.need == 140 && first.reach == 300, "the gun car first: the length off its reach");
    expect(last.need == first.need, "the gun car last: the same (either end may lead)");
    expect(middle.need == 220, "the gun car in the middle: half the length off");
    expect(needs_of(161, 0, 300).need == 124 && needs_of(161, 0, 300).radius == 192, "a pixel longer: the next 16 px step");
    expect(needs_of(150, 0, 300).need == needs_of(160, 0, 300).need && needs_of(150, 0, 300).radius == needs_of(160, 0, 300).radius,
           "a few pixels shorter on a curve: the same needs (the same kept answer)");
    const TrainNeeds cannon = needs_of(60, 60, 250), mortar = needs_of(60, 60, 600);
    expect(cannon.need != mortar.need && cannon.reach != mortar.reach, "two reaches: two needs (two kept answers)");
    expect(needs_of(60, 0, 0).need == 0 && needs_of(60, 0, -5).reach == 0, "no reach: no point is in reach");
    expect(needs_of(400, 0, 300).need < 0, "a train longer than its reach: no point is in reach");
    expect(goal_cell(0) == 4 && goal_cell(7) == 4 && goal_cell(8) == 12 && goal_cell(-1) == -4 && goal_cell(-8) == -4 && goal_cell(-9) == -12,
           "the goal's 8 px cells, below 0 too");
    for (int v = -40; v <= 40; ++v) expect(std::abs(goal_cell(v) - v) <= 4, "a cell's middle is within 4 px");
}

// The editor's walls numbered past the script's own (a script wall VIEW_WALL0 above the block, one wall drawn and saved).
void number_cases() {
    expect(editor_wall_numbers(2, {}) == std::vector<long>({0, 1}), "no wall of the script: from 0");
    expect(editor_wall_numbers(1, {0}) == std::vector<long>({1}), "the script's VIEW_WALL0: the editor's wall is VIEW_WALL1");
    expect(editor_wall_numbers(3, {1, 3}) == std::vector<long>({0, 2, 4}), "the gaps between the script's numbers are used");
    expect(editor_wall_numbers(0, {0}).empty(), "no wall of the editor: none written");
    const std::vector<long> mixed = editor_wall_numbers(5, {2, 0, 7});
    for (long n : mixed) expect(n != 0 && n != 2 && n != 7, "no number of the script's walls is written again");
}

void timing() {
    // 50 walls of 64 points (3150 segments) over a 6000 x 6000 map; sight lines up to 700 px (a long detectRange).
    std::vector<Wall> walls;
    unsigned seed = 12345;
    auto rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return static_cast<int>((seed >> 8) % static_cast<unsigned>(n)); };
    for (int k = 0; k < 50; ++k) {
        std::string t;
        int x = rnd(6000), y = rnd(6000);
        for (int i = 0; i < 64; ++i) {
            t += std::to_string(x) + "," + std::to_string(y) + ";";
            x += rnd(81) - 40;
            y += rnd(81) - 40;
        }
        t.pop_back();
        walls.push_back(wall_of(t.c_str()));
    }
    const int N = 1000000;
    int seen = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        const int px = rnd(6000), py = rnd(6000);
        seen += sees(walls, {px, py}, {px + rnd(1401) - 700, py + rnd(1401) - 700}) ? 1 : 0;
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("timing: 50 walls, 3150 segments: %d sight lines in %.0f ms (%.3f us each), %d seen\n", N, ms, ms * 1000.0 / N, seen);
    std::vector<Wall> few(walls.begin(), walls.begin() + 4);
    const auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        const int px = rnd(6000), py = rnd(6000);
        seen += sees(few, {px, py}, {px + rnd(1401) - 700, py + rnd(1401) - 700}) ? 1 : 0;
    }
    const double ms4 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
    std::printf("timing: 4 walls, 252 segments: %d sight lines in %.0f ms (%.3f us each), %d seen in both\n", N, ms4,
                ms4 * 1000.0 / N, seen);
}

}  // namespace

int main(int argc, char** argv) {
    fixed_cases();
    needs_cases();
    number_cases();
    if (argc > 1) {
        std::ifstream in(argv[1]);
        std::ofstream out(std::string(argv[1]) + ".out");
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream s(line);
            int ax, ay, bx, by, px, py, qx, qy;
            if (!(s >> ax >> ay >> bx >> by >> px >> py >> qx >> qy)) continue;
            const Segment seg = make_segment({ax, ay}, {bx, by});
            out << (blocks(seg, {px, py}, {qx, qy}) ? 1 : 0) << (blocks(seg, {qx, qy}, {px, py}) ? 1 : 0) << "\n";
        }
    }
    timing();
    std::printf(g_failed ? "%d fixed cases FAILED\n" : "fixed cases passed\n", g_failed);
    return g_failed ? 1 : 0;
}
