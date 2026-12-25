// The two parts of a split train come apart in a curve (BUGS.md F83, the second fault of change 559).
//
// A train's car stands 48 px from the next along the rails, but in a curve their middles are only 33-42 px apart, and
// right after a split the two parts' ends meet at one rail point. Engine_FindTouchingCar (0x409d00) looks at the rail
// point at a moving train's front and the one after it, and Engine_Touches (0x409dd0, strict) counts two ends that
// left the same point as touching whatever their distances. So the first step either part made after the split -
// whichever way - "touched" the other: Train_HandleContact (0x40abb0) put the front back where it was, Train_Collide
// set both speeds to the floor of 0.01 px/ms and turned the other part round (Train_Reverse), and every step after it
// found the same touch: both parts held for good (seen on v0.2.14 and main: a locomotive uncoupled in a curve and
// ordered back stood 42-45 px from the cars with its order, the cars with theirs).
//
// Now a touch between the two parts of one split, in a step that takes the moving part away from the other along the
// rails, is not a collision: the step stands. Only the moving part's own step counts (the other part's moves are its
// own steps), with its sign along the link its front is on (a RailPos is the point the end left, a link out of it and
// the distance along it): the step went forward (the distance grew, or the front passed the link's far point) or back;
// and each end of the touched car lies ahead on that link (further along it, or on the link from its far point, or
// on the same link from the other end, or beyond the point both links lead to) or behind (nearer along it, or on
// another link out of the point the front left, or on a link into that point from elsewhere). Away = forward with the
// end behind, or back with the end ahead. A step toward either end (an order toward the cars, the part behind rolling
// into them in the split's first frame) collides or couples as before, and where the rails do not say (ends farther
// apart than one link and its points) the engine's collision stands. Only when the mate is all the step meets: with
// another car touching at the next point or a car on a crossing link the engine's handling stands too (mate_alone). Seen in a curve (task 508's record): the
// locomotive turned round to go back has its front on the link out of the point the cars' rear end left, the cars'
// end at that point, behind: each step forward is away. Ordered toward, its front runs on the link the cars' rear end
// is on from the other end: ahead, each step forward is closer.
//
// The pair: remembered at the split (BreakTrain and Train_Detach, split_stop.cpp's call sites: the old first car is in
// the part in front, the old last in the part behind) as each part's car count and one car of each, held as the car's
// address with its creation time and VID - compared with live cars only, never read through. It is forgotten when:
//   - the two parts are more than 96 px apart in a straight line (a car's length between their nearest cars; a straight
//     line is never longer than the rails, so they are at least that far apart on the track too);
//   - either part's car count changes (coupled to anything, split again, a car destroyed) or its remembered car is not
//     in it any more;
//   - a level is loaded (a new level, RESTART, a saved game loaded: the engine's Level_Load) - a game loaded in the
//     middle of a split plays the engine's way from then on;
//   - more than 8 pairs: the oldest goes.
// Game state only, the same steps on both machines of a match (no addresses compared but for equality). Its
// "split apart:" lines go to LocoFix.log in test mode only (LOCOFIX_TEST=1).
#include "patch.h"

#include <windows.h>

#include <cmath>
#include <cstdint>

namespace {

bool g_test = false;   // LOCOFIX_TEST=1, read once at install: the log lines are for the tests

constexpr uintptr_t TRAIN_HANDLE_CONTACT = 0x40abb0;
constexpr uintptr_t ENGINE_FIND_TOUCHING = 0x409d00;
constexpr uintptr_t ENGINE_TOUCHES = 0x409dd0;         // (other, strict): reads only
constexpr uintptr_t ENGINE_FIND_CROSSING = 0x409bc0;   // a car on a link crossing the front's or the next: reads only
constexpr uintptr_t G_OBJECT_MAP = 0x4a9c10;   // the map hash: the unit list (count +0x38, items +0x40)
constexpr size_t MAP_COUNT = 0x38, MAP_ITEMS = 0x40;
constexpr size_t O_CREATE_TIME = 0x18, O_VID = 0x1c, O_X = 0x30, O_Y = 0x34;
constexpr size_t E_PREV = 0xa4, E_NEXT = 0xa8, E_FRONT = 0xc8, E_REAR = 0xd8;
constexpr size_t DOT_LINKS = 0x1c, LINK_SIZE = 0x14, LINK_LENGTH = 4, DOT_OCCUPANT = 0xdc;
constexpr float APART = 96.0f;
constexpr int MAX_PAIRS = 8;

template <typename T> T at(const void* p, size_t offset) {
    return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset);
}

struct RailPos {
    const uint8_t* dot;
    int distance;
    int fraction;   // 1/65536 px
    int link;
};

struct Key {
    uintptr_t car = 0;
    uint32_t created = 0;
    int vid = 0;
};

struct Pair {
    Key a, b;   // a car of the part in front, a car of the part behind
    int count_a = 0, count_b = 0;
};

Pair g_pairs[MAX_PAIRS];
int g_count = 0;
unsigned g_excused = 0;

int nvid_of(const void* car) {
    const void* vid = at<const void*>(car, O_VID);
    return vid ? at<int>(vid, 4) : -1;
}

Key key_of(const void* car) {
    Key k;
    k.car = reinterpret_cast<uintptr_t>(car);
    k.created = at<uint32_t>(car, O_CREATE_TIME);
    k.vid = nvid_of(car);
    return k;
}

bool is_key(const void* car, const Key& k) {
    return reinterpret_cast<uintptr_t>(car) == k.car && at<uint32_t>(car, O_CREATE_TIME) == k.created && nvid_of(car) == k.vid;
}

const void* first_of(const void* car) {
    for (int n = 0; car && at<const void*>(car, E_PREV) && n < 1000; ++n) car = at<const void*>(car, E_PREV);
    return car;
}

// the train's car count, and whether the key's car is one of them
int count_with(const void* car, const Key& k, bool& has) {
    int n = 0;
    has = false;
    for (const void* c = first_of(car); c && n < 1000; c = at<const void*>(c, E_NEXT), ++n)
        if (is_key(c, k)) has = true;
    return n;
}

void forget(int i) {
    for (int j = i + 1; j < g_count; ++j) g_pairs[j - 1] = g_pairs[j];
    --g_count;
}

// which pair the two trains are, -1 none; a pair whose part changed is forgotten on the way
int pair_of(const void* one, const void* two) {
    for (int i = 0; i < g_count; ++i) {
        Pair& p = g_pairs[i];
        bool a1, b1, a2, b2;
        const int n1a = count_with(one, p.a, a1);
        count_with(one, p.b, b1);
        const int n2a = count_with(two, p.a, a2);
        count_with(two, p.b, b2);
        const void* front = a1 ? one : a2 ? two : nullptr;
        const void* behind = b1 ? one : b2 ? two : nullptr;
        if (!front && !behind) continue;
        const int nf = front == one ? n1a : n2a, nb = behind == one ? n1a : n2a;
        if ((front && nf != p.count_a) || (behind && nb != p.count_b) || (front && front == behind)) {
            if (g_test) patch::log("split apart: a pair forgotten - a part changed (%d -> %d cars, %d -> %d cars)", p.count_a,
                       front ? nf : -1, p.count_b, behind ? nb : -1);
            forget(i--);
            continue;
        }
        if (front && behind) return i;
    }
    return -1;
}

// the key's car when it is still one of the level's units (its address found in the unit list, then its creation time
// and VID the same): read only then
const void* live_car(const Key& k) {
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return nullptr;
    const uintptr_t* list = at<const uintptr_t*>(map, MAP_ITEMS);
    const int n = at<int>(map, MAP_COUNT);
    for (int i = 0; list && i < n; ++i)
        if (list[i] == k.car) return is_key(reinterpret_cast<const void*>(k.car), k) ? reinterpret_cast<const void*>(k.car) : nullptr;
    return nullptr;
}

float nearest_apart(const void* one, const void* two) {
    float best = 1e9f;
    int n = 0;
    for (const void* c = first_of(one); c && n < 1000; c = at<const void*>(c, E_NEXT), ++n) {
        int m = 0;
        for (const void* d = first_of(two); d && m < 1000; d = at<const void*>(d, E_NEXT), ++m) {
            const float dx = at<float>(c, O_X) - at<float>(d, O_X), dy = at<float>(c, O_Y) - at<float>(d, O_Y);
            best = (std::min)(best, std::sqrt(dx * dx + dy * dy));
        }
    }
    return best;
}

const uint8_t* far_dot(const RailPos& p) {
    return p.dot ? at<const uint8_t*>(p.dot, DOT_LINKS + p.link * LINK_SIZE) : nullptr;
}
float along(const RailPos& p) { return p.distance + p.fraction / 65536.0f; }

// where the end q lies from the end p, along p's link: +1 ahead (the way p's distance grows), -1 behind, 0 the rails do
// not say (farther than one link and its points, or not on the rails)
int lies(const RailPos& p, const RailPos& q) {
    if (!p.dot || !q.dot) return 0;
    const uint8_t *pf = far_dot(p), *qf = far_dot(q);
    if (p.dot == q.dot) {
        if (p.link != q.link) return -1;   // on another link out of the point p left
        return along(q) > along(p) ? 1 : along(q) < along(p) ? -1 : 0;
    }
    if (pf == q.dot) return 1;    // q left the point p's link leads to (the same link from its other end, or the next)
    if (qf == p.dot) return -1;   // q is on a link into the point p left, from another point
    if (pf && pf == qf) return 1;   // both links lead to one point: q beyond it
    return 0;
}

// the front's step from a to b along a's link: +1 forward, -1 back, 0 none or the rails do not say
int step_of(const RailPos& a, const RailPos& b) {
    if (!a.dot || !b.dot) return 0;
    if (a.dot == b.dot && a.link == b.link) return along(b) > along(a) ? 1 : along(b) < along(a) ? -1 : 0;
    if (b.dot == far_dot(a)) return 1;    // over the link's far point
    if (far_dot(b) == a.dot) return -1;   // back over the point it had left
    return 0;
}

// the step of the train's front from a to b against the touched car's ends: +1 it takes it nearer either end, -1 away
// from every end the rails say anything about, 0 they say nothing
int toward(const RailPos& a, const RailPos& b, const void* car) {
    const int step = step_of(a, b);
    if (!step) return 0;
    int result = 0;
    for (size_t end : {E_FRONT, E_REAR}) {
        const int where = lies(a, at<RailPos>(car, end));
        if (where * step > 0) return 1;
        if (where * step < 0) result = -1;
    }
    return result;
}

using Touches_t = int(__thiscall*)(void* car, void* other, int strict);
using FindCrossing_t = void*(__thiscall*)(void* car);

// Whether the mate is the only thing the step meets. Engine_FindTouchingCar returns one car: the occupant of the
// front's point when it touches, else the next point's - so with the mate at the front's point a car touching at the
// next point was never looked at, and Train_HandleContact asks Engine_FindCrossingCar only when no car touches. Any
// other car in touch there, or a car on a crossing link: the engine's handling stands (a step excused into it could
// run the part into that train). Engine_Touches and Engine_FindCrossingCar only read.
bool mate_alone(void* car, const RailPos& front, const void* other) {
    if (front.dot && at<const void*>(front.dot, DOT_OCCUPANT) == other) {
        if (const uint8_t* next = far_dot(front)) {
            void* occupant = at<void*>(next, DOT_OCCUPANT);
            if (occupant && occupant != other && reinterpret_cast<Touches_t>(ENGINE_TOUCHES)(car, occupant, 1)) return false;
        }
    }
    return reinterpret_cast<FindCrossing_t>(ENGINE_FIND_CROSSING)(car) == nullptr;
}

using FindTouching_t = void*(__thiscall*)(void* car, int* side);
using HandleContact_t = int(__fastcall*)(void* car, void* edx, RailPos* previous, float* speed);
HandleContact_t g_handle_contact = nullptr;

int __fastcall handle_contact(void* car, void* edx, RailPos* previous, float* speed) {
    if (g_count) {
        int side = -1;
        void* other = reinterpret_cast<FindTouching_t>(ENGINE_FIND_TOUCHING)(car, &side);
        if (other) {
            const int i = pair_of(car, other);
            if (i >= 0) {
                const RailPos now = at<RailPos>(car, E_FRONT);
                const int way = toward(*previous, now, other);
                if (way < 0 && mate_alone(car, now, other)) {
                    if (g_test && (g_excused++ < 20 || (g_excused & 255) == 0))
                        patch::log("split apart: VID %d and VID %d of one split touch, the step (%.1f -> %.1f px along its "
                                   "link) takes them apart on the rails: no collision (%u so far)", nvid_of(car),
                                   nvid_of(other), along(*previous), along(now), g_excused);
                    return 0;
                }
            }
        } else {
            // not touching: the pair this train is in is forgotten once the parts are a car's length apart
            for (int i = 0; i < g_count; ++i) {
                bool a, b;
                const int n = count_with(car, g_pairs[i].a, a);
                count_with(car, g_pairs[i].b, b);
                if (!a && !b) continue;
                if ((a && b) || n != (a ? g_pairs[i].count_a : g_pairs[i].count_b)) {
                    if (g_test) patch::log("split apart: a pair forgotten - a part changed (%d cars now)", n);
                    forget(i--);
                    continue;
                }
                const void* mate = live_car(a ? g_pairs[i].b : g_pairs[i].a);
                const float apart = mate ? nearest_apart(car, mate) : 1e9f;
                if (apart > APART) {
                    if (g_test) patch::log("split apart: a pair forgotten - %s", mate ? "the parts are a car's length apart" : "a part is gone");
                    forget(i--);
                }
            }
        }
    }
    return g_handle_contact(car, edx, previous, speed);
}

}  // namespace

// split_stop.cpp, at the split: the old first car (in the part in front) and the old last (in the part behind)
void split_apart_remember(void* front, void* behind) {
    if (!g_handle_contact || !front || !behind || first_of(front) == first_of(behind)) return;
    if (g_count == MAX_PAIRS) forget(0);
    Pair& p = g_pairs[g_count++];
    p.a = key_of(front);
    p.b = key_of(behind);
    bool has;
    p.count_a = count_with(front, p.a, has);
    p.count_b = count_with(behind, p.b, has);
}

// frame_limit.cpp's Level_Load wrapper: no pair outlives its level (a restart, a saved game loaded)
void split_apart_level_loading() {
    if (g_count && g_test) patch::log("split apart: %d pair(s) forgotten at the level's load", g_count);
    g_count = 0;
}

void install_split_apart() {
    char test[8] = {};
    g_test = GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1';
    const uint8_t start[] = {0x51, 0x53, 0x56, 0x8D, 0x44, 0x24, 0x08};   // push ecx / ebx / esi / lea eax,[esp+8]
    g_handle_contact = reinterpret_cast<HandleContact_t>(patch::hook(
        TRAIN_HANDLE_CONTACT, start, sizeof start, reinterpret_cast<void*>(&handle_contact), "Train_HandleContact"));
}
