// Trains of chosen armies pass the red lights of an editor map: on a map whose script has
// `#define PASS_RED_LIGHTS <mask>` (bit n: army n - the editor offers 4, the neutrals, and 8, the
// pirates; editor_mission.cpp writes it), a train of such an army may run along a one-way line
// against its direction, where every other train stops. The campaign's maps (no define) keep the
// engine's rule.
//
// The engine's rule. A one-way line (script SetPushLine) sets RailDot.pushLink of every point of its
// way to the link toward its end; a red post (VID 152) only shows where one ends - it is not in the
// rail network. Two places test a line, both against the train's army bits (flags >> 10 & 3), the
// one property of a train the engine keeps per army and the map saves:
//  - RailDot_CanPass (0x433780), asked by the route search (RailDot_Search, RailDot_HasRoomToReverse)
//    for every link: its last test refuses a link whose far point's pushLink leads back
//    (0x433860: mov edx,[ecx+0xc] / xor ecx,ecx / cmp edx,esi / setne cl - ecx the far point, esi
//    the link's backLink, ebp the engine or 0);
//  - Train_Update (0x40b4d0), every frame for each car of a train: a car whose front heads into such
//    a link stops the train, sounds 0x94, turns it round and - moving to a point - drops its command
//    (0x40b60e: cmp [edx+0xc],edi / je 0x40b636 - edx the far point, edi the backLink, esi the
//    train's first car).
// With the define, both tests let a train of a chosen army through. A line's push (push_flag 1) is
// unchanged: it pushes a train that runs along the line, any army's, and one running against it is
// not pushed (Train_Update's push test needs the car's link to be the line's). Per army and not per
// train: a train's cars change ends when it turns round and trains couple and uncouple in play, so a
// mark of one train would have to follow every car, and the map keeps nothing of the kind; the army
// is kept by every car and saved with the map.
//
// The exit of a car to bring (editor-mission.md "A car to bring"): on a map whose script has `#define DELIVERY_EXIT 1`
// with `DELIVERY_LX` / `DELIVERY_LY` (the screen point of the exit line's end past the map's edge, as SetPushLine
// takes it) and `DELIVERY_OPEN 1`, a train of army 0, the player's, that has a car of DELIVERY_NVID in it may run along
// that one line against its direction - out of the map through the entry the author chose for the rule - and every
// other train stops at it as before: the player's other trains too, so none drives out to stand on the track past the
// edge, where an arrival through that entry would wait for it for ever (a way to hold the enemy's reinforcements off
// for good, which the original never had). A mod's car is written `1303/*gear-car:platform*/`; the name gives this
// game's number (mods_number_of), as the script's own number is remapped when the level loads.
// The lights decide: the line itself holds every train (MAP_RULES.md 5 - a semaphore is only a picture to the engine, its
// colour ties to nothing), so the editor writes DELIVERY_OPEN from the posts at the exit's end on the map - 0 when a red
// one faces the trains going out (editor_edit.cpp map_exit_closed) - and a closed exit stays as it was. The line is
// found as SetPushLine found its begin (RailMap_FindNearestDot: the point with links nearest by its screen position)
// and a link's far point belongs to it when the way back along the line's push links ends there. Its push is
// untouched: arrivals coming in along it are pushed in as before.
//
// A factory's exit line keeps the engine's rule for every army. A factory (VID 102) releases its cars
// onto the line that starts at its door; a train let through it drove up that line to the door (seen
// on a copy of a reporter's map: a pirate train ordered to a point on its factory's line stood at the
// door with PASS_RED_LIGHTS 8, and stopped past the line's end without it), where it holds the
// factory's next car. So the far point of a link entered against a line is followed back along the
// line to its first point, and a line whose first point lies within 100 px of a factory (the campaign's
// lines start 22-79 px from theirs) is not passed. A repair point's (VID 104) line runs through the
// building, which a train may drive through either way: it stays passable.
#include "army_roles.h"
#include "mods.h"
#include "patch.h"
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// The values of the map script's `#define <name> <value>` lines (each on a line of its own) that LocoFix reads as the
// level loads - PASS_RED_LIGHTS, the car to bring's DELIVERY... (delivery_mark.cpp), the targets' WIN_TARGETS and
// LOSE_TARGETS (target_mark.cpp) and the view walls' VIEW_WALL<n> (view_walls.cpp) -, by name.
std::unordered_map<std::string, std::string> map_script_defines(const char* map) {
    std::unordered_map<std::string, std::string> out;
    std::string path = map ? map : "";
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos) return out;
    std::ifstream in(patch::game_folder() + path.substr(0, dot) + ".lgc");
    static const std::string KEY = "#define";
    std::string line;
    while (std::getline(in, line)) {
        const size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line.compare(start, KEY.size(), KEY) != 0) continue;
        size_t n = line.find_first_not_of(" \t", start + KEY.size());
        if (n == start + KEY.size() || n == std::string::npos) continue;
        const size_t e = line.find_first_of(" \t", n);
        if (e == std::string::npos) continue;
        const std::string name = line.substr(n, e - n);
        // the first line of a name counts, as the editor writes each once (PASS_RED_LIGHTS was read so before)
        if (name == "PASS_RED_LIGHTS" || name.rfind("DELIVERY", 0) == 0 || name == "WIN_TARGETS" || name == "LOSE_TARGETS" ||
            name.rfind("VIEW_WALL", 0) == 0)
            out.emplace(name, line.substr(e));
    }
    return out;
}

namespace {

constexpr uintptr_t CAN_PASS_TEST = 0x433860, CAN_PASS_BACK = 0x433865;
constexpr uintptr_t AGAINST_TEST = 0x40b60e, AGAINST_YES = 0x40b636, AGAINST_NO = 0x40b613;

unsigned g_mask = 0;   // the armies whose trains pass (bit n: army n)
uintptr_t g_can_pass_back = CAN_PASS_BACK, g_against_yes = AGAINST_YES, g_against_no = AGAINST_NO;

// ---- a factory's exit line ----
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr int LAYERS = 16;
constexpr size_t O_VID = 0x1c, O_X = 0x30, O_Y = 0x34;   // GameObject; Vid +4: its number
constexpr size_t DOT_PUSH = 0x0c, DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, LINK_SIZE = 0x14, DOT_X = 0xe0, DOT_Y = 0xe4;   // RailDot, RailLink
constexpr int VID_FACTORY = 102;
constexpr float DOOR = 100.0f;   // a line's first point this near a factory is its exit line

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

std::vector<std::pair<float, float>> g_factories;   // the level's factories, read at the first question
bool g_factories_read = false;
std::unordered_map<const void*, bool> g_exit_of;   // a rail point: on a factory's exit line

const void* link_dot(const void* d, int k) { return at<const void*>(d, DOT_LINKS + k * LINK_SIZE); }

void read_factories() {
    g_factories_read = true;
    g_factories.clear();
    const uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w) return;
    for (int layer = 0; layer < LAYERS; ++layer) {
        const uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        const int count = at<int>(list, LIST_COUNT);
        uint8_t* const* items = at<uint8_t* const*>(list, LIST_ITEMS);
        for (int i = 0; items && i < count; ++i) {
            const void* vid = items[i] ? at<const void*>(items[i], O_VID) : nullptr;
            if (vid && at<int>(vid, 4) == VID_FACTORY) g_factories.push_back({at<float>(items[i], O_X), at<float>(items[i], O_Y)});
        }
    }
}

// 1 when the rail point `d` (on a one-way line) is on a line whose first point is a factory's door.
int __cdecl exit_point(const void* d) {
    if (!d) return 0;
    const auto known = g_exit_of.find(d);
    if (known != g_exit_of.end()) return known->second;
    if (!g_factories_read) read_factories();
    const void* first = d;   // back along the line: the point whose push link leads here
    for (int step = 0; step < 256; ++step) {
        const void* before = nullptr;
        const int links = at<int>(first, DOT_LINK_COUNT);
        for (int k = 0; k < links && k < 6 && !before; ++k) {
            const void* n = link_dot(first, k);
            const int push = n ? at<int>(n, DOT_PUSH) : -1;
            if (push >= 0 && push < 6 && link_dot(n, push) == first && n != d) before = n;
        }
        if (!before) break;
        first = before;
    }
    const float fx = static_cast<float>(at<int>(first, DOT_X)), fy = static_cast<float>(at<int>(first, DOT_Y));
    bool exit = false;
    const bool logged = g_exit_of.count(first) != 0;   // the line's first point: once a line
    for (const auto& f : g_factories)
        if ((f.first - fx) * (f.first - fx) + (f.second - fy) * (f.second - fy) < DOOR * DOOR) {
            exit = true;
            if (!logged) patch::log("red lights: the line from %.0f,%.0f is the exit of the factory at %.0f,%.0f - no train enters it against its way",
                       fx, fy, f.first, f.second);
            break;
        }
    g_exit_of[d] = exit;
    g_exit_of[first] = exit;
    return exit;
}
int(__cdecl* g_exit_point)(const void*) = &exit_point;

// ---- the exit of a car to bring ----
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;   // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c, DOT_Z = 0xe8;
bool g_out_on = false;                // DELIVERY_EXIT 1 with its line's outer end
int g_out_nvid = -1;                  // the car to bring's VID: only a train with such a car goes out
int g_out_x = 0, g_out_y = 0;         // that end, screen coordinates
const void* g_out_first = nullptr;    // its rail point, found at the first question
bool g_out_found = false;
std::unordered_map<const void*, bool> g_out_of;   // a rail point: on that line

// The first point of the one-way line through `d`: back along the push links to the point no link of the line
// leads to (as exit_point walks it).
const void* line_first(const void* d) {
    const void* first = d;
    for (int step = 0; step < 256; ++step) {
        const void* before = nullptr;
        const int links = at<int>(first, DOT_LINK_COUNT);
        for (int k = 0; k < links && k < 6 && !before; ++k) {
            const void* n = link_dot(first, k);
            const int push = n ? at<int>(n, DOT_PUSH) : -1;
            if (push >= 0 && push < 6 && link_dot(n, push) == first && n != d) before = n;
        }
        if (!before) break;
        first = before;
    }
    return first;
}

// 1 when `d` lies on the exit line of the car to bring.
int out_point(const void* d) {
    if (!g_out_on || !d) return 0;
    if (!g_out_found) {   // RailMap_FindNearestDot of the line's outer end: squared ints, the first of equals
        g_out_found = true;
        const uint8_t* map = reinterpret_cast<const uint8_t*>(G_RAIL_MAP);
        const int count = at<int>(map, RAIL_MAP_COUNT);
        const void* const* items = at<const void* const*>(map, RAIL_MAP_ITEMS);
        int best = 0xfffffff;
        for (int i = 0; items && i < count; ++i) {
            const void* p = items[i];
            if (!p || at<int>(p, DOT_LINK_COUNT) < 1) continue;
            const int dx = at<int>(p, DOT_X) - g_out_x, dy = at<int>(p, DOT_Y) - at<int>(p, DOT_Z) - g_out_y;
            if (dx * dx + dy * dy < best) {
                best = dx * dx + dy * dy;
                g_out_first = p;
            }
        }
        if (g_out_first)
            patch::log("red lights: the exit of the car to bring - the line from %d,%d: the player's trains drive out along it",
                       at<int>(g_out_first, DOT_X), at<int>(g_out_first, DOT_Y) - at<int>(g_out_first, DOT_Z));
    }
    if (!g_out_first) return 0;
    const auto known = g_out_of.find(d);
    if (known != g_out_of.end()) return known->second;
    const bool on = line_first(d) == g_out_first;
    g_out_of[d] = on;
    return on;
}

// Whether the train of `car` (an Engine: prevCar / nextCar, engine.md "A train") holds a car of the VID to bring.
constexpr size_t E_PREV = 0xa4, E_NEXT = 0xa8;
bool carries(const void* car) {
    if (!car || g_out_nvid < 0) return false;
    const void* c = car;
    for (int k = 0; k < 64 && at<const void*>(c, E_PREV); ++k) c = at<const void*>(c, E_PREV);
    for (int k = 0; k < 64 && c; ++k, c = at<const void*>(c, E_NEXT)) {
        const void* vid = at<const void*>(c, O_VID);
        if (vid && at<int>(vid, 4) == g_out_nvid) return true;
    }
    return false;
}

// 1 when a train of army `army` (its car `car`) may enter the rail point `d` against its one-way line: an army of
// PASS_RED_LIGHTS anywhere but on a factory's exit line; on the exit of the car to bring the player's train that has
// such a car in it - any other train of the player's stops at the exit's lights as before, so none can drive out to
// stand on the track past the edge (where an arrival through that entry would wait for it for ever).
int __cdecl passes(const void* d, int army, const void* car) {
    if (((g_mask >> army) & 1) && !exit_point(d)) return 1;
    return army_is_player(army) && out_point(d) && carries(car);   // a rule of the game: any player's train (army_roles.h)
}
int(__cdecl* g_passes)(const void*, int, const void*) = &passes;

// RailDot_CanPass's last test: edx gets the far point's pushLink; when it leads back (the link is entered against a
// one-way line) and the train may pass there (passes), a value that is never the backLink (esi + 1), so the link
// passes. eax is free here (the original's next lines do not read it), ecx is cleared after it.
__declspec(naked) void can_pass_test() {
    __asm {
        mov edx, [ecx + 0xc]
        test ebp, ebp
        jz done
        cmp edx, esi
        jne done
        mov eax, [ebp + 0x28]
        shr eax, 10
        and eax, 3
        push ecx
        push ebp
        push eax
        push ecx
        call dword ptr [g_passes]
        add esp, 12
        pop ecx
        mov edx, [ecx + 0xc]
        test eax, eax
        jz done
        lea edx, [esi + 1]
    done:
        xor ecx, ecx
        jmp dword ptr [g_can_pass_back]
    }
}

// Train_Update's test of a car heading into a one-way line against it: a train that may pass there (passes, by the
// army of the train's first car) goes on as if the line were not there. ecx and edx are loaded again on both ways
// on; eax is kept.
__declspec(naked) void against_test() {
    __asm {
        cmp [edx + 0xc], edi
        jne no
        push eax
        mov ecx, [esi + 0x28]
        shr ecx, 10
        and ecx, 3
        push esi
        push ecx
        push edx
        call dword ptr [g_passes]
        add esp, 12
        mov ecx, eax
        pop eax
        test ecx, ecx
        jnz no
        jmp dword ptr [g_against_yes]
    no:
        jmp dword ptr [g_against_no]
    }
}

long define_value(const std::unordered_map<std::string, std::string>& d, const char* name) {
    const auto it = d.find(name);
    return it == d.end() ? 0 : std::strtol(it->second.c_str(), nullptr, 0);
}

}  // namespace

// frame_limit.cpp's Level_Load wrapper, before a level loads.
void red_lights_level_loading(const char* map) {
    const unsigned was = g_mask;
    const auto defines = map_script_defines(map);
    g_mask = static_cast<unsigned>(define_value(defines, "PASS_RED_LIGHTS")) & 15u;
    g_factories_read = false;   // the new level's factories and rail points
    g_exit_of.clear();
    if (g_mask || was)
        patch::log("red lights: %s - trains of armies mask %u pass the one-way lines", map ? map : "?", g_mask);
    const bool out_was = g_out_on;   // the exit of a car to bring
    g_out_on = define_value(defines, "DELIVERY") != 0 && define_value(defines, "DELIVERY_EXIT") != 0 &&
               define_value(defines, "DELIVERY_OPEN") != 0;   // its lights green (or none) - the editor wrote what they say
    g_out_x = static_cast<int>(define_value(defines, "DELIVERY_LX"));
    g_out_y = static_cast<int>(define_value(defines, "DELIVERY_LY"));
    g_out_nvid = -1;   // DELIVERY_NVID: a mod's car is written "1303/*gear-car:platform*/" - its name gives this game's number
    if (const auto it = defines.find("DELIVERY_NVID"); it != defines.end()) {
        const std::string& v = it->second;
        const size_t a = v.find("/*"), b = a == std::string::npos ? a : v.find("*/", a + 2);
        const int named = b == std::string::npos ? -1 : mods_number_of(v.substr(a + 2, b - a - 2));
        g_out_nvid = named >= 0 ? named : static_cast<int>(std::strtol(v.c_str(), nullptr, 0));
        if (g_out_nvid <= 0) g_out_nvid = -1;
    }
    g_out_first = nullptr;
    g_out_found = false;
    g_out_of.clear();
    if (g_out_on)
        patch::log("red lights: %s - the exit of the car to bring from %d,%d is open to the player's trains with a VID %d", map ? map : "?",
                   g_out_x, g_out_y, g_out_nvid);
    else if (define_value(defines, "DELIVERY") != 0 && define_value(defines, "DELIVERY_EXIT") != 0)
        patch::log("red lights: %s - the exit of the car to bring from %d,%d has a red light: closed as before", map ? map : "?", g_out_x,
                   g_out_y);
    else if (out_was)
        patch::log("red lights: %s - no exit of a car to bring", map ? map : "?");
}

unsigned red_lights_mask() { return g_mask; }

void install_red_lights() {
    const uint8_t can_pass[] = {0x8B, 0x51, 0x0C, 0x33, 0xC9};   // mov edx,[ecx+0xc] / xor ecx,ecx
    const uint8_t can_pass_back[] = {0x3B, 0xD6};                // cmp edx,esi
    const uint8_t against[] = {0x39, 0x7A, 0x0C, 0x74, 0x23};    // cmp [edx+0xc],edi / je 0x40b636
    const uint8_t against_no[] = {0x8B, 0x50, 0x28};             // mov edx,[eax+0x28]
    if (!patch::check(CAN_PASS_TEST, can_pass, sizeof can_pass) || !patch::check(CAN_PASS_BACK, can_pass_back, sizeof can_pass_back) ||
        !patch::check(AGAINST_TEST, against, sizeof against) || !patch::check(AGAINST_NO, against_no, sizeof against_no)) {
        patch::log("skipped red lights: unexpected bytes");
        return;
    }
    patch::write_call(CAN_PASS_TEST, nullptr, 0, reinterpret_cast<void*>(&can_pass_test), sizeof can_pass, true);
    patch::write_call(AGAINST_TEST, nullptr, 0, reinterpret_cast<void*>(&against_test), sizeof against, true);
}
