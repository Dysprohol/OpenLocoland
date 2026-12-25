// Tests of the rear end of a long car laid along the rails (src/LocoFix/long_car.h, BUGS.md F90) without the game: a
// twin of the engine's three functions - Engine_UpdateRear (0x40a310) as the engine has it, Train_MoveCars (0x40adf0)
// laying each car's front on the rear of the car in front, Train_Reverse (0x409930) swapping the ends, and the first
// car's front driven on with RailPos_FindRoute's (0x4334f0) step to the next point: one link taken off, the rest cut
// to the next link's length - on a straight line, a curve, a junction and a dead end, with the cars of a mod's train
// (106, 46, 80, 80, 80, 94, 80 px) and the game's (48). Built and run by tools/test_long_car.py.
#include "../src/LocoFix/long_car.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

namespace {

int g_failed = 0, g_passed = 0;

void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    (ok ? g_passed : g_failed)++;
}

struct Dot;
struct Link {
    Dot* dot = nullptr;
    int length = 0, back = 0, direction = 0;
};
struct Dot {
    double x = 0, y = 0;
    std::vector<Link> links;
};

struct Net {
    std::vector<std::unique_ptr<Dot>> dots;
    Dot* add(double x, double y) {
        dots.push_back(std::make_unique<Dot>());
        dots.back()->x = x;
        dots.back()->y = y;
        return dots.back().get();
    }
    static int dir_of(const Dot* a, const Dot* b) {   // 0-255, 0 east, counter-clockwise (y down)
        const double t = std::atan2(-(b->y - a->y), b->x - a->x);
        return static_cast<int>(std::lround(t / (2 * 3.14159265358979) * 256)) & 0xff;
    }
    void join(Dot* a, Dot* b) {
        const int length = static_cast<int>(std::lround(std::hypot(b->x - a->x, b->y - a->y)));
        a->links.push_back({b, length, static_cast<int>(b->links.size()), dir_of(a, b)});
        b->links.push_back({a, length, static_cast<int>(a->links.size()) - 1, dir_of(b, a)});
    }
    // the long_car.h view
    int count(Dot* d) const { return static_cast<int>(d->links.size()); }
    Dot* to(Dot* d, int k) const { return d->links[k].dot; }
    int length(Dot* d, int k) const { return d->links[k].length; }
    int back(Dot* d, int k) const { return d->links[k].back; }
    int direction(Dot* d, int k) const { return d->links[k].direction; }
    int towards(Dot* d, int direction) const {   // RailDot_LinkTowards: the link nearest the direction
        int best = -1, best_diff = 999;
        for (int k = 0; k < count(d); ++k) {
            int diff = std::abs(((d->links[k].direction - direction) & 0xff));
            if (diff > 128) diff = 256 - diff;
            if (diff < best_diff) best = k, best_diff = diff;
        }
        return best;
    }
    int find_link(Dot* d, Dot* other) const {
        for (int k = 0; k < count(d); ++k)
            if (d->links[k].dot == other) return k;
        return -1;
    }
};

using Pos = long_car::Pos<Dot*>;

struct Car {
    int length = 48;
    Pos front, rear;
    double x = 0, y = 0;
};

// Engine_UpdateRear as the engine has it (re/c/00408000.c), every branch
void update_rear_engine(const Net& n, Car& c, const Pos& previous) {
    const int whole = c.length, d = c.front.distance;
    Dot* a = c.front.dot;
    if (whole < d) {
        c.rear = {n.to(a, c.front.link), whole - d + n.length(a, c.front.link), n.back(a, c.front.link)};
        return;
    }
    if (c.rear.dot == a) {
        c.rear.distance = whole - d;
        return;
    }
    if (previous.dot == a) {
        int k = n.find_link(a, c.rear.dot);
        if (k < 0) {   // "rail 1": the straightest way back; rear.link kept (F88)
            k = n.towards(a, (n.direction(a, c.front.link) - 0x80) & 0xff);
            c.rear.dot = n.to(a, k);
        }
        const int length = n.length(a, k);
        if (whole < length + d) {
            if (c.front.link == k) {
                c.rear.distance = whole - d + length;
                return;
            }
            c.rear = {a, whole - d, k};
            return;
        }
        c.rear.distance = whole - length - d;   // past rear.dot on the old rear link, whatever its length
        return;
    }
    const int lp = n.length(previous.dot, previous.link);
    if (previous.dot != c.rear.dot) {
        if (whole < d + lp) {   // zmdots5
            c.rear = {n.to(previous.dot, previous.link), whole - c.front.distance, n.back(previous.dot, previous.link)};
            return;
        }
        int k = n.find_link(previous.dot, c.rear.dot);   // zmdots6
        c.rear = {previous.dot, whole - lp - d, k};
        if (k < 0) c.rear.link = n.towards(c.rear.dot, (n.direction(previous.dot, previous.link) - 0x80) & 0xff);
        return;
    }
    if (whole < d + lp) {
        c.rear = {n.to(previous.dot, previous.link), whole - d, n.back(previous.dot, previous.link)};
        return;
    }
    c.rear.distance = whole - d - lp;
}

// The fix as train_fold.cpp has it: a car over 63 px laid by long_car.h, the others by the engine
bool g_fixed = false;
void update_rear(const Net& n, Car& c, const Pos& previous) {
    if (g_fixed && c.length > 63) {
        Pos rear;
        if (long_car::lay_rear(n, c.front, c.length, c.rear, rear)) {
            c.rear = rear;
            return;
        }
    }
    update_rear_engine(n, c, previous);
}

void end_place(const Net& n, const Pos& p, double& x, double& y) {   // Engine_UpdatePosition: on the link's line
    Dot* o = n.to(p.dot, p.link);
    const double t = static_cast<double>(p.distance) / n.length(p.dot, p.link);
    x = p.dot->x + (o->x - p.dot->x) * t;
    y = p.dot->y + (o->y - p.dot->y) * t;
}

struct Train {
    std::vector<Car> cars;   // from the first
};

// Train_MoveCars: every car's rear from its front, the next car's front on that rear
void move_cars(const Net& n, Train& t, Pos previous) {
    for (size_t i = 0; i < t.cars.size(); ++i) {
        Car& c = t.cars[i];
        update_rear(n, c, previous);
        if (i + 1 < t.cars.size()) {
            Car& next = t.cars[i + 1];
            previous = next.front;
            next.front = {n.to(c.rear.dot, c.rear.link), n.length(c.rear.dot, c.rear.link) - c.rear.distance,
                          n.back(c.rear.dot, c.rear.link)};
        }
        double fx, fy, rx, ry;
        end_place(n, c.front, fx, fy);
        end_place(n, c.rear, rx, ry);
        c.x = (fx + rx) / 2;
        c.y = (fy + ry) / 2;
    }
}

void reverse(Train& t) {   // Train_Reverse
    for (Car& c : t.cars) std::swap(c.front, c.rear);
    std::vector<Car> back(t.cars.rbegin(), t.cars.rend());
    t.cars = back;
}

// Train_Update's step of the first car's front: on by `speed`; past its link, RailPos_FindRoute: one link off, the next
// link (`next` picks it: the route), the rest cut to its length; at a dead end the front stops at the point
int g_next_choice = -1;   // -1: the straightest
bool drive(const Net& n, Train& t, int speed) {
    Car& f = t.cars.front();
    const Pos previous = f.front;
    f.front.distance += speed;
    const int length = n.length(f.front.dot, f.front.link);
    if (f.front.distance > length) {
        Dot* p = n.to(f.front.dot, f.front.link);
        if (n.count(p) < 2) {
            f.front.distance = length;   // a dead end ahead
        } else {
            const int came = n.back(f.front.dot, f.front.link);
            f.front.distance -= length;
            int k = g_next_choice >= 0 && g_next_choice < n.count(p) && g_next_choice != came
                        ? g_next_choice : n.towards(p, n.direction(f.front.dot, f.front.link));
            if (k == came) k = (k + 1) % n.count(p);
            f.front.dot = p;
            f.front.link = k;
            if (n.length(p, k) < f.front.distance) f.front.distance = n.length(p, k);   // the cut
        }
    }
    move_cars(n, t, previous);
    return true;
}

// A train laid behind a front on a line of points (front on link 0 -> 1 of `line` reversed: the train faces line[0])
Train make_train(Net& n, const std::vector<Dot*>& line, int front_link, int front_distance, const std::vector<int>& lengths) {
    // each car laid once by walking the rails (as a map puts them), the next car's front on its rear; then the train's
    // rule settles it
    Train t;
    for (int len : lengths) {
        Car c;
        c.length = len;
        if (t.cars.empty()) {
            c.front = {line[front_link + 1], front_distance, n.find_link(line[front_link + 1], line[front_link])};
        } else {
            const Car& p = t.cars.back();
            c.front = {n.to(p.rear.dot, p.rear.link), n.length(p.rear.dot, p.rear.link) - p.rear.distance, n.back(p.rear.dot, p.rear.link)};
        }
        long_car::lay_rear(n, c.front, c.length, Pos{}, c.rear);
        t.cars.push_back(c);
    }
    move_cars(n, t, t.cars[0].front);
    return t;
}

struct Result {
    int jumps = 0;
    double biggest = 0, off = 0;
    bool rear_within = true;
};

// The rear end's distance from the rails: its place on its link's line against the same length laid along the rails
double off_rails(const Net& n, const Car& c) {
    if (c.rear.distance <= n.length(c.rear.dot, c.rear.link)) return 0;
    Pos laid;
    if (!long_car::lay_rear(n, c.front, c.length, c.rear, laid)) return 0;
    double ax, ay, bx, by;
    end_place(n, c.rear, ax, ay);
    end_place(n, laid, bx, by);
    return std::hypot(ax - bx, ay - by);
}

// `turns` times: drive `steps` steps, stop, reverse; every car's step measured
Result run(const Net& n, Train t, int turns, int steps, int speed) {
    Result r;
    std::vector<double> px, py;
    for (const Car& c : t.cars) px.push_back(c.x), py.push_back(c.y);
    for (int turn = 0; turn < turns; ++turn) {
        for (int s = 0; s < steps; ++s) {
            drive(n, t, speed);
            for (size_t i = 0; i < t.cars.size(); ++i) {
                const Car& c = t.cars[i];
                const double step = std::hypot(c.x - px[i], c.y - py[i]);
                if (step > r.biggest) r.biggest = step;
                if (step > speed + 1.5) ++r.jumps;
                px[i] = c.x, py[i] = c.y;
                r.off = std::fmax(r.off, off_rails(n, c));
                const bool dead_end = n.count(n.to(c.rear.dot, c.rear.link)) < 2;
                if (c.rear.distance >= n.length(c.rear.dot, c.rear.link) && !dead_end) r.rear_within = false;
            }
        }
        reverse(t);
        std::reverse(px.begin(), px.end());
        std::reverse(py.begin(), py.end());
    }
    return r;
}

std::vector<Dot*> straight(Net& n, int points, double step) {
    std::vector<Dot*> line;
    for (int i = 0; i < points; ++i) line.push_back(n.add(i * step, 1000));
    for (int i = 0; i + 1 < points; ++i) n.join(line[i], line[i + 1]);
    return line;
}

// a line with a 45-degree bend every `every` points (curves of the game's lattice)
std::vector<Dot*> curvy(Net& n, int points, double step, int every) {
    std::vector<Dot*> line;
    double x = 0, y = 1000, a = 0;
    for (int i = 0; i < points; ++i) {
        line.push_back(n.add(x, y));
        if (i % every == every - 1) a += 3.14159265358979 / 4 * ((i / every) % 2 ? -1 : 1);
        x += step * std::cos(a);
        y += step * std::sin(a);
    }
    for (int i = 0; i + 1 < points; ++i) n.join(line[i], line[i + 1]);
    return line;
}

const std::vector<int> MOD = {106, 46, 80, 80, 80, 94, 80};
const std::vector<int> GAME = {48, 48, 48, 48, 48, 48, 48};

}  // namespace

int main() {
    char what[200];
    {
        Net n;
        auto line = straight(n, 80, 35.5);
        // the mod's train on a straight line, turned 20 times, before the fix and after
        g_fixed = false;
        const Result before = run(n, make_train(n, line, 20, 10, MOD), 20, 30, 2);
        g_fixed = true;
        const Result after = run(n, make_train(n, line, 20, 10, MOD), 20, 30, 2);
        std::snprintf(what, sizeof what, "straight, the mod's train before the fix: jumps (%d, the biggest step %.1f px)", before.jumps, before.biggest);
        check(before.jumps > 0, what);
        std::snprintf(what, sizeof what, "straight, the mod's train after: no jump (%d, the biggest step %.1f px), every rear end within its link",
                      after.jumps, after.biggest);
        check(after.jumps == 0 && after.rear_within, what);
        // the game's train: the same with and without the fix, step by step
        g_fixed = false;
        Train a = make_train(n, line, 20, 10, GAME);
        g_fixed = true;
        Train b = make_train(n, line, 20, 10, GAME);
        bool same = true;
        for (int turn = 0; turn < 20 && same; ++turn) {
            for (int s = 0; s < 30; ++s) {
                g_fixed = false;
                drive(n, a, 2);
                g_fixed = true;
                drive(n, b, 2);
                for (size_t i = 0; i < a.cars.size(); ++i) {
                    const Car &p = a.cars[i], &q = b.cars[i];
                    if (p.front.dot != q.front.dot || p.front.distance != q.front.distance || p.front.link != q.front.link ||
                        p.rear.dot != q.rear.dot || p.rear.distance != q.rear.distance || p.rear.link != q.rear.link)
                        same = false;
                }
            }
            reverse(a);
            reverse(b);
        }
        check(same, "straight, the game's train (7 x 48): every end the same with the fix as without, step by step");
    }
    {
        Net n;
        auto line = curvy(n, 120, 35.5, 4);
        g_fixed = false;
        const Result before = run(n, make_train(n, line, 30, 10, MOD), 20, 30, 2);
        g_fixed = true;
        const Result after = run(n, make_train(n, line, 30, 10, MOD), 20, 30, 2);
        std::snprintf(what, sizeof what, "curves, before: jumps %d, the rear end off the rails up to %.1f px", before.jumps, before.off);
        check(before.jumps > 0 && before.off > 2, what);
        std::snprintf(what, sizeof what, "curves, after: jumps %d (the biggest step %.1f px), the rear end off the rails %.1f px", after.jumps,
                      after.biggest, after.off);
        check(after.jumps == 0 && after.off == 0 && after.rear_within, what);
    }
    {
        // a car of 64-70 px (not longer than two links): where the engine's rule does not run past the link, the fix lays it
        // the same
        Net n;
        auto line = straight(n, 40, 35.5);
        int differ = 0, compared = 0;
        for (int len = 64; len <= 70; ++len)
            for (int link = 5; link < 30; ++link)
                for (int d = 0; d <= 35; ++d) {
                    Car c;
                    c.length = len;
                    c.front = {line[link + 1], d, n.find_link(line[link + 1], line[link])};
                    c.rear = c.front;
                    long_car::lay_rear(n, c.front, len, Pos{}, c.rear);   // a place to start from
                    const Pos previous = c.front;
                    Car e = c;
                    update_rear_engine(n, e, previous);
                    if (e.rear.distance >= n.length(e.rear.dot, e.rear.link)) continue;
                    Pos laid;
                    long_car::lay_rear(n, c.front, len, c.rear, laid);
                    ++compared;
                    if (laid.dot != e.rear.dot || laid.distance != e.rear.distance || laid.link != e.rear.link) ++differ;
                }
        std::snprintf(what, sizeof what, "cars of 64-70 px: the fix lays the rear as the engine does (%d of %d differ)", differ, compared);
        check(differ == 0 && compared > 1000, what);
    }
    {
        // a junction: the train drives from the main line onto the branch, stops with the junction under it, turns; every
        // car's rear end goes back the way it came by (the branch), not the straight way on
        Net n;
        auto main_line = straight(n, 40, 35.5);
        Dot* j = main_line[20];
        std::vector<Dot*> branch{j};
        for (int i = 1; i < 20; ++i) branch.push_back(n.add(j->x + i * 25.1, j->y - i * 25.1));
        for (int i = 0; i + 1 < 20; ++i) n.join(branch[i], branch[i + 1]);
        g_fixed = true;
        Train t = make_train(n, main_line, 2, 10, MOD);   // facing line[0] (west), the body east of it to before the junction
        reverse(t);   // now facing east
        g_next_choice = -1;
        // drive east: at the junction take the branch (its link of j)
        const int branch_link = n.find_link(j, branch[1]);
        bool turned_ok = true;
        int jumps = 0;
        std::vector<double> px, py;
        for (const Car& c : t.cars) px.push_back(c.x), py.push_back(c.y);
        for (int s = 0; s < 250; ++s) {
            g_next_choice = branch_link;
            drive(n, t, 2);
            for (size_t i = 0; i < t.cars.size(); ++i) {
                if (std::hypot(t.cars[i].x - px[i], t.cars[i].y - py[i]) > 3.5) ++jumps;
                px[i] = t.cars[i].x, py[i] = t.cars[i].y;
            }
        }
        // the junction is now under the train: turn it and lay it again
        bool over = false;   // the junction under the train
        for (const Car& c : t.cars)
            if (c.front.dot == j || c.rear.dot == j) over = true;
        reverse(t);
        std::reverse(px.begin(), px.end());
        std::reverse(py.begin(), py.end());
        for (int s = 0; s < 60; ++s) {
            g_next_choice = -1;
            drive(n, t, 2);
            for (size_t i = 0; i < t.cars.size(); ++i) {
                const Car& c = t.cars[i];
                if (std::hypot(c.x - px[i], c.y - py[i]) > 3.5) ++jumps;
                px[i] = c.x, py[i] = c.y;
                // a car of the branch side: its rear point never on the main line east of the junction
                for (int k = 21; k < 40; ++k)
                    if (c.rear.dot == main_line[k]) turned_ok = false;
            }
        }
        std::snprintf(what, sizeof what, "a junction: over it and back, every rear end the way its car came by, jumps %d", jumps);
        check(over && turned_ok && jumps == 0, what);
    }
    {
        // a dead end: the train runs to the buffer stop, turns, runs off, comes back, turns again
        Net n;
        auto line = straight(n, 40, 35.5);
        g_fixed = true;
        const Result r = run(n, make_train(n, line, 3, 0, MOD), 8, 120, 2);
        std::snprintf(what, sizeof what, "a dead end: turned at the buffer stop and away, jumps %d (the biggest step %.1f px)", r.jumps, r.biggest);
        check(r.jumps == 0, what);
    }
    {
        // the rule alone: integers only - the same answer twice, and a car of 64 links' length is left to the engine
        Net n;
        auto line = straight(n, 200, 35.5);
        Pos front{line[80], 10, n.find_link(line[80], line[79])}, rear;
        // the front end 10 px from point 80 toward 79: the car goes back over 80, 81 ... - 556 px from 80, 15 links of 36
        check(long_car::lay_rear(n, front, 566, Pos{}, rear) && rear.dot == line[95] && rear.distance == 16 &&
                  rear.link == n.find_link(line[95], line[96]),
              "the rule: 566 px back from a front 10 px from a point - 15 links of 36 and 16 px on the 16th");
        Pos again;
        long_car::lay_rear(n, front, 566, Pos{}, again);
        check(again.dot == rear.dot && again.distance == rear.distance && again.link == rear.link, "the rule: the same answer twice");
        check(!long_car::lay_rear(n, front, 64 * 36 + 40, Pos{}, rear), "the rule: a car longer than 64 links is left to the engine");
        Pos end_front{line[198], 5, n.find_link(line[198], line[197])};   // 101 px back from 198: 36 to the end, 65 past it
        check(long_car::lay_rear(n, end_front, 106, Pos{}, rear) && rear.dot == line[198] && rear.distance == 101 && rear.link == n.find_link(line[198], line[199]),
              "the rule: past a dead end on the line of the last link");
    }
    std::printf("%d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
