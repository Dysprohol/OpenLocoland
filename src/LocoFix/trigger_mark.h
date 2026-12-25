// Triggers: an object appears or goes when a train of an army enters a region or takes a money crate (trigger_mark.cpp;
// editor-mission.md "Triggers").
#pragma once
#include <cstdint>
#include <vector>

namespace trigger_mark {

// The command that marks an object, kept in its command stack as the map saves it, as target_mark.h's:
// {ACT_TRIGGER, kind, trigger + army * 256, MAGIC} - an act the engine does not have.
constexpr int ACT_TRIGGER = 176;
constexpr int MAGIC = 0x67697254;   // "Trig"
constexpr int APPEARS = 1, GOES = 2, AREA = 3, CRATE = 4;   // the kinds: an object's, a region's, a crate's
constexpr int ANYONE_BIT = 1024;    // the mark's third value: number + army * 256, + this for ANYONE's train
constexpr int UNKNOWN = 15;         // value(): any other kind (a hand-edited map) - taken out at a level's load as the others
constexpr int CRATE_NEAR = 90;      // px: a crate never seen with a goal - the nearest engine within this of where it lay
constexpr int MAX = 255;            // triggers of a map, numbered 1..MAX: the mark's 8 bits of the number

struct Mark {
    int kind = 0;      // 0 none
    int trigger = 0;   // 1..MAX
    int army = 0;      // a region's or a crate's: whose train sets it off (TRAIN OF / TAKEN BY) - not a role: the zero of an unmarked object
    bool anyone = false;   // ... or ANYONE's: whoever's train (the mark's bit 10; army then as it was, which an older game takes)
};
Mark get(uint8_t* o);
// Marks it (kind 0 takes the mark away).
void set(uint8_t* o, const Mark& m);
// The mark as one number (the editor's history keeps it), and back - the trigger's in bits 0-14, ON LEVELS' in 15-16.
int value(uint8_t* o);
void set_value(uint8_t* o, int v);

// ON LEVELS (569; editor-mission.md "Levels"): an object there only from a level of the game up - the missions' way
// (l08, l10: more of the enemy's guns on NORMAL and again on HARD, never fewer). A command of its stack as the trigger's:
// {ACT_TRIGGER, from, 0, MAGIC_LEVEL}, from 2 (NORMAL and HARD) or 3 (HARD); none: every level. In play the script's
// first frame asks TriggerFire(-level) with GetDifficulty() - NORMAL in a match on both machines - and the objects of a
// higher level go.
constexpr int MAGIC_LEVEL = 0x6c76654c;   // "Levl"
constexpr int LEVEL_SHIFT = 15, LEVEL_MASK = 3 << LEVEL_SHIFT;
int level(uint8_t* o);                    // 2 or 3; 0 every level
void set_level(uint8_t* o, int from);
bool can_level(uint8_t* o);               // a car, or an object that is no unit, rail, region or crate
std::vector<uint8_t*> leveled();          // the map's objects with a level of their own

// What may carry which mark: a region an AREA, the money crate a CRATE, a rail APPEARS only, any other object that is
// no unit, car, region or crate APPEARS or GOES.
bool can_source(uint8_t* o);
bool can_change(uint8_t* o);
bool can_go(uint8_t* o);

struct Source {
    uint8_t* o;
    Mark mark;
    int nvid;
    float x, y, z;
    float w, h;   // a region's width and height (its rectangle round x, y - z on the screen), 0 for a crate
};
// The map's regions and crates that are triggers, by their numbers (the removed ones left out).
std::vector<Source> sources();
// The objects marked to appear or go with trigger t (0: every one).
std::vector<uint8_t*> changes(int trigger);
// The lowest number no trigger has, 0 when all MAX are taken.
int next_free();

}  // namespace trigger_mark

// frame_limit.cpp's Level_Load wrapper, after the level is loaded: in play the marks go out of the stacks, the objects
// of each trigger are kept and the APPEARS ones taken out of the world until their trigger happens; in the editor the
// marks stay.
void trigger_mark_level_loaded(void* world, bool held);
// TriggerFire(t), the script's extern 181: trigger t's objects appear or go (restart.cpp's hook of Script_CallExtern);
// TriggerFire(-n): the level is n - the objects of a higher one go (ON LEVELS), a car as RemoveCar takes it.
bool triggers_extern(uint8_t* world, int function);
// editor_edit.cpp: an object out of the world as the editor's delete takes it (a rail with its points and links, the
// cars by it finding their links again) and back as its undo brings it.
void edit_trigger_hide(uint8_t* o);
void edit_trigger_show(uint8_t* o);
