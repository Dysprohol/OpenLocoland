// The fields of the mods' things and the names of the engine's values: MADE by tools/mod_fields.py from its
// description (python tools\mod_fields.py), which tools/res_tool.py reads too - do not change it here, change it
// there and run it. tools/test_mods.py checks this file is what it makes. Included by mods_merge.h.
#pragma once

#include <cstdint>

namespace mods_merge {

const char* const ANIMATIONS[17] = {"STAND", "STOP_MOVE", "GO", "START_MOVE", "L_ROTATE", "R_ROTATE", "OPEN", "CLOSE", "FIGHT", "SALUT", "STAND_OPEN", "LOAD", "UNLOAD", "WOUND", "BIRTH", "DEATH", "DEATH2"};
struct AnimationAlias {
    const char* name;
    int value;
};
const AnimationAlias ANIMATION_ALIASES[] = {{"BUILD", 1}, {"HIT", 7}, {"LINK", 11}, {"LAZY", 12}, {"CLASH", 12}};
// A value's spellings, read in small or capital letters; `written` marks the one res_tool writes, which the errors list.
struct ClassName {
    int value;
    const char* name;
    bool written;
};
const ClassName CLASSES[] = {{0, "B_Terrain", true}, {0, "TERRAIN", false}, {1, "B_Object", true}, {1, "OBJECT", false}, {2, "B_Unit", true}, {2, "UNIT", false}, {2, "B_Monster", false}, {3, "B_Building", true}, {3, "BUILDING", false}, {4, "B_Plane", true}, {4, "AVIA", false}, {4, "B_AVIA", false}, {5, "B_Cannon", true}, {5, "CANNON", false}, {6, "B_Primitive", true}, {6, "PRIMITIVE", false}, {7, "B_Man", true}, {8, "B_BuildedTerrain", true}, {9, "B_Sprite", true}, {9, "SPRITE", false}, {10, "B_Frame", true}, {10, "FRAME", false}, {12, "B_Linker", true}, {12, "LINKER", false}, {19, "B_Text", true}, {19, "TEXT", false}, {20, "B_CivRobot", true}, {20, "CIV_ROBOT", false}, {20, "B_CIV_ROBOT", false}, {21, "B_Engine", true}, {21, "ENGINE", false}, {22, "B_Rail", true}, {22, "RAIL", false}, {23, "B_Region", true}, {23, "REGION", false}, {24, "B_Depo", true}, {24, "DEPO", false}, {25, "B_Creature", true}, {25, "CREATURE", false}, {26, "B_Balloon", true}, {26, "BALLOON", false}, {27, "B_BigMissile", true}, {27, "MISSILE", false}, {27, "B_MISSILE", false}};
struct BitName {
    uint32_t bit;
    const char* name;
    bool written;
};
const BitName SPRITE_TYPES[] = {{0x1u, "U_Terrain", true}, {0x1u, "TERRAIN", false}, {0x2u, "U_Object", true}, {0x2u, "OBJECT", false}, {0x4u, "U_Unit", true}, {0x4u, "UNIT", false}, {0x4u, "U_Monster", false}, {0x8u, "U_Avia", true}, {0x8u, "AVIA", false}, {0x10u, "U_Menu", true}, {0x10u, "MENU", false}, {0x20u, "U_RailWay", true}, {0x20u, "RAILWAY", false}, {0x40u, "U_Region", true}, {0x40u, "REGION", false}, {0x80u, "U_TACTIC", true}, {0x80u, "TACTIC", false}, {0x200u, "U_Cannon", true}, {0x200u, "CANNON", false}, {0x400u, "U_Sprite", true}, {0x400u, "SPRITE", false}};
const BitName OBJECT_FLAGS[] = {{0x1u, "P_RandBirth", true}, {0x2u, "P_Gravity", true}, {0x4u, "P_Gravity2", true}, {0x8u, "P_BuildSizeToGridZ", true}, {0x8u, "RAISES_GROUND", false}, {0x10u, "P_Track", true}, {0x20u, "P_BuildVidZToGridZ", true}, {0x40u, "P_Map", true}, {0x40u, "IN_GRID", false}, {0x40u, "P_Hash", false}, {0x80u, "P_BirthAsSmoke", true}, {0x100u, "P_Noise", true}, {0x100u, "SCATTER", false}, {0x200u, "P_ZeroZ", true}, {0x200u, "ON_GROUND", false}, {0x400u, "P_RandSpeed", true}, {0x400u, "HIDE", false}, {0x800u, "P_Gamma", true}, {0x800u, "OWN_COLOURS", false}, {0x1000u, "P_Wind", true}, {0x1000u, "WIND", false}, {0x2000u, "P_SkipMapEd", true}, {0x4000u, "P_Crush", true}, {0x4000u, "RUN_OVER", false}, {0x8000u, "P_AlwaysTop", true}, {0x8000u, "ON_TOP", false}, {0x10000u, "P_Wave", true}, {0x10000u, "BOBBING", false}, {0x20000u, "P_InvisibleForEnemy", true}, {0x20000u, "OWN_ARMY_ONLY", false}, {0x40000u, "P_CreateChildEnd", true}, {0x80000u, "P_VertDir", true}, {0x100000u, "P_MoveWithAnyDirection", true}, {0x200000u, "P_Blur", true}, {0x400000u, "P_RandZSpeed", true}, {0x800000u, "P_DblLight", true}, {0x1000000u, "P_OnePhase", true}, {0x2000000u, "P_NotChangeLinkerCoor", true}, {0x2000000u, "GROUND_VARIANT", false}, {0x4000000u, "P_RadialDamage", true}, {0x4000000u, "DAMAGE_FALLOFF", false}, {0x8000000u, "P_SelfMoving", true}, {0x10000000u, "P_Bounce", true}, {0x20000000u, "P_HardwareDirect", true}, {0x40000000u, "P_Ground", true}, {0x40000000u, "P_MappedBuild", false}, {0x80000000u, "P_NotDamageForFriend", true}, {0x80000000u, "SPARE_OWN_ARMY", false}};
const BitName WEAPON_FLAGS[] = {{0x1u, "P_AnyDirFire", true}, {0x2u, "P_FrontEye", true}, {0x4u, "P_DirectHead", true}, {0x8u, "P_RandomTarget", true}, {0x10u, "P_InTurn", true}, {0x20u, "P_SelfDirecting", true}, {0x40u, "P_Moved", true}, {0x40u, "PUSHABLE", false}, {0x80u, "P_AttackAnyArmy", true}, {0x100u, "P_Thrower", true}, {0x200u, "P_Pusher", true}, {0x400u, "P_NotBreakAnimation", true}, {0x800u, "P_HomoRotate", true}, {0x1000u, "P_MoveWithAnyDirection", true}, {0x2000u, "P_HaveHeadToFlagman", true}, {0x4000u, "P_HpToDirection", true}, {0x8000u, "P_NotStopInAttack", true}, {0x10000u, "P_ImmediateFireToDirection", true}, {0x20000u, "P_Crusher", true}};
const BitName BEHAVES[] = {{0x1u, "beh_aggressive", true}, {0x1u, "AGGRESSIVE", false}, {0x2u, "beh_active", true}, {0x2u, "ACTIVE", false}, {0x4u, "beh_careful", true}, {0x4u, "CAREFUL", false}, {0x8u, "BEH_HAUNT", true}, {0x8u, "HAUNT", false}, {0x8u, "beh_random_move", false}, {0x10u, "BEH_BIGFIRE", true}, {0x10u, "BIGFIRE", false}};
const BitName CAR_ROLES[] = {{0x1u, "ammo", true}, {0x2u, "repair", true}};
const BitName BARS[] = {{0x1u, "always", true}, {0x2u, "cursor", true}, {0x4u, "never", true}};
// A column: its kind (i int, h int in hex, f float, c class, b raw bytes in hex, t text, p byte, u o w e r d a set of
// bits: BIT_SETS) and where it is in the record (objects: in the part after the name, -1 the name, -2 the picture,
// -3 OWN_FIELD: not in the record, OpenLocoland's own value kept beside it in Object::own;
// animations: the block of 17; weapons: in the record; sounds: the file's number).
struct Column {
    const char* name;
    char kind;
    int offset;
    int size;
};
constexpr int OWN_FIELD = -3;
// RESTool's names of the same single fields, taken in a mod table's header (and as a JSON key) in their place.
struct ColumnAlias {
    const char* table;
    const char* restool;
    const char* ours;
};
const ColumnAlias COLUMN_ALIASES[] = {{"objects", "NVid", "nvid"}, {"objects", "Name", "name"}, {"objects", "SpriteType", "spriteType"}, {"objects", "SpriteClass", "spriteClass"}, {"objects", "Property", "flags"}, {"objects", "MoveMask", "moveMask"}, {"objects", "MaxHP", "maxHp"}, {"objects", "MaxSpeed", "speed"}, {"objects", "MaxZSpeed", "speedZ"}, {"objects", "RotationPeriod", "rotateTime"}, {"objects", "NWeapon", "weaponIndex"}, {"objects", "DeathRange", "damageRadius"}, {"objects", "DeathDamage", "damage"}, {"objects", "LinkVid", "linkNvid"}, {"objects", "TopZ", "altitude"}, {"objects", "NoDir", "nDir"}, {"objects", "VidName", "imageFile"}, {"animations", "NVid", "nvid"}, {"animations", "NoFrame", "frames"}, {"animations", "SFX", "sfx"}, {"animations", "ChildX", "childForward"}, {"animations", "ChildY", "childSide"}, {"animations", "ChildZ", "childZ"}, {"animations", "ChildVid", "childNvid"}, {"animations", "NoChild", "childCount"}, {"weapons", "SpriteType", "kind"}, {"weapons", "Property", "flags"}, {"weapons", "Length", "length"}, {"weapons", "Weight", "mass"}, {"weapons", "Power", "power"}, {"weapons", "DetectRange", "detectRange"}, {"weapons", "BattleRange", "battleRange"}, {"weapons", "WeaponAim", "aim"}, {"weapons", "ReloadTime", "reloadTime"}, {"weapons", "BuildTime", "buildTime"}, {"weapons", "DefaultArmy", "army"}, {"weapons", "DefaultBehave", "behave"}};
const Column OBJECT_COLUMNS[] = {{"name", 't', -1, 0}, {"spriteType", 'u', 0, 4}, {"spriteClass", 'c', 4, 4}, {"flags", 'o', 8, 4}, {"moveMask", 'h', 12, 4}, {"sizeX", 'f', 16, 4}, {"sizeY", 'f', 20, 4}, {"sizeZ", 'f', 24, 4}, {"maxHp", 'i', 28, 4}, {"speed", 'f', 32, 4}, {"speedZ", 'f', 36, 4}, {"acceleration", 'f', 40, 4}, {"deceleration", 'f', 44, 4}, {"rotateTime", 'f', 48, 4}, {"weaponIndex", 'i', 52, 4}, {"damageRadius", 'f', 56, 4}, {"damage", 'i', 60, 4}, {"linkOffsetX", 'f', 64, 4}, {"linkOffsetY", 'f', 68, 4}, {"linkOffsetZ", 'f', 72, 4}, {"linkNvid", 'i', 76, 4}, {"altitude", 'f', 80, 4}, {"unknown_54", 'b', 84, 28}, {"nDir", 'i', 112, 4}, {"gammaR", 'i', 592, 4}, {"gammaG", 'i', 596, 4}, {"gammaB", 'i', 600, 4}, {"gammaA", 'i', 604, 4}, {"scaleX", 'f', 608, 4}, {"scaleY", 'f', 612, 4}, {"scaleZ", 'f', 616, 4}, {"imageFile", 't', -2, 0}, {"syncWithParent", 'i', -3, 4}, {"price", 'i', -3, 4}, {"carRole", 'r', -3, 4}, {"countsAs", 'i', -3, 4}, {"nextGun", 'i', -3, 4}, {"gunAhead", 'f', -3, 4}, {"gunRight", 'f', -3, 4}, {"gunUp", 'f', -3, 4}, {"gunFacing", 'f', -3, 4}, {"gunArc", 'f', -3, 4}, {"shotsPerShell", 'i', -3, 4}, {"ramHoldFire", 'i', -3, 4}, {"freeShots", 'i', -3, 4}, {"nightLight", 'i', -3, 4}, {"damagedPicture", 'i', -3, 4}, {"spreadFire", 'i', -3, 4}, {"damageVs", 'm', -3, 0}, {"minTargetHeight", 'f', -3, 4}, {"colour", 'g', -3, 0}, {"bars", 'd', -3, 4}};
const Column ANIM_COLUMNS[] = {{"frames", 'i', 0, 4}, {"sfx", 'i', 1, 4}, {"childForward", 'f', 2, 4}, {"childSide", 'f', 3, 4}, {"childZ", 'f', 4, 4}, {"childNvid", 'i', 5, 4}, {"childCount", 'i', 6, 4}};
const Column WEAPON_COLUMNS[] = {{"kind", 'u', 0, 4}, {"flags", 'w', 4, 4}, {"length", 'f', 8, 4}, {"mass", 'f', 12, 4}, {"power", 'f', 16, 4}, {"detectRange", 'f', 20, 4}, {"battleRange", 'f', 24, 4}, {"aim", 'f', 28, 4}, {"reloadTime", 'i', 32, 4}, {"buildTime", 'i', 36, 4}, {"lifeTime", 'i', 40, 4}, {"ammo", 'i', 44, 4}, {"army", 'i', 48, 4}, {"behave", 'e', 52, 4}, {"iconFrame", 'i', 56, 4}, {"priority", 'i', 60, 4}, {"unknown_40", 'f', 64, 4}};
const Column SOUND_COLUMNS[] = {{"param", 'p', 0, 1}, {"file1", 't', 0, 0}, {"file2", 't', 1, 0}, {"file3", 't', 2, 0}, {"file4", 't', 3, 0}, {"file5", 't', 4, 0}, {"file6", 't', 5, 0}, {"file7", 't', 6, 0}, {"file8", 't', 7, 0}};
const Column CONSTANT_COLUMNS[] = {{"value", 'i', 0, 4}};
// A field that names a thing: the table it names, and the suffix of a thing written in place there (<owner>.link).
struct Reference {
    const char* table;
    const char* column;
    const char* names;
    const char* in_place;
};
const Reference REFERENCES[] = {{"objects", "weaponIndex", "weapons", "weapon"}, {"objects", "linkNvid", "objects", "link"}, {"objects", "nextGun", "objects", "gun"}, {"objects", "damagedPicture", "objects", "damaged"}, {"animations", "sfx", "sounds", "sfx"}, {"animations", "childNvid", "objects", "child"}};
// The ready colours a type's colour (kind g) may name, in the order of their numbers from 1; a level's reach.
const char* const COLOURS[] = {"dark stone", "ash", "sand", "rust", "moss"};
constexpr int COLOUR_LEVEL = 127;
// An object type's switches: a JSON file's true and false are taken as 1 and 0.
const char* const SWITCHES[] = {"syncWithParent", "ramHoldFire", "freeShots", "nightLight", "spreadFire"};

}  // namespace mods_merge
