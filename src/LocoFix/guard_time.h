// The time the script guards take (script_safety.cpp, world_script.cpp, live_objects.cpp): the processor's cycles
// inside them, summed, and said in LocoFix.log as the game ends against the time it ran (script_safety_report) - the
// guards' own cost, which a frame rate in a shared test box cannot tell from its noise.
#pragma once

#include <intrin.h>

extern unsigned long long g_guard_cycles;

struct GuardTimer {
    unsigned long long start = __rdtsc();
    ~GuardTimer() { g_guard_cycles += __rdtsc() - start; }
};
