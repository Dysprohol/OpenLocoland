// The factions of an editor map: the neutrals (army 2) fight only whoever attacks them, the
// pirates (army 3) fight every side. Only on a map whose script has `#define FACTIONS 1` (the
// editor writes it into the settings' block of every map it saves, editor_mission.cpp; the
// template has it); the campaign's maps keep the engine's rules.
//
// The engine's rules. Object_FindTarget (0x449ea0) is where a unit firing on its own (behave bit
// 0, BEH_AGGRESSIVE: Unit_Action, Engine_UpdateAttack, the balloons and the planes) picks its
// target from the unit list of g_objectMap. Its army test (0x449f7b ... 0x449ff3) takes a
// candidate of another army - or of any army when the shooter's weapon has flag 0x80 -, not one
// whose VID has flag 0x20000 (hidden), and of army 2 only with that weapon flag, or for a shooter
// of army 1 at a train (spriteClass 0x15) after script SetEnemyCanAttackNeutralTrains (World
// flags 0x2). (In the network mode never: neither player's units fire at the neutrals on their
// own, mp.cpp.) So no one fires at a neutral on its own, a neutral with BEH_AGGRESSIVE fires at
// ours, the enemy and the pirates alike, and the pirates fire at ours and the enemy but not at the
// neutrals. A shot hurts through the death explosion of its projectile, Object_Action case 15
// (0x447cc3 ...): every object in the explosion's box gets ACT_DAMAGE 85 (var1 the damage, var2
// the projectile, created with its shooter's army by Object_Construct) at 0x447ea0 (with a damage
// radius, Vid flag 0x4000000) or 0x447eb2 (the whole damage).
//
// On a map with FACTIONS:
//  - the army test is ours (may_target): a neutral shooter takes only a candidate of an army that
//    provoked it (grudge, below); a neutral candidate is taken by the pirates always and by an
//    army it holds a grudge against; the rest is the engine's test, unchanged;
//  - a hit of a neutral by another army (note_hit, before each ACT_DAMAGE of an explosion) gives
//    the neutral object hit, when it has a weapon, and every armed neutral that sees it (within
//    its weapon's detectRange, the octagonal distance of Object_FindTarget), a grudge against that
//    army: they answer that army - only that one - from then on, and its units may take them as
//    targets too. A grudge lasts to the end of the level. A neutral without BEH_AGGRESSIVE (the
//    editor's NEVER) never fires on its own;
//  - a neutral with no weapon (can_answer: none of its own, none on its turret - a car of crates, a
//    locomotive, a building) takes no grudge: it cannot answer, so no hit makes it a target, neither
//    a stray shell's nor one aimed at it. Before 2026-12-18 it took one, and cars standing as
//    decoration beside a fight were shot to pieces by the side whose shell had touched them.
//  - the enemy and the neutrals' trains (enemy_stance, the one place of it): the map's NEUTRAL TRAINS - ONLY WHEN
//    HIT (the grudges above), FIRES (the script's SetEnemyCanAttackNeutralTrains, the engine's own switch) or NEVER
//    (`#define NEUTRAL_TRAINS_NEVER 1`: no gun of the enemy takes a neutral train's car as its target on its own,
//    whatever that train did - a grudge, a weapon of flag 0x80 and the engine's switch count for nothing; the
//    damage of an explosion beside it and an order to attack it are not the pick of a target and stay). A train
//    can have a value of its own in the map's place (its panel's THE ENEMY:, train_stance.h): asked first.
// A map without FACTIONS runs the original test exactly (may_target's last lines) and records no
// grudges.
//
// The player's mouse. Player_HandleMouse picks the cursor and the right click's order by the army of
// the object under the cursor: an object of the enemy (army 1) - or a train of the neutrals - of
// spriteType above 2 (not the crates and decorations) gets the attack cursor (5, far 6, out of
// reach 12, no ammo 1, an unarmed train's clash 3) and the right click attacks it (ACT 0x20, the
// clash 0x97); a repair point (VID 104) of any army but the enemy's is a place to be repaired at
// (cursor 4, a move there). Player_HandleInput does not take a hidden object of the enemy (VID flag
// 0x20000: the mines) as the one under the cursor, and a click on an object of the enemy does not
// send it ACT 9 (the click it answers). The four tests are `and eax,0xc00 / cmp eax,0x400`; on a map
// with FACTIONS army 3 - the pirates, who fight every side - passes them as the enemy
// (enemy_test), so the player sees and handles the pirates as an enemy: the same cursors and
// orders, the attack cursor exactly where the right click attacks. The pirates that answer only
// whoever attacks them (FACTIONS_PEACEFUL) are attacked by a right click as well (the hit gives
// them the grudge above), so they get the attack cursor too. The neutrals and every army of a map
// without FACTIONS keep the engine's tests. The click's attack is an order (ACT 0x20: Engine_SetTrainCommand
// gives the train's turrets the goal itself), not Object_FindTarget's pick, so it needs no grudge: a train
// told to attack an object without a weapon fires at it as before.
#include "patch.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unordered_map>

bool mp_on();   // mp.cpp: the network mode

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;        // World* g_world
constexpr uintptr_t G_OBJECT_MAP = 0x4a9c10;   // the map hash: +0x34 the unit list
constexpr uintptr_t ARMY_TEST = 0x449f7b;      // in Object_FindTarget: mov ecx,[edi+0x28] ...
constexpr uintptr_t ARMY_TEST_PASSED = 0x449ff3;   // test bl,8 (the uplink test)
constexpr uintptr_t NOT_A_TARGET = 0x44a163;       // the next candidate
constexpr uintptr_t HIT_RADIUS = 0x447e9c;     // mov ecx,edi / fstp st(0) / call [ebx+4] (ACT_DAMAGE)
constexpr uintptr_t HIT_WHOLE = 0x447eb0;      // mov ecx,edi / call [edx+4] (ACT_DAMAGE)

constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_LINK = 0x40, O_UPLINK = 0x44;
constexpr size_t V_CLASS = 0x10, V_FLAGS = 0x14, V_LINK = 0x5c, V_WEAPON = 0x404;
constexpr size_t W_KIND = 0x00, W_FLAGS = 0x04, W_DETECT = 0x14;
constexpr size_t MAP_UNITS_COUNT = 0x38, MAP_UNITS = 0x40;   // the ObjectList at +0x34
constexpr size_t WORLD_FLAGS = 0x04;
constexpr int NEUTRAL = 2, PIRATES = 3;

// The game's world and its map hash; tools/test_factions.cpp (FACTIONS_TEST) has its own in their place.
#ifdef FACTIONS_TEST
void* world();
void* object_map();
#else
void* world() { return *reinterpret_cast<void**>(G_WORLD); }
void* object_map() { return *reinterpret_cast<void**>(G_OBJECT_MAP); }
#endif

template <typename T> T& at(void* p, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset);
}

int army(void* o) { return (at<uint32_t>(o, O_FLAGS) >> 10) & 3; }

bool g_on = false;   // the level's script has FACTIONS
// The armies that answer only whoever attacks them (bit n: army n): `#define FACTIONS_PEACEFUL <mask>`
// of the script, else 4 - the neutrals; the editor sets the neutrals' and the pirates' bits
// (AiKnobs.peaceful). Ours and the enemy always fight each other.
unsigned g_peaceful = 4;
bool peaceful(int a) { return ((g_peaceful >> a) & 1) != 0 && a > 1; }
bool g_trains_never = false;   // the map's NEUTRAL TRAINS is NEVER (`#define NEUTRAL_TRAINS_NEVER 1` of the script)

// The armies a neutral object answers (bit n: army n), with its VID: an object made later at the
// same address is another one. The entry goes with its object (factions_object_deleted, from
// script_refs.cpp's Object_Destruct): with only the VID as a check, a new object of the same VID at a
// freed object's address took its grudge - where an address is free again differs between two
// machines, so the network mode's simulation would part (docs/dev/determinism-rules.md).
struct Grudge {
    void* vid;
    unsigned armies;
};
std::unordered_map<void*, Grudge> g_grudges;

unsigned grudge_of(void* o) {
    const auto g = g_grudges.find(o);
    return g != g_grudges.end() && g->second.vid == at<void*>(o, O_VID) ? g->second.armies : 0;
}

// The object's or its carriers' (a turret's car, a gun on its host).
bool holds_grudge(void* o, int against) {
    for (int depth = 0; o && depth < 4; ++depth, o = at<void*>(o, O_UPLINK))
        if (grudge_of(o) & (1u << against)) return true;
    return false;
}

void add_grudge(void* o, int against) {
    Grudge& g = g_grudges[o];
    if (g.vid != at<void*>(o, O_VID)) g = {at<void*>(o, O_VID), 0};
    if (g.armies & (1u << against)) return;
    g.armies |= 1u << against;
    patch::log("factions: neutral VID %d at %.0f,%.0f answers army %d", at<int>(at<void*>(o, O_VID), 4),
               at<float>(o, O_X), at<float>(o, O_Y), against);
}

// The range a unit sees in: its weapon's, or its turret's (a combat car); 0 unarmed.
float sight_of(void* o) {
    void* vid = at<void*>(o, O_VID);
    void* link = at<void*>(o, O_LINK);
    void* turret = link && at<void*>(link, O_VID) == at<void*>(vid, V_LINK) ? at<void*>(link, O_VID) : nullptr;
    for (void* v : {vid, turret}) {
        void* w = v ? at<void*>(v, V_WEAPON) : nullptr;
        if (w && at<uint32_t>(w, W_KIND) && at<float>(w, W_DETECT) > 0) return at<float>(w, W_DETECT);
    }
    return 0;
}

float distance(void* a, void* b) {   // Object_FindTarget's: the longer side and half the shorter
    float dx = at<float>(a, O_X) - at<float>(b, O_X), dy = at<float>(a, O_Y) - at<float>(b, O_Y);
    dx = dx < 0 ? -dx : dx;
    dy = dy < 0 ? -dy : dy;
    return dx > dy ? dx + dy * 0.5f : dy + dx * 0.5f;
}

// Whether an object can answer an attack: it has a weapon, its own or its turret's. (Object_FindTarget finds
// nothing for a shooter without one either.)
bool can_answer(void* o) { return sight_of(o) > 0; }

// Before an explosion damages `target`: a neutral hit by another army holds a grudge against it when it can
// answer, and so does every armed neutral that sees it.
//
// THE place of "an army that answers only whoever attacks it": a grudge is made here and nowhere else, and
// may_target reads it. Two questions meet here - the armies' (does `side` answer `by`: peaceful(), today
// FACTIONS_PEACEFUL; the table of each pair of armies, FIGHTS / ANSWERS / NEVER, is to answer it in its place:
// army_roles.h) and the object's (can_answer: one without a weapon answers no one, so it takes no grudge and no
// hit makes it a target). The table replaces the first; the second stays as it is.
void __cdecl note_hit(void* target, void* source) {
    if (!g_on || !target || !source || !peaceful(army(target))) return;
    const int side = army(target);
    const int by = army(source);
    if (by == side) return;
    if (can_answer(target)) add_grudge(target, by);
    void* map = object_map();
    if (!map) return;
    void** units = at<void**>(map, MAP_UNITS);
    for (int i = at<int>(map, MAP_UNITS_COUNT) - 1; units && i >= 0; --i) {
        void* u = units[i];
        if (!u || u == target || army(u) != side) continue;
        const float sight = sight_of(u);
        if (sight > 0 && distance(u, target) <= sight) add_grudge(u, by);
    }
}

// The money crate (VID 169) takes its goal through Object_FindTarget too: its weapon (41: 60 px, the crate's army 3)
// is how it is picked up - a train of another army within reach becomes its goal, and the script's F169_8 pays the
// player 100 for one of ours and ends the crate. It is no side in a fight, so the map's fight rules are not its own:
// it keeps the engine's test. Before 2026-12-03 a map whose pirates answer only whoever attacks them
// (FACTIONS_PEACEFUL with bit 3) made every crate of army 3 one of those pirates - no train could ever take it.
constexpr int VID_CRATE = 169;

// How the enemy's guns stand to a neutral train - THE place of the editor's NEUTRAL TRAINS, asked by may_target for
// a shooter of army 1 and a car of army 2 (or what rides on it) and by nothing else: ANSWERS (ONLY WHEN HIT: a
// target only through a grudge, as any neutral), FIGHTS (FIRES: a target always - the engine's switch, World flag
// 2, script SetEnemyCanAttackNeutralTrains) or NEVER (no target at all). Today the map's one value; the table of
// each pair of armies (army_roles.h, FIGHTS / ANSWERS / NEVER) is to answer here in its place - the two lines of
// the map's value are that one line then. Before the map's value the train's own, when it has one: kept with each
// of its cars (train_stance.cpp names them as the level loads, from the cars' command stacks; an entry goes with
// its object, as a grudge does - factions_object_deleted).
enum Stance { ANSWERS, FIGHTS, NEVER };
std::unordered_map<void*, Stance> g_own_stance;
Stance enemy_stance(void* car) {
    const auto own = g_own_stance.find(car);
    if (own != g_own_stance.end()) return own->second;   // the train's own
    if (g_trains_never) return NEVER;                    // the map's
    return (at<uint32_t>(world(), WORLD_FLAGS) & 2) != 0 ? FIGHTS : ANSWERS;
}

// The neutrals' train car a candidate is, or rides on (a combat car's turret has hit points of its own and holds
// its car's grudge: NEVER is the whole car's), else nullptr.
void* neutral_car(void* o) {
    for (int depth = 0; o && depth < 4; ++depth, o = at<void*>(o, O_UPLINK))
        if (army(o) == NEUTRAL && at<int>(at<void*>(o, O_VID), V_CLASS) == 0x15) return o;
    return nullptr;
}

// Object_FindTarget's army test: 1 when `shooter` may take `target` (see above).
int __cdecl may_target(void* shooter, void* target) {
    const int from = army(shooter), to = army(target);
    void* vid = at<void*>(target, O_VID);
    const bool any_army = (at<uint32_t>(at<void*>(at<void*>(shooter, O_VID), V_WEAPON), W_FLAGS) & 0x80) != 0;
    if (from == to && !any_army) return 0;
    if (at<uint32_t>(vid, V_FLAGS) & 0x20000) return 0;
    // the network mode: no side fires at the neutrals' trains on its own - army 1 is a player there, not the computer
    void* car = !mp_on() && from == 1 && to == NEUTRAL ? neutral_car(target) : nullptr;
    const Stance stance = car ? enemy_stance(car) : ANSWERS;
    if (stance == NEVER) return 0;
    const bool neutral_trains = stance == FIGHTS && car == target;   // the engine's switch: the cars themselves
    const bool crate = at<int>(at<void*>(shooter, O_VID), 4) == VID_CRATE;   // Vid.nvid
    if (g_on && !crate) {   // a peaceful army fires only at whom it holds a grudge against; an army against all sides
                  // (neither ours nor the enemy, not peaceful) fires at the peaceful ones too
        if (peaceful(from)) return holds_grudge(shooter, to);
        if (peaceful(to)) return from > 1 || any_army || (to == NEUTRAL && neutral_trains) || holds_grudge(target, from);
        return 1;
    }
    return to != NEUTRAL || any_army || neutral_trains;
}

uintptr_t g_army_test_passed = ARMY_TEST_PASSED, g_not_a_target = NOT_A_TARGET;

// In place of the army test: esi the candidate, edi the shooter; eax, ecx, edx and ebp are free
// there (the code after the test loads what it uses).
__declspec(naked) void army_test() {
    __asm {
        push esi
        push edi
        call may_target
        add esp, 8
        test eax, eax
        jz skip
        jmp dword ptr [g_army_test_passed]
    skip:
        jmp dword ptr [g_not_a_target]
    }
}

// The two ACT_DAMAGE calls of an explosion: edi the object hit, esi the exploding projectile; the
// arguments are pushed, the return address is ours (the bytes after the call).
__declspec(naked) void hit_radius() {
    __asm {
        fstp st(0)
        pushad
        push esi
        push edi
        call note_hit
        add esp, 8
        popad
        mov ecx, edi
        jmp dword ptr [ebx + 4]
    }
}

__declspec(naked) void hit_whole() {
    __asm {
        pushad
        push esi
        push edi
        call note_hit
        add esp, 8
        popad
        mov ecx, edi
        jmp dword ptr [edx + 4]
    }
}

// The army bits of the player's enemy: army 1 (0x400); the network mode (mp.cpp) makes it the other army's, so
// the player of army 1 sees and handles army 0 as the enemy.
extern "C" uint32_t g_factions_enemy_bits = 0x400;
bool g_enemy_tests_taken = false;   // ENEMY_TESTS below go through enemy_test (mp.cpp asks: factions_enemy_tests())

// The player's tests of the enemy, `and eax,0xc00 / cmp eax,0x400` (eax the object's flags): the same
// flags for the jumps after it, with the pirates of a FACTIONS map as the enemy. eax is the army's
// bits after it, as there (0x400 for the pirates; only the tests use it).
constexpr uintptr_t ENEMY_TESTS[] = {
    0x431914,   // Player_HandleMouse: a repair point not of the enemy repairs
    0x431a17,   // Player_HandleMouse: the enemy's object, or the neutrals' train, is attacked
    0x4320b9,   // Player_HandleInput: the enemy's hidden object is not under the cursor
    0x432120,   // Player_HandleInput: a click on the enemy's object does not send it ACT 9
};

__declspec(naked) void enemy_test() {
    __asm {
        and eax, 0xc00
        cmp eax, 0xc00
        jne compare
        cmp byte ptr [g_on], 0
        je compare
        mov eax, g_factions_enemy_bits
    compare:
        cmp eax, g_factions_enemy_bits
        ret
    }
}

// The value of `#define <name> <n>` of the map's script, `fallback` without it.
unsigned script_number(const char* map, const char* name, unsigned fallback) {
    std::string path = map ? map : "";
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return fallback;
    std::ifstream in(patch::game_folder() + path.substr(0, dot) + ".lgc");
    const std::string KEY = std::string("#define ") + name;
    std::string line;
    while (std::getline(in, line)) {
        const size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line.compare(start, KEY.size(), KEY) != 0) continue;
        const std::string rest = line.substr(start + KEY.size());
        if (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t')) return static_cast<unsigned>(std::strtoul(rest.c_str(), nullptr, 0));
    }
    return fallback;
}

// `#define FACTIONS 1` on a line of its own in the map's script (<map>.lgc).
bool script_has_factions(const char* map) {
    std::string path = map ? map : "";
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::ifstream in(patch::game_folder() + path.substr(0, dot) + ".lgc");
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start != std::string::npos && line.compare(start, std::string::npos, "#define FACTIONS 1") == 0) return true;
    }
    return false;
}

}  // namespace

// mp.cpp: the four tests of the enemy (ENEMY_TESTS) go through enemy_test, so its own patch of them is not needed.
bool factions_enemy_tests() { return g_enemy_tests_taken; }

void factions_object_deleted(void* object) {
    g_grudges.erase(object);
    g_own_stance.erase(object);
}

// train_stance.cpp, after a level that is played is loaded: a neutral train's car with its train's own NEUTRAL TRAINS
// (train_stance.h: 1 FIRES, 2 ONLY WHEN HIT, 3 NEVER).
void factions_train_stance(void* car, int value) {
    if (!g_on || !car || value < 1 || value > 3) return;
    g_own_stance[car] = value == 1 ? FIGHTS : value == 2 ? ANSWERS : NEVER;
}

// Whether army 3 of this level is the editor's pirates (FACTIONS): minimap.cpp draws them black.
// In the campaign army 3 is the money crates and the reinforcements' point locomotive.
bool factions_pirates() { return g_on; }
// The armies that answer only whoever attacks them (army_roles.cpp), 0 on a map without FACTIONS.
unsigned factions_peaceful() { return g_on ? g_peaceful : 0; }

// frame_limit.cpp's Level_Load wrapper, before a level loads.
void factions_level_loading(const char* map) {
    g_grudges.clear();
    g_own_stance.clear();
    const bool was = g_on;
    g_on = script_has_factions(map);
    g_peaceful = g_on ? script_number(map, "FACTIONS_PEACEFUL", 4) & 15u : 4;
    g_trains_never = g_on && script_number(map, "NEUTRAL_TRAINS_NEVER", 0) != 0;
    if (g_on || was)
        patch::log("factions: %s %s, peaceful armies mask %u%s", map ? map : "?", g_on ? "- the editor's rules (FACTIONS)" : "- the engine's rules",
                   g_peaceful, g_trains_never ? ", the enemy never fires at the neutrals' trains" : "");
}

void install_factions() {
    // mov ecx,[edi+0x28] / mov eax,[esi+0x28] / mov ebp,ecx / xor ebp,eax / test ebp,0xc00 / jne +0x13
    const uint8_t test[] = {0x8B, 0x4F, 0x28, 0x8B, 0x46, 0x28, 0x8B, 0xE9, 0x33, 0xE8,
                            0xF7, 0xC5, 0x00, 0x0C, 0x00, 0x00, 0x75, 0x13};
    // cmp ecx,0x400 / jne / cmp [edx+0x10],0x15 / jne: the end of the test
    const uint8_t test_end[] = {0x81, 0xF9, 0x00, 0x04, 0x00, 0x00, 0x0F, 0x85, 0x7A, 0x01, 0x00, 0x00,
                                0x83, 0x7A, 0x10, 0x15, 0x0F, 0x85, 0x70, 0x01, 0x00, 0x00};
    const uint8_t radius[] = {0x8B, 0xCF, 0xDD, 0xD8, 0xFF, 0x53, 0x04};
    const uint8_t whole[] = {0x8B, 0xCF, 0xFF, 0x52, 0x04};
    if (!patch::check(ARMY_TEST, test, sizeof test) ||
        !patch::check(ARMY_TEST_PASSED - sizeof test_end, test_end, sizeof test_end) ||
        !patch::check(HIT_RADIUS, radius, sizeof radius) || !patch::check(HIT_WHOLE, whole, sizeof whole)) {
        patch::log("skipped factions: unexpected bytes");
        return;
    }
    patch::write_call(ARMY_TEST, nullptr, 0, reinterpret_cast<void*>(&army_test), 5, true);   // the rest is never reached
    patch::write_call(HIT_RADIUS, nullptr, 0, reinterpret_cast<void*>(&hit_radius), sizeof radius, false);
    patch::write_call(HIT_WHOLE, nullptr, 0, reinterpret_cast<void*>(&hit_whole), sizeof whole, false);

    // and eax,0xc00 / cmp eax,0x400
    const uint8_t enemy[] = {0x25, 0x00, 0x0C, 0x00, 0x00, 0x3D, 0x00, 0x04, 0x00, 0x00};
    for (uintptr_t a : ENEMY_TESTS)
        if (!patch::check(a, enemy, sizeof enemy)) {
            patch::log("skipped the pirates as the player's enemy: unexpected bytes at %08X", static_cast<unsigned>(a));
            return;
        }
    for (uintptr_t a : ENEMY_TESTS) patch::write_call(a, nullptr, 0, reinterpret_cast<void*>(&enemy_test), sizeof enemy, false);
    g_enemy_tests_taken = true;
}
