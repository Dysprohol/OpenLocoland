// The fight between the armies, as the roles' table has it (army_roles.h): who a unit firing on its own may take
// as its target, the grudge of an army that only answers, and what the player's click attacks. The table says how
// each army stands to each other - Fires, Answers or Never; nothing here tests an army's number.
//
// The engine's rules. Object_FindTarget (0x449ea0) is where a unit firing on its own (behave bit
// 0, BEH_AGGRESSIVE: Unit_Action, Engine_UpdateAttack, the balloons and the planes) picks its
// target from the unit list of g_objectMap. Its army test (0x449f7b ... 0x449ff3) takes a
// candidate of another army - or of any army when the shooter's weapon has flag 0x80 -, not one
// whose VID has flag 0x20000 (hidden), and of army 2 only with that weapon flag, or for a shooter
// of army 1 at a train (spriteClass 0x15) after script SetEnemyCanAttackNeutralTrains (World
// flags 0x2). So in the original no one fires at a neutral on its own, a neutral with BEH_AGGRESSIVE
// fires at ours, the enemy and the pirates alike, and the pirates fire at ours and the enemy but not at
// the neutrals. A shot hurts through the death explosion of its projectile, Object_Action case 15
// (0x447cc3 ...): every object in the explosion's box gets ACT_DAMAGE 85 (var1 the damage, var2
// the projectile, created with its shooter's army by Object_Construct) at 0x447ea0 (with a damage
// radius, Vid flag 0x4000000) or 0x447eb2 (the whole damage).
//
// Here, in every game:
//  - the army test is the table's (may_target, army_target_rule): a unit takes a candidate of an army its
//    own Fires at; of an army it only Answers when the unit holds a grudge against that army (below); of an
//    army it Counters (a map without a table: the war's sides at an army that only answers) when the candidate
//    holds a grudge against the unit's army; of an army it Never fires at, never - and the computer's
//    guns nobody's trains where the level's script lets them. A map without a table of its own has the
//    original's stances, with the editor's FACTIONS / FACTIONS_PEACEFUL where it has them (army_roles.cpp);
//  - a hit by an army that the object's army only Answers (note_hit, before each ACT_DAMAGE of an
//    explosion) gives the object hit, when it has a weapon, and every armed unit of its army that sees it
//    (within its weapon's detectRange, the octagonal distance of Object_FindTarget), a grudge against that
//    army: they answer that army - only that one - from then on, and its units may take them as targets too.
//    A grudge lasts to the end of the level. A unit without BEH_AGGRESSIVE (the editor's NEVER) never fires on
//    its own;
//  - an object with no weapon (can_answer: none of its own, none on its turret - a car of crates, a
//    locomotive, a building) takes no grudge: it cannot answer, so no hit makes it a target, neither
//    a stray shell's nor one aimed at it. Before 2026-12-18 it took one, and cars standing as
//    decoration beside a fight were shot to pieces by the side whose shell had touched them.
//  - the neutrals' trains (the editor's NEUTRAL TRAINS): the roles' table answers for them as for any pair - the
//    computer's army that builds and attacks toward nobody's army (army_roles.cpp army_target_rule): the map's value
//    (FIRES the script's switch, ONLY WHEN HIT the pair's stance, NEVER `#define NEUTRAL_TRAINS_NEVER 1`) and, before
//    it, a train's own (its panel's THE ENEMY:, train_stance.h), which may_target looks up here and passes in.
// The original's table has no army that Answers, so a map without FACTIONS runs the engine's test exactly
// and records no grudges.
//
// The player's mouse. Player_HandleMouse picks the cursor and the right click's order by the army of
// the object under the cursor: an object of the enemy (army 1) - or a train of the neutrals - of
// spriteType above 2 (not the crates and decorations) gets the attack cursor (5, far 6, out of
// reach 12, no ammo 1, an unarmed train's clash 3) and the right click attacks it (ACT 0x20, the
// clash 0x97); a repair point (VID 104) of any army but the enemy's is a place to be repaired at
// (cursor 4, a move there). Player_HandleInput does not take a hidden object of the enemy (VID flag
// 0x20000: the mines) as the one under the cursor, and a click on an object of the enemy does not
// send it ACT 9 (the click it answers). The four tests are `and eax,0xc00 / cmp eax,0x400`; here "the
// enemy" is an army the local player's click attacks (enemy_test: the table's `attacks` of the local
// player's army) - in the single game the computer's enemy, and the pirates of a map with FACTIONS
// whichever way they fight (a hit gives the peaceful ones their grudge); in a network match the other
// player's army as well. The neutrals keep the engine's own test of their trains. The click's attack is an order (ACT 0x20:
// Engine_SetTrainCommand gives the train's turrets the goal itself), not Object_FindTarget's pick, so it needs no
// grudge: a train told to attack an object without a weapon fires at it as before.
#include "patch.h"

#include <cstdint>
#include <unordered_map>

#include "army_roles.h"
#include "car_guns.h"
#include "local_army.h"
#include "damage_vs.h"

int view_walls_see(void* self, void* target);   // view_walls.cpp: no map's wall between them (1 on a map without walls)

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

int army(void* o) { return (at<uint32_t>(o, O_FLAGS) >> 10) & (ARMY_COUNT - 1); }

// The armies an object answers (bit n: army n), with its VID: an object made later at the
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

// Before an explosion damages `target`: an object hit by an army that its own army only answers holds a grudge
// against it when it can answer, and so does every armed unit of its army that sees it (within its range, and no
// view wall of the map between them). Per object damaged: one
// read of the table (no army of the original's table answers: nothing more is done there).
//
// THE place of "an army that answers only whoever attacks it": a grudge is made here and nowhere else, and
// may_target reads it. Two questions meet here - the armies' (does `side` answer `by`: the roles' table, the
// pair's stance ANSWERS) and the object's (can_answer: one without a weapon answers no one, so it takes no grudge
// and no hit makes it a target). ANSWERS is a rule of armed objects, under any table.
void __cdecl note_hit(void* target, void* source) {
    if (!target || !source) return;
    const int side = army(target);
    const int by = army(source);
    if (by == side || army_stance(side, by) != ArmyStance::Answers) return;
    if (can_answer(target)) add_grudge(target, by);
    void* map = object_map();
    if (!map) return;
    void** units = at<void**>(map, MAP_UNITS);
    for (int i = at<int>(map, MAP_UNITS_COUNT) - 1; units && i >= 0; --i) {
        void* u = units[i];
        if (!u || u == target || army(u) != side) continue;
        const float sight = sight_of(u);
        if (sight > 0 && distance(u, target) <= sight && view_walls_see(u, target)) add_grudge(u, by);
    }
}

// The money crate (VID 169) takes its goal through Object_FindTarget too: its weapon (41: 60 px, the crate's army 3)
// is how it is picked up - a train of another army within reach becomes its goal, and the script's F169_8 pays the
// player 100 for one of ours and ends the crate. It is no side in a fight, so the map's fight rules are not its own:
// it keeps the engine's test. Before 2026-12-03 a map whose pirates answer only whoever attacks them
// (FACTIONS_PEACEFUL with bit 3) made every crate of army 3 one of those pirates - no train could ever take it.
constexpr int VID_CRATE = 169;
constexpr int B_ENGINE = 0x15;   // a train's car

// A neutral train's own NEUTRAL TRAINS (train_stance.cpp names its cars as the level loads; an entry goes with its
// object, as a grudge does - factions_object_deleted): an ArmyStance, which army_target_rule takes before the map's.
std::unordered_map<void*, int> g_own_stance;

// The train's car a candidate is, or rides on (a combat car's turret holds its car's grudge and its car's NEUTRAL
// TRAINS), of the candidate's own army; else nullptr.
void* carrier_car(void* o) {
    const int side = army(o);
    for (int depth = 0; o && depth < 4; ++depth, o = at<void*>(o, O_UPLINK))
        if (army(o) == side && at<int>(at<void*>(o, O_VID), V_CLASS) == B_ENGINE) return o;
    return nullptr;
}

// Object_FindTarget's army test: 1 when `shooter` may take `target` (see above). Per candidate of every unit that
// looks for a target: a few reads of the two objects and one of the roles' table; the grudges are looked up only
// for a pair that does not fire on its own, and only while the level has any; a train's own value only while the
// level has one.
int __cdecl may_target(void* shooter, void* target) {
    const int from = army(shooter), to = army(target);
    void* vid = at<void*>(target, O_VID);
    void* own = at<void*>(shooter, O_VID);
    const bool any_army = (at<uint32_t>(at<void*>(own, V_WEAPON), W_FLAGS) & 0x80) != 0;
    if (at<uint32_t>(vid, V_FLAGS) & 0x20000) return 0;   // hidden (a mine on the rails): nobody's target
    if (!car_guns_may_target(shooter, target)) return 0;  // a mod's gun that does not turn that way, or holds its fire (car_guns.cpp)
    if (!car_guns_high_enough(shooter, target)) return 0;  // a mod's gun that takes only fliers and high things (minTargetHeight)
    void* car = carrier_car(target);
    int stance = -1;
    if (car && !g_own_stance.empty()) {
        const auto it = g_own_stance.find(car);
        if (it != g_own_stance.end()) stance = it->second;
    }
    switch (army_target_rule(from, to, any_army, at<int>(own, 4) == VID_CRATE, car == target, stance, car != nullptr)) {   // Vid.nvid
    case ArmyTarget::Yes: return 1;
    case ArmyTarget::ShooterGrudge: return !g_grudges.empty() && holds_grudge(shooter, to);
    case ArmyTarget::TargetGrudge: return !g_grudges.empty() && holds_grudge(target, from);
    default: return 0;
    }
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
// arguments are pushed (85, the damage, the projectile, 0), the return address is ours (the bytes after the call). The
// damage a mod's damageVs changes (damage_vs.cpp) is written back in its place: [esp+40] after pushad.
__declspec(naked) void hit_radius() {
    __asm {
        fstp st(0)
        pushad
        push esi
        push edi
        call note_hit
        add esp, 8
        push dword ptr [esp + 40]
        push esi
        push edi
        call damage_vs_scaled
        add esp, 12
        mov [esp + 40], eax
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
        push dword ptr [esp + 40]
        push esi
        push edi
        call damage_vs_scaled
        add esp, 12
        mov [esp + 40], eax
        popad
        mov ecx, edi
        jmp dword ptr [edx + 4]
    }
}

bool g_army_test_taken = false;     // Object_FindTarget's army test goes through may_target
bool g_enemy_tests_taken = false;   // ENEMY_TESTS below go through enemy_test

// Whether the local player's click attacks an object with these army bits (its flags & 0xc00). The interface's
// question, of the local player's army (local_army.h): asked for the object under the cursor, once a frame and at
// a click - two reads of the table.
int __cdecl click_attacks(uint32_t army_bits) {
    return army_attacks(local_army(), static_cast<int>(army_bits >> 10)) ? 1 : 0;
}

// Whether the local player's click attacks the trains of an army whose other objects it does not (the original:
// the neutrals' trains) - the table's train_clicks. Asked after click_attacks said no.
int __cdecl click_attacks_trains(uint32_t army_bits) {
    return (army_role(local_army()).train_clicks >> ((army_bits >> 10) & (ARMY_COUNT - 1))) & 1;
}

// The player's tests of the enemy, `and eax,0xc00 / cmp eax,0x400` (eax the object's flags): the zero flag for the
// je / jne after each, set when the local player's click attacks the object's army. eax is the object's army bits
// after it, as there: two of the places go on to test them for the neutrals' trains.
constexpr uintptr_t ENEMY_TESTS[] = {
    0x431914,   // Player_HandleMouse: a repair point not of the enemy repairs
    0x431a17,   // Player_HandleMouse: the enemy's object, or the neutrals' train, is attacked
    0x4320b9,   // Player_HandleInput: the enemy's hidden object is not under the cursor
    0x432120,   // Player_HandleInput: a click on the enemy's object does not send it ACT 9
};

__declspec(naked) void enemy_test() {
    __asm {
        and eax, 0xc00
        push ecx
        push edx
        push eax            // kept: the army bits
        push eax
        call click_attacks
        add esp, 4
        cmp eax, 1          // the zero flag: attacked
        pop eax             // (pop leaves the flags)
        pop edx
        pop ecx
        ret
    }
}

// The two tests of the neutrals' trains that follow an enemy test, `cmp eax,0x800` (eax the object's army bits; the
// test of the object's class stands beside each): the zero flag for the jne after each, set when the local player's
// click attacks that army's trains. eax stays the army bits.
constexpr uintptr_t TRAIN_TESTS[] = {
    0x431a30,   // Player_HandleMouse: a train of the neutrals is attacked
    0x432138,   // Player_HandleInput: a click on a train of the neutrals does not send it ACT 9
};

__declspec(naked) void train_test() {
    __asm {
        push ecx
        push edx
        push eax            // kept: the army bits
        push eax
        call click_attacks_trains
        add esp, 4
        cmp eax, 1          // the zero flag: its trains are attacked
        pop eax
        pop edx
        pop ecx
        ret
    }
}

}  // namespace

// army_roles.cpp: whether the level's script let the computer's guns take nobody's trains (the script's
// SetEnemyCanAttackNeutralTrains: World flags 0x2 - the engine's state, which nothing but the roles' rule asks).
bool engine_neutral_trains() {
    void* w = world();
    return w && (at<uint32_t>(w, WORLD_FLAGS) & 2) != 0;
}

// mp.cpp: a match needs both - the engine's own tests know one player, army 0, and one enemy, army 1.
bool factions_army_test() { return g_army_test_taken; }
bool factions_enemy_tests() { return g_enemy_tests_taken; }

void factions_object_deleted(void* object) {
    g_grudges.erase(object);
    g_own_stance.erase(object);
}

// train_stance.cpp, after a level that is played is loaded: a neutral train's car with its train's own NEUTRAL TRAINS
// (train_stance.h: 1 FIRES, 2 ONLY WHEN HIT, 3 NEVER), on a map of the editor's rules.
void factions_train_stance(void* car, int value) {
    if (!army_roles_editor_rules() || !car || value < 1 || value > 3) return;
    g_own_stance[car] = static_cast<int>(value == 1 ? ArmyStance::Fires : value == 2 ? ArmyStance::Answers : ArmyStance::Never);
}

// frame_limit.cpp's Level_Load wrapper, before a level loads: no grudge and no train's own value outlives its level.
void factions_level_loading() {
    g_grudges.clear();
    g_own_stance.clear();
}

void install_factions() {
    // mov ecx,[edi+0x28] / mov eax,[esi+0x28] / mov ebp,ecx / xor ebp,eax / test ebp,0xc00 / jne +0x13
    const uint8_t test[] = {0x8B, 0x4F, 0x28, 0x8B, 0x46, 0x28, 0x8B, 0xE9, 0x33, 0xE8,
                            0xF7, 0xC5, 0x00, 0x0C, 0x00, 0x00, 0x75, 0x13};
    // cmp ecx,0x400 / jne / cmp [edx+0x10],0x15 / jne: the end of the test
    const uint8_t test_end[] = {0x81, 0xF9, 0x00, 0x04, 0x00, 0x00, 0x0F, 0x85, 0x7A, 0x01, 0x00, 0x00,   // not a role: the engine's test this patch takes out, the roles answer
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
    g_army_test_taken = true;

    // and eax,0xc00 / cmp eax,0x400
    const uint8_t enemy[] = {0x25, 0x00, 0x0C, 0x00, 0x00, 0x3D, 0x00, 0x04, 0x00, 0x00};   // not a role: the engine's test this patch takes out, the roles answer
    for (uintptr_t a : ENEMY_TESTS)
        if (!patch::check(a, enemy, sizeof enemy)) {
            patch::log("skipped the player's enemy by the roles: unexpected bytes at %08X", static_cast<unsigned>(a));
            return;
        }
    const uint8_t neutral_train[] = {0x3D, 0x00, 0x08, 0x00, 0x00};   // cmp eax,0x800 - not a role: as above
    for (uintptr_t a : TRAIN_TESTS)
        if (!patch::check(a, neutral_train, sizeof neutral_train)) {
            patch::log("skipped the player's enemy by the roles: unexpected bytes at %08X", static_cast<unsigned>(a));
            return;
        }
    for (uintptr_t a : ENEMY_TESTS) patch::write_call(a, nullptr, 0, reinterpret_cast<void*>(&enemy_test), sizeof enemy, false);
    for (uintptr_t a : TRAIN_TESTS) patch::write_call(a, nullptr, 0, reinterpret_cast<void*>(&train_test), sizeof neutral_train, false);
    g_enemy_tests_taken = true;
}
