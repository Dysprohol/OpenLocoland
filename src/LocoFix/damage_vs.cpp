// A mod's damage by target (587; docs/dev/mods.md "Damage by target"). A type a mod gives damageVs - a shell, a rocket,
// anything whose explosion hurts - does its damage times a number to the targets it names: the target's own type first,
// then the game's type that type counts as (countsAs), then the target's class; any other target takes the damage as
// it is. The engine's explosion (Object_Action 15) gives each object in its reach ACT_DAMAGE with the damage of the
// exploding object's type (its VID's +0x48, the record's `damage`); factions.cpp's two hooks of those calls ask here.
//
// The sum is in whole numbers only, so two machines of a match count alike: damage * per mille + what is left over of the
// target's earlier hits, the whole thousands of it the hit, the rest kept with the target for its next one (1.5 on a
// shell of 1: 1, 2, 1, 2 ...; 0.25: 0, 0, 0, 1). What is kept is an object's own: it goes with the object and with the
// level, and determinism.cpp's frame hash takes it with the object, in the objects' order.
//
// Without a mod's damageVs nothing changes: the table is empty and the hook gives the damage back as it came.
#include "damage_vs.h"

#include <cstring>
#include <unordered_map>

#include "patch.h"

namespace {

constexpr int TYPES = 2048;
constexpr int DAMAGE_VS_CLASS = -1000;     // mods_merge.h: a class c is the target -1000 - c
constexpr size_t O_VID = 0x1c, V_NVID = 0x04, V_CLASS = 0x10;

template <class T> T at(const void* p, size_t o) {
    T v;
    std::memcpy(&v, static_cast<const uint8_t*>(p) + o, sizeof v);
    return v;
}

std::vector<std::vector<std::pair<int, int>>> g_table;   // by the exploding type's number; empty: none
int g_counts_as[TYPES];                                  // a type's countsAs (0 none)
bool g_any = false;
std::unordered_map<const void*, int> g_rest;             // per mille left over, by object (never 0)

int per_mille_of(const std::vector<std::pair<int, int>>& list, int nvid, int cls) {
    const int base = nvid >= 0 && nvid < TYPES ? g_counts_as[nvid] : 0;
    int by_base = -1, by_class = -1;
    for (const auto& [target, per_mille] : list) {
        if (target == nvid) return per_mille;
        if (base > 0 && target == base) by_base = per_mille;
        if (target == DAMAGE_VS_CLASS - cls) by_class = per_mille;
    }
    return by_base >= 0 ? by_base : by_class;
}

}  // namespace

void damage_vs_use(const std::map<int, std::vector<std::pair<int, int>>>& table, const std::map<int, int>& counts_as) {
    g_table.assign(TYPES, {});
    std::memset(g_counts_as, 0, sizeof g_counts_as);
    for (const auto& [nvid, as] : counts_as)
        if (nvid >= 0 && nvid < TYPES) g_counts_as[nvid] = as;
    size_t n = 0;
    for (const auto& [nvid, list] : table)
        if (nvid >= 0 && nvid < TYPES && !list.empty()) {
            g_table[nvid] = list;
            ++n;
        }
    g_any = n > 0;
    if (!g_any) g_table.clear();
    g_rest.clear();
    if (g_any) patch::log("mods: %zu type(s) do their damage times a number to some targets (damageVs)", n);
}

int __cdecl damage_vs_scaled(void* target, void* source, int damage) {
    if (!g_any || !target || !source || damage <= 0) return damage;
    const void* svid = at<const void*>(source, O_VID);
    const void* tvid = at<const void*>(target, O_VID);
    if (!svid || !tvid) return damage;
    const int shell = at<int>(svid, V_NVID);
    if (shell < 0 || shell >= TYPES || g_table[shell].empty()) return damage;
    const int per_mille = per_mille_of(g_table[shell], at<int>(tvid, V_NVID), at<int>(tvid, V_CLASS));
    if (per_mille < 0) return damage;
    const auto kept = g_rest.find(target);
    const long long sum = static_cast<long long>(damage) * per_mille + (kept != g_rest.end() ? kept->second : 0);
    const int rest = static_cast<int>(sum % 1000);
    if (rest) g_rest[target] = rest;
    else if (kept != g_rest.end()) g_rest.erase(kept);
    const long long out = sum / 1000;
    return out > 0x7fffffff ? 0x7fffffff : static_cast<int>(out);
}

uint32_t damage_vs_rest(const void* object) {
    if (g_rest.empty()) return 0;
    const auto it = g_rest.find(object);
    return it != g_rest.end() ? static_cast<uint32_t>(it->second) : 0;
}

void damage_vs_object_deleted(void* object) {
    if (!g_rest.empty()) g_rest.erase(object);
}

void damage_vs_level_loading() { g_rest.clear(); }
