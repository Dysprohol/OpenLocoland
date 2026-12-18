// Test mode only: the armies' money by role (docs/dev/armies.md "Money", the rig's money test).
//
// LOCOFIX_MONEYTEST=<step>@<x>,<y>:<what><army>[;...] next to LOCOFIX_TEST=1 and LOCOFIX_DET (in a network match the
// same on both machines): at that step of a level
//   m<army>  the mine (VID 165) nearest the point, within WITHIN px, made that army's (ACT_SET_ARMY: the engine's
//            capture, its event)
//   s<army>  the creature of a coin (VID 268, 416, 422, 511-514) nearest the point (at any distance) clicked by that army's player: in a
//            match a salute command (ACT 9) of the machine whose army it is, the way a click goes (mp.cpp); in the
//            single game ACT 9 on it, as Player_HandleInput gives it
// and the four armies' money to LocoFix.log ("MONEYTEST step <n>: 0:<money> 1:<money> 2:<money> 3:<money>") at those
// steps and every LIST_EVERY steps while it is set.
#include "patch.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <windows.h>

unsigned det_step();                       // determinism.cpp: the step about to run
bool mp_on();                              // mp.cpp
bool mp_test_salute(void* unit, int army);   // mp.cpp: a salute command of this machine's army, as a click gives it

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38, G_OBJECT_MAP = 0x4a9c10;
constexpr size_t WORLD_PLAYERS = 0x220, PLAYER_MONEY = 0x04, WORLD_LAYERS = 0x4c;
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, V_NVID = 0x04;
constexpr uint32_t ACT_SALUTE = 9, ACT_SET_ARMY = 97;
constexpr int WITHIN = 400, LIST_EVERY = 256, MINE = 165, LAYERS = 16;
constexpr int COIN_CREATURES[] = {268, 416, 422, 511, 512, 513, 514};
using Action_t = int(__fastcall*)(void* self, void* edx, uint32_t act, uint32_t a, uint32_t b, uint32_t c);

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

struct Act {
    unsigned step;
    int x, y;
    char what;
    int army;
};
std::vector<Act> g_acts;
bool g_read = false;

void read_setting() {
    g_read = true;
    char test[4] = {}, text[1024] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) || test[0] != '1') return;
    if (!GetEnvironmentVariableA("LOCOFIX_MONEYTEST", text, sizeof text)) return;
    for (const char* p = text; *p;) {
        Act a = {};
        char* e = nullptr;
        a.step = static_cast<unsigned>(std::strtoul(p, &e, 10));
        bool ok = *e == '@';
        if (ok) a.x = static_cast<int>(std::strtol(e + 1, &e, 10)), ok = *e == ',';
        if (ok) a.y = static_cast<int>(std::strtol(e + 1, &e, 10)), ok = *e == ':' && (e[1] == 'm' || e[1] == 's');
        if (ok) {
            a.what = e[1];
            a.army = static_cast<int>(std::strtol(e + 2, &e, 10));
            if (a.army >= 0 && a.army < 4) g_acts.push_back(a);
        }
        const char* next = std::strchr(p, ';');
        if (!next) break;
        p = next + 1;
    }
    patch::log("moneytest: %zu acts", g_acts.size());
}

bool is_one_of(int nvid, char what) {
    if (what == 'm') return nvid == MINE;
    for (int v : COIN_CREATURES)
        if (v == nvid) return true;
    return false;
}

// Every object of the world's 16 layer lists (as determinism.cpp's hash walks them): the mines and the creatures are
// not all in the object map's unit list.
template <typename F> void each_object(F f) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w) return;
    for (int l = 0; l < LAYERS; ++l) {
        uint8_t* list = w + WORLD_LAYERS + l * 0x10;
        void** items = at<void**>(list, 0x0c);
        for (int i = 0; items && i < at<int>(list, 0x04); ++i)
            if (items[i] && at<void*>(items[i], O_VID)) f(items[i]);
    }
}

bool g_listed = false;   // the mines and creatures of the level, once to the log

void* nearest(const Act& a) {
    if (!g_listed) {
        g_listed = true;
        each_object([](void* u) {
            const int nvid = at<int>(at<void*>(u, O_VID), V_NVID);
            if (is_one_of(nvid, 'm') || is_one_of(nvid, 's'))
                patch::log("MONEYTEST object: VID %d army %u at %.0f,%.0f", nvid, (at<uint32_t>(u, O_FLAGS) >> 10) & 3,
                           at<float>(u, O_X), at<float>(u, O_Y));
        });
    }
    void* best = nullptr;
    // a mine within WITHIN px; a creature anywhere (they fly about: the nearest one, the same on both machines)
    float best_d = a.what == 'm' ? static_cast<float>(WITHIN * WITHIN) + 1.0f : 3.4e38f;
    each_object([&](void* u) {
        if (!is_one_of(at<int>(at<void*>(u, O_VID), V_NVID), a.what)) return;
        const float dx = at<float>(u, O_X) - static_cast<float>(a.x), dy = at<float>(u, O_Y) - static_cast<float>(a.y);
        if (dx * dx + dy * dy < best_d) {
            best_d = dx * dx + dy * dy;
            best = u;
        }
    });
    return best;
}
int g_last[4] = {};   // the money last seen: a change is logged at its step ("MONEYTEST change")

void list_money(unsigned step, bool list) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w) return;
    int money[4] = {};
    for (int a = 0; a < 4; ++a)
        if (void* p = at<void*>(w, WORLD_PLAYERS + 4 * a)) money[a] = at<int>(p, PLAYER_MONEY);
    if (list)
        patch::log("MONEYTEST step %u: 0:%d 1:%d 2:%d 3:%d", step, money[0], money[1], money[2], money[3]);
    for (int a = 0; a < 4; ++a)
        if (step && money[a] != g_last[a])
            patch::log("MONEYTEST change step %u: army %d %+d = %d", step, a, money[a] - g_last[a], money[a]);
    for (int a = 0; a < 4; ++a) g_last[a] = money[a];
}

}  // namespace

// Each step of a level (determinism.cpp, after the match's turn).
void money_test_step() {
    if (!g_read) read_setting();
    if (g_acts.empty()) return;
    const unsigned step = det_step();
    bool list = step % LIST_EVERY == 0;
    for (const Act& a : g_acts) {
        if (a.step != step) continue;
        list = true;
        void* o = nearest(a);
        const char* done = "nothing there";
        if (o && a.what == 'm') {
            reinterpret_cast<Action_t>(at<uintptr_t*>(o, 0)[1])(o, nullptr, ACT_SET_ARMY, static_cast<uint32_t>(a.army), 0, 0);
            done = "the mine taken";
        } else if (o && mp_on()) {
            done = mp_test_salute(o, a.army) ? "a salute command given" : "another machine's army";
        } else if (o) {
            reinterpret_cast<Action_t>(at<uintptr_t*>(o, 0)[1])(o, nullptr, ACT_SALUTE, 0, 0, 0);
            done = "saluted";
        }
        if (o)
            patch::log("MONEYTEST step %u at %d,%d: %c%d - %s (VID %d at %.0f,%.0f)", step, a.x, a.y, a.what, a.army, done,
                       at<int>(at<void*>(o, O_VID), V_NVID), at<float>(o, O_X), at<float>(o, O_Y));
        else
            patch::log("MONEYTEST step %u at %d,%d: %c%d - %s", step, a.x, a.y, a.what, a.army, done);
    }
    list_money(step, list);
}
