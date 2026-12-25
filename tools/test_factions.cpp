// The fight rules of an editor map (src/LocoFix/factions.cpp: note_hit, may_target, asking the roles' table of
// army_roles.cpp, built with it) without the game: objects, types
// and weapons made here with the engine's fields, a world and a unit list of the test's own. Who takes a grudge from
// a hit - an object that can answer, and the armed ones that see it - and whom a shooter of each army may take as its
// target, for each army pair and each setting of a map. tools/test_factions.py builds and runs it (32 bits, as the
// game: the fields are at the engine's offsets).
#define FACTIONS_TEST
#include "../src/LocoFix/patch.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

// what factions.cpp and army_roles.cpp ask of the rest of LocoFix
static bool g_mp = false;
static int g_grudge_lines = 0;
int mp_player_army(int player) { return g_mp && player >= 0 && player < 2 ? player : -1; }   // a match of two
int mp_salute_army(void*) { return -1; }
bool car_guns_may_target(void*, void*) { return true; }   // car_guns.h: a mod's guns only
bool car_guns_high_enough(void*, void*) { return true; }  // car_guns.h: a mod's minTargetHeight only
int __cdecl damage_vs_scaled(void*, void*, int damage) { return damage; }   // damage_vs.h: a mod's damageVs only
int local_seat_army() { return 0; }   // local_army.h: the machine's player, asked by the click's tests only
int view_walls_see(void*, void*) { return 1; }   // view_walls.cpp: a map without view walls (tools/test_view_walls.py tests them)
namespace patch {
void log(const char* format, ...) {
    if (std::strstr(format, "answers army")) ++g_grudge_lines;
}
std::string game_folder() { return std::string(); }
}  // namespace patch

#include "../src/LocoFix/factions.cpp"

namespace {

struct Weapon {
    uint8_t bytes[0x48] = {};
};
struct Vid {
    uint8_t bytes[0x408] = {};
};
struct Object {
    uint8_t bytes[0x48] = {};
};
std::deque<Weapon> g_weapons;
std::deque<Vid> g_vids;
std::deque<Object> g_objects;
std::vector<void*> g_units;
uint8_t g_map[0x44] = {};
uint8_t g_test_world[0x10] = {};

void* world() { return g_test_world; }
void* object_map() {
    at<int>(g_map, MAP_UNITS_COUNT) = static_cast<int>(g_units.size());
    at<void**>(g_map, MAP_UNITS) = g_units.data();
    return g_map;
}

constexpr float RANGE = 300;       // a gun's detectRange
constexpr int CLASS_TRAIN = 0x15;  // a car of a train (Vid.spriteClass)
constexpr int CLASS_OTHER = 0x10;
constexpr int NVID_GUN = 21, NVID_CAR = 45;

void* weapon(uint32_t kind, uint32_t flags, float detect) {
    g_weapons.emplace_back();
    void* w = g_weapons.back().bytes;
    at<uint32_t>(w, W_KIND) = kind;
    at<uint32_t>(w, W_FLAGS) = flags;
    at<float>(w, W_DETECT) = detect;
    return w;
}

void* vid(int nvid, int sprite_class, void* its_weapon, void* link = nullptr, uint32_t flags = 0) {
    g_vids.emplace_back();
    void* v = g_vids.back().bytes;
    at<int>(v, 4) = nvid;
    at<int>(v, V_CLASS) = sprite_class;
    at<uint32_t>(v, V_FLAGS) = flags;
    at<void*>(v, V_LINK) = link;
    at<void*>(v, V_WEAPON) = its_weapon;
    return v;
}

void* object(void* its_vid, int its_army, float x, float y) {
    g_objects.emplace_back();
    void* o = g_objects.back().bytes;
    at<void*>(o, O_VID) = its_vid;
    at<uint32_t>(o, O_FLAGS) = static_cast<uint32_t>(its_army) << 10;
    at<float>(o, O_X) = x;
    at<float>(o, O_Y) = y;
    g_units.push_back(o);
    return o;
}

// the types of every case: a weapon of no kind is the engine's "no weapon" (every Vid has the pointer)
void* const NO_WEAPON = weapon(0, 0, 0);
void* const GUN = weapon(4, 0, RANGE);
void* const GUN_ANY_ARMY = weapon(4, 0x80, RANGE);
void* const CRATE_REACH = weapon(4, 0, 60);
void* const V_GUN = vid(NVID_GUN, CLASS_OTHER, GUN);                     // a gun on the ground, a turret
void* const V_GUN_CAR = vid(20, CLASS_TRAIN, NO_WEAPON, V_GUN);          // a combat car: the gun is its turret
void* const V_CAR = vid(NVID_CAR, CLASS_TRAIN, NO_WEAPON);               // a car of crates
void* const V_HOUSE = vid(102, CLASS_OTHER, NO_WEAPON);                  // a building
void* const V_MINE = vid(86, CLASS_OTHER, NO_WEAPON, nullptr, 0x20000);  // hidden
void* const V_GUN_ANY = vid(22, CLASS_OTHER, GUN_ANY_ARMY);
void* const V_CRATE = vid(VID_CRATE, CLASS_OTHER, CRATE_REACH);

// a combat car with its turret; the turret is the one that shoots (Object_FindTarget's shooter)
struct GunCar {
    void* car;
    void* turret;
};
GunCar gun_car(int its_army, float x, float y) {
    GunCar g{object(V_GUN_CAR, its_army, x, y), object(V_GUN, its_army, x, y)};
    at<void*>(g.car, O_LINK) = g.turret;
    at<void*>(g.turret, O_UPLINK) = g.car;
    return g;
}

// a shell of an army, as an explosion's source
void* shell(int its_army) {
    g_objects.emplace_back();
    void* o = g_objects.back().bytes;
    at<void*>(o, O_VID) = V_CAR;
    at<uint32_t>(o, O_FLAGS) = static_cast<uint32_t>(its_army) << 10;
    return o;
}

int g_checks = 0, g_failed = 0;

void check(bool ok, const char* format, ...) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    char text[240];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    std::printf("FAIL %s\n", text);
}

// a new level: `factions` the map has FACTIONS, `mask` its FACTIONS_PEACEFUL, `trains` NEUTRAL TRAINS at FIRES
// (World flags 2), `match` a network match
ArmyMapRules g_level_rules;
void level(bool factions, unsigned mask, bool trains = false, bool match = false) {
    g_objects.clear();
    g_units.clear();
    g_grudges.clear();
    g_grudge_lines = 0;
    g_own_stance.clear();
    g_mp = match;
    at<uint32_t>(g_test_world, WORLD_FLAGS) = trains ? 2u : 0u;
    ArmyMapRules rules;   // the map's lines, as the roles' table reads them
    rules.factions = factions;
    rules.peaceful = factions ? mask : 4;
    g_level_rules = rules;
    army_roles_set(rules);
}

// the level's NEUTRAL TRAINS at NEVER (`#define NEUTRAL_TRAINS_NEVER 1`) or not, the table computed again
void trains_never(bool on) {
    g_level_rules.trains_never = on;
    army_roles_set(g_level_rules);
}

// the level becomes a network match: the roles are computed again, as when its players are known
void match_starts() {
    g_mp = true;
    army_roles_players_changed();
}

// The rule as a map's author reads it, written apart from factions.cpp: may a gun of army `from` take an object of
// army `to` on its own, on a map with FACTIONS and the mask - `hit`: the object was hit by army `from` before,
// `armed`: it has a weapon, `train`: it is a train's car, `trains`: NEUTRAL TRAINS at FIRES and no match.
bool expected(unsigned mask, int from, int to, bool hit, bool armed, bool train, bool trains) {
    const auto calm = [mask](int a) { return a > 1 && ((mask >> a) & 1) != 0; };
    if (from == to) return false;
    if (calm(from)) return false;          // it was not hit: it has no one to answer
    if (!calm(to)) return true;            // a side in the fight
    if (from > 1) return true;             // an army against all sides fights the calm ones too
    if (to == 2 && from == 1 && train && trains) return true;
    return hit && armed;                   // only one that can answer becomes a target by a hit
}

void every_pair() {
    for (unsigned mask : {4u, 8u, 12u, 0u})
        for (int trains = 0; trains < 2; ++trains)
            for (int from = 0; from < 4; ++from)
                for (int to = 0; to < 4; ++to)
                    for (int hit = 0; hit < 2; ++hit)
                        for (int kind = 0; kind < 3; ++kind) {   // 0 a car of crates, 1 a building, 2 a combat car
                            level(true, mask, trains != 0);
                            const GunCar shooter = gun_car(from, 0, 0);
                            void* target = kind == 2 ? gun_car(to, 100, 0).car : object(kind ? V_HOUSE : V_CAR, to, 100, 0);
                            if (hit) note_hit(target, shell(from));
                            const bool want = expected(mask, from, to, hit != 0, kind == 2, kind != 1, trains != 0);
                            check((may_target(shooter.turret, target) != 0) == want,
                                  "mask %u trains %d: army %d's gun at army %d's %s%s - wanted %d", mask, trains, from, to,
                                  kind == 2 ? "combat car" : kind ? "building" : "car of crates", hit ? " it hit" : "", want);
                        }
}

void the_rule() {
    // the neutrals answer only attackers (the default): a hit car of crates takes no grudge from any army's shell,
    // stray or aimed, however often; neither does a building or a locomotive
    for (int by : {0, 1, 3}) {
        level(true, 4);
        void* crates = object(V_CAR, 2, 100, 0);
        void* house = object(V_HOUSE, 2, 120, 0);
        const GunCar foe = gun_car(by, 0, 0);
        for (int n = 0; n < 3; ++n) {
            note_hit(crates, shell(by));
            note_hit(house, shell(by));
        }
        check(g_grudges.empty() && g_grudge_lines == 0, "an unarmed neutral hit by army %d took a grudge", by);
        check((may_target(foe.turret, crates) != 0) == (by == 3) && (may_target(foe.turret, house) != 0) == (by == 3),
              "army %d's gun and the unarmed neutrals it hit", by);
    }
    // an armed neutral hit: it and its turret answer that army and only that one, and that army may take it
    for (int by : {0, 1, 3}) {
        level(true, 4);
        const GunCar yellow = gun_car(2, 100, 0);
        const GunCar foe = gun_car(by, 0, 0);
        const GunCar other = gun_car(by == 0 ? 1 : 0, 0, 50);
        check(!may_target(yellow.turret, foe.car) && (may_target(foe.turret, yellow.car) != 0) == (by == 3),
              "an armed neutral not hit yet and army %d", by);
        note_hit(yellow.car, shell(by));
        check(may_target(yellow.turret, foe.car) && may_target(foe.turret, yellow.car), "an armed neutral hit by army %d answers it and is fought", by);
        check(!may_target(yellow.turret, other.car) && !may_target(other.turret, yellow.car),
              "an armed neutral hit by army %d and the army that did not hit it", by);
        check(g_grudge_lines == 2, "the log's lines of a grudge (the car's, its turret's), army %d: %d", by, g_grudge_lines);
    }
    // the witnesses: an armed neutral that sees a neutral hit answers, also when the one hit cannot; one out of its
    // sight does not; the unarmed one beside them stays no target
    {
        level(true, 4);
        void* crates = object(V_CAR, 2, 100, 0);
        void* beside = object(V_CAR, 2, 130, 0);
        const GunCar guard = gun_car(2, 100 + RANGE - 10, 0);
        void* tower = object(V_GUN, 2, 100, RANGE - 10);
        const GunCar distant = gun_car(2, 100 + RANGE + 200, 0);
        const GunCar red = gun_car(1, 0, 0);
        note_hit(crates, shell(1));
        check(may_target(guard.turret, red.car) && may_target(red.turret, guard.car), "the guard that saw the hit answers and is fought");
        check(may_target(tower, red.car) && may_target(red.turret, tower), "the tower that saw the hit answers and is fought");
        check(!may_target(distant.turret, red.car) && !may_target(red.turret, distant.car), "the gun too far to see it");
        check(!may_target(red.turret, crates) && !may_target(red.turret, beside), "the cars of crates beside a fight");
    }
    // a train of an armed and an unarmed car: the hit combat car is fought, the car of crates coupled to it is not
    {
        level(true, 4);
        const GunCar yellow = gun_car(2, 100, 0);
        void* crates = object(V_CAR, 2, 100, 32);
        const GunCar red = gun_car(1, 0, 0);
        note_hit(yellow.car, shell(1));
        note_hit(crates, shell(1));
        check(may_target(red.turret, yellow.car) && !may_target(red.turret, crates), "an armed train's car of crates");
    }
    // its own army's explosion (a neutral's exploding tank) gives no grudge
    {
        level(true, 4);
        const GunCar yellow = gun_car(2, 100, 0);
        note_hit(yellow.car, shell(2));
        check(g_grudges.empty(), "a neutral's own explosion");
    }
}

void the_settings() {
    // NEUTRAL TRAINS at FIRES: the enemy's guns take the neutrals' cars, armed or not, without a hit - not their
    // buildings, not in a match, and not the player's guns
    {
        level(true, 4, true);
        void* crates = object(V_CAR, 2, 100, 0);
        void* house = object(V_HOUSE, 2, 120, 0);
        const GunCar red = gun_car(1, 0, 0), green = gun_car(0, 0, 50);
        check(may_target(red.turret, crates) && !may_target(red.turret, house) && !may_target(green.turret, crates), "NEUTRAL TRAINS: FIRES");
        match_starts();
        check(!may_target(red.turret, crates), "NEUTRAL TRAINS: FIRES in a match");
    }
    // a train's own NEUTRAL TRAINS before the map's: on a map at ONLY WHEN HIT one train NEVER, one FIRES, one without
    // a value; then the same trains with the map at NEVER and at FIRES; an entry goes with its object
    {
        level(true, 4);
        const GunCar never = gun_car(2, 100, 0), fires = gun_car(2, 150, 0), plain = gun_car(2, 200, 0), hit = gun_car(2, 250, 0);
        const GunCar red = gun_car(1, 0, 0), green = gun_car(0, 0, 50);
        void* crates = object(V_CAR, 2, 120, 0);
        factions_train_stance(never.car, 3);
        factions_train_stance(fires.car, 1);
        factions_train_stance(crates, 1);
        factions_train_stance(hit.car, 2);
        factions_train_stance(plain.car, 0);
        check(g_own_stance.size() == 4, "own values: four cars named, none for a car as the map");
        check(!may_target(red.turret, never.car) && may_target(red.turret, fires.car) && may_target(red.turret, crates) &&
                  !may_target(red.turret, plain.car) && !may_target(red.turret, hit.car),
              "own values on a map at ONLY WHEN HIT, no hit");
        check(!may_target(green.turret, fires.car) && !may_target(green.turret, never.car), "own values are the enemy's: the player's guns as before");
        note_hit(never.car, shell(1));
        note_hit(plain.car, shell(1));
        note_hit(hit.car, shell(1));
        check(!may_target(red.turret, never.car) && !may_target(red.turret, never.turret) && may_target(never.turret, red.car),
              "own NEVER after a hit: it answers, the enemy takes neither the car nor its turret");
        check(may_target(red.turret, plain.car) && may_target(red.turret, hit.car), "the others after a hit: targets");
        trains_never(true);   // the map at NEVER
        check(!may_target(red.turret, never.car) && may_target(red.turret, fires.car) && may_target(red.turret, crates) &&
                  !may_target(red.turret, plain.car) && may_target(red.turret, hit.car),
              "own values on a map at NEVER: FIRES and ONLY WHEN HIT (hit) are the trains' own, the train without a value never");
        trains_never(false);
        at<uint32_t>(g_test_world, WORLD_FLAGS) = 2;   // the map at FIRES
        void* spared = object(V_CAR, 2, 300, 0);
        void* other = object(V_CAR, 2, 320, 0);
        factions_train_stance(spared, 2);
        check(!may_target(red.turret, never.car) && !may_target(red.turret, spared) && may_target(red.turret, other),
              "own values on a map at FIRES: NEVER and ONLY WHEN HIT (no hit) are spared, a car without a value is not");
        match_starts();
        check(!may_target(red.turret, crates) && !may_target(red.turret, spared) && may_target(red.turret, never.car), "own values in a match: not asked, the grudges alone");
        g_mp = false;
        army_roles_players_changed();
        factions_object_deleted(never.car);
        factions_object_deleted(fires.car);
        check(g_own_stance.size() == 3 && may_target(red.turret, never.car), "an own value goes with its object");
        level(false, 4);
        void* car = object(V_CAR, 2, 100, 0);
        factions_train_stance(car, 3);
        check(g_own_stance.empty(), "a map without FACTIONS: no own values");
    }
    {   // ONLY WHEN HIT: the turret of an armed car that was hit is a target with its car (what NEVER takes away below)
        level(true, 4);
        const GunCar yellow = gun_car(2, 150, 0), red = gun_car(1, 0, 0);
        check(!may_target(red.turret, yellow.turret), "ONLY WHEN HIT: a turret, no hit");
        note_hit(yellow.car, shell(1));
        check(may_target(red.turret, yellow.turret) && may_target(red.turret, yellow.car), "ONLY WHEN HIT: the car and its turret after the hit");
    }
    // NEUTRAL TRAINS at NEVER: no gun of the enemy takes a car of the neutrals - not an unarmed one, not an armed one
    // it has hit (the car holds its grudge and answers; the enemy does not fire back), not with the engine's switch
    // on as well, not with a weapon that fires at every army. The rest is as without it: the neutrals' guns on the
    // ground and their buildings, the player's and the pirates' guns, a match (army 1 is a player there)
    for (const bool trains : {false, true}) {
        level(true, 4, trains);
        trains_never(true);
        void* crates = object(V_CAR, 2, 100, 0);
        void* tower = object(V_GUN, 2, 120, 0);
        const GunCar yellow = gun_car(2, 150, 0), red = gun_car(1, 0, 0), green = gun_car(0, 0, 50), black = gun_car(3, 50, 50);
        void* any = object(V_GUN_ANY, 1, 0, 20);
        check(!may_target(red.turret, crates) && !may_target(red.turret, yellow.car), "NEUTRAL TRAINS: NEVER, no hit (switch %d)", trains);
        note_hit(crates, shell(1));
        note_hit(yellow.car, shell(1));
        check(holds_grudge(yellow.car, 1) && may_target(yellow.turret, red.car), "NEVER: the armed car that was hit still answers (switch %d)", trains);
        check(!may_target(red.turret, crates) && !may_target(red.turret, yellow.car) && !may_target(any, yellow.car),
              "NEVER: the enemy's guns take no car of the neutrals, hit or not (switch %d)", trains);
        check(!may_target(red.turret, yellow.turret) && !may_target(any, yellow.turret), "NEVER: nor the turret of a car that was hit (switch %d)", trains);
        check(holds_grudge(tower, 1) && may_target(red.turret, tower), "NEVER: a neutral gun on the ground that answers is fought as before");
        check(may_target(black.turret, crates) && may_target(black.turret, yellow.car), "NEVER: the pirates' guns as before");
        check(!may_target(green.turret, yellow.car), "NEVER: the player's guns, no hit of theirs");
        note_hit(yellow.car, shell(0));
        check(may_target(green.turret, yellow.car) && !may_target(green.turret, crates), "NEVER: the player's guns after their hit, as before");
        match_starts();
        check(may_target(red.turret, yellow.car) && !may_target(red.turret, crates), "NEVER in a match: army 1 is a player, the grudges alone");
    }
    {   // the neutrals in a fight with every side, the enemy at NEVER: its guns still take no car of theirs
        level(true, 0);
        trains_never(true);
        void* crates = object(V_CAR, 2, 100, 0);
        void* house = object(V_HOUSE, 2, 120, 0);
        const GunCar yellow = gun_car(2, 150, 0), red = gun_car(1, 0, 0), green = gun_car(0, 0, 50);
        check(!may_target(red.turret, crates) && !may_target(red.turret, yellow.car) && may_target(red.turret, house) &&
                  may_target(yellow.turret, red.car) && may_target(green.turret, crates),
              "NEVER with the neutrals against all sides");
    }
    // the neutrals in a fight with every side: every army's guns take them, armed or not; a hit records nothing
    {
        level(true, 0);
        void* crates = object(V_CAR, 2, 100, 0);
        const GunCar yellow = gun_car(2, 150, 0), red = gun_car(1, 0, 0), green = gun_car(0, 0, 50);
        note_hit(crates, shell(1));
        check(g_grudges.empty() && may_target(red.turret, crates) && may_target(green.turret, crates) &&
                  may_target(yellow.turret, red.car) && may_target(yellow.turret, green.car),
              "the neutrals in a fight with every side");
    }
    // a weapon that takes any army (flag 0x80): its own army's and an unarmed neutral, but nothing hidden
    {
        level(true, 4);
        void* crates = object(V_CAR, 2, 100, 0);
        void* own = object(V_CAR, 1, 120, 0);
        void* mine = object(V_MINE, 0, 140, 0);
        void* any = object(V_GUN_ANY, 1, 0, 0);
        check(may_target(any, crates) && may_target(any, own) && !may_target(any, mine), "a weapon of flag 0x80");
    }
    // the pirates (not calm by default): they take every neutral, everyone takes them; set to answer only attackers,
    // an unarmed one of theirs takes no grudge and an armed one does
    {
        level(true, 4);
        void* crates = object(V_CAR, 2, 100, 0);
        const GunCar black = gun_car(3, 0, 0), green = gun_car(0, 0, 50);
        void* loot = object(V_CAR, 3, 0, 30);
        check(may_target(black.turret, crates) && may_target(green.turret, black.car) && may_target(green.turret, loot), "the pirates against all sides");
        level(true, 12);
        const GunCar calm = gun_car(3, 100, 0), ours = gun_car(0, 0, 0);
        void* cargo = object(V_CAR, 3, 100, 32);
        note_hit(cargo, shell(0));
        check(grudge_of(cargo) == 0 && !may_target(ours.turret, cargo), "calm pirates: the unarmed car hit");
        check(may_target(ours.turret, calm.car) && may_target(calm.turret, ours.car), "calm pirates: the armed car that saw it");
    }
    // the money crate keeps the engine's test under every rule: a train of another army, never the neutrals'
    for (unsigned mask : {4u, 12u}) {
        level(true, mask);
        void* crate = object(V_CRATE, 3, 0, 0);
        void* ours = object(V_CAR, 0, 10, 0);
        void* red = object(V_CAR, 1, 10, 0);
        void* yellow = object(V_CAR, 2, 10, 0);
        check(may_target(crate, ours) && may_target(crate, red) && !may_target(crate, yellow), "the money crate, mask %u", mask);
    }
    // a map without FACTIONS: the engine's test, and a hit records nothing
    {
        level(false, 4);
        const GunCar yellow = gun_car(2, 100, 0), red = gun_car(1, 0, 0), black = gun_car(3, 0, 50);
        note_hit(yellow.car, shell(1));
        check(g_grudges.empty() && !may_target(red.turret, yellow.car) && may_target(yellow.turret, red.car) &&
                  may_target(black.turret, red.car) && !may_target(black.turret, yellow.car),
              "a map without FACTIONS");
        at<uint32_t>(g_test_world, WORLD_FLAGS) = 2;
        check(may_target(red.turret, yellow.car) && !may_target(black.turret, yellow.car), "a map without FACTIONS, SetEnemyCanAttackNeutralTrains");
    }
    // a grudge goes with its object: another object at the same address has none
    {
        level(true, 4);
        const GunCar yellow = gun_car(2, 100, 0), red = gun_car(1, 0, 0);
        note_hit(yellow.car, shell(1));
        factions_object_deleted(yellow.car);
        check(!may_target(red.turret, yellow.car), "an object made at a deleted one's address");
    }
}

}  // namespace

int main() {
    every_pair();
    the_rule();
    the_settings();
    std::printf("%d checks of the fight rules, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
