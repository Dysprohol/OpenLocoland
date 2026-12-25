// A mod's damage by target: what explodes hurts some targets more or less than others (damageVs, damage_vs.cpp;
// docs/dev/mods.md "Damage by target").
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Each exploding type's targets and multipliers (mods_merge.h damage_vs_bytes: a type's number, or DAMAGE_VS_CLASS - its
// class; per mille), and each new type's countsAs (the type a target counts as). Before the level's objects are made;
// an empty table takes every multiplier away.
void damage_vs_use(const std::map<int, std::vector<std::pair<int, int>>>& table, const std::map<int, int>& counts_as);
// The damage an explosion of `source` does to `target` instead of `damage` (factions.cpp's two ACT_DAMAGE hooks).
int __cdecl damage_vs_scaled(void* target, void* source, int damage);
// What is left over of an object's per mille (0 none): determinism.cpp's frame hash takes it with the object.
uint32_t damage_vs_rest(const void* object);
// The object is deleted (script_refs.cpp) / a level loads (frame_limit.cpp): what was left over goes with it.
void damage_vs_object_deleted(void* object);
void damage_vs_level_loading();
