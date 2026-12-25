// PlayerOrder(unit, reset), the arrivals' runner's script function 180 (editor_mission.cpp ArrivalFight; editor-mission.md
// "The player's order wins"): has a player given the train of car `unit` an order of their own since the runner gave it
// its own? A train of an arrival that guards, attacks or attacks a target gets its orders from the runner once a second;
// without this the runner took a train of the player's back from whatever the player had sent it to (the hunt attacks
// the next hostile train, the guard drives back to its point). The same for a train of the map with an editor's order
// (OrderPlayer of the runner, since change 499: the order ends at the player's own). reset 1: the runner gives the
// train its order now - the car is watched from here on and 0 is returned; reset 0: 1 when a player's order came since.
//
// Where a player's order comes from, and nowhere else:
// - A single game: Player_HandleInput (0x431cc0, Player vtable slot 6) - the mouse and the keys of the player whose
//   type is 1 or 3 (it returns at once for any other player) turned into Engine_MoveToPoint, Engine_SetTrainCommand
//   (stop, mine, patrol), Action 32 / 37 / 150 / 151 (attack, attack a point, couple, ram), Object_ClearCommands and
//   Train_GoToNearestRepair (the key R) on the selected train - the functions mp.cpp makes the match's commands of. It
//   runs no script: World_CallScript, the only way into the script machine, is not reached from it (the decompiled call
//   graph of Player_HandleInput, re/c), and the acts it gives through the objects' Action (9 the salute - its
//   animation alone -, 0x23, 0x25, 0x5f, 0x78, 0x97, 0x9f, 0x56) are none of those that call the script (0x55 a hit,
//   0x61 the army, 0x82, 0x83); it updates no object either: the objects move in GameWorld_Run's own loop, the script
//   runs right after Game_Step - both outside it. So whatever changes a train's command while it runs is the player's
//   input. It is watched around the call (HandleInput_orders below), outside a network match.
// - A network match: there the input only queues the command (mp.cpp intercepting()); the turn's commands of both
//   players run at the start of the step, in mp_step (mp.cpp), which determinism.cpp's Game_Step wrapper calls -
//   determinism.cpp watches that call (player_orders_commands). On both machines at the same step, from the same commands,
//   so both read the same answer. mp_step runs nothing else that orders a train (the test switches LOCOFIX_MP_FUZZ and
//   _STRESS give a player's commands as a player would).
// What is compared, of each watched car: the command (flags bits 2-6), its goal object (+0x3c), the rail points of a
// move or a patrol (goalDot +0xb0, patrolFrom +0xb4, patrolTo +0xb8) and the command stack's length - Engine_SetTrainCommand
// sets all of them on every car of the train, and every order of the list above goes through it or clears the stack. An
// order that leaves all of them as they were (the same point again, a stop of a train that stands) is not seen - it
// changes nothing the runner would take back either. Selecting a train, firing on or off, a click that salutes - not
// orders - change none of them.
// The cars are kept by their address only while they are in the world's unit list (looked up before every watch, never
// read through a kept address), and a car the runner starts to watch forgets any earlier mark: a car made at the
// address of one gone has nothing of it by the time the runner asks. Deterministic: the marks come from the same
// commands at the same step on both machines of a match; nothing of the clock, the camera or the local player.
#include "patch.h"

#include <algorithm>
#include <cstdint>
#include <vector>

bool mp_on();   // mp.cpp: a network match runs

namespace {

constexpr uintptr_t G_OBJECT_MAP = 0x4a9c10;   // the map hash: the unit list (count +0x38, items +0x40)
constexpr uintptr_t VT_ENGINE = 0x47536c;      // a train's car (World_CreateObject's Engine, mp.cpp)
constexpr uintptr_t PLAYER_HANDLE_INPUT = 0x4758c4 + 6 * 4;   // Player vtable slot 6: HandleInput
constexpr size_t O_FLAGS = 0x28, O_GOAL = 0x3c, O_COMMANDS_COUNT = 0x58 + 0x04;
constexpr size_t E_GOAL_DOT = 0xb0, E_PATROL_FROM = 0xb4, E_PATROL_TO = 0xb8;
constexpr uint32_t COMMAND_BITS = 0x7c;
using HandleInput_t = int(__fastcall*)(void* player, void* edx, void* mouse);

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

struct Order {
    const void* car;
    uint32_t command;
    const void *goal, *dot, *from, *to;
    int stack;
    bool operator==(const Order& o) const {
        return command == o.command && goal == o.goal && dot == o.dot && from == o.from && to == o.to && stack == o.stack;
    }
};

std::vector<const void*> g_watched;   // the cars the runner gave an order (reset 1), alive at the last look
std::vector<const void*> g_ordered;   // of them, those a player gave an order since
std::vector<Order> g_before;          // the watched cars as a watch began
bool g_open = false;
HandleInput_t g_input = nullptr;

bool has(const std::vector<const void*>& v, const void* p) { return std::find(v.begin(), v.end(), p) != v.end(); }

Order order_of(const void* car) {
    return {car,
            at<uint32_t>(car, O_FLAGS) & COMMAND_BITS,
            at<const void*>(car, O_GOAL),
            at<const void*>(car, E_GOAL_DOT),
            at<const void*>(car, E_PATROL_FROM),
            at<const void*>(car, E_PATROL_TO),
            at<int>(car, O_COMMANDS_COUNT)};
}

// The watched cars still in the world's unit list, in its order.
std::vector<const void*> alive() {
    std::vector<const void*> out;
    const uint8_t* map = *reinterpret_cast<const uint8_t* const*>(G_OBJECT_MAP);
    if (!map) return out;
    const void* const* units = at<const void* const*>(map, 0x40);
    const int count = at<int>(map, 0x38);
    for (int i = 0; units && i < count; ++i)
        if (const void* u = units[i])
            if (at<uintptr_t>(u, 0) == VT_ENGINE && has(g_watched, u) && !has(out, u)) out.push_back(u);
    return out;
}

void watch_begin() {
    g_open = false;
    g_before.clear();
    if (g_watched.empty()) return;
    g_watched = alive();   // the gone ones forgotten, with their marks
    g_ordered.erase(std::remove_if(g_ordered.begin(), g_ordered.end(), [](const void* c) { return !has(g_watched, c); }), g_ordered.end());
    for (const void* c : g_watched) g_before.push_back(order_of(c));
    g_open = !g_before.empty();
}

void watch_end(const char* how) {
    if (!g_open) return;
    g_open = false;
    const std::vector<const void*> now = alive();
    for (const Order& b : g_before)
        if (has(now, b.car) && !(order_of(b.car) == b) && !has(g_ordered, b.car)) {
            g_ordered.push_back(b.car);
            const Order n = order_of(b.car);
            patch::log("player order: a train the arrivals' runner leads got its player's order (%s) - command %u -> %u", how,
                       static_cast<unsigned>(b.command >> 2), static_cast<unsigned>(n.command >> 2));
        }
    g_before.clear();
}

// Player vtable slot 6, before the network mode's and the probe's wrappers (they call this one): a single game's
// player's input, watched.
int __fastcall HandleInput_orders(void* player, void* edx, void* mouse) {
    if (mp_on() || g_watched.empty()) return g_input(player, edx, mouse);
    watch_begin();
    const int result = g_input(player, edx, mouse);
    watch_end("input");
    return result;
}

}  // namespace

// determinism.cpp's Game_Step wrapper, around mp_step: a network match's commands of the turn, watched (begin, then end).
void player_orders_commands(bool begin) {
    if (!mp_on()) return;
    if (begin) watch_begin();
    else watch_end("match command");
}

// PlayerOrder(unit, reset) for arrival_entry.cpp, which takes the script's arguments (car: the object of `unit`, nullptr
// when it is no object - a unit gone reads as the int 0).
int player_order(const void* car, bool reset) {
    if (!car || at<uintptr_t>(car, 0) != VT_ENGINE) return 0;
    if (reset) {
        if (!has(g_watched, car)) g_watched.push_back(car);
        g_ordered.erase(std::remove(g_ordered.begin(), g_ordered.end(), car), g_ordered.end());
        return 0;
    }
    if (!has(g_ordered, car)) return 0;
    g_ordered.erase(std::remove(g_ordered.begin(), g_ordered.end(), car), g_ordered.end());   // said once: the runner drops
    g_watched.erase(std::remove(g_watched.begin(), g_watched.end(), car), g_watched.end());   // the order for good
    return 1;
}

void install_player_orders() {
    g_input = *reinterpret_cast<HandleInput_t*>(PLAYER_HANDLE_INPUT);
    if (!g_input) {
        patch::log("player order: the Player's HandleInput is not there - a player's order to an arrival's train is not seen");
        return;
    }
    void* wrapper = reinterpret_cast<void*>(&HandleInput_orders);
    patch::write(PLAYER_HANDLE_INPUT, &wrapper, 4);
}
