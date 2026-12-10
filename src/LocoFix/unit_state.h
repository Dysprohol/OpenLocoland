// A train car's life and ammunition as the map's author set them (unit_state.cpp).
#pragma once
#include <cstdint>

namespace unit_state {

// The command that carries them, kept in the car's command stack as the map saves it:
// {ACT_UNIT_STATE, life in percent of the army's full value or -1 (full), shells or -1 (full), MAGIC}.
constexpr int ACT_UNIT_STATE = 171;
constexpr int MAGIC = 0x74617453;   // "Stat"

// What the car carries: its life in percent, -1 when it is full (or nothing is set).
int life(uint8_t* car);
// Its shells, -1 when it has the full load (or nothing is set).
int shells(uint8_t* car);
// Sets both (-1: full; both -1 takes the command away, so the car is saved as it always was) and shows them at once:
// the car's hit points and its turret's (a gun car's health bar is its turret's) and its shells.
void set(uint8_t* car, int life, int shells);
// The life and shells it carries (full when it carries nothing) put on the car again - after its army changed, whose
// full value is another.
void apply(uint8_t* car);
// The full load of the car's gun, 0 for none or no limit.
int max_shells(uint8_t* car);

}  // namespace unit_state

// frame_limit.cpp's Level_Load wrapper: every car that carries the command gets its life and shells; in a level that
// is played the command leaves the stack (the engine never sees it), in the editor's held level it stays.
void unit_state_level_loaded(void* world, bool held);
