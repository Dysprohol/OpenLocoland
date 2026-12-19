// A neutral train's own NEUTRAL TRAINS: how the enemy's guns stand to this one train, in the place of the map's value
// (train_stance.cpp; the rule is army_roles.cpp's army_target_rule; editor-mission.md "A train's own NEUTRAL TRAINS").
#pragma once
#include <cstdint>

namespace train_stance {

// The command that carries it, kept in each car's command stack as the map saves it (as unit_state.h's):
// {ACT_TRAIN_STANCE, the value, 0, MAGIC}. A car without the command: AS_MAP.
constexpr int ACT_TRAIN_STANCE = 175;
constexpr int MAGIC = 0x636e7453;   // "Stnc"
constexpr int AS_MAP = 0, FIRES = 1, ONLY_WHEN_HIT = 2, NEVER = 3;

// The car's value.
int value(uint8_t* car);
// Sets it (AS_MAP takes the command away, so the car is saved as it always was).
void set(uint8_t* car, int value);

}  // namespace train_stance

// frame_limit.cpp's Level_Load wrapper, after the level is loaded: in a level that is played every car that carries
// the command is named to factions.cpp and the command leaves the stack (the engine never sees it); in the editor's
// held level it stays.
void train_stance_level_loaded(void* world, bool held);
