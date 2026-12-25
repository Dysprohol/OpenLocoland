r"""The fields of the mods' things, described once (docs/dev/mods.md "One description of the fields").

    python tools\mod_fields.py            writes what is made from it: src/LocoFix/mod_fields.h and docs/schema/*.json
    python tools\mod_fields.py --check    says which of them is not what this file makes now (exit code 1)

Each field of an object type, an animation, a weapon and a sound: its name (the tables' column and the JSON files' key),
its kind of value, where it lives in the game's record, RESTool's name of the same single field (taken in a table's
header and as a JSON key in its place), the table of things it names, and what it is in a few words. Beside them the
names the engine's values take (classes, sets of bits, animations). Read by tools/res_tool.py (the tables, the merge,
the JSON files), made into the C++ of LocoFix's merge (src/LocoFix/mod_fields.h, included by mods_merge.h) and into the
JSON schemas editors read (docs/schema/), so none of them can drift from the others: tools/test_mods.py runs --check.
Not from here, by hand in both languages: RESTool's own file layout (res_tool.py RT_OBJ, RT_WEAP, RT_CONSTANTS;
mods_merge.h the same), which is that tool's format, not our fields.

Kinds: i int, h int shown in hex, f float, c class (CLASS_NAMES), b raw bytes in hex (`size` of them), t text,
m multipliers by target (damageVs: "class:B_Unit x1.5, game:85 x2"; pairs of int32 target, int32 per mille),
g a type's colour (colour: one of COLOURS, or three levels "-40 -40 -40"; 4 bytes - red, green, blue as signed bytes and
the colour's number in COLOURS from 1, 0 for the levels -, none when empty),
p byte, u o w e r d sets of bits (SPRITE_TYPES, OBJECT_FLAGS, WEAPON_FLAGS, BEHAVES, CAR_ROLES: one of the two, BARS: one
of the three). Offsets: an object's in the part of
its record after its name (-1 its name, -2 its picture's file, -3 OWN: not in the record, OpenLocoland's own value kept
beside it by the merge and read by LocoFix), an animation's the number of its 17 values' block, a
weapon's in its record, a sound's file the number of the file (0-7).
"""
import json
import os
import sys
from collections import namedtuple

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
HEADER = os.path.join(REPO, "src", "LocoFix", "mod_fields.h")
SCHEMAS = os.path.join(REPO, "docs", "schema")

# The engine's names of values (docs/MODDING-constants.md: where each comes from). Every value has its spellings, any
# of them read in small or capital letters; the first is the one written: RESTool's, else the game's header's, else ours.
CLASS_NAMES = {0: ["B_Terrain", "TERRAIN"], 1: ["B_Object", "OBJECT"], 2: ["B_Unit", "UNIT", "B_Monster"],
               3: ["B_Building", "BUILDING"], 4: ["B_Plane", "AVIA", "B_AVIA"], 5: ["B_Cannon", "CANNON"],
               6: ["B_Primitive", "PRIMITIVE"], 7: ["B_Man"], 8: ["B_BuildedTerrain"], 9: ["B_Sprite", "SPRITE"],
               10: ["B_Frame", "FRAME"], 12: ["B_Linker", "LINKER"], 19: ["B_Text", "TEXT"],
               20: ["B_CivRobot", "CIV_ROBOT", "B_CIV_ROBOT"], 21: ["B_Engine", "ENGINE"], 22: ["B_Rail", "RAIL"],
               23: ["B_Region", "REGION"], 24: ["B_Depo", "DEPO"], 25: ["B_Creature", "CREATURE"],
               26: ["B_Balloon", "BALLOON"], 27: ["B_BigMissile", "MISSILE", "B_MISSILE"]}
# Sets of bits: names joined by | or + (U_Unit|U_Avia); a number alone is taken as it is.
SPRITE_TYPES = {0x1: ["U_Terrain", "TERRAIN"], 0x2: ["U_Object", "OBJECT"], 0x4: ["U_Unit", "UNIT", "U_Monster"],
                0x8: ["U_Avia", "AVIA"], 0x10: ["U_Menu", "MENU"], 0x20: ["U_RailWay", "RAILWAY"],
                0x40: ["U_Region", "REGION"], 0x80: ["U_TACTIC", "TACTIC"], 0x200: ["U_Cannon", "CANNON"],
                0x400: ["U_Sprite", "SPRITE"]}
OBJECT_FLAGS = {0x1: ["P_RandBirth"], 0x2: ["P_Gravity"], 0x4: ["P_Gravity2"], 0x8: ["P_BuildSizeToGridZ", "RAISES_GROUND"],
                0x10: ["P_Track"], 0x20: ["P_BuildVidZToGridZ"], 0x40: ["P_Map", "IN_GRID", "P_Hash"],
                0x80: ["P_BirthAsSmoke"], 0x100: ["P_Noise", "SCATTER"], 0x200: ["P_ZeroZ", "ON_GROUND"],
                0x400: ["P_RandSpeed", "HIDE"], 0x800: ["P_Gamma", "OWN_COLOURS"], 0x1000: ["P_Wind", "WIND"],
                0x2000: ["P_SkipMapEd"], 0x4000: ["P_Crush", "RUN_OVER"], 0x8000: ["P_AlwaysTop", "ON_TOP"],
                0x10000: ["P_Wave", "BOBBING"], 0x20000: ["P_InvisibleForEnemy", "OWN_ARMY_ONLY"],
                0x40000: ["P_CreateChildEnd"], 0x80000: ["P_VertDir"], 0x100000: ["P_MoveWithAnyDirection"],
                0x200000: ["P_Blur"], 0x400000: ["P_RandZSpeed"], 0x800000: ["P_DblLight"], 0x1000000: ["P_OnePhase"],
                0x2000000: ["P_NotChangeLinkerCoor", "GROUND_VARIANT"], 0x4000000: ["P_RadialDamage", "DAMAGE_FALLOFF"],
                0x8000000: ["P_SelfMoving"], 0x10000000: ["P_Bounce"], 0x20000000: ["P_HardwareDirect"],
                0x40000000: ["P_Ground", "P_MappedBuild"], 0x80000000: ["P_NotDamageForFriend", "SPARE_OWN_ARMY"]}
WEAPON_FLAGS = {0x1: ["P_AnyDirFire"], 0x2: ["P_FrontEye"], 0x4: ["P_DirectHead"], 0x8: ["P_RandomTarget"],
                0x10: ["P_InTurn"], 0x20: ["P_SelfDirecting"], 0x40: ["P_Moved", "PUSHABLE"], 0x80: ["P_AttackAnyArmy"],
                0x100: ["P_Thrower"], 0x200: ["P_Pusher"], 0x400: ["P_NotBreakAnimation"], 0x800: ["P_HomoRotate"],
                0x1000: ["P_MoveWithAnyDirection"], 0x2000: ["P_HaveHeadToFlagman"], 0x4000: ["P_HpToDirection"],
                0x8000: ["P_NotStopInAttack"], 0x10000: ["P_ImmediateFireToDirection"], 0x20000: ["P_Crusher"]}
BEHAVES = {0x1: ["beh_aggressive", "AGGRESSIVE"], 0x2: ["beh_active", "ACTIVE"], 0x4: ["beh_careful", "CAREFUL"],
           0x8: ["BEH_HAUNT", "HAUNT", "beh_random_move"], 0x10: ["BEH_BIGFIRE", "BIGFIRE"]}
CAR_ROLES = {0x1: ["ammo"], 0x2: ["repair"]}   # one of them (0 none): the game's car a mod's car works as, 45 or 85
BARS = {0x1: ["always"], 0x2: ["cursor"], 0x4: ["never"]}   # one of them (0: as the game decides): when a unit's bars are drawn
SETS = {"u": (SPRITE_TYPES, "a sprite type", "SPRITE_TYPES"), "o": (OBJECT_FLAGS, "a flag", "OBJECT_FLAGS"),
        "w": (WEAPON_FLAGS, "a flag", "WEAPON_FLAGS"), "e": (BEHAVES, "a behaviour", "BEHAVES"), "r": (CAR_ROLES, "a role", "CAR_ROLES"),
        "d": (BARS, "a way to draw the bars", "BARS")}
ANIMATIONS = ["STAND", "STOP_MOVE", "GO", "START_MOVE", "L_ROTATE", "R_ROTATE", "OPEN", "CLOSE", "FIGHT", "SALUT",
              "STAND_OPEN", "LOAD", "UNLOAD", "WOUND", "BIRTH", "DEATH", "DEATH2"]   # ANI_... of export.lgc
ANIMATION_ALIASES = {"BUILD": 1, "HIT": 7, "LINK": 11, "LAZY": 12, "CLASH": 12}         # export.lgc's other names

Field = namedtuple("Field", "name kind offset size restool names words")
OWN = -3   # an object type's field that is not in the game's record: OpenLocoland's own, kept beside it by the merge


def f(name, kind, offset, restool=None, names=None, words="", size=4):
    return Field(name, kind, offset, size, restool, names, words)


# The ready colours a type's colour may name (591): targets, not numbers - each is worked out for the type from the average
# colour of its picture, as the editor's KIND'S COLOUR buttons (editor_vid_colour.cpp READY, in this order).
COLOURS = ["dark stone", "ash", "sand", "rust", "moss"]
COLOUR_LEVEL = 127   # a level of red, green or blue: -127 (darkest) to 127, 0 leaves it


# An object type's switches: 1 on, 0 off, and in a JSON file also true and false (since 0.2.15-beta.5; beta.4 took only
# 1 and 0, and left a mod with "syncWithParent": true out). Both spellings make the same cell, so the same merged tables.
SWITCHES = ("syncWithParent", "ramHoldFire", "freeShots", "nightLight", "spreadFire")


# The key columns of the tables (a JSON file's thing is keyed by its file's name, or its "id")
KEYS = {"objects": [f("nvid", "k", None, "NVid", words="the object type's number (a mod's own: a name)")],
        "animations": [f("nvid", "k", None, "NVid", words="the object type"), f("anim", "k", None, words="which animation")],
        "weapons": [f("index", "k", None, words="the weapon's number (a mod's own: a name)")],
        "sounds": [f("index", "k", None, words="the sound's number (a mod's own: a name)")],
        "constants": [f("index", "k", None, words="the constant's number, 0-25")]}
FIELDS = {
    "objects": [
        f("name", "t", -1, "Name", words="the data's own label (the authors' Russian names); the player sees the names of "
                                          "the language packs (\"names\", lang\\<code>\\strings.ini)", size=0),
        f("spriteType", "u", 0x00, "SpriteType", words="what kind of thing it is (U_Unit, U_Object, U_Sprite ...)"),
        f("spriteClass", "c", 0x04, "SpriteClass", words="how the engine runs it (B_Unit, B_Engine, B_Object ...)"),
        f("flags", "o", 0x08, "Property", words="switches, joined by | (P_Map|P_Gamma)"),
        f("moveMask", "h", 0x0c, "MoveMask", words="what it bumps into"),
        f("sizeX", "f", 0x10, words="width in pixels; a new type may leave it out (or -1): measured from its picture"),
        f("sizeY", "f", 0x14, words="depth on the ground in pixels; left out (or -1): measured"),
        f("sizeZ", "f", 0x18, words="height in pixels; left out (or -1): measured"),
        f("maxHp", "i", 0x1c, "MaxHP", words="hit points"),
        f("speed", "f", 0x20, "MaxSpeed", words="top speed, px/s (999999: does not move)"),
        f("speedZ", "f", 0x24, "MaxZSpeed", words="top speed up and down"),
        f("acceleration", "f", 0x28, words="speeding up (999999: at once)"),
        f("deceleration", "f", 0x2c, words="slowing down (999999: at once)"),
        f("rotateTime", "f", 0x30, "RotationPeriod", words="milliseconds for a full turn (0: at once)"),
        f("weaponIndex", "i", 0x34, "NWeapon", "weapons", "its weapon: the game's (game:3), this mod's by name, mod:name, "
                                                         "or one written in place; its lifeTime, build time and icon too"),
        f("damageRadius", "f", 0x38, "DeathRange", words="how far its death's blast reaches"),
        f("damage", "i", 0x3c, "DeathDamage", words="the damage its death does around it"),
        f("linkOffsetX", "f", 0x40, words="where the thing linked on it sits: aside, to its right"),
        f("linkOffsetY", "f", 0x44, words="where the thing linked on it sits: ahead"),
        f("linkOffsetZ", "f", 0x48, words="where the thing linked on it sits: up"),
        f("linkNvid", "i", 0x4c, "LinkVid", "objects", "the thing linked on it (a gun on a car): the game's (game:26), this "
                                                       "mod's by name, mod:name, or one written in place; 0 none"),
        f("altitude", "f", 0x50, "TopZ", words="flying height, the highest step it climbs, how high it bobs"),
        f("unknown_54", "b", 0x54, words="28 bytes in hex the engine skips", size=28),
        f("nDir", "i", 0x70, "NoDir", words="how many directions (looks) its picture has, 1 or more"),
        f("gammaR", "i", 0x250, words="a shift of its colours, red (-255 to 255)"),
        f("gammaG", "i", 0x254, words="a shift of its colours, green"),
        f("gammaB", "i", 0x258, words="a shift of its colours, blue"),
        f("gammaA", "i", 0x25c, words="a shift of its colours, alpha"),
        f("scaleX", "f", 0x260, words="its drawing scale (1 for almost all)"),
        f("scaleY", "f", 0x264, words="its drawing scale"),
        f("scaleZ", "f", 0x268, words="its drawing scale"),
        f("imageFile", "t", -2, "VidName", words="its picture: the game's (vid/258.vid) or the mod's own file of that name",
          size=0),
        # OWN: OpenLocoland's own, kept beside the game's record (mods_merge.h Object::own, res_tool.py ModState.own)
        f("syncWithParent", "i", OWN, words="1: a part linked on another type (linkNvid) starts on its parent's frame, so the "
                                            "two animate in step; each parent keeps its own random start"),
        f("price", "i", OWN, words="what a factory takes for it, 0 or more, apart from its build time; without it the build "
                                   "time in seconds is the price"),
        f("carRole", "r", OWN, words="a car on the rails that works as one of the game's two: ammo fills the guns of its train "
                                     "as the ammunition car (45) does, repair mends it, lays mines and takes them away as the "
                                     "repair car (85)"),
        f("countsAs", "i", OWN, words="the game's type a new type counts as in the scripts' lists - who has won or lost, the "
                                      "points, the hit points by difficulty (GetVid(nvid,VID_BASE)): the game's number its "
                                      "base ends in (game:5) unless written; 0 none (a type made from nothing)"),
        f("nextGun", "i", OWN, names="objects", words="on a car: one more gun beside the one it links (linkNvid); on that gun: the "
                                                      "next one, up to eight. The mod's by name, mod:name, the game's (game:26), or "
                                                      "one written in place; 0 none"),
        f("gunAhead", "f", OWN, words="where a gun named by nextGun sits on its car: ahead of the car's middle, px"),
        f("gunRight", "f", OWN, words="where it sits: to the car's right, px (below 0: to its left)"),
        f("gunUp", "f", OWN, words="where it sits: up, px"),
        f("gunFacing", "f", OWN, words="the way it faces at rest, degrees from the car's front: 90 its right side, -90 its left"),
        f("gunArc", "f", OWN, words="how far it turns to either side of that, degrees (0 or 180: all round)"),
        f("shotsPerShell", "i", OWN, words="how many of its shots one shell of the car's store is, 1 to 64 (0: 1) - a light fast gun "
                                            "does not empty the store it shares"),
        f("ramHoldFire", "i", OWN, words="1 on a car: the guns of its train leave the train it is ordered to ram alone"),
        f("freeShots", "i", OWN, words="1 on a gun named by nextGun: it takes no shells from the car's store (rifles from the slits "
                                        "of a car that carries no gun)"),
        f("nightLight", "i", OWN, words="1: it belongs to the dark. A light (a colour box) gives the ground and what stands on it "
                                         "back the colours the night took, in its own colour, nothing by day; a picture is seen "
                                         "only while the street lamps are lit. 2: a light that is an ordinary one by day and "
                                         "gives back what the night took as it darkens; a picture seen always. A JSON file's true is read as 1, "
                                         "false as no field"),
        f("damagedPicture", "i", OWN, names="objects", words="the type whose picture is drawn while the thing has half its life or "
                                                             "less, with as many frames as its own: the mod's by name, mod:name, or "
                                                             "one written in place; 0 none"),
        f("spreadFire", "i", OWN, words="1 on a gun: on a train it takes a target no other gun of the train is shooting at, while there "
                                         "is one in its reach"),
        f("damageVs", "m", OWN, size=0, words="on what explodes (a shell, a rocket, a thing whose death hurts around it): its damage "
                                               "times a number for some targets - class:B_Unit x1.5, game:85 x2, tank x0.25 (a "
                                               "JSON object: {\"class:B_Unit\": 1.5}); 0 to 100, three decimals. The target's "
                                               "own type first, then the game's type it counts as, then its class"),
        f("minTargetHeight", "f", OWN, words="on a thing that fires (a gun on a car, one named by nextGun, a tower): it takes a target "
                                              "that is no flier only when it stands at least that many px above the ground under it - "
                                              "a gun on a fort's wall, not a robot -, a train's car never; fliers as always. 0: any"),
        f("colour", "g", OWN, size=0, words="the type's colour in every army, by day and by night: one of the editor's ready "
                                             "colours (dark stone, ash, sand, rust, moss), worked out from its picture, or three "
                                             "levels of red, green and blue, -127 (darkest) to 127, 0 leaving it - -40 -40 -40 "
                                             "(a JSON object: {\"red\": -40, \"green\": -40, \"blue\": -40}). A map's "
                                             "colour of the type wins. A unit takes it only when colours.tsv says own for it"),
        f("bars", "d", OWN, words="when a unit's bars (its health, its ammunition) are drawn: always - with the key I and under the "
                                  "cursor, also where the game draws none (a creature, a robot that does not fight); cursor - only "
                                  "under the cursor; never. Without it the game decides as before. Only the drawing: an enemy's "
                                  "hidden thing (a mine) stays hidden")],
    "animations": [
        f("frames", "i", 0, "NoFrame", words="frames per direction"),
        f("sfx", "i", 1, "SFX", "sounds", "the sound it plays: the game's (game:52), this mod's by name, mod:name, or one "
                                          "written in place; 0 none"),
        f("childForward", "f", 2, "ChildX", words="where what it throws starts: aside, to its right (the name says forward; the game puts it across)"),
        f("childSide", "f", 3, "ChildY", words="where what it throws starts: ahead (the name says side; the game puts it along its direction)"),
        f("childZ", "f", 4, "ChildZ", words="where what it throws starts: up"),
        f("childNvid", "i", 5, "ChildVid", "objects", "what it throws (a shell, smoke, a wreck): the game's (game:342), "
                                                      "this mod's by name, mod:name, or one written in place; 0 none"),
        f("childCount", "i", 6, "NoChild", words="how many")],
    "weapons": [
        f("kind", "u", 0x00, "SpriteType", words="what it aims at (U_Unit ...)"),
        f("flags", "w", 0x04, "Property", words="switches, joined by |"),
        f("length", "f", 0x08, "Length", words="a car's length on the rails"),
        f("mass", "f", 0x0c, "Weight", words="a car's mass"),
        f("power", "f", 0x10, "Power", words="a car's pulling force (more than its mass: a locomotive)"),
        f("detectRange", "f", 0x14, "DetectRange", words="how far it sees"),
        f("battleRange", "f", 0x18, "BattleRange", words="how far it fires (0: it does not)"),
        f("aim", "f", 0x1c, "WeaponAim", words="its aim"),
        f("reloadTime", "i", 0x20, "ReloadTime", words="milliseconds between shots"),
        f("buildTime", "i", 0x24, "BuildTime", words="milliseconds a factory takes; the price is that in seconds, unless the type has a price of its own"),
        f("lifeTime", "i", 0x28, words="how long a thing whose weaponIndex names this weapon lives, ms (999999: for ever)"),
        f("ammo", "i", 0x2c, words="the most shells it carries (999999: no end)"),
        f("army", "i", 0x30, "DefaultArmy", words="the army it is made for"),
        f("behave", "e", 0x34, "DefaultBehave", words="how a unit behaves (beh_aggressive: it fires by itself)"),
        f("iconFrame", "i", 0x38, words="its icon: the frame of the unit bar's picture"),
        f("priority", "i", 0x3c, words="how much enemies want it as a target"),
        f("unknown_40", "f", 0x40, words="the dead zone: it fires only at a target farther than this, px")],
    "sounds": [f("param", "p", 0, words="the game's unidentified byte (50 for its shots)", size=1)] +
              [f(f"file{i + 1}", "t", i, words=f"its WAV file number {i + 1} (wav/my_shot.wav)", size=0) for i in range(8)],
    "constants": [f("value", "i", 0, words="the constant's value")],
}
# A thing written in place in a JSON file, where a field names one, is named <owner>.<suffix> unless it has an "id"
IN_PLACE = {("objects", "linkNvid"): "link", ("objects", "weaponIndex"): "weapon", ("animations", "childNvid"): "child",
            ("animations", "sfx"): "sfx", ("objects", "nextGun"): "gun", ("objects", "damagedPicture"): "damaged"}


def columns(table):
    """A table's columns in their order: its keys, then its fields (res_tool.py COLUMNS) - what a mod may give."""
    return [k.name for k in KEYS[table]] + [x.name for x in FIELDS[table]]


def record_columns(table):
    """The columns of the game's own file (res_tool.py RECORD_COLUMNS: unpack, pack, a map's vids.tsv): without the
    fields OpenLocoland keeps beside the record (OWN)."""
    return [k.name for k in KEYS[table]] + [x.name for x in FIELDS[table] if x.offset != OWN]


def aliases(table):
    """RESTool's names of the same single fields, taken in their place: {RESTool's: ours}."""
    return {x.restool: x.name for x in KEYS[table] + FIELDS[table] if x.restool}


def references():
    """{(table, column): the table of things it names}."""
    return {(t, x.name): x.names for t in FIELDS for x in FIELDS[t] if x.names}


# ---------------------------------------------------------------- C++ ---------

def cpp():
    """src/LocoFix/mod_fields.h: the same lists for mods_merge.h."""
    q = json.dumps
    out = ["// The fields of the mods' things and the names of the engine's values: MADE by tools/mod_fields.py from its",
           "// description (python tools\\mod_fields.py), which tools/res_tool.py reads too - do not change it here, change it",
           "// there and run it. tools/test_mods.py checks this file is what it makes. Included by mods_merge.h.",
           "#pragma once", "", "#include <cstdint>", "", "namespace mods_merge {", ""]
    out += ["const char* const ANIMATIONS[17] = {" + ", ".join(q(a) for a in ANIMATIONS) + "};",
            "struct AnimationAlias {", "    const char* name;", "    int value;", "};",
            "const AnimationAlias ANIMATION_ALIASES[] = {" + ", ".join("{%s, %d}" % (q(k), v) for k, v in ANIMATION_ALIASES.items()) + "};",
            "// A value's spellings, read in small or capital letters; `written` marks the one res_tool writes, which the errors list.",
            "struct ClassName {", "    int value;", "    const char* name;", "    bool written;", "};",
            "const ClassName CLASSES[] = {" + ", ".join("{%d, %s, %s}" % (v, q(n), "true" if i == 0 else "false")
                                                       for v, ns in CLASS_NAMES.items() for i, n in enumerate(ns)) + "};",
            "struct BitName {", "    uint32_t bit;", "    const char* name;", "    bool written;", "};"]
    for kind, (names, _, cname) in SETS.items():
        out.append(f"const BitName {cname}[] = {{" + ", ".join("{0x%xu, %s, %s}" % (b, q(n), "true" if i == 0 else "false")
                                                              for b, ns in names.items() for i, n in enumerate(ns)) + "};")
    out += ["// A column: its kind (i int, h int in hex, f float, c class, b raw bytes in hex, t text, p byte, u o w e r d a set of",
            "// bits: BIT_SETS) and where it is in the record (objects: in the part after the name, -1 the name, -2 the picture,",
            "// -3 OWN_FIELD: not in the record, OpenLocoland's own value kept beside it in Object::own;",
            "// animations: the block of 17; weapons: in the record; sounds: the file's number).",
            "struct Column {", "    const char* name;", "    char kind;", "    int offset;", "    int size;", "};",
            f"constexpr int OWN_FIELD = {OWN};",
            "// RESTool's names of the same single fields, taken in a mod table's header (and as a JSON key) in their place.",
            "struct ColumnAlias {", "    const char* table;", "    const char* restool;", "    const char* ours;", "};",
            "const ColumnAlias COLUMN_ALIASES[] = {" + ", ".join("{%s, %s, %s}" % (q(t), q(r), q(o)) for t in FIELDS
                                                                  for r, o in aliases(t).items()) + "};"]
    for table, cname in (("objects", "OBJECT_COLUMNS"), ("animations", "ANIM_COLUMNS"), ("weapons", "WEAPON_COLUMNS"),
                         ("sounds", "SOUND_COLUMNS"), ("constants", "CONSTANT_COLUMNS")):
        out.append(f"const Column {cname}[] = {{" + ", ".join("{%s, '%s', %d, %d}" % (q(x.name), x.kind, x.offset, x.size)
                                                            for x in FIELDS[table]) + "};")
    out += ["// A field that names a thing: the table it names, and the suffix of a thing written in place there (<owner>.link).",
            "struct Reference {", "    const char* table;", "    const char* column;", "    const char* names;", "    const char* in_place;", "};",
            "const Reference REFERENCES[] = {" + ", ".join("{%s, %s, %s, %s}" % (q(t), q(c), q(n), q(IN_PLACE[(t, c)]))
                                                          for (t, c), n in references().items()) + "};",
            "// The ready colours a type's colour (kind g) may name, in the order of their numbers from 1; a level's reach.",
            "const char* const COLOURS[] = {" + ", ".join(q(c) for c in COLOURS) + "};",
            f"constexpr int COLOUR_LEVEL = {COLOUR_LEVEL};",
            "// An object type's switches: a JSON file's true and false are taken as 1 and 0.",
            "const char* const SWITCHES[] = {" + ", ".join(q(s) for s in SWITCHES) + "};",
            "", "}  // namespace mods_merge", ""]
    return "\n".join(out)


# ---------------------------------------------------------------- schemas ------

def value_schema(table, x):
    """A field's schema: what it takes, with the names an editor offers and the field's words."""
    if x.kind == "c":
        one = {"anyOf": [{"type": "integer"}, {"enum": [n for ns in CLASS_NAMES.values() for n in ns]}, {"type": "string"}]}
    elif x.kind in SETS:
        names = [n for ns in SETS[x.kind][0].values() for n in ns]
        one = {"anyOf": [{"type": "integer"}, {"type": "string", "examples": names}]}
    elif x.kind == "t":
        one = {"type": "string"}
    elif x.kind == "m":
        one = {"anyOf": [{"type": "object", "additionalProperties": {"type": "number", "minimum": 0, "maximum": 100}},
                         {"type": "string"}]}
    elif x.kind == "g":
        level = {"type": "integer", "minimum": -COLOUR_LEVEL, "maximum": COLOUR_LEVEL}
        one = {"anyOf": [{"enum": COLOURS},
                         {"type": "object", "additionalProperties": False, "patternProperties": {"^x-": {}},
                          "properties": {"note": {}, "red": level, "green": level, "blue": level}},
                         {"type": "string", "examples": ["-40 -40 -40"]}]}
    elif x.kind == "b":
        one = {"type": "string", "pattern": "^([0-9a-fA-F]{2} ?){0,%d}$" % x.size}
    elif table == "objects" and x.name in SWITCHES:
        one = {"type": ["number", "string", "boolean"]}
    else:
        one = {"type": ["number", "string"]}
    if x.names:
        one = {"anyOf": [{"type": "integer"}, {"type": "string"}, {"$ref": f"{x.names[:-1]}.schema.json"}]}
    one = dict(one, description=x.words)
    return {"anyOf": [one, {"type": "null", "description": "null: 0, or nothing (a value of its base taken away)"}]}


def thing_schema(table, title):
    props = {"format": {"const": 1, "description": "the files' format: 1"},
             "$schema": {"type": "string"},
             "note": {"description": "free text: a comment the game skips"},
             "id": {"type": "string", "description": "the name of a thing written in place (a file's own thing is named by the file)"},
             "base": {"type": "string", "description": "start from a thing of the game (game:25) or of a mod in depends (mod:name)"},
             "changes": {"type": "string", "description": "change a thing that exists - the game's (game:258) or another mod's "
                                                         "(mod:name) - instead of adding one"}}
    for x in FIELDS[table]:
        props[x.name] = value_schema(table, x)
    for r, o in aliases(table).items():
        if o in props:
            props[r] = dict(value_schema(table, next(x for x in FIELDS[table] if x.name == o)),
                            description=f"RESTool's name of {o}")
    if table == "objects":
        anim = {"type": "object", "additionalProperties": False, "patternProperties": {"^x-": {}},
                "properties": dict({"note": {}}, **{x.name: value_schema("animations", x) for x in FIELDS["animations"]},
                                   **{r: value_schema("animations", next(x for x in FIELDS["animations"] if x.name == o))
                                      for r, o in aliases("animations").items() if o != "nvid"})}
        props["animations"] = {"type": "object", "description": "its animations by name, each with its fields; null takes one away",
                               "propertyNames": {"enum": ANIMATIONS + list(ANIMATION_ALIASES) + ["ANI_" + a for a in ANIMATIONS]},
                               "additionalProperties": {"anyOf": [anim, {"type": "null"}]}}
        props["palette"] = {"description": "where the editor offers it: false not at all; a part written in place is offered only "
                                           "with a palette block",
                            "anyOf": [{"type": "boolean"},
                                      {"type": "object", "additionalProperties": False, "patternProperties": {"^x-": {}},
                                       "properties": {"note": {}, "group": {"type": "string", "description": "a group of the editor's "
                                                                            "palette (GroupTrainCombat ...); none: MODS"},
                                                      "army": {"enum": [0, 1, 2, 3], "description": "placed for: 0 ours, 1 the "
                                                                                                    "enemy's, 2 neutral, 3 pirates"}}}]}
        props["names"] = {"type": "object", "description": "its names for the player, by language (en, pl, de, cs, hu, ru)",
                          "propertyNames": {"pattern": "^([a-z]{2,3}|note|x-.*)$"}, "additionalProperties": {"type": "string"}}
    return {"$schema": "http://json-schema.org/draft-07/schema#", "$id": f"{table[:-1]}.schema.json",
            "title": title, "type": "object", "additionalProperties": False, "patternProperties": {"^x-": {}},
            "properties": props}


def schemas():
    """{file name: schema}: one for each kind of thing's file, and mod.json's."""
    out = {"object.schema.json": thing_schema("objects", "An object type of an OpenLocoland mod (objects/<name>.json)"),
           "weapon.schema.json": thing_schema("weapons", "A weapon of an OpenLocoland mod (weapons/<name>.json)"),
           "sound.schema.json": thing_schema("sounds", "A sound of an OpenLocoland mod (sounds/<name>.json)")}
    for name in out:
        out[name]["required"] = []
    out["mod.schema.json"] = {
        "$schema": "http://json-schema.org/draft-07/schema#", "$id": "mod.schema.json",
        "title": "An OpenLocoland mod's mod.json", "type": "object", "required": ["format"], "additionalProperties": False,
        "patternProperties": {"^x-": {}},
        "properties": {"format": {"const": 1}, "$schema": {"type": "string"}, "note": {},
                       "id": {"type": "string", "description": "the mod's folder's name"},
                       "name": {"type": "string", "description": "the name the launcher and the MODS page show"},
                       "version": {"type": "string", "description": "1.0; the newest copy of a mod is used"},
                       "author": {"type": "string"}, "description": {"type": "string"},
                       "openlocoland": {"type": "string", "description": "the OpenLocoland version it needs at least (0.2.15)"},
                       "depends": {"type": "array", "items": {"type": "string", "pattern": "^[A-Za-z0-9_-]+( *>= *[0-9][0-9.]*)?$"},
                                   "description": "the mods (folders' names) it needs and builds on; \"plants >= 1.2\": that version or newer"},
                       "optional": {"type": "array", "items": {"type": "string", "pattern": "^[A-Za-z0-9_-]+$"},
                                    "description": "mods it can work with: loaded first when they are there, nothing fails when not"},
                       "incompatible": {"type": "array", "items": {"type": "string", "pattern": "^[A-Za-z0-9_-]+$"},
                                        "description": "mods it does not work with: of the two, the one applied later is left out"},
                       "enabled": {"type": "boolean", "description": "false leaves the mod out"},
                       "order": {"type": "array", "items": {"type": "string"},
                                 "description": "objects/ files read first, in this order: the order the types are numbered and offered"},
                       "scripts": {"type": "array", "items": {"type": "string", "pattern": "^[^\\\\/:]+\\.lgc$"},
                                   "description": "the files of its scripts folder in the order to join them (without it: by their names)"},
                       "everyMap": {"type": "boolean", "description": "true: its script runs on every map played while the mod is "
                                    "on, the game's missions too (since 0.2.15-beta.5; write \"openlocoland\": \"0.2.15-beta.5\")"},
                       "categories": {"description": "kept for later: not supported yet"}}}
    return {name: json.dumps(s, indent=2, ensure_ascii=False) + "\n" for name, s in out.items()}


def made():
    """{path: text} of everything made from the description."""
    out = {HEADER: cpp()}
    for name, text in schemas().items():
        out[os.path.join(SCHEMAS, name)] = text
    return out


def check():
    """The files made from the description that differ from what it makes now (their paths)."""
    return [p for p, text in made().items()
            if not os.path.isfile(p) or open(p, encoding="utf-8", newline="").read() != text]


def main(argv):
    if argv == ["--check"]:
        bad = check()
        for p in bad:
            print(f"{os.path.relpath(p, REPO)}: not what tools/mod_fields.py makes - run it")
        return 1 if bad else 0
    for p, text in made().items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(text)
        print(os.path.relpath(p, REPO))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
