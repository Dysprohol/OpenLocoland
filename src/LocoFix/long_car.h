// The rear end of a long car laid along the rails (BUGS.md F90; train_fold.cpp, tested on its own by tools/test_long_car.cpp).
//
// A car's two ends are RailPos: the front counts from the point behind the front end (front.dot) forward along
// front.link, the rear from the point on the car's front side of the rear end (rear.dot) back along rear.link.
// Engine_UpdateRear (0x40a310) lays the rear end at most one point behind front.dot and puts the rest of the car's
// length on that point's link, past its far end when the car is longer (on the line of the link, off the rails in a
// curve). The game's cars (48 px, the stone on rails 63) never come there; a mod's car longer than two links (the links
// are 35-51 px) does, and Train_Reverse (0x409930) then makes that rear the first car's front: RailPos_FindRoute
// (0x4334f0) takes one link off it and cuts the rest to the next link's length - the whole train jumps by what was cut.
//
// The rule here: from the front end back toward front.dot, and on point by point along the rails until the car's
// length is used up; rear.distance stays under its link's length (as the engine keeps it for its own cars). At a
// junction the way back is the one the car came by: the one that reaches the old rear point (the car's rear.dot before
// this step, a point of the way the car lies on), at that point its old rear link; when the old rear point is not
// found (a car just made or put on the rails elsewhere), the link that goes on the straightest (the engine's own
// RailDot_LinkTowards, as Engine_UpdateRear's "rail 1" branch). At a dead end the rear end goes past it on the line of
// the last link (the engine's rule for a dead end, train_fold.cpp F24 / F88). Only integers and the rail network: the
// same on every machine.
//
// Net is the rail network: count(dot), to(dot, k) (0: no point), length(dot, k), back(dot, k) (the far point's link
// back), direction(dot, k) (0-255), towards(dot, direction) (RailDot_LinkTowards: the link nearest a direction).
#pragma once

namespace long_car {

template <typename Dot>
struct Pos {
    Dot dot{};
    int distance = 0;
    int link = -1;
};

constexpr int MOST_LINKS = 64;      // links walked for one car at most (a car of 64 x 35 px); more: not laid here
constexpr int SEARCH_DEPTH = 12;    // links searched beyond a junction for the old rear point
constexpr int SEARCH_MARGIN = 64;   // px beyond the car's length the old rear point is looked for (a step is a few px)

template <typename Net, typename Dot>
bool valid_link(const Net& net, Dot d, int k) {
    return d && k >= 0 && k < net.count(d) && net.to(d, k);
}

// The length of the shortest way from `p` (not back by link `came`) to `target`, at most `budget` px and SEARCH_DEPTH
// links; -1: none.
template <typename Net, typename Dot>
int reach(const Net& net, Dot p, int came, Dot target, int budget, int depth) {
    if (p == target) return 0;
    if (depth <= 0) return -1;
    int best = -1;
    const int count = net.count(p);
    for (int k = 0; k < count; ++k) {
        if (k == came || !net.to(p, k)) continue;
        const int length = net.length(p, k);
        if (length > budget) continue;
        const int rest = reach(net, net.to(p, k), net.back(p, k), target, budget - length, depth - 1);
        if (rest >= 0 && (best < 0 || length + rest < best)) best = length + rest;
    }
    return best;
}

// The link of `p` the car's body goes on by, `came` the link it came along from the front, `left` the length still to
// lay; -1: p is a dead end.
template <typename Net, typename Dot>
int way_back(const Net& net, Dot p, int came, int left, const Pos<Dot>& old_rear) {
    const int count = net.count(p);
    int only = -1, ways = 0;
    for (int k = 0; k < count; ++k)
        if (k != came && net.to(p, k)) {
            if (only < 0) only = k;
            ++ways;
        }
    if (ways <= 1) return only;
    // a junction: the way the car came by
    if (p == old_rear.dot && old_rear.link != came && valid_link(net, p, old_rear.link)) return old_rear.link;
    if (old_rear.dot) {
        int best = -1, best_length = 0;
        for (int k = 0; k < count; ++k) {
            if (k == came || !net.to(p, k)) continue;
            const int length = net.length(p, k);
            const int rest = reach(net, net.to(p, k), net.back(p, k), old_rear.dot, left + SEARCH_MARGIN - length, SEARCH_DEPTH);
            if (rest >= 0 && (best < 0 || length + rest < best_length)) {
                best = k;
                best_length = length + rest;
            }
        }
        if (best >= 0) return best;
    }
    // not found: the straightest way on, against the direction of the link it came along
    const int k = net.towards(p, (net.direction(p, came) + 0x80) & 0xff);
    return k >= 0 && k < count && k != came && net.to(p, k) ? k : only;
}

// The rear end of a car `whole` px long whose front is `front`, `old_rear` its rear before (the hint for junctions).
// False when the front names no link or the way is longer than MOST_LINKS (the caller keeps the engine's rule).
template <typename Net, typename Dot>
bool lay_rear(const Net& net, const Pos<Dot>& front, int whole, const Pos<Dot>& old_rear, Pos<Dot>& rear) {
    const Dot a = front.dot;
    const int k = front.link;
    if (!valid_link(net, a, k)) return false;
    const int d = front.distance;
    if (whole < d) {   // on the front's own link (Engine_UpdateRear's first branch, the same numbers)
        rear = {net.to(a, k), net.length(a, k) - d + whole, net.back(a, k)};
        return true;
    }
    int left = whole - d;   // from front.dot on
    Dot p = a, q{};
    int came = k, q_link = -1;
    for (int n = 0; n < MOST_LINKS; ++n) {
        const int j = way_back(net, p, came, left, old_rear);
        if (j < 0) {   // a dead end: past it on the line of the link to it
            if (!q) rear = {net.to(a, k), net.length(a, k) - d + whole, net.back(a, k)};   // front.dot itself
            else rear = {q, net.length(q, q_link) + left, q_link};
            return true;
        }
        const int length = net.length(p, j);
        if (length > left) {
            rear = {p, left, j};
            return true;
        }
        left -= length;
        q = p;
        q_link = j;
        came = net.back(p, j);
        p = net.to(p, j);
    }
    return false;
}

}  // namespace long_car
