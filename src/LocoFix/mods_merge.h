// The player's mods applied to objects.res (docs/dev/mods.md): the rule of tools/res_tool.py's `mods`
// command, in C++ for LocoFix (mods.cpp) and for tools/test_mods.cpp, which checks the two give the same
// bytes and the same report. Nothing of the game here - only the file's layout - so the test builds it
// alone.
//
// A mod is a folder of <game>\mods with a mod.ini (or of maps\<map>\mods, a mod the map brings along:
// mod_sources); its objects.tsv, animations.tsv, weapons.tsv,
// sounds.tsv and constants.tsv (UTF-8, res_tool's columns, only the rows and columns it changes) are
// applied in that order (with what RESTool's OBJ.ini, WEAP.ini, SFX.ini and CNST.ini give them, after each table's
// .tsv: read_restool), the mods in the order of their folders' names, each after the mods its requires=
// names. A mod names what it adds (an object type, a weapon, a sound) and the merge numbers it: new object
// types get free numbers of POOL_FIRST..POOL_LAST, kept from one merge to the next in numbers.tsv, new
// weapons and sounds the next indices; a cell that refers to one takes a number (the game's), a name (the
// mod's own) or mod:name (a required mod's). imageFile and the sounds' files name a file of the mod's own
// folder when it has one there. A value another mod set differently is a conflict (unless that mod is in this one's
// requires=) - new things never are -;
// the later mod is not applied at all, nor is a mod with an error, nor a mod that needs one of those; the
// report says which and why.
#pragma once

#include <windows.h>

#include "vid_sizes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mods_merge {

constexpr int POOL_FIRST = 1300, POOL_LAST = 2047;   // the numbers new object types get (World.vids ends at 0x7ff); as mods.h, res_tool.py
constexpr size_t OBJ_FIXED = 0x26c, OBJ_ANIMS = 0x74;
constexpr int SOUND_FILES = 8;

const char* const ANIMATIONS[17] = {"STAND", "STOP_MOVE", "GO", "START_MOVE", "L_ROTATE", "R_ROTATE", "OPEN", "CLOSE", "FIGHT",
                                    "SALUT", "STAND_OPEN", "LOAD", "UNLOAD", "WOUND", "BIRTH", "DEATH", "DEATH2"};
// The names a column of engine values takes - res_tool.py's CLASS_NAMES, SPRITE_TYPES, OBJECT_FLAGS, WEAPON_FLAGS and
// BEHAVES, entry for entry (docs/MODDING-constants.md: where each comes from). A value has several spellings, read in
// small or capital letters; `written` marks the one res_tool writes, which the errors list.
struct ClassName {
    int value;
    const char* name;
    bool written;
};
const ClassName CLASSES[] = {{0, "B_Terrain", true}, {0, "TERRAIN", false}, {1, "B_Object", true}, {1, "OBJECT", false},
                           {2, "B_Unit", true}, {2, "UNIT", false}, {2, "B_Monster", false}, {3, "B_Building", true},
                           {3, "BUILDING", false}, {4, "B_Plane", true}, {4, "AVIA", false}, {4, "B_AVIA", false}, {5, "B_Cannon", true},
                           {5, "CANNON", false}, {6, "B_Primitive", true}, {6, "PRIMITIVE", false}, {7, "B_Man", true},
                           {8, "B_BuildedTerrain", true}, {9, "B_Sprite", true}, {9, "SPRITE", false}, {10, "B_Frame", true},
                           {10, "FRAME", false}, {12, "B_Linker", true}, {12, "LINKER", false}, {19, "B_Text", true}, {19, "TEXT", false},
                           {20, "B_CivRobot", true}, {20, "CIV_ROBOT", false}, {20, "B_CIV_ROBOT", false}, {21, "B_Engine", true},
                           {21, "ENGINE", false}, {22, "B_Rail", true}, {22, "RAIL", false}, {23, "B_Region", true},
                           {23, "REGION", false}, {24, "B_Depo", true}, {24, "DEPO", false}, {25, "B_Creature", true},
                           {25, "CREATURE", false}, {26, "B_Balloon", true}, {26, "BALLOON", false}, {27, "B_BigMissile", true},
                           {27, "MISSILE", false}, {27, "B_MISSILE", false}};
// Columns that are sets of bits: names joined by | (U_Unit|U_Avia), a bit with no name a hex number among them
// (U_Unit|0x100), a number alone as it is.
struct BitName {
    uint32_t bit;
    const char* name;
    bool written;
};
const BitName SPRITE_TYPES[] = {{0x1u, "U_Terrain", true}, {0x1u, "TERRAIN", false}, {0x2u, "U_Object", true}, {0x2u, "OBJECT", false},
                              {0x4u, "U_Unit", true}, {0x4u, "UNIT", false}, {0x4u, "U_Monster", false}, {0x8u, "U_Avia", true},
                              {0x8u, "AVIA", false}, {0x10u, "U_Menu", true}, {0x10u, "MENU", false}, {0x20u, "U_RailWay", true},
                              {0x20u, "RAILWAY", false}, {0x40u, "U_Region", true}, {0x40u, "REGION", false}, {0x80u, "U_TACTIC", true},
                              {0x80u, "TACTIC", false}, {0x200u, "U_Cannon", true}, {0x200u, "CANNON", false}, {0x400u, "U_Sprite", true},
                              {0x400u, "SPRITE", false}};
const BitName OBJECT_FLAGS[] = {{0x1u, "P_RandBirth", true}, {0x2u, "P_Gravity", true}, {0x4u, "P_Gravity2", true},
                              {0x8u, "P_BuildSizeToGridZ", true}, {0x8u, "RAISES_GROUND", false}, {0x10u, "P_Track", true},
                              {0x20u, "P_BuildVidZToGridZ", true}, {0x40u, "P_Map", true}, {0x40u, "IN_GRID", false},
                              {0x40u, "P_Hash", false}, {0x80u, "P_BirthAsSmoke", true}, {0x100u, "P_Noise", true},
                              {0x100u, "SCATTER", false}, {0x200u, "P_ZeroZ", true}, {0x200u, "ON_GROUND", false},
                              {0x400u, "P_RandSpeed", true}, {0x400u, "HIDE", false}, {0x800u, "P_Gamma", true},
                              {0x800u, "OWN_COLOURS", false}, {0x1000u, "P_Wind", true}, {0x1000u, "WIND", false},
                              {0x2000u, "P_SkipMapEd", true}, {0x4000u, "P_Crush", true}, {0x4000u, "RUN_OVER", false},
                              {0x8000u, "P_AlwaysTop", true}, {0x8000u, "ON_TOP", false}, {0x10000u, "P_Wave", true},
                              {0x10000u, "BOBBING", false}, {0x20000u, "P_InvisibleForEnemy", true}, {0x20000u, "OWN_ARMY_ONLY", false},
                              {0x40000u, "P_CreateChildEnd", true}, {0x80000u, "P_VertDir", true},
                              {0x100000u, "P_MoveWithAnyDirection", true}, {0x200000u, "P_Blur", true}, {0x400000u, "P_RandZSpeed", true},
                              {0x800000u, "P_DblLight", true}, {0x1000000u, "P_OnePhase", true}, {0x2000000u, "P_NotChangeLinkerCoor", true},
                              {0x2000000u, "GROUND_VARIANT", false}, {0x4000000u, "P_RadialDamage", true},
                              {0x4000000u, "DAMAGE_FALLOFF", false}, {0x8000000u, "P_SelfMoving", true}, {0x10000000u, "P_Bounce", true},
                              {0x20000000u, "P_HardwareDirect", true}, {0x40000000u, "P_Ground", true},
                              {0x40000000u, "P_MappedBuild", false}, {0x80000000u, "P_NotDamageForFriend", true},
                              {0x80000000u, "SPARE_OWN_ARMY", false}};
const BitName WEAPON_FLAGS[] = {{0x1u, "P_AnyDirFire", true}, {0x2u, "P_FrontEye", true}, {0x4u, "P_DirectHead", true},
                              {0x8u, "P_RandomTarget", true}, {0x10u, "P_InTurn", true}, {0x20u, "P_SelfDirecting", true},
                              {0x40u, "P_Moved", true}, {0x40u, "PUSHABLE", false}, {0x80u, "P_AttackAnyArmy", true},
                              {0x100u, "P_Thrower", true}, {0x200u, "P_Pusher", true}, {0x400u, "P_NotBreakAnimation", true},
                              {0x800u, "P_HomoRotate", true}, {0x1000u, "P_MoveWithAnyDirection", true},
                              {0x2000u, "P_HaveHeadToFlagman", true}, {0x4000u, "P_HpToDirection", true},
                              {0x8000u, "P_NotStopInAttack", true}, {0x10000u, "P_ImmediateFireToDirection", true},
                              {0x20000u, "P_Crusher", true}};
const BitName BEHAVES[] = {{0x1u, "beh_aggressive", true}, {0x1u, "AGGRESSIVE", false}, {0x2u, "beh_active", true},
                         {0x2u, "ACTIVE", false}, {0x4u, "beh_careful", true}, {0x4u, "CAREFUL", false}, {0x8u, "BEH_HAUNT", true},
                         {0x8u, "HAUNT", false}, {0x8u, "beh_random_move", false}, {0x10u, "BEH_BIGFIRE", true},
                         {0x10u, "BIGFIRE", false}};
struct BitSet {
    char kind;
    const BitName* names;
    size_t count;
    const char* what;
};
const BitSet BIT_SETS[] = {{'u', SPRITE_TYPES, sizeof SPRITE_TYPES / sizeof *SPRITE_TYPES, "a sprite type"},
                           {'o', OBJECT_FLAGS, sizeof OBJECT_FLAGS / sizeof *OBJECT_FLAGS, "a flag"},
                           {'w', WEAPON_FLAGS, sizeof WEAPON_FLAGS / sizeof *WEAPON_FLAGS, "a flag"},
                           {'e', BEHAVES, sizeof BEHAVES / sizeof *BEHAVES, "a behaviour"}};
inline const BitSet* bit_set(char kind) {
    for (const BitSet& b : BIT_SETS)
        if (b.kind == kind) return &b;
    return nullptr;
}

// A column: its kind (i int, h int in hex, f float, c class, b raw bytes in hex, t text, p byte, a animation,
// u o w e a set of bits: BIT_SETS)
// and where it is in the record (objects: in the part after the name; weapons: in the record).
struct Column {
    const char* name;
    char kind;
    int offset;
    int size;
};
// res_tool.py's COLUMN_ALIASES: RESTool's names of the same fields, taken in a mod table's header in their place.
struct ColumnAlias {
    const char* table;
    const char* restool;
    const char* ours;
};
const ColumnAlias COLUMN_ALIASES[] = {{"objects", "NVid", "nvid"}, {"objects", "Name", "name"}, {"objects", "SpriteType", "spriteType"},
                                      {"objects", "SpriteClass", "spriteClass"}, {"objects", "Property", "flags"},
                                      {"objects", "MoveMask", "moveMask"}, {"objects", "MaxHP", "maxHp"}, {"objects", "MaxSpeed", "speed"},
                                      {"objects", "MaxZSpeed", "speedZ"}, {"objects", "RotationPeriod", "rotateTime"},
                                      {"objects", "NWeapon", "weaponIndex"}, {"objects", "DeathRange", "damageRadius"},
                                      {"objects", "DeathDamage", "damage"}, {"objects", "LinkVid", "linkNvid"}, {"objects", "TopZ", "altitude"},
                                      {"objects", "NoDir", "nDir"}, {"objects", "VidName", "imageFile"}, {"animations", "NVid", "nvid"},
                                      {"animations", "NoFrame", "frames"}, {"animations", "SFX", "sfx"}, {"animations", "ChildX", "childForward"},
                                      {"animations", "ChildY", "childSide"}, {"animations", "ChildZ", "childZ"},
                                      {"animations", "ChildVid", "childNvid"}, {"animations", "NoChild", "childCount"},
                                      {"weapons", "SpriteType", "kind"}, {"weapons", "Property", "flags"}, {"weapons", "Length", "length"},
                                      {"weapons", "Weight", "mass"}, {"weapons", "Power", "power"}, {"weapons", "DetectRange", "detectRange"},
                                      {"weapons", "BattleRange", "battleRange"}, {"weapons", "WeaponAim", "aim"},
                                      {"weapons", "ReloadTime", "reloadTime"}, {"weapons", "BuildTime", "buildTime"},
                                      {"weapons", "DefaultArmy", "army"}, {"weapons", "DefaultBehave", "behave"}};

const Column OBJECT_COLUMNS[] = {
    {"spriteType", 'u', 0x00, 4},  {"spriteClass", 'c', 0x04, 4}, {"flags", 'o', 0x08, 4},        {"moveMask", 'h', 0x0c, 4},
    {"sizeX", 'f', 0x10, 4},       {"sizeY", 'f', 0x14, 4},       {"sizeZ", 'f', 0x18, 4},        {"maxHp", 'i', 0x1c, 4},
    {"speed", 'f', 0x20, 4},       {"speedZ", 'f', 0x24, 4},      {"acceleration", 'f', 0x28, 4}, {"deceleration", 'f', 0x2c, 4},
    {"rotateTime", 'f', 0x30, 4},  {"weaponIndex", 'i', 0x34, 4}, {"damageRadius", 'f', 0x38, 4}, {"damage", 'i', 0x3c, 4},
    {"linkOffsetX", 'f', 0x40, 4}, {"linkOffsetY", 'f', 0x44, 4}, {"linkOffsetZ", 'f', 0x48, 4},  {"linkNvid", 'i', 0x4c, 4},
    {"altitude", 'f', 0x50, 4},    {"unknown_54", 'b', 0x54, 28}, {"nDir", 'i', 0x70, 4},         {"gammaR", 'i', 0x250, 4},
    {"gammaG", 'i', 0x254, 4},     {"gammaB", 'i', 0x258, 4},     {"gammaA", 'i', 0x25c, 4},      {"scaleX", 'f', 0x260, 4},
    {"scaleY", 'f', 0x264, 4},     {"scaleZ", 'f', 0x268, 4},     {"name", 't', -1, 0},           {"imageFile", 't', -2, 0}};
const Column ANIM_COLUMNS[] = {{"frames", 'i', 0, 4},      {"sfx", 'i', 1, 4},        {"childForward", 'f', 2, 4}, {"childSide", 'f', 3, 4},
                               {"childZ", 'f', 4, 4},      {"childNvid", 'i', 5, 4},  {"childCount", 'i', 6, 4}};
const Column WEAPON_COLUMNS[] = {
    {"kind", 'u', 0x00, 4},        {"flags", 'w', 0x04, 4},     {"length", 'f', 0x08, 4},     {"mass", 'f', 0x0c, 4},
    {"power", 'f', 0x10, 4},       {"detectRange", 'f', 0x14, 4}, {"battleRange", 'f', 0x18, 4}, {"aim", 'f', 0x1c, 4},
    {"reloadTime", 'i', 0x20, 4},  {"buildTime", 'i', 0x24, 4}, {"lifeTime", 'i', 0x28, 4},   {"ammo", 'i', 0x2c, 4},
    {"army", 'i', 0x30, 4},        {"behave", 'e', 0x34, 4},    {"iconFrame", 'i', 0x38, 4},  {"priority", 'i', 0x3c, 4},
    {"unknown_40", 'f', 0x40, 4}};
const Column SOUND_COLUMNS[] = {{"param", 'p', 0, 1},  {"file1", 't', 0, 0}, {"file2", 't', 1, 0}, {"file3", 't', 2, 0}, {"file4", 't', 3, 0},
                                {"file5", 't', 4, 0},  {"file6", 't', 5, 0}, {"file7", 't', 6, 0}, {"file8", 't', 7, 0}};
const Column CONSTANT_COLUMNS[] = {{"value", 'i', 0, 4}};

struct Object {
    int32_t nvid = 0;
    std::string name;    // CP1251
    std::string fixed;   // OBJ_FIXED bytes after the name
    std::string image;   // CP1251
};
struct Sound {
    uint8_t param = 0;
    std::string files[SOUND_FILES];
};
struct Res {
    std::vector<Object> objects;
    std::string constants;
    std::vector<std::string> weapons;   // 0x44 bytes each
    std::vector<Sound> sounds;
};

struct Failure {   // an error in a mod, or a conflict with another one (`other`)
    std::string text;
    std::string other;
};

// ---- the file ----

inline uint32_t u32(const std::string& s, size_t o) {
    uint32_t v;
    std::memcpy(&v, s.data() + o, 4);
    return v;
}
inline void put32(std::string& s, size_t o, uint32_t v) { std::memcpy(&s[o], &v, 4); }
inline std::string le32(uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); }

// objects.res's tables; false (and `why`) when it is not the file res_tool knows.
inline bool read_res(const std::string& data, Res& res, std::string& why) {
    const char* const ids[] = {"OBJ ", "CNST", "WEAP", "SFX "};
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "DATA") != 0) {
        why = "not a RES file of type DATA";
        return false;
    }
    std::vector<std::vector<std::string>> chunks;
    size_t o = 12;
    while (o < data.size()) {
        if (o + 20 > data.size() || chunks.size() >= 4 || data.compare(o, 4, ids[chunks.size()]) != 0) {
            why = "unexpected chunks - a different version of objects.res?";
            return false;
        }
        const uint32_t size = u32(data, o + 4), flags = u32(data, o + 8), extra = u32(data, o + 12), count = u32(data, o + 16);
        const size_t end = o + 8 + size;
        if (flags != 0x80000000u || extra != 0 || end > data.size()) {
            why = "unexpected chunks - a different version of objects.res?";
            return false;
        }
        std::vector<std::string> records;
        size_t r = o + 20;
        for (uint32_t i = 0; i < count; ++i) {
            if (r + 4 > end || r + 4 + u32(data, r) > end) {
                why = "records do not fill a chunk";
                return false;
            }
            const uint32_t n = u32(data, r);
            records.push_back(data.substr(r + 4, n));
            r += 4 + n;
        }
        if (r != end) {
            why = "records do not fill a chunk";
            return false;
        }
        chunks.push_back(records);
        o = end + (size & 1);
    }
    if (chunks.size() != 4 || chunks[1].size() != 1) {
        why = "unexpected chunks - a different version of objects.res?";
        return false;
    }
    for (const std::string& rec : chunks[0]) {
        Object ob;
        if (rec.size() < 4) {
            why = "a short object record";
            return false;
        }
        ob.nvid = static_cast<int32_t>(u32(rec, 0));
        const size_t name_end = rec.find('\0', 4);
        if (name_end == std::string::npos || name_end + 1 + OBJ_FIXED > rec.size()) {
            why = "a short object record";
            return false;
        }
        ob.name = rec.substr(4, name_end - 4);
        ob.fixed = rec.substr(name_end + 1, OBJ_FIXED);
        const size_t image_at = name_end + 1 + OBJ_FIXED, image_end = rec.find('\0', image_at);
        if (image_end == std::string::npos || image_end + 1 != rec.size()) {
            why = "object " + std::to_string(ob.nvid) + ": bytes after the image file";
            return false;
        }
        ob.image = rec.substr(image_at, image_end - image_at);
        res.objects.push_back(ob);
    }
    res.constants = chunks[1][0];
    for (const std::string& rec : chunks[2]) {
        if (rec.size() != 0x44) {
            why = "a weapon record of another size";
            return false;
        }
        res.weapons.push_back(rec);
    }
    for (const std::string& rec : chunks[3]) {
        Sound s;
        if (rec.empty()) {
            why = "an empty sound record";
            return false;
        }
        s.param = static_cast<uint8_t>(rec[0]);
        size_t p = 1;
        for (int i = 0; i < SOUND_FILES; ++i) {
            const size_t e = rec.find('\0', p);
            if (e == std::string::npos) {
                why = "a short sound record";
                return false;
            }
            s.files[i] = rec.substr(p, e - p);
            p = e + 1;
        }
        if (p != rec.size()) {
            why = "bytes after a sound's files";
            return false;
        }
        res.sounds.push_back(s);
    }
    return true;
}

// The file of the tables, as res_tool's write_chunks: chunks padded to an even size but the last, the size
// in the header counting them without the pad.
inline std::string write_res(const Res& res) {
    std::vector<std::vector<std::string>> chunks(4);
    for (const Object& ob : res.objects)
        chunks[0].push_back(le32(static_cast<uint32_t>(ob.nvid)) + ob.name + '\0' + ob.fixed + ob.image + '\0');
    chunks[1].push_back(res.constants);
    chunks[2] = res.weapons;
    for (const Sound& s : res.sounds) {
        std::string rec(1, static_cast<char>(s.param));
        for (const std::string& f : s.files) rec += f + '\0';
        chunks[3].push_back(rec);
    }
    const char* const ids[] = {"OBJ ", "CNST", "WEAP", "SFX "};
    std::string body;
    uint32_t unpadded = 4;
    for (int i = 0; i < 4; ++i) {
        std::string payload = le32(0x80000000u) + le32(0) + le32(static_cast<uint32_t>(chunks[i].size()));
        for (const std::string& r : chunks[i]) payload += le32(static_cast<uint32_t>(r.size())) + r;
        body += std::string(ids[i], 4) + le32(static_cast<uint32_t>(payload.size())) + payload;
        unpadded += 8 + static_cast<uint32_t>(payload.size());
        if ((payload.size() & 1) && i < 3) body += '\0';
    }
    return std::string("RES ") + le32(unpadded) + "DATA" + body;
}

// ---- values ----

inline std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n\v\f");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n\v\f") - a + 1);
}
inline std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// res_tool's parse_int: decimal or 0x hex, a minus in front; false when it is not one.
inline bool parse_int(const std::string& text, long long& out) {
    std::string t = lower(trim(text));
    bool neg = false;
    if (!t.empty() && t[0] == '-') {
        neg = true;
        t.erase(0, 1);
    }
    if (!t.empty() && t[0] == '+') t.erase(0, 1);
    int base = 10;
    if (t.size() > 2 && t[0] == '0' && t[1] == 'x') {
        base = 16;
        t.erase(0, 2);
    }
    if (t.empty()) return false;
    long long v = 0;
    for (char c : t) {
        int d = c >= '0' && c <= '9' ? c - '0' : base == 16 && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return false;
        v = v * base + d;
        if (v > 0x1ffffffffLL) v = 0x1ffffffffLL;   // too big anyway
    }
    out = neg ? -v : v;
    return true;
}

inline bool to_cp1251(const std::string& utf8, std::string& out) {
    if (utf8.empty()) {
        out.clear();
        return true;
    }
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return false;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &w[0], n);
    BOOL lossy = FALSE;
    const int m = WideCharToMultiByte(1251, WC_NO_BEST_FIT_CHARS, w.data(), n, nullptr, 0, nullptr, &lossy);
    if (m <= 0 || lossy) return false;
    out.assign(m, '\0');
    WideCharToMultiByte(1251, WC_NO_BEST_FIT_CHARS, w.data(), n, &out[0], m, nullptr, nullptr);
    return true;
}

// The bytes of a cell (`size` of them: 4, or 28 for kind b, 1 for p; any for t); false and `why` when the
// text is not a value of that kind.
inline bool cell_bytes(char kind, int size, const std::string& text, std::string& out, std::string& why) {
    long long v = 0;
    switch (kind) {
    case 't':
        if (!to_cp1251(text, out)) {
            why = "a letter the game's code page (1251) does not have";
            return false;
        }
        return true;
    case 'p':
        if (!parse_int(text, v)) {
            why = "not a number";
            return false;
        }
        if (v < 0 || v > 255) {
            why = "is a byte, 0-255";
            return false;
        }
        out.assign(1, static_cast<char>(v));
        return true;
    case 'b': {
        std::string hex;
        for (char c : text)
            if (c != ' ') hex += c;
        out.clear();
        if (hex.empty()) {
            out.assign(size, '\0');
            return true;
        }
        if (hex.size() % 2) {
            why = "not hex bytes";
            return false;
        }
        for (size_t i = 0; i < hex.size(); i += 2) {
            long long b = 0;
            if (!parse_int("0x" + hex.substr(i, 2), b)) {
                why = "not hex bytes";
                return false;
            }
            out += static_cast<char>(b);
        }
        if (static_cast<int>(out.size()) != size) {
            why = "needs " + std::to_string(size) + " bytes in hex";
            return false;
        }
        return true;
    }
    case 'f': {
        const std::string t = trim(text);
        if (lower(t).compare(0, 2, "0x") == 0) {
            if (!parse_int(t, v) || v < -0x80000000LL || v > 0xffffffffLL) {
                why = "not a number";
                return false;
            }
            out = le32(static_cast<uint32_t>(v));
            return true;
        }
        char* end = nullptr;
        const double d = t.empty() ? 0 : std::strtod(t.c_str(), &end);
        if (t.empty() || *end) {
            why = "not a number";
            return false;
        }
        if (std::isfinite(d) && std::fabs(d) > 3.4028235677973366e38) {
            why = "too big for a float";
            return false;
        }
        const float f = static_cast<float>(d);
        out.assign(reinterpret_cast<const char*>(&f), 4);
        return true;
    }
    case 'c': {
        const std::string t = upper(trim(text));
        bool named = false;
        for (const ClassName& c : CLASSES)
            if (t == upper(c.name)) {
                v = c.value;
                named = true;
            }
        if (!named && !parse_int(text, v)) {
            why = "not a class (";
            bool first = true;
            for (const ClassName& c : CLASSES)
                if (c.written) {
                    why += std::string(first ? "" : ", ") + c.name;
                    first = false;
                }
            why += ") nor a number";
            return false;
        }
        break;
    }
    case 'u':
    case 'o':
    case 'w':
    case 'e': {
        const BitSet& set = *bit_set(kind);
        if (parse_int(trim(text), v)) break;   // a number alone, as it is
        std::vector<std::string> parts;
        for (size_t a = 0;;) {
            const size_t bar = text.find_first_of("|+", a);   // RESTool joins with +
            parts.push_back(text.substr(a, bar == std::string::npos ? std::string::npos : bar - a));
            if (bar == std::string::npos) break;
            a = bar + 1;
        }
        unsigned long long bits = 0;
        bool alone = false;
        for (const std::string& part : parts) {
            const std::string p = trim(part);
            const std::string u = upper(p);
            bool named = false;
            for (size_t i = 0; i < set.count; ++i)
                if (u == upper(set.names[i].name)) {
                    bits |= set.names[i].bit;
                    named = true;
                }
            if (named) continue;
            long long n = 0;
            if (!parse_int(p, n)) {
                why = "'" + p + "' is not " + set.what + " (";
                bool first = true;
                for (size_t i = 0; i < set.count; ++i)
                    if (set.names[i].written) {
                        why += std::string(first ? "" : ", ") + set.names[i].name;
                        first = false;
                    }
                why += ") nor a number";
                return false;
            }
            if (parts.size() == 1) {
                v = n;
                alone = true;
                break;
            }
            if (n < -0x80000000LL || n > 0xffffffffLL) {
                why = "does not fit in 32 bits";
                return false;
            }
            bits |= static_cast<uint32_t>(n);
        }
        if (!alone) v = static_cast<long long>(bits);
        break;
    }
    default:
        if (!parse_int(text, v)) {
            why = "not a number";
            return false;
        }
    }
    if (v < -0x80000000LL || v > 0xffffffffLL) {
        why = "does not fit in 32 bits";
        return false;
    }
    out = le32(static_cast<uint32_t>(v));
    return true;
}

// res_tool's anim_index: an ANI_ name (with or without ANI_) or 0-16.
inline bool anim_index(const std::string& text, int& out) {
    std::string t = upper(trim(text));
    if (t.compare(0, 4, "ANI_") == 0) t.erase(0, 4);
    for (int i = 0; i < 17; ++i)
        if (t == ANIMATIONS[i]) {
            out = i;
            return true;
        }
    // export.lgc's other names of the same animations (res_tool's ANIMATION_ALIASES)
    static const struct { const char* name; int value; } aliases[] = {
        {"BUILD", 1}, {"HIT", 7}, {"LINK", 11}, {"LAZY", 12}, {"CLASH", 12}};
    for (const auto& a : aliases)
        if (t == a.name) {
            out = a.value;
            return true;
        }
    long long v;
    if (!parse_int(t, v) || t.find('x') != std::string::npos || v < 0 || v > 16) return false;
    out = static_cast<int>(v);
    return true;
}

// ---- files ----

inline bool read_file(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    out.clear();
    char buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) out.append(buffer, n);
    std::fclose(f);
    return true;
}
inline bool is_file(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// A TSV of res_tool: the header's columns, then (line number, cells) - comments (#) and blank lines skipped.
struct Tsv {
    std::vector<std::string> columns;
    std::vector<std::pair<int, std::vector<std::string>>> rows;
    // What one of RESTool's files gives a table (read_restool): the file's name, and for each row each cell's line and
    // field in that file (0 and "" for a cell the record does not give). Both empty for a .tsv.
    std::string file;
    std::vector<std::vector<std::pair<int, std::string>>> given;
};
inline bool read_tsv(const std::string& path, const std::string& shown, Tsv& tsv, std::string& why) {
    std::string text;
    if (!read_file(path, text)) {
        why = shown + ": cannot be read";
        return false;
    }
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    int number = 0;
    bool header = true;
    while (a <= text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        ++number;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (trim(line).empty() || line[0] == '#') {
            if (b == text.size()) break;
            continue;
        }
        std::vector<std::string> cells;
        size_t c = 0;
        for (;;) {
            const size_t t = line.find('\t', c);
            cells.push_back(line.substr(c, t == std::string::npos ? std::string::npos : t - c));
            if (t == std::string::npos) break;
            c = t + 1;
        }
        if (header) {
            tsv.columns = cells;
            header = false;
        } else {
            if (cells.size() > tsv.columns.size()) {
                why = shown + ":" + std::to_string(number) + ": " + std::to_string(cells.size()) + " cells, " +
                      std::to_string(tsv.columns.size()) + " columns";
                return false;
            }
            cells.resize(tsv.columns.size());
            tsv.rows.emplace_back(number, cells);
        }
        if (b == text.size()) break;
    }
    return true;
}

// The [mod] section of a mod.ini (UTF-8): keys in lower case.
inline std::map<std::string, std::string> read_mod_ini(const std::string& path) {
    std::map<std::string, std::string> out;
    std::string text, section;
    if (!read_file(path, text)) return out;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        const std::string line = trim(text.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            std::string s = line;
            while (!s.empty() && (s.front() == '[' || s.front() == ' ')) s.erase(0, 1);
            while (!s.empty() && (s.back() == ']' || s.back() == ' ')) s.pop_back();
            section = lower(s);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq != std::string::npos && section == "mod") out[lower(trim(line.substr(0, eq)))] = trim(line.substr(eq + 1));
    }
    return out;
}

// A mod folder's name: letters a-z, digits, - and _ (it goes into the game's file names).
inline bool good_folder_name(const std::string& n) {
    if (n.empty()) return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    return true;
}

// The subfolders of a folder, not those starting with . or _, by name (case ignored first).
inline std::vector<std::string> mod_folders_any(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string n = fd.cFileName;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !n.empty() && n[0] != '.' && n[0] != '_') out.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

// The mods of a mods folder: its subfolders with a mod.ini, not those starting with . or _, by name.
inline std::vector<std::string> mod_folders(const std::string& mods_dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((mods_dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string n = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.empty() || n[0] == '.' || n[0] == '_') continue;
        if (is_file(mods_dir + "\\" + n + "\\mod.ini")) out.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

// A mod to apply: its id (the folder's name), its folder, the folder as a game path (what a picture of its own is
// named by in objects.res: mods\<id>, maps\<map>\mods\<id>), and the map it came with ("" for one of mods\).
struct ModSource {
    std::string id, path, rel, map;
};

// mod.ini's version= as numbers: "1.10" -> {1, 10}; a part's leading digits, 0 without.
inline std::vector<long long> version_of(const std::string& v) {
    std::vector<long long> out;
    size_t a = 0;
    while (a <= v.size()) {
        size_t b = v.find('.', a);
        if (b == std::string::npos) b = v.size();
        long long n = 0;
        for (size_t i = a; i < b && i - a < 9 && std::isdigit(static_cast<unsigned char>(v[i])); ++i) n = n * 10 + (v[i] - '0');
        out.push_back(n);
        a = b + 1;
    }
    while (out.size() > 1 && out.back() == 0) out.pop_back();
    return out;
}

// The map folders of a maps folder, relative to it: every <map> that holds <map>.map, then the maps of the players'
// campaigns - custom_story\<campaign>\<map>, and <campaign>\<map> of a campaign at the old place (a folder with a
// campaign.ini; docs/dev/formats.md "Campaigns") - each holding <map>.map. In that order, each part by name.
inline std::vector<std::string> map_folders(const std::string& maps_dir) {
    std::vector<std::string> out, campaigns;
    for (const std::string& map : mod_folders_any(maps_dir)) {
        if (is_file(maps_dir + "\\" + map + "\\" + map + ".map")) {
            out.push_back(map);
        } else if (lower(map) == "custom_story") {
            for (const std::string& c : mod_folders_any(maps_dir + "\\" + map))
                if (is_file(maps_dir + "\\" + map + "\\" + c + "\\campaign.ini")) campaigns.push_back(map + "\\" + c);
        } else if (is_file(maps_dir + "\\" + map + "\\campaign.ini")) {
            campaigns.push_back(map);
        }
    }
    std::sort(campaigns.begin(), campaigns.end(), [](const std::string& a, const std::string& b) {
        const bool na = lower(a).compare(0, 13, "custom_story\\") == 0, nb = lower(b).compare(0, 13, "custom_story\\") == 0;
        return na != nb ? na : lower(a) != lower(b) ? lower(a) < lower(b) : a < b;
    });
    for (const std::string& c : campaigns)
        for (const std::string& map : mod_folders_any(maps_dir + "\\" + c))
            if (is_file(maps_dir + "\\" + c + "\\" + map + "\\" + map + ".map")) out.push_back(c + "\\" + map);
    return out;
}

// The mods to apply: those of `mods_dir` and those that maps bring along - maps_dir\<map>\mods\<id>\, the same layout,
// for every map folder of map_folders (none when maps_dir is empty; with mods_dir empty, only the maps'). One copy of each id: the newest version=,
// the one of mods\ when they are as new, else the first map's; `notes` says which copies were left and why. In the
// order of their ids, as mod_folders orders them.
inline std::vector<ModSource> mod_sources(const std::string& mods_dir, const std::string& maps_dir, std::vector<std::string>& notes) {
    std::vector<ModSource> all;
    if (!mods_dir.empty())   // none of the mods folder: only the maps' (the launcher's box Mods not ticked)
        for (const std::string& id : mod_folders(mods_dir)) all.push_back({id, mods_dir + "\\" + id, "mods\\" + id, ""});
    if (!maps_dir.empty())
        for (const std::string& map : map_folders(maps_dir))
            for (const std::string& id : mod_folders(maps_dir + "\\" + map + "\\mods"))
                all.push_back({id, maps_dir + "\\" + map + "\\mods\\" + id, "maps\\" + map + "\\mods\\" + id, map});
    std::vector<ModSource> out;
    for (const ModSource& m : all) {
        size_t k = 0;
        while (k < out.size() && lower(out[k].id) != lower(m.id)) ++k;
        if (k == out.size()) {
            out.push_back(m);
            continue;
        }
        const auto ini_a = read_mod_ini(out[k].path + "\\mod.ini"), ini_b = read_mod_ini(m.path + "\\mod.ini");
        const auto va = ini_a.find("version"), vb = ini_b.find("version");
        const std::string a = va != ini_a.end() ? trim(va->second) : "", b = vb != ini_b.end() ? trim(vb->second) : "";
        const auto where = [](const ModSource& s) { return s.map.empty() ? std::string("the one of mods\\") : "the one with the map " + s.map; };
        const auto copy = [](const ModSource& s) { return s.map.empty() ? std::string("its copy in mods\\") : "its copy with the map " + s.map; };
        const bool newer = version_of(b) > version_of(a);
        const ModSource& kept = newer ? m : out[k];
        const ModSource& left = newer ? out[k] : m;
        notes.push_back(kept.id + ": " + copy(left) + " is not used - " + where(kept) + " is" +
                        (a == b ? " (the same version" + (a.empty() ? std::string("") : " " + a) + ")"
                                : " (version " + (newer ? b : a) + ", that one " + (newer ? a : b) + ")"));
        if (newer) out[k] = m;
    }
    std::sort(out.begin(), out.end(), [](const ModSource& x, const ModSource& y) {
        const std::string lx = lower(x.id), ly = lower(y.id);
        return lx != ly ? lx < ly : x.id < y.id;
    });
    return out;
}

// ---- RESTool's text files ----
// RESTool, another modding tool for these files, writes objects.res as OBJ.ini, WEAP.ini, SFX.ini and CNST.ini in its
// "gen0" layout, which is Locoland's (code page 1251; a record's Field=value lines after a ;------------------------- line,
// in WEAP.ini and SFX.ini with the record's number after the dashes). A mod may hold those files instead of its tables,
// or beside them: read_restool turns them into rows of our tables, as res_tool.py's rt_records and rt_tables do, rule
// for rule (docs/dev/mods.md "RESTool's files").

struct RtField {
    const char* name;
    int count;                // its values: 1-4, or 17 (one per animation, in the animations' column)
    const char* columns[4];   // ours; none for ForMoveUpDownZ, LifeTime and Reserved, the parts of unknown_54
};
const RtField RT_OBJ[] = {{"NVid", 1, {"nvid"}}, {"Name", 1, {"name"}}, {"SpriteType", 1, {"spriteType"}},
                          {"SpriteClass", 1, {"spriteClass"}}, {"Property", 1, {"flags"}}, {"MoveMask", 1, {"moveMask"}},
                          {"SizeXYZ", 3, {"sizeX", "sizeY", "sizeZ"}}, {"MaxHP", 1, {"maxHp"}}, {"MaxSpeed", 1, {"speed"}},
                          {"MaxZSpeed", 1, {"speedZ"}}, {"Acceleration", 2, {"acceleration", "deceleration"}},
                          {"RotationPeriod", 1, {"rotateTime"}}, {"NWeapon", 1, {"weaponIndex"}}, {"DeathRange", 1, {"damageRadius"}},
                          {"DeathDamage", 1, {"damage"}}, {"LinkCoor", 3, {"linkOffsetX", "linkOffsetY", "linkOffsetZ"}},
                          {"LinkVid", 1, {"linkNvid"}}, {"TopZ", 1, {"altitude"}}, {"ForMoveUpDownZ", 2, {}}, {"LifeTime", 1, {}},
                          {"Reserved", 1, {}}, {"NoDir", 1, {"nDir"}}, {"NoFrame", 17, {"frames"}}, {"SFX", 17, {"sfx"}},
                          {"ChildX", 17, {"childForward"}}, {"ChildY", 17, {"childSide"}}, {"ChildZ", 17, {"childZ"}},
                          {"ChildVid", 17, {"childNvid"}}, {"NoChild", 17, {"childCount"}},
                          {"GammaRGBA", 4, {"gammaR", "gammaG", "gammaB", "gammaA"}}, {"ScaleXYZ", 3, {"scaleX", "scaleY", "scaleZ"}},
                          {"VidName", 1, {"imageFile"}}};
// unknown_54's parts: where in it, the kind, how many values
struct RtPart {
    const char* name;
    int at;
    char kind;
    int size;
    int count;
};
const RtPart RT_UNKNOWN_54[] = {{"ForMoveUpDownZ", 0, 'f', 4, 2}, {"LifeTime", 8, 'i', 4, 1}, {"Reserved", 12, 'b', 16, 1}};
// WEAP.ini's fields by PLACE: from MaxAmmo on, RESTool's names sit one place off for Locoland (docs/MODDING-constants.md),
// so its MaxAmmo is our lifeTime ... and its Period our unknown_40, a float RESTool shows as the whole number of its bits.
const RtField RT_WEAP[] = {{"SpriteType", 1, {"kind"}}, {"Property", 1, {"flags"}}, {"Length", 1, {"length"}}, {"Weight", 1, {"mass"}},
                           {"Power", 1, {"power"}}, {"DetectRange", 1, {"detectRange"}}, {"BattleRange", 1, {"battleRange"}},
                           {"WeaponAim", 1, {"aim"}}, {"ReloadTime", 1, {"reloadTime"}}, {"BuildTime", 1, {"buildTime"}},
                           {"MaxAmmo", 1, {"lifeTime"}}, {"Icon", 1, {"ammo"}}, {"DefaultArmy", 1, {"army"}},
                           {"DefaultBehave", 1, {"behave"}}, {"EnemyRating", 1, {"iconFrame"}}, {"DeadZone", 1, {"priority"}},
                           {"Period", 1, {"unknown_40"}}};
const char* const RT_CONSTANTS[] = {"MaxScrollSpeedX", "MaxScrollSpeedY", "Gravitation", "Gravitation2", "RepairSpeed", "AmmoReloadTime",
                                    "RailRepairSpeed", "MasterRepairSpeed", "PatrolRadius", "DepoMillisecondsInSecond", "DebugMode",
                                    "DepoAutoRepairTimeInSeconds", "MasterAutoRepairTimeInSeconds", "MouseTipsTime",
                                    "DepoAutoAddHpPerSecond", "MasterAutoAddHpPerSecond", "FortCannonsAutoAddHpPerSecond",
                                    "RepairSettingMineTime", "RepairDestroyingMineTime", "DirijbanAmmoReloadTime", "SelectUnitGamma",
                                    "AttackUnitGamma", "LightedUnitGamma", "NukeForBirth", "SafeClashSpeed", "MessageStartDelay"};
constexpr const char* RT_DASHES = ";-------------------------";

// A cp1251 text in UTF-8, as the tables' cells are.
inline std::string from_cp1251(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(1251, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, L'\0');
    MultiByteToWideChar(1251, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    const int m = WideCharToMultiByte(CP_UTF8, 0, w.data(), n, nullptr, 0, nullptr, nullptr);
    std::string out(m > 0 ? m : 0, '\0');
    if (m > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), n, &out[0], m, nullptr, nullptr);
    return out;
}

// The values of an array: the parts between spaces and tabs.
inline std::vector<std::string> rt_split(const std::string& text) {
    std::vector<std::string> out;
    std::string part;
    for (char ch : text) {
        if (std::strchr(" \t\r\n\v\f", ch) && ch) {
            if (!part.empty()) out.push_back(part);
            part.clear();
        } else {
            part += ch;
        }
    }
    if (!part.empty()) out.push_back(part);
    return out;
}

struct RtValue {
    std::string field;
    int line;
    std::string value;
};
struct RtRecord {
    int line;           // its ;------------------------- line
    std::string key;    // the text after the dashes
    std::vector<RtValue> values;
};

// The records of one of RESTool's files (res_tool.py's rt_records): blank lines, comments (;), the section line ([)
// and the layout's lines (const, DWORD ...) skipped, any other line a Field=value of a field of that file, once a
// record; CNST.ini one record of all its lines. Code page 1251, or UTF-8 after its BOM. False and `why` naming the
// file and the line.
inline bool rt_records(const std::string& file, const std::string& data, std::vector<RtRecord>& records, std::string& why) {
    std::string text;
    if (data.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        text = data.substr(3);
    } else {
        const size_t bad = data.find('\x98');
        if (bad != std::string::npos) {
            why = file + ":" + std::to_string(std::count(data.begin(), data.begin() + static_cast<long>(bad), '\n') + 1) +
                  ": a byte (0x98) that code page 1251 does not have";
            return false;
        }
        text = from_cp1251(data);
    }
    std::vector<std::string> fields;
    if (file == "OBJ.ini")
        for (const RtField& f : RT_OBJ) fields.push_back(f.name);
    else if (file == "WEAP.ini")
        for (const RtField& f : RT_WEAP) fields.push_back(f.name);
    else if (file == "SFX.ini")
        fields = {"Priority", "Wave"};
    else
        fields.assign(std::begin(RT_CONSTANTS), std::end(RT_CONSTANTS));
    const bool constants = file == "CNST.ini";
    bool current = false;
    int number = 0;
    for (size_t a = 0; a <= text.size();) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        ++number;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string t = trim(line);
        const std::string word = t.substr(0, t.find_first_of(" \t\r\n\v\f"));
        if (t.empty() || (t.compare(0, 2, ";-") == 0 && constants)) {
        } else if (t.compare(0, 2, ";-") == 0) {
            std::string key = t.substr(1);
            key.erase(0, key.find_first_not_of('-'));
            records.push_back({number, trim(key), {}});
            current = true;
        } else if (t[0] == ';' || t[0] == '[' || word == "const" || word == "DWORD" || word == "FLOAT" || word == "STRING" ||
                   word == "CHAR" || word == "BYTE") {
        } else {
            const size_t eq = line.find('=');
            if (eq == std::string::npos) {
                why = file + ":" + std::to_string(number) + ": not a Field=value line";
                return false;
            }
            const std::string field = trim(line.substr(0, eq));
            if (std::find(fields.begin(), fields.end(), field) == fields.end()) {
                why = file + ":" + std::to_string(number) + ": " + field + " is not a field of " + file;
                return false;
            }
            if (!current) {
                if (!constants) {
                    why = file + ":" + std::to_string(number) + ": " + field + "= before the first record's " + RT_DASHES + " line";
                    return false;
                }
                records.push_back({number, "", {}});
                current = true;
            }
            for (const RtValue& v : records.back().values)
                if (v.field == field) {
                    why = file + ":" + std::to_string(number) + ": " + field + " twice in one record";
                    return false;
                }
            records.back().values.push_back({field, number, line.substr(eq + 1)});
        }
        if (b == text.size()) break;
    }
    return true;
}

// A table's columns in res_tool.py's order (its COLUMNS), which a RESTool row's cells follow.
inline std::vector<std::string> rt_columns(const std::string& table) {
    std::vector<std::string> out;
    if (table == "objects") {
        out = {"nvid", "name"};
        for (const Column& c : OBJECT_COLUMNS)
            if (c.offset >= 0) out.push_back(c.name);
        out.push_back("imageFile");
    } else if (table == "animations") {
        out = {"nvid", "anim"};
        for (const Column& c : ANIM_COLUMNS) out.push_back(c.name);
    } else if (table == "weapons") {
        out = {"index"};
        for (const Column& c : WEAPON_COLUMNS) out.push_back(c.name);
    } else if (table == "sounds") {
        out = {"index"};
        for (const Column& c : SOUND_COLUMNS) out.push_back(c.name);
    } else {
        out = {"index", "value"};
    }
    return out;
}

// What RESTool's files in a mod's folder give our tables (res_tool.py's rt_tables): a table each, in the order OBJ.ini
// (objects, then animations), WEAP.ini, SFX.ini, CNST.ini - a row per record (and an animations row for each animation
// its 17-value fields give), the cells in our columns' text, `given` naming the line and field of each cell the record
// gives (an empty value gives none: it leaves the value as it is). False and `why` naming the file, line and field.
inline bool read_restool(const std::string& folder, std::vector<std::pair<std::string, Tsv>>& out, std::string& why) {
    const char* const files[][2] = {{"objects", "OBJ.ini"}, {"weapons", "WEAP.ini"}, {"sounds", "SFX.ini"}, {"constants", "CNST.ini"}};
    for (const auto& ft : files) {
        const std::string table = ft[0], file = ft[1], path = folder + "\\" + file;
        if (!is_file(path)) continue;
        std::string data;
        if (!read_file(path, data)) {
            why = file + ": cannot be read";
            return false;
        }
        std::vector<RtRecord> records;
        if (!rt_records(file, data, records, why)) return false;
        Tsv tsv, anims;
        tsv.file = anims.file = file;
        tsv.columns = rt_columns(table);
        anims.columns = rt_columns("animations");
        const auto col = [](const Tsv& t, const std::string& c) {
            return static_cast<size_t>(std::find(t.columns.begin(), t.columns.end(), c) - t.columns.begin());
        };
        const auto add_row = [](Tsv& t, int line) {
            t.rows.emplace_back(line, std::vector<std::string>(t.columns.size()));
            t.given.emplace_back(t.columns.size(), std::make_pair(0, std::string()));
        };
        const auto set = [&col](Tsv& t, const std::string& c, const std::string& text, int line, const std::string& field) {
            const size_t i = col(t, c);
            t.rows.back().second[i] = text;
            t.given.back()[i] = {line, field};
        };
        for (const RtRecord& r : records) {
            const auto got = [&r](const std::string& field) -> const RtValue* {
                for (const RtValue& v : r.values)
                    if (v.field == field) return &v;
                return nullptr;
            };
            if (table == "objects") {
                if (r.values.empty()) continue;
                const RtValue* nvid = got("NVid");
                if (!nvid) {
                    why = file + ":" + std::to_string(r.line) + ": a record without NVid=";
                    return false;
                }
                add_row(tsv, nvid->line);
                tsv.rows.back().second[col(tsv, "nvid")] = nvid->value;
                std::map<int, size_t> anim_rows;   // animation -> its row in `anims`
                for (const RtField& f : RT_OBJ) {
                    const RtValue* v = got(f.name);
                    if (!v || f.columns[0] == nullptr || std::string(f.name) == "NVid") continue;
                    if (f.count == 1) {
                        if (!v->value.empty()) set(tsv, f.columns[0], v->value, v->line, f.name);
                        continue;
                    }
                    const std::vector<std::string> parts = rt_split(v->value);
                    if (parts.empty()) continue;
                    if (static_cast<int>(parts.size()) != f.count) {
                        why = file + ":" + std::to_string(v->line) + ": " + f.name + " needs " + std::to_string(f.count) + " values, not " +
                              std::to_string(parts.size());
                        return false;
                    }
                    for (int i = 0; i < f.count; ++i) {
                        if (f.count != 17) {
                            set(tsv, f.columns[i], parts[i], v->line, f.name);
                            continue;
                        }
                        if (!anim_rows.count(i)) {
                            add_row(anims, nvid->line);
                            anims.rows.back().second[col(anims, "nvid")] = nvid->value;
                            anims.rows.back().second[col(anims, "anim")] = ANIMATIONS[i];
                            anim_rows[i] = anims.rows.size() - 1;
                        }
                        const size_t k = col(anims, f.columns[0]);
                        anims.rows[anim_rows[i]].second[k] = parts[i];
                        anims.given[anim_rows[i]][k] = {v->line, f.name};
                    }
                }
                // ForMoveUpDownZ, LifeTime and Reserved: unknown_54 when one of them is given, the parts not given 0
                std::string raw(28, '\0');
                const RtValue* first = nullptr;
                for (const RtPart& p : RT_UNKNOWN_54) {
                    const RtValue* v = got(p.name);
                    if (!v || trim(v->value).empty()) continue;
                    if (!first) first = v;
                    const std::vector<std::string> parts = p.kind == 'b' ? std::vector<std::string>{v->value} : rt_split(v->value);
                    if (static_cast<int>(parts.size()) != p.count) {
                        why = file + ":" + std::to_string(v->line) + ": " + p.name + " needs " + std::to_string(p.count) + " values, not " +
                              std::to_string(parts.size());
                        return false;
                    }
                    for (int i = 0; i < p.count; ++i) {
                        std::string bytes, bad;
                        if (!cell_bytes(p.kind, p.size, parts[i], bytes, bad)) {
                            why = file + ":" + std::to_string(v->line) + ": " + p.name + " '" + parts[i] + "': " + bad;
                            return false;
                        }
                        raw.replace(static_cast<size_t>(p.at + 4 * i), bytes.size(), bytes);
                    }
                }
                if (first) {
                    static const char* const hex = "0123456789abcdef";
                    std::string text;
                    for (char ch : raw) text += std::string(1, hex[(static_cast<unsigned char>(ch) >> 4) & 15]) + hex[ch & 15];
                    set(tsv, "unknown_54", text, first->line, first->field);
                }
                continue;
            }
            if (table == "constants") {
                for (const RtValue& v : r.values) {
                    if (v.value.empty()) continue;
                    const size_t i = static_cast<size_t>(std::find(std::begin(RT_CONSTANTS), std::end(RT_CONSTANTS), v.field) - std::begin(RT_CONSTANTS));
                    add_row(tsv, v.line);
                    tsv.rows.back().second[col(tsv, "index")] = std::to_string(i);
                    set(tsv, "value", v.value, v.line, v.field);
                }
                continue;
            }
            if (r.key.empty()) {
                why = file + ":" + std::to_string(r.line) + ": a record needs its " + (table == "weapons" ? "weapon" : "sound") +
                      "'s number or a name after the dashes";
                return false;
            }
            add_row(tsv, r.line);
            tsv.rows.back().second[col(tsv, "index")] = r.key;
            if (table == "weapons") {
                for (const RtField& f : RT_WEAP) {
                    const RtValue* v = got(f.name);
                    if (!v || v->value.empty()) continue;
                    std::string text = v->value;
                    if (std::string(f.name) == "Period") {   // the float's bits as a whole number
                        long long n = 0;
                        const bool number = parse_int(text, n);
                        if (!number || n < -0x80000000LL || n > 0xffffffffLL) {
                            why = file + ":" + std::to_string(v->line) + ": Period '" + text + "': " +
                                  (number ? "does not fit in 32 bits" : "not a whole number (a float's bits)");
                            return false;
                        }
                        char bits[16];
                        std::snprintf(bits, sizeof bits, "0x%08x", static_cast<unsigned>(n & 0xffffffffLL));
                        text = bits;
                    }
                    set(tsv, f.columns[0], text, v->line, f.name);
                }
            } else {
                const RtValue* priority = got("Priority");
                if (priority && !priority->value.empty()) set(tsv, "param", priority->value, priority->line, "Priority");
                const RtValue* wave = got("Wave");
                if (wave && wave->value.find_first_not_of(' ') != std::string::npos) {
                    std::vector<std::string> parts, waves;
                    for (size_t a = 0;;) {
                        const size_t s = wave->value.find(' ', a);
                        parts.push_back(wave->value.substr(a, s == std::string::npos ? std::string::npos : s - a));
                        if (s == std::string::npos) break;
                        a = s + 1;
                    }
                    if (parts.size() == 9 && parts[8].empty()) {
                        waves.assign(parts.begin(), parts.begin() + 8);
                    } else {
                        for (const std::string& p : parts)
                            if (!p.empty()) waves.push_back(p);
                    }
                    if (waves.size() > SOUND_FILES) {
                        why = file + ":" + std::to_string(wave->line) + ": Wave has at most " + std::to_string(SOUND_FILES) + " files, not " +
                              std::to_string(waves.size());
                        return false;
                    }
                    for (int i = 0; i < SOUND_FILES; ++i)
                        set(tsv, "file" + std::to_string(i + 1), i < static_cast<int>(waves.size()) ? waves[i] : "", wave->line, "Wave");
                }
            }
        }
        out.emplace_back(table, std::move(tsv));
        if (table == "objects") out.emplace_back("animations", std::move(anims));
    }
    return true;
}

// ---- applying ----

// A name of a mod's object, weapon or sound: a letter or _ first, then letters, digits, _ - .
inline bool good_id(const std::string& n) {
    if (n.empty() || !((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= 'A' && n[0] <= 'Z') || n[0] == '_')) return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
    return true;
}

// numbers.tsv: mod:name, number - in its order (lines starting with # and other numbers left out).
inline std::vector<std::pair<std::string, int>> read_numbers(const std::string& path) {
    std::vector<std::pair<std::string, int>> out;
    std::string text;
    if (!read_file(path, text)) return out;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || line[0] == '#') continue;
        const std::string name = line.substr(0, tab);
        std::string rest = line.substr(tab + 1);
        const size_t tab2 = rest.find('\t');
        if (tab2 != std::string::npos) rest = rest.substr(0, tab2);
        long long n = 0;
        if (name.find(':') != std::string::npos && parse_int(rest, n) && n >= POOL_FIRST && n <= POOL_LAST)
            out.emplace_back(name, static_cast<int>(n));
    }
    return out;
}

inline std::string numbers_text(const std::vector<std::pair<std::string, int>>& numbers) {
    std::string out = "# The numbers the mods' object types got (mods.md): mod:name, number. Kept, so a map saved here\n"
                      "# finds its objects again; a number is never given to another name.\n";
    for (const auto& [name, n] : numbers) out += name + "\t" + std::to_string(n) + "\n";
    return out;
}

// ---- the mods a map uses (docs/dev/mods.md "The mods a map uses"; res_tool.py map_mods, the same rule) ----

// The mods' types a script names by name: a number (or -1) with "/*mod:name*/" right after it, as the editor writes
// them and mods.cpp's renumber_script puts them right - "mod:name" each, in the order written.
inline std::vector<std::string> script_tags(const std::string& text) {
    std::vector<std::string> out;
    const auto word = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    for (size_t c = text.find("/*"); c != std::string::npos; c = text.find("/*", c + 2)) {
        size_t d = c;
        while (d > 0 && text[d - 1] >= '0' && text[d - 1] <= '9') --d;
        if (d == c) continue;
        if (d > 0 && text[d - 1] == '-') --d;
        if (d > 0 && word(text[d - 1])) continue;
        const size_t e = text.find("*/", c + 2);
        if (e == std::string::npos) break;
        const std::string id = text.substr(c + 2, e - c - 2);
        const size_t colon = id.find(':');
        if (colon != std::string::npos && good_folder_name(id.substr(0, colon)) && good_id(id.substr(colon + 1))) out.push_back(id);
    }
    // ... and GetModVid("mod:name") (LocoFix's extern 228: the number asked for by the name), after those
    for (size_t c = text.find("GetModVid"); c != std::string::npos; c = text.find("GetModVid", c + 9)) {
        if (c > 0 && word(text[c - 1])) continue;
        size_t d = c + 9;
        while (d < text.size() && (text[d] == ' ' || text[d] == '\t')) ++d;
        if (d >= text.size() || text[d] != '(') continue;
        ++d;
        while (d < text.size() && (text[d] == ' ' || text[d] == '\t')) ++d;
        if (d >= text.size() || text[d] != '"') continue;
        const size_t e = text.find('"', d + 1);
        if (e == std::string::npos) break;
        const std::string id = text.substr(d + 1, e - d - 1);
        const size_t colon = id.find(':');
        if (colon != std::string::npos && good_folder_name(id.substr(0, colon)) && good_id(id.substr(colon + 1))) out.push_back(id);
    }
    return out;
}

// Whether a mod adds object types of its own: a name (not a number of the game's, not another mod's mod:name) in the
// key column of its objects.tsv, or as the NVid of a record of its OBJ.ini (RESTool's layout). A mod without one only
// changes values, and nothing on a map can show it is used. A file that cannot be read as what it is counts for nothing.
inline bool adds_objects(const std::string& folder) {
    const auto own = [](const std::string& cell) {
        const std::string id = trim(cell);
        long long n = 0;
        return !parse_int(id, n) && id.find(':') == std::string::npos && good_id(id);
    };
    Tsv tsv;
    std::string why;
    if (is_file(folder + "\\objects.tsv") && read_tsv(folder + "\\objects.tsv", "objects.tsv", tsv, why)) {
        size_t key = tsv.columns.size();
        for (size_t i = 0; i < tsv.columns.size(); ++i)
            if (tsv.columns[i] == "nvid" || tsv.columns[i] == "NVid") key = i;
        if (key != tsv.columns.size())
            for (const auto& row : tsv.rows)
                if (own(row.second[key])) return true;
    }
    std::string data;
    std::vector<RtRecord> records;
    if (is_file(folder + "\\OBJ.ini") && read_file(folder + "\\OBJ.ini", data) && rt_records("OBJ.ini", data, records, why))
        for (const RtRecord& r : records)
            for (const RtValue& v : r.values)
                if (v.field == "NVid" && own(v.value)) return true;
    return false;
}

struct MapMod {
    std::string id;      // the mod's folder name
    std::string why;     // what of the map uses it
    bool found = false;  // whether `source` is one: the mod is somewhere as files
    ModSource source;    // the copy the game takes (mod_sources: the newest version=, mods\ on a tie)
};
struct MapMods {
    std::vector<MapMod> used;         // the mods the map uses, in the order of their ids
    std::vector<std::string> left;    // the mods of the map's own mods folder that nothing uses
};

// The mods the map `name` of the folder `map_dir` uses (its <name>.map's folder): the mods of its objects (<name>.mods,
// the table every save writes: "1300<tab>gear-car:platform"), the mods its scripts name (every .lgc of the folder:
// script_tags - what Mission settings writes, an author's own code), and what those need (requires= of their mod.ini,
// closed over). A mod of the map's own mods folder that nothing of that uses is `left` - unless it adds no object type of
// its own (adds_objects): such a mod only changes values, nothing can show it used, and the author put it there, so it
// is kept, with what it requires. `sources`: mod_sources of the game's mods and maps folders.
inline MapMods map_mods(const std::string& map_dir, const std::string& name, const std::vector<ModSource>& sources) {
    struct Use {
        std::string id;
        std::vector<std::string> objects, script, needed_by;
        bool kept = false;
    };
    std::vector<Use> uses;
    std::vector<std::string> todo;   // ids whose requires= are still to be read
    const auto use = [&](const std::string& written) -> Use& {
        std::string id = written;
        for (const ModSource& s : sources)
            if (lower(s.id) == lower(written)) id = s.id;
        for (Use& u : uses)
            if (lower(u.id) == lower(id)) return u;
        uses.push_back({id, {}, {}, {}, false});
        todo.push_back(id);
        return uses.back();
    };
    const auto add = [](std::vector<std::string>& list, const std::string& item) {
        if (std::find(list.begin(), list.end(), item) == list.end()) list.push_back(item);
    };
    std::string text;
    if (read_file(map_dir + "\\" + name + ".mods", text)) {
        size_t a = 0;
        while (a < text.size()) {
            size_t b = text.find('\n', a);
            if (b == std::string::npos) b = text.size();
            std::string line = text.substr(a, b - a);
            a = b + 1;
            while (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t tab = line.find('\t');
            if (line.empty() || line[0] == '#' || tab == std::string::npos) continue;
            const std::string id = trim(line.substr(tab + 1));
            const size_t colon = id.find(':');
            if (colon == std::string::npos || colon == 0) continue;
            add(use(id.substr(0, colon)).objects, id.substr(colon + 1));
        }
    }
    std::vector<std::string> scripts;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((map_dir + "\\*.lgc").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {   // the name's own end (the pattern also takes a short name's: x.lgcx is X~1.LGC)
            const std::string f = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower(f.substr(f.size() - 4)) == ".lgc") scripts.push_back(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(scripts.begin(), scripts.end(), [](const std::string& x, const std::string& y) {
        return lower(x) != lower(y) ? lower(x) < lower(y) : x < y;
    });
    for (const std::string& s : scripts)
        if (read_file(map_dir + "\\" + s, text))
            for (const std::string& tag : script_tags(text)) add(use(tag.substr(0, tag.find(':'))).script, tag.substr(tag.find(':') + 1));
    const auto source_of = [&](const std::string& id) -> const ModSource* {
        for (const ModSource& s : sources)
            if (lower(s.id) == lower(id)) return &s;
        return nullptr;
    };
    const auto close = [&]() {   // requires= of every mod taken, and of what they require
        while (!todo.empty()) {
            const std::string id = todo.front();
            todo.erase(todo.begin());
            const ModSource* s = source_of(id);
            if (!s) continue;
            const auto ini = read_mod_ini(s->path + "\\mod.ini");
            const auto requires = ini.find("requires");
            if (requires == ini.end()) continue;
            size_t a = 0;   // split_list's commas
            while (a <= requires->second.size()) {
                size_t b = requires->second.find(',', a);
                if (b == std::string::npos) b = requires->second.size();
                const std::string r = trim(requires->second.substr(a, b - a));
                if (!r.empty()) add(use(r).needed_by, s->id);
                a = b + 1;
            }
        }
    };
    close();
    MapMods out;
    for (const std::string& id : mod_folders(map_dir + "\\mods")) {
        bool taken = false;
        for (const Use& u : uses) taken = taken || lower(u.id) == lower(id);
        if (taken) continue;
        if (adds_objects(map_dir + "\\mods\\" + id)) {
            out.left.push_back(id);
        } else {
            use(id).kept = true;
            close();
        }
    }
    std::sort(uses.begin(), uses.end(), [](const Use& x, const Use& y) { return lower(x.id) != lower(y.id) ? lower(x.id) < lower(y.id) : x.id < y.id; });
    const auto joined = [](const std::vector<std::string>& list) {
        std::string t;
        for (const std::string& s : list) t += (t.empty() ? "" : ", ") + s;
        return t;
    };
    for (const Use& u : uses) {
        MapMod m;
        m.id = u.id;
        std::vector<std::string> why;
        if (!u.objects.empty()) why.push_back("its objects: " + joined(u.objects));
        if (!u.script.empty()) why.push_back("its script: " + joined(u.script));
        if (!u.needed_by.empty()) why.push_back("needed by " + joined(u.needed_by));
        if (u.kept) why.push_back("kept - in the map's mods folder, it adds no object type");
        for (const std::string& w : why) m.why += (m.why.empty() ? "" : "; ") + w;
        if (const ModSource* s = source_of(u.id)) {
            m.found = true;
            m.source = *s;
        }
        out.used.push_back(m);
    }
    return out;
}

struct Owner {
    std::string mod;
    std::string bytes;
};
struct State {
    Res res;
    std::vector<int> game_objects;              // the numbers of objects.res's own types
    size_t game_weapons = 0, game_sounds = 0;
    std::map<std::string, Owner> owners;        // "table|key|column" -> the mod that set it, with the value
    std::map<std::string, int> ids[3];          // objects, weapons, sounds: "mod:name" -> number, of the mods applied
    std::vector<std::pair<std::string, int>> numbers;   // the table: mod:name -> number, kept and added to
    std::vector<std::string> standing;          // the last mod's new types given STAND 1 (apply_mod), for its report line
    std::vector<std::string> notes;             // the last mod's lines of its types' sizes taken from their pictures (apply_mod)
    std::string game_folder;                    // where the game's own pictures are ("" - not looked at)
};

struct ModResult {
    std::string folder;
    std::string map;    // the map it came with ("" for one of the mods folder)
    std::string line;   // the report's line, after "<folder>: "
    std::vector<std::string> notes;   // the report's lines after it: "<mod>:<type>: sizes ... from its picture ..."
    bool applied = false;
    std::vector<std::pair<std::string, int>> objects;   // the object types it added: name, number
};

inline const Column* find_column(const Column* columns, size_t n, const std::string& name) {
    for (size_t i = 0; i < n; ++i)
        if (name == columns[i].name) return &columns[i];
    return nullptr;
}

inline int table_of(const std::string& t) { return t == "objects" ? 0 : t == "weapons" ? 1 : 2; }

// The number a new object type gets: its own from the table, else the lowest free one of the pool.
inline bool number_of(State& st, const std::string& full, int& out, std::string& why) {
    for (const auto& [name, n] : st.numbers)
        if (name == full) {
            out = n;
            return true;
        }
    for (int n = POOL_FIRST; n <= POOL_LAST; ++n) {
        bool used = std::find(st.game_objects.begin(), st.game_objects.end(), n) != st.game_objects.end();
        for (const auto& e : st.numbers) used = used || e.second == n;
        if (!used) {
            st.numbers.emplace_back(full, n);
            out = n;
            return true;
        }
    }
    why = "no free object number for " + full + " (the numbers " + std::to_string(POOL_FIRST) + "-" + std::to_string(POOL_LAST) +
          " are all taken)";
    return false;
}

// A key as the report says it: mod:name for a mod's object, weapon or sound, else the number.
inline std::string shown_of(const State& st, int table, long long number) {
    for (const auto& [name, n] : st.ids[table])
        if (n == number) return name;
    return std::to_string(number);
}

// The number a cell names: a number as it is; a name - this mod's own (`own`, its new ones of that table);
// mod:name - one of a required mod's. False and `why` when it names nothing.
inline bool resolve(const State& st, int table, const std::string& text, const std::string& name, const std::vector<std::string>& requires,
                    const std::map<std::string, int>& own, long long& out, std::string& why) {
    std::string t = trim(text);
    if (parse_int(t, out)) return true;
    const std::string what = table == 0 ? "object" : table == 1 ? "weapon" : "sound";
    const size_t colon = t.find(':');
    if (colon != std::string::npos) {
        const std::string mod = t.substr(0, colon), id = t.substr(colon + 1);
        if (mod == name) {
            t = id;
        } else {
            if (std::find(requires.begin(), requires.end(), mod) == requires.end()) {
                why = "names " + t + ", but " + mod + " is not in requires= of its mod.ini";
                return false;
            }
            const auto it = st.ids[table].find(t);
            if (it == st.ids[table].end()) {
                why = "no " + what + " " + id + " in " + mod;
                return false;
            }
            out = it->second;
            return true;
        }
    }
    if (!good_id(t)) {
        why = "not a number nor a name";
        return false;
    }
    const auto it = own.find(t);
    if (it == own.end()) {
        why = "no " + what + " " + t + " in this mod";
        return false;
    }
    out = it->second;
    return true;
}

// The mod's new types whose names are most like `id` (the longest same start, at least 3 letters and half the longer
// name): those a mistyped name probably meant. In the order the mod adds them.
inline std::vector<std::string> named_like(const std::string& id, const std::vector<std::pair<std::string, int>>& types) {
    std::vector<std::string> out;
    size_t best = 0;
    for (const auto& [type, n] : types) {
        size_t k = 0;
        while (k < id.size() && k < type.size() && id[k] == type[k]) ++k;
        if (k < 3 || 2 * k < (std::max)(id.size(), type.size()) || k < best) continue;
        if (k > best) out.clear();
        best = k;
        out.push_back(type);
    }
    return out;
}

// The rows of a mod's palette.tsv, colours.tsv or events.tsv, the [Units] keys of its lang\<code>\strings.ini and its
// icons\*.png name its types; a name that is none of the types it adds does nothing (mods.cpp reads them for the mod's
// own types only). The report's warnings for those, after the mod's other lines ("<mod>:<name>: <file>:<line>: ...").
inline void side_file_warnings(const std::string& folder, const std::string& name, const std::vector<std::pair<std::string, int>>& types,
                               std::vector<std::string>& out) {
    const auto known = [&types](const std::string& id) {
        for (const auto& [type, n] : types)
            if (type == id) return true;
        return false;
    };
    const auto like = [&types](const std::string& id) {
        std::string list;
        for (const std::string& t : named_like(id, types)) list += (list.empty() ? "; named like it: " : ", ") + t;
        return list;
    };
    for (const char* table : {"palette", "colours", "events"}) {
        const std::string file = std::string(table) + ".tsv";
        Tsv tsv;
        std::string why;
        if (!is_file(folder + "\\" + file) || !read_tsv(folder + "\\" + file, file, tsv, why)) continue;
        const size_t key = static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), "nvid") - tsv.columns.begin());
        if (key == tsv.columns.size()) continue;
        for (const auto& [line, cells] : tsv.rows) {
            const std::string id = trim(cells[key]);
            if (id.empty() || known(id)) continue;
            out.push_back(name + ":" + id + ": " + file + ":" + std::to_string(line) + ": no type " + id + " in this mod - the row does nothing" + like(id));
        }
    }
    for (const std::string& code : mod_folders_any(folder + "\\lang")) {
        const std::string shown = "lang\\" + code + "\\strings.ini";
        std::string text, section;
        if (!read_file(folder + "\\" + shown, text)) continue;
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        int number = 0;
        for (size_t a = 0; a < text.size();) {   // as mods.cpp's read_units
            size_t b = text.find('\n', a);
            if (b == std::string::npos) b = text.size();
            const std::string line = trim(text.substr(a, b - a));
            a = b + 1;
            ++number;
            if (line.empty() || line[0] == ';') continue;
            if (line[0] == '[') {
                section = lower(line);
                continue;
            }
            const size_t eq = line.find('=');
            if (section != "[units]" || eq == std::string::npos) continue;
            const std::string id = trim(line.substr(0, eq));
            if (id.empty() || known(id)) continue;
            out.push_back(name + ":" + id + ": " + shown + ":" + std::to_string(number) + ": no type " + id +
                          " in this mod - the name is never shown" + like(id));
        }
    }
    std::vector<std::string> icons;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "\\icons\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {   // the name's own end (the pattern also takes a short name's)
            const std::string f = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower(f.substr(f.size() - 4)) == ".png") icons.push_back(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(icons.begin(), icons.end(), [](const std::string& x, const std::string& y) {
        return lower(x) != lower(y) ? lower(x) < lower(y) : x < y;
    });
    for (const std::string& f : icons) {
        const std::string id = f.substr(0, f.size() - 4);
        bool used = false;   // the game opens icons\<name>.png: Windows' names, case ignored
        for (const auto& [type, n] : types) used = used || lower(type) == lower(id);
        if (!used) out.push_back(name + ":" + id + ": icons\\" + f + ": no type " + id + " in this mod - the picture is never shown" + like(id));
    }
}

// One mod applied to `st` (in place); false with `fail` set when it has an error or a conflict.
inline bool apply_mod(State& st, const std::string& folder, const std::string& name, const std::vector<std::string>& requires,
                      int counts[4], Failure& fail, std::vector<std::pair<std::string, int>>& new_objects, const std::string& rel_folder = "") {
    const char* const TABLES[] = {"objects", "animations", "weapons", "sounds", "constants"};
    struct File {
        std::string table;
        Tsv tsv;
        const Column* columns;
        size_t ncol;
        std::vector<std::string> keys;
        std::string file;   // objects.tsv ..., or the RESTool file the rows come from (tsv.given then names each cell)
    };
    const auto setup = [](File& f, const std::string& t) {
        f.table = t;
        f.columns = t == "objects" ? OBJECT_COLUMNS : t == "animations" ? ANIM_COLUMNS : t == "weapons" ? WEAPON_COLUMNS
                  : t == "sounds" ? SOUND_COLUMNS : CONSTANT_COLUMNS;
        f.ncol = t == "objects" ? std::size(OBJECT_COLUMNS) : t == "animations" ? std::size(ANIM_COLUMNS)
               : t == "weapons" ? std::size(WEAPON_COLUMNS) : t == "sounds" ? std::size(SOUND_COLUMNS) : 1;
        f.keys = t == "objects" ? std::vector<std::string>{"nvid"} : t == "animations" ? std::vector<std::string>{"nvid", "anim"}
                                                                   : std::vector<std::string>{"index"};
        f.file = f.tsv.file.empty() ? t + ".tsv" : f.tsv.file;
    };
    std::vector<File> files;
    for (const char* table : TABLES) {
        const std::string t = table, file = t + ".tsv", path = folder + "\\" + file;
        if (!is_file(path)) continue;
        File f;
        if (!read_tsv(path, file, f.tsv, fail.text)) return false;
        setup(f, t);
        for (std::string& c : f.tsv.columns)
            for (const ColumnAlias& a : COLUMN_ALIASES)
                if (t == a.table && c == a.restool) c = a.ours;
        for (size_t i = 0; i < f.tsv.columns.size(); ++i)
            if (std::find(f.tsv.columns.begin(), f.tsv.columns.begin() + i, f.tsv.columns[i]) != f.tsv.columns.begin() + i) {
                fail.text = file + ": the column " + f.tsv.columns[i] + " twice";
                return false;
            }
        for (const std::string& c : f.tsv.columns)
            if (std::find(f.keys.begin(), f.keys.end(), c) == f.keys.end() && !find_column(f.columns, f.ncol, c)) {
                fail.text = file + ": no column " + c + " in " + t;
                return false;
            }
        for (const std::string& k : f.keys)
            if (std::find(f.tsv.columns.begin(), f.tsv.columns.end(), k) == f.tsv.columns.end()) {
                fail.text = file + ": the key column " + k + " is missing";
                return false;
            }
        files.push_back(std::move(f));
    }
    // RESTool's files, instead of the tables or beside them: after a table's .tsv, what they give it
    std::vector<std::pair<std::string, Tsv>> restool;
    if (!read_restool(folder, restool, fail.text)) return false;
    for (auto& [t, tsv] : restool) {
        File f;
        f.tsv = std::move(tsv);
        setup(f, t);
        files.push_back(std::move(f));
    }
    const auto order = [&TABLES](const File& f) {
        return std::find_if(std::begin(TABLES), std::end(TABLES), [&f](const char* t) { return f.table == t; }) - std::begin(TABLES);
    };
    std::stable_sort(files.begin(), files.end(), [&order](const File& a, const File& b) { return order(a) < order(b); });
    const auto col_of = [](const Tsv& tsv, const std::string& c) {
        return static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin());
    };
    // the mod's own new objects, weapons and sounds: the names in their key column, numbered first, so any row can
    // name any of them
    std::map<std::string, int> own[3];
    std::vector<std::pair<std::string, std::string>> defined[3];   // the new names in the order added, each with its first row
    for (const char* table : {"objects", "weapons", "sounds"}) {
        const std::string t = table;
        for (const File& f : files) {
            if (f.table != t) continue;
            const size_t k = col_of(f.tsv, f.keys[0]);
            for (const auto& [line, cells] : f.tsv.rows) {
                const std::string id = trim(cells[k]);
                long long n = 0;
                if (parse_int(id, n) || id.find(':') != std::string::npos) continue;
                if (!good_id(id)) {
                    const std::string label = f.tsv.given.empty() ? f.keys[0] : t == "objects" ? "NVid" : t == "weapons" ? "weapon" : "sound";
                    fail.text = f.file + ":" + std::to_string(line) + ": " + label + " '" + id + "' is not a number nor a name";
                    return false;
                }
                auto& names = own[table_of(t)];
                if (names.count(id)) continue;
                defined[table_of(t)].emplace_back(id, f.file + ":" + std::to_string(line));
                if (t == "objects") {
                    int number = 0;
                    if (!number_of(st, name + ":" + id, number, fail.text)) return false;
                    names[id] = number;
                    Object ob;
                    ob.nvid = number;
                    ob.fixed.assign(OBJ_FIXED, '\0');
                    st.res.objects.push_back(ob);
                    new_objects.emplace_back(id, number);
                } else if (t == "weapons") {
                    names[id] = static_cast<int>(st.res.weapons.size());
                    st.res.weapons.push_back(std::string(0x44, '\0'));
                } else {
                    names[id] = static_cast<int>(st.res.sounds.size());
                    st.res.sounds.push_back(Sound());
                }
            }
        }
    }
    st.notes.clear();   // the report's lines after the mod's: nDir below 1, then the sizes taken from pictures
    int values = 0;
    // What the game takes in silence but nothing uses, for the report's lines after those (docs/dev/mods.md "Links the
    // report checks"): numbers that point at nothing, the mod's weapons and sounds no row names, the side files' names.
    std::vector<std::string> warnings;
    std::set<long long> used[3];   // the objects, weapons and sounds the mod's cells name
    // the mod's new types: which of sizeX, sizeY, sizeZ the mod gives (bits 1, 2, 4) and the picture each names, for
    // the sizes it leaves out (an empty cell, or a number below 0 such as -1), measured from that picture below
    struct Picture {
        std::string path;    // to read ("" when there is none to look at)
        std::string shown;   // as the report names it
        bool own = false;    // in the mod's folder (else the game's)
    };
    std::map<long long, int> sizes_given;
    std::map<long long, Picture> pictures;
    for (const File& f : files) {
        const std::string& t = f.table;
        const std::string& file = f.file;
        const int ref = t == "animations" ? 0 : table_of(t);
        for (size_t ri = 0; ri < f.tsv.rows.size(); ++ri) {
            const auto& [line, cells] = f.tsv.rows[ri];
            const std::string at = file + ":" + std::to_string(line);
            long long key = 0;
            int anim = 0;
            std::string why;
            const std::string& key_cell = cells[col_of(f.tsv, f.keys[0])];
            if (t != "constants") {
                if (!resolve(st, ref, key_cell, name, requires, own[ref], key, why)) {
                    fail.text = at + ": " + why;
                    return false;
                }
                if (t == "animations" && !anim_index(cells[col_of(f.tsv, "anim")], anim)) {
                    fail.text = at + ": animation is 0-16 or one of STAND, STOP_MOVE, GO, START_MOVE, L_ROTATE, R_ROTATE, "
                                     "OPEN, CLOSE, FIGHT, SALUT, STAND_OPEN, LOAD, UNLOAD, WOUND, BIRTH, DEATH, DEATH2, "
                                     "BUILD, HIT, LINK, LAZY, CLASH";
                    return false;
                }
            } else {
                const size_t n = st.res.constants.size() / 4;
                if (!parse_int(key_cell, key) || key < 0 || key >= static_cast<long long>(n)) {
                    fail.text = at + ": no constant " + trim(key_cell) + " (0-" + std::to_string(n - 1) + ")";
                    return false;
                }
            }
            long long ignored = 0;
            const bool numeric = parse_int(key_cell, ignored);
            Object* object = nullptr;
            std::string* weapon = nullptr;
            Sound* sound = nullptr;
            if (t == "objects" || t == "animations") {
                for (Object& ob : st.res.objects)
                    if (ob.nvid == key) object = &ob;
                if (!object || (numeric && std::find(st.game_objects.begin(), st.game_objects.end(), key) == st.game_objects.end())) {
                    fail.text = at + ": no object " + std::to_string(key) + " in the game (a mod's object is named, not numbered)";
                    return false;
                }
            } else if (t == "weapons" || t == "sounds") {
                const size_t count = t == "weapons" ? st.res.weapons.size() : st.res.sounds.size();
                const size_t game = t == "weapons" ? st.game_weapons : st.game_sounds;
                if (key < 0 || key >= static_cast<long long>(count) || (numeric && key >= static_cast<long long>(game))) {
                    fail.text = at + ": no " + t.substr(0, t.size() - 1) + " " + std::to_string(key) +
                                " in the game (a mod's is named, not numbered)";
                    return false;
                }
                if (t == "weapons") weapon = &st.res.weapons[static_cast<size_t>(key)];
                else sound = &st.res.sounds[static_cast<size_t>(key)];
            }
            std::string shown = std::to_string(key);
            bool mine = false;   // one of this mod's new things
            if (t != "constants") {
                for (const auto& [id, n] : own[ref])
                    if (n == key && !mine) {
                        shown = name + ":" + id;
                        mine = true;
                    }
                if (!mine) shown = shown_of(st, ref, key);
            }
            const std::string key_text = std::to_string(key) + (t == "animations" ? std::string("|") + ANIMATIONS[anim] : "");
            for (size_t ci = 0; ci < f.tsv.columns.size(); ++ci) {
                const std::string& c = f.tsv.columns[ci];
                // a RESTool row's cell: the line and field that give it
                const std::pair<int, std::string> given = f.tsv.given.empty() ? std::make_pair(0, std::string()) : f.tsv.given[ri][ci];
                if (std::find(f.keys.begin(), f.keys.end(), c) != f.keys.end() || (cells[ci].empty() && !given.first)) continue;
                const std::string cat = given.first ? file + ":" + std::to_string(given.first) : at;
                const std::string& label = given.first ? given.second : c;
                const Column* column = find_column(f.columns, f.ncol, c);
                std::string text = cells[ci];
                // a cell that names an object, a weapon or a sound
                const int names_table = (t == "objects" && c == "linkNvid") || (t == "animations" && c == "childNvid") ? 0
                                      : t == "objects" && c == "weaponIndex"                                        ? 1
                                      : t == "animations" && c == "sfx"                                             ? 2
                                                                                                                    : -1;
                if (names_table >= 0) {
                    long long n = 0;
                    if (!resolve(st, names_table, text, name, requires, own[names_table], n, why)) {
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': " + why;
                        return false;
                    }
                    used[names_table].insert(n);
                    // a number is taken as it is (the game's); one the game does not have points at nothing
                    long long ignored_n = 0;
                    const std::string who = (mine ? shown : name + ":" + shown) + (t == "animations" ? std::string(" ") + ANIMATIONS[anim] : "");
                    if (parse_int(text, ignored_n)) {
                        if (names_table == 0 && n > 0 && std::find(st.game_objects.begin(), st.game_objects.end(), n) == st.game_objects.end())
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no object " + std::to_string(n) +
                                               " in the game - " + (c == "linkNvid" ? "nothing is linked" : "nothing is thrown") +
                                               " (a mod's type is named, not numbered)");
                        else if (names_table == 1 && (n < 0 || n >= static_cast<long long>(st.game_weapons)))
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no weapon " + std::to_string(n) +
                                               " in the game (0-" + std::to_string(st.game_weapons - 1) + "; a mod's weapon is named)");
                        else if (names_table == 2 && (n < 0 || n >= static_cast<long long>(st.game_sounds)))
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no sound " + std::to_string(n) +
                                               " in the game (0-" + std::to_string(st.game_sounds - 1) + "; a mod's sound is named) - nothing is heard");
                    }
                    text = std::to_string(n);
                }
                // a size of one of the mod's new types: below 0 (-1) is not a size but "measure it", as an empty cell
                const int axis = t != "objects" || !mine ? -1 : c == "sizeX" ? 0 : c == "sizeY" ? 1 : c == "sizeZ" ? 2 : -1;
                if (axis >= 0) {
                    std::string probe, ignored;
                    float v = 0;
                    if (cell_bytes('f', 4, text, probe, ignored)) std::memcpy(&v, probe.data(), 4);
                    if (v < 0) continue;
                    sizes_given[key] |= 1 << axis;
                }
                if (column->kind == 't' && c != "name" && !text.empty()) {   // a file of the mod's own folder
                    std::string rel = text;
                    for (char& ch : rel)
                        if (ch == '/') ch = '\\';
                    const bool picture = t == "objects" && mine && c == "imageFile";
                    if (is_file(folder + "\\" + rel)) {
                        if (picture) pictures[key] = {folder + "\\" + rel, rel, true};
                        const size_t slash = folder.find_last_of('\\');
                        text = (rel_folder.empty() ? "mods\\" + folder.substr(slash == std::string::npos ? 0 : slash + 1) : rel_folder) +
                               "\\" + rel;
                    } else if (picture) {
                        const std::string& g = st.game_folder;
                        pictures[key] = {g.empty() ? "" : g + (g.back() == '\\' || g.back() == '/' ? "" : "\\") + rel, rel, false};
                    }
                }
                std::string raw;
                if (!cell_bytes(column->kind, column->size, text, raw, why)) {
                    fail.text = cat + ": " + label + " '" + cells[ci] + "': " + why;
                    return false;
                }
                // nDir below 1: the engine divided by it as the game started (BUGS.md F44). A new type of the mod's own
                // takes 1 - its picture read as one look; a type it does not add keeps its value. A line each in the report.
                if (t == "objects" && c == "nDir") {
                    const int32_t n_dir = static_cast<int32_t>(u32(raw, 0));
                    if (n_dir < 1) {
                        if (!mine) {
                            st.notes.push_back(name + ":" + shown + ": nDir " + std::to_string(n_dir) + " in " + cat + " is below 1 - its nDir " +
                                               std::to_string(static_cast<int32_t>(u32(object->fixed, 0x70))) + " kept");
                            continue;
                        }
                        put32(raw, 0, 1);
                        st.notes.push_back(shown + ": nDir " + std::to_string(n_dir) + ": one direction taken");
                    }
                }
                const std::string okey = t + "|" + key_text + "|" + c;
                const auto owner = st.owners.find(okey);
                const std::string what = shown + (t == "animations" ? std::string(" ") + ANIMATIONS[anim] : "");
                if (owner != st.owners.end() && owner->second.mod != name &&
                    std::find(requires.begin(), requires.end(), owner->second.mod) == requires.end()) {   // a mod may change what it requires
                    if (owner->second.bytes != raw) {
                        fail.other = owner->second.mod;
                        fail.text = t + " " + what + " " + c;
                        return false;
                    }
                } else {
                    if (given.first && owner != st.owners.end() && owner->second.mod == name && owner->second.bytes != raw) {   // RESTool's file says it again
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': this mod gives " + t + " " + what + " " + c + " another value already";
                        return false;
                    }
                    st.owners[okey] = {name, raw};
                }
                // into the record
                if (t == "objects") {
                    if (column->offset == -1) object->name = raw;
                    else if (column->offset == -2) object->image = raw;
                    else object->fixed.replace(column->offset, raw.size(), raw);
                } else if (t == "animations") {
                    object->fixed.replace(OBJ_ANIMS + (column->offset * 17 + anim) * 4, 4, raw);
                } else if (t == "weapons") {
                    weapon->replace(column->offset, 4, raw);
                } else if (t == "sounds") {
                    if (column->kind == 'p') sound->param = static_cast<uint8_t>(raw[0]);
                    else sound->files[column->offset] = raw;
                } else {
                    st.res.constants.replace(static_cast<size_t>(key) * 4, 4, raw);
                }
                ++values;
            }
        }
    }
    // A new type with no frames in any of its 17 animations - a type made only in objects.tsv, without an animation row -
    // stands in STAND 1, one frame a direction: the engine shows a type with none in its frame 0 whichever way it is
    // turned (Vid_Read leaves every animation 0 frames a direction, Object_SetDirection adds the direction times that),
    // while its picture holds a look for each of its nDir directions (docs/dev/mods.md "Turning, shadow and where the
    // object stands"; a modder's tree of nDir 5 on Discord, 2026-12-03, kept frame 0 once placed). Of nDir 1 it is the
    // same frame 0 as before. Not an owner's value: a mod that requires this one may give the type its animations.
    st.standing.clear();
    for (const auto& [id, n] : own[0])
        for (Object& ob : st.res.objects) {
            if (ob.nvid != n) continue;
            if (static_cast<int32_t>(u32(ob.fixed, 0x70)) < 1) {   // no nDir given: 0, which the engine divided by (F44)
                put32(ob.fixed, 0x70, 1);
                st.notes.push_back(name + ":" + id + ": no nDir: one direction taken");
            }
            bool frames = false;
            for (size_t a = 0; a < 17; ++a) frames = frames || u32(ob.fixed, OBJ_ANIMS + a * 4) != 0;
            if (!frames) {
                put32(ob.fixed, OBJ_ANIMS, 1);
                st.standing.push_back(id);
            }
        }
    // A new type's sizes the mod leaves out are measured from its picture (vid_sizes.h; docs/dev/mods.md "Sizes from the
    // picture"), each of the three on its own, in the looks it stands in: its nDir directions, the frames a direction of
    // its first animation with frames apart. A picture that cannot be measured leaves the game's bush's 30 20 30. Not
    // an owner's value, as STAND 1: a mod that requires this one may give the sizes. A line each in the report.
    const size_t ndir_at = static_cast<size_t>(find_column(OBJECT_COLUMNS, std::size(OBJECT_COLUMNS), "nDir")->offset);
    for (const auto& [id, n] : own[0]) {
        const int given = sizes_given.count(n) ? sizes_given[n] : 0;
        if (given == 7) continue;
        Object* ob = nullptr;
        for (Object& o : st.res.objects)
            if (o.nvid == n) ob = &o;
        int step = 0;
        for (size_t a = 0; a < 17 && !step; ++a) step = static_cast<int>(u32(ob->fixed, OBJ_ANIMS + a * 4));
        vid_sizes::Sizes s;
        std::string why, data;
        bool measured = false;
        const auto p = pictures.find(n);
        if (p == pictures.end()) why = "it names no picture (imageFile)";
        else if (p->second.path.empty() || !read_file(p->second.path, data)) why = "no such file";
        else measured = vid_sizes::measure(data, static_cast<int>(u32(ob->fixed, ndir_at)), step, s, why);
        const int value[3] = {s.x, s.y, s.z};
        const char* const names[3] = {"sizeX", "sizeY", "sizeZ"};
        std::string list;
        for (int a = 0; a < 3; ++a) {
            if (given & (1 << a)) continue;
            const float v = static_cast<float>(value[a]);
            std::memcpy(&ob->fixed[0x10 + 4 * static_cast<size_t>(a)], &v, 4);
            list += (list.empty() ? "" : ", ") + std::string(names[a]) + " " + std::to_string(value[a]);
        }
        if (!given) list = "sizes " + std::to_string(s.x) + " " + std::to_string(s.y) + " " + std::to_string(s.z);
        std::string note = name + ":" + id + ": " + list;
        if (measured) {
            note += std::string(" from ") + (p->second.own ? "its picture " : "the game's picture ") + p->second.shown;
            if (!s.heights && !(given & 4)) note += " (no heights of its pixels: sizeZ is how far it reaches above its middle)";
        } else {
            note += " (a bush's) - " + (p == pictures.end() ? why : "its picture " + p->second.shown + " cannot be measured: " + why);
        }
        st.notes.push_back(note);
    }
    // A weapon or a sound the mod names and no row of it uses is taken in silence and does nothing: a type takes a
    // weapon by its weaponIndex (its lifeTime too), an animation a sound by its sfx. A type named like it is likely the
    // one meant (a modder's weapon glowing_flowers_light_begin for the type glowing_flowers_light_start, To_do 6.12).
    for (const auto& [id, where] : defined[1]) {
        if (used[1].count(own[1][id])) continue;
        std::string line = name + ":" + id + ": " + where + ": no type of this mod takes this weapon (a type takes a weapon by its "
                           "weaponIndex) - its values do nothing";
        for (const std::string& t : named_like(id, new_objects)) {
            int weapon = 0;
            for (const Object& ob : st.res.objects)
                if (ob.nvid == own[0][t]) weapon = static_cast<int32_t>(u32(ob.fixed, 0x34));
            std::string w = std::to_string(weapon);
            for (const auto& [wid, wn] : own[1])
                if (wn == weapon) w = wid;
            line += (line.find("; named like it: ") == std::string::npos ? "; named like it: " : ", ") + t + " (weaponIndex " + w + ")";
        }
        warnings.push_back(line);
    }
    for (const auto& [id, where] : defined[2]) {
        if (used[2].count(own[2][id])) continue;
        std::string line = name + ":" + id + ": " + where + ": no animation of this mod plays this sound (an animation takes a sound "
                           "by its sfx) - it is never heard";
        for (const std::string& t : named_like(id, new_objects)) line += (line.find("; named like it: ") == std::string::npos ? "; named like it: " : ", ") + t;
        warnings.push_back(line);
    }
    side_file_warnings(folder, name, new_objects, warnings);
    st.notes.insert(st.notes.end(), warnings.begin(), warnings.end());
    for (int i = 0; i < 3; ++i)
        for (const auto& [id, n] : own[i]) st.ids[i][name + ":" + id] = n;
    counts[0] = static_cast<int>(own[0].size());
    counts[1] = static_cast<int>(own[1].size());
    counts[2] = static_cast<int>(own[2].size());
    counts[3] = values;
    return true;
}

inline std::vector<std::string> split_list(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(',', a);
        if (b == std::string::npos) b = s.size();
        const std::string item = trim(s.substr(a, b - a));
        if (!item.empty()) out.push_back(item);
        a = b + 1;
    }
    return out;
}

// Every mod of `mods_dir` on top of `res`, each after the mods its requires= names: the report's results, one per
// mod folder in the folders' order, and `applied` the mods applied in the order they were; `res` holds the mods that
// applied and `numbers` (the table of an earlier merge, whose numbers stay) the numbers of every name now.
inline std::vector<ModResult> apply_mods(Res& res, const std::vector<ModSource>& sources, std::vector<std::pair<std::string, int>>& numbers,
                                         std::vector<std::string>* applied_order = nullptr, const std::string& game_folder = "") {
    State st;
    st.res = res;
    st.game_folder = game_folder;
    for (const Object& ob : res.objects) st.game_objects.push_back(ob.nvid);
    st.game_weapons = res.weapons.size();
    st.game_sounds = res.sounds.size();
    st.numbers = numbers;
    std::vector<std::string> folders;
    std::map<std::string, const ModSource*> source;
    for (const ModSource& m : sources) {
        folders.push_back(m.id);
        source[m.id] = &m;
    }
    std::map<std::string, ModResult> results;
    std::vector<std::pair<std::string, std::vector<std::string>>> pending;
    std::vector<std::string> failed, applied;
    for (const std::string& folder : folders) {
        ModResult& r = results[folder];
        r.folder = folder;
        r.map = source[folder]->map;
        const auto ini = read_mod_ini(source[folder]->path + "\\mod.ini");
        const auto enabled = ini.find("enabled");
        const auto requires = ini.find("requires");
        if (!good_folder_name(folder)) {
            r.line = "not loaded - the folder's name may have only letters a-z, digits, - and _";
            failed.push_back(folder);
        } else if (enabled != ini.end() && trim(enabled->second) == "0") {
            r.line = "off (enabled=0 in its mod.ini)";
            failed.push_back(folder);
        } else {
            pending.emplace_back(folder, requires != ini.end() ? split_list(requires->second) : std::vector<std::string>());
        }
    }
    const auto has = [](const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); };
    while (!pending.empty()) {
        bool progress = false;
        for (size_t i = 0; i < pending.size() && !progress; ++i) {
            const auto [folder, requires] = pending[i];
            ModResult& r = results[folder];
            std::string missing, down;
            for (const std::string& q : requires) {
                if (missing.empty() && !has(folders, q)) missing = q;
                if (down.empty() && has(failed, q)) down = q;
            }
            bool ready = true;
            for (const std::string& q : requires) ready = ready && has(applied, q);
            if (!missing.empty() || !down.empty()) {
                r.line = !missing.empty() ? "not loaded - needs the mod " + missing + ", which is not in the mods folder"
                                          : "not loaded - needs the mod " + down + ", which is not loaded";
                failed.push_back(folder);
            } else if (ready) {
                State trial = st;
                Failure fail;
                int counts[4];
                std::vector<std::pair<std::string, int>> added;
                if (!apply_mod(trial, source[folder]->path, folder, requires, counts, fail, added, source[folder]->rel)) {
                    r.line = fail.other.empty() ? "not loaded - " + fail.text : "not loaded - conflict with " + fail.other + ": " + fail.text;
                    failed.push_back(folder);
                } else {
                    st = std::move(trial);
                    r.applied = true;
                    r.objects = added;
                    applied.push_back(folder);
                    r.line = "on - " + std::to_string(counts[0]) + " new objects, " + std::to_string(counts[1]) + " new weapons, " +
                             std::to_string(counts[2]) + " new sounds, " + std::to_string(counts[3]) + " values";
                    for (size_t k = 0; k < st.standing.size(); ++k)
                        r.line += (k ? ", " : " - no animation rows, so STAND 1 (a frame a direction): ") + st.standing[k];
                    st.standing.clear();
                    r.notes = st.notes;
                    st.notes.clear();
                }
            } else {
                continue;
            }
            pending.erase(pending.begin() + static_cast<long>(i));
            progress = true;
        }
        if (!progress) {
            for (const auto& [folder, requires] : pending) {
                std::string list;
                for (const std::string& q : requires) list += (list.empty() ? "" : ", ") + q;
                results[folder].line = "not loaded - its requires= go round in a circle (" + list + ")";
                failed.push_back(folder);
            }
            pending.clear();
        }
    }
    std::vector<ModResult> out;
    for (const std::string& folder : folders) {
        ModResult r = results[folder];
        if (!r.map.empty()) r.line += " - with the map " + r.map;
        out.push_back(r);
    }
    res = std::move(st.res);
    numbers = st.numbers;
    if (applied_order) *applied_order = applied;
    return out;
}


// The mods of `mods_dir` alone (no maps' own).
inline std::vector<ModResult> apply_mods(Res& res, const std::string& mods_dir, std::vector<std::pair<std::string, int>>& numbers,
                                         std::vector<std::string>* applied_order = nullptr, const std::string& game_folder = "") {
    std::vector<std::string> notes;
    return apply_mods(res, mod_sources(mods_dir, "", notes), numbers, applied_order, game_folder);
}

}  // namespace mods_merge
