// A mod's script that runs away - a loop that never ends, a function that calls itself for ever - is stopped, and the
// map goes on (docs/dev/mods.md "A mod's script").
//
// The interpreter (Script_CallFunction 0x43c940) runs main() once a frame, and GameTact() inside it calls ModsTact()
// (mods_scripts.cpp's level.lgc), which calls the mods' MapInit() and MapLoop(). A loop of a script is a jump back:
// while / for / goto end in opcode 0x1c with a negative offset, do-while in 0x18 (a conditional jump) back; a call is
// 0x1e. The interpreter's switch takes those three from its jump table (0x43d85c, slots 5, 8 and 10); the slots point
// at stubs of ours that count, for the World's script machine only, every jump back and every call made by code that
// lies between the mods' first function and ModsTact() - the mods' code and nothing else: the map's own code, every
// original mission, is never counted. The count starts again at each call of ModsTact(). Past LIMIT in one step of the
// game the step's script ends there (the interpreter's position set to the code's end: its loop stops and puts the
// value stack back where it was before main(), as after a return), the call in ModsTact() that was running - the mod's
// MapLoop(), or its MapInit() and then its MapLoop() too - becomes a "push 0" of the same size (0x01, the operand
// left), so it never runs again on this level, and logs\mods.txt says which mod and which of its functions. The next
// step plays on with the rest. A count, not a time: the same on every computer (multiplayer will be lockstep).
#include "patch.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

void mods_scripts_line(const std::string& text);              // mods_scripts.cpp: LocoFix.log and logs\mods.txt
std::string mods_scripts_owner(const std::string& function);  // mods_scripts.cpp: "<id>'s Name" of a mod's function
void mods_guard_timing_said();                                 // below: the tests' timing of main()

namespace {

constexpr uintptr_t JUMP_TABLE = 0x43d85c;   // Script_CallFunction's switch: the case of each slot
constexpr int SLOT_JUMP_IF = 5, SLOT_JUMP = 8, SLOT_CALL = 10;
constexpr uintptr_t CASE_JUMP_IF = 0x43d243, CASE_JUMP = 0x43d29e, CASE_CALL = 0x43d332;
constexpr uintptr_t LOOP_END = 0x43d6e9;     // cmp ebx, [ebp+0x38] / jl: the next opcode, or the end
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t WORLD_SCRIPT = 0x14c;
constexpr size_t SCRIPT_SYMBOL_COUNT = 0x14, SCRIPT_SYMBOLS = 0x1c, SCRIPT_CODE = 0x34, SCRIPT_CODE_SIZE = 0x38;
constexpr uint32_t LIMIT = 1000000;          // jumps back and calls of the mods' code in one step of the game

// read by the stubs
uint8_t* g_script = nullptr;   // the World's script machine while its level has mods' scripts, else null
int g_lo = 0, g_hi = 0;        // the mods' code: [first mod function, ModsTact)
int g_tact = -1, g_tact_end = 0;
int g_site = -1;               // the opcode of the call in ModsTact being run, -1 none
uint32_t g_count = 0;
uint32_t g_limit = LIMIT;
uintptr_t g_case_jump_if = CASE_JUMP_IF, g_case_jump = CASE_JUMP, g_case_call = CASE_CALL, g_loop_end = LOOP_END;
uint64_t g_counted = 0, g_steps = 0;   // for the level's line: what a step of the mods' code costs

struct Function {
    int at;
    std::string name;
};
std::vector<Function> g_functions;   // the script's functions by their code, for naming the one that ran away

std::string function_at(int ip) {
    std::string name;
    for (const Function& f : g_functions)
        if (f.at <= ip) name = f.name;
    return name;
}

// The call at `site` in ModsTact (0x1e and the callee's offset) made a push of the same size.
void disable(int site) {
    uint8_t* code = *reinterpret_cast<uint8_t**>(g_script + SCRIPT_CODE);
    if (site >= g_tact && site + 5 <= g_tact_end && code[site] == 0x1e) code[site] = 0x01;
}

int call_target(int site) {
    const uint8_t* code = *reinterpret_cast<uint8_t**>(g_script + SCRIPT_CODE);
    int target = 0;
    std::memcpy(&target, code + site + 1, 4);
    return target;
}

void __cdecl stopped(int ip) {
    const std::string where = function_at(ip - 1);
    std::string entry = "-", also;
    if (g_site >= 0) {
        const int target = call_target(g_site);
        for (const Function& f : g_functions)
            if (f.at == target) entry = f.name;
        disable(g_site);
        // a MapInit that ran away: its mod's MapLoop is not run either
        if (entry.size() > 9 && entry.compare(entry.size() - 9, 9, "__MapInit") == 0) {
            const std::string loop = entry.substr(0, entry.size() - 7) + "MapLoop";
            int loop_at = -1;
            for (const Function& f : g_functions)
                if (f.name == loop) loop_at = f.at;
            const uint8_t* code = *reinterpret_cast<uint8_t**>(g_script + SCRIPT_CODE);
            for (int s = g_tact; loop_at >= 0 && s + 5 <= g_tact_end; ++s)
                if (code[s] == 0x1e && call_target(s) == loop_at) {
                    disable(s);
                    also = ", and its MapLoop() is not run either";
                }
        }
    }
    char text[768];
    std::snprintf(text, sizeof text,
                  "%s ran past %u jumps back and calls in one step of the game (in %s) - the count is of all the mods' scripts "
                  "together in that step, so a busy mod before it counts too - stopped: %s does not run again on this level%s; the "
                  "map goes on",
                  mods_scripts_owner(entry).c_str(), g_limit, mods_scripts_owner(where).c_str(), mods_scripts_owner(entry).c_str(),
                  also.c_str());
    mods_scripts_line(text);
    g_count = 0;
    g_site = -1;
}

// 0x1c: jump; 0x18: pop, jump when 0. A jump back of the mods' code counts.
__declspec(naked) void jump_stub() {
    __asm {
        cmp ebp, g_script
        jne plain
        cmp ebx, g_lo
        jl plain
        cmp ebx, g_hi
        jge plain
        cmp dword ptr [edi + ebx], 0
        jge plain
        inc g_count
        push eax
        mov eax, g_count
        cmp eax, g_limit
        pop eax
        ja stop
    plain:
        jmp dword ptr [g_case_jump]
    stop:
        pushad
        pushfd
        push ebx
        call stopped
        add esp, 4
        popfd
        popad
        mov ebx, dword ptr [ebp + 0x38]
        jmp dword ptr [g_loop_end]
    }
}

__declspec(naked) void jump_if_stub() {
    __asm {
        cmp ebp, g_script
        jne plain
        cmp ebx, g_lo
        jl plain
        cmp ebx, g_hi
        jge plain
        cmp dword ptr [edi + ebx], 0
        jge plain
        inc g_count
        push eax
        mov eax, g_count
        cmp eax, g_limit
        pop eax
        ja stop
    plain:
        jmp dword ptr [g_case_jump_if]
    stop:
        pushad
        pushfd
        push ebx
        call stopped
        add esp, 4
        popfd
        popad
        mov ebx, dword ptr [ebp + 0x38]
        jmp dword ptr [g_loop_end]
    }
}

// 0x1e: call. A call of ModsTact starts the count; a call made in ModsTact is the mod's entry being run; a call made by
// the mods' code counts.
__declspec(naked) void call_stub() {
    __asm {
        cmp ebp, g_script
        jne plain
        push eax
        mov eax, dword ptr [edi + ebx]
        cmp eax, g_tact
        jne not_tact
        mov eax, g_count
        add dword ptr [g_counted], eax
        adc dword ptr [g_counted + 4], 0
        add dword ptr [g_steps], 1
        adc dword ptr [g_steps + 4], 0
        mov g_count, 0
        mov g_site, -1
        jmp done
    not_tact:
        cmp ebx, g_tact
        jl not_site
        cmp ebx, g_tact_end
        jge not_site
        lea eax, [ebx - 1]
        mov g_site, eax
        jmp done
    not_site:
        cmp ebx, g_lo
        jl done
        cmp ebx, g_hi
        jge done
        inc g_count
        mov eax, g_count
        cmp eax, g_limit
        ja stop
    done:
        pop eax
    plain:
        jmp dword ptr [g_case_call]
    stop:
        pop eax
        pushad
        pushfd
        push ebx
        call stopped
        add esp, 4
        popfd
        popad
        mov ebx, dword ptr [ebp + 0x38]
        jmp dword ptr [g_loop_end]
    }
}

}  // namespace

// mods_scripts.cpp, after a level loaded with mods' scripts joined (`on`), or without (`on` false): the mods' code and
// ModsTact found among the World script's functions.
void mods_guard_level_loaded(bool on) {
    mods_guard_timing_said();
    if (g_script && g_steps)
        patch::log("mods: the mods' scripts made %.1f jumps back and calls a step on average over %llu steps", double(g_counted) / double(g_steps),
                   static_cast<unsigned long long>(g_steps));
    g_script = nullptr;
    g_lo = g_hi = 0;
    g_tact = -1;
    g_tact_end = 0;
    g_site = -1;
    g_count = 0;
    g_counted = g_steps = 0;
    g_functions.clear();
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!on || !world) return;
    uint8_t* script = world + WORLD_SCRIPT;
    const int count = *reinterpret_cast<int*>(script + SCRIPT_SYMBOL_COUNT);
    const uint8_t* symbols = *reinterpret_cast<uint8_t**>(script + SCRIPT_SYMBOLS);
    const int code_size = *reinterpret_cast<int*>(script + SCRIPT_CODE_SIZE);
    if (!symbols || count <= 0) return;
    int lo = -1, tact = -1;
    for (int i = 0; i < count; ++i) {
        const uint8_t* s = symbols + i * 0x18;
        if (s[4] != 3) continue;   // a script function
        const char* name = *reinterpret_cast<char* const*>(s);
        const int at = *reinterpret_cast<const int*>(s + 0xc);
        if (!name) continue;
        g_functions.push_back({at, name});
        if (std::strncmp(name, "mod_", 4) == 0 && (lo < 0 || at < lo)) lo = at;
        if (std::strcmp(name, "ModsTact") == 0) tact = at;
    }
    std::sort(g_functions.begin(), g_functions.end(), [](const Function& a, const Function& b) { return a.at < b.at; });
    if (lo < 0 || tact < lo) return;
    int end = code_size;
    for (const Function& f : g_functions)
        if (f.at > tact && f.at < end) end = f.at;
    g_lo = lo;
    g_hi = tact;
    g_tact = tact;
    g_tact_end = end;
    if (const char* limit = std::getenv("LOCOFIX_MOD_SCRIPT_LIMIT"))   // the tests' own limit (a timing with none: 0)
        g_limit = std::strtoul(limit, nullptr, 10) ? std::strtoul(limit, nullptr, 10) : 0xffffffffu;
    g_script = script;
}

// ---- the tests' timing (LOCOFIX_SCRIPT_TIMING=1): main() timed every step, the average said as the level changes ----
namespace {
constexpr uintptr_t MAIN_CALL = 0x4236fb;   // GameWorld_Run: call World_CallScript(this, -1, 0, 0) - main(), once a frame
constexpr uintptr_t WORLD_CALL_SCRIPT = 0x41f590;
using CallScript_t = int(__fastcall*)(void* world, void* edx, int function, void* object, int arg);
LARGE_INTEGER g_frequency;
bool g_guard_off = false;
long long g_main_ticks = 0, g_main_calls = 0;

int __fastcall timed_main(void* world, void* edx, int function, void* object, int arg) {
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    const int r = reinterpret_cast<CallScript_t>(WORLD_CALL_SCRIPT)(world, edx, function, object, arg);
    QueryPerformanceCounter(&b);
    g_main_ticks += b.QuadPart - a.QuadPart;
    if (++g_main_calls == 1000) {   // a line every 1000 steps: a test reads the last ones
        patch::log("script timing: main() took %.2f us a step on average over 1000 steps (the guard's counting %s); the mods' code made %.1f "
                   "jumps back and calls a step",
                   double(g_main_ticks) * 1e6 / double(g_frequency.QuadPart) / 1000.0, g_guard_off ? "off - no stubs" : "on",
                   g_steps ? double(g_counted) / double(g_steps) : 0.0);
        g_main_ticks = g_main_calls = 0;
        g_counted = g_steps = 0;
    }
    return r;
}
}  // namespace

void mods_guard_timing_said() {
    if (g_main_calls)
        patch::log("script timing: main() took %.2f us a step on average over %lld steps (the guard's counting %s)",
                   double(g_main_ticks) * 1e6 / double(g_frequency.QuadPart) / double(g_main_calls), g_main_calls,
                   std::getenv("LOCOFIX_MOD_SCRIPT_GUARD") && std::strcmp(std::getenv("LOCOFIX_MOD_SCRIPT_GUARD"), "0") == 0 ? "off" : "on");
    g_main_ticks = g_main_calls = 0;
}

void install_mods_guard() {
    if (const char* timing = std::getenv("LOCOFIX_SCRIPT_TIMING"); timing && std::strcmp(timing, "1") == 0) {
        uint8_t call[5] = {0xE8};
        const int32_t rel = static_cast<int32_t>(WORLD_CALL_SCRIPT - (MAIN_CALL + 5));
        std::memcpy(call + 1, &rel, 4);
        if (patch::check(MAIN_CALL, call, sizeof call)) {
            QueryPerformanceFrequency(&g_frequency);
            patch::write_call(MAIN_CALL, nullptr, 0, reinterpret_cast<void*>(&timed_main), 5);
            patch::log("script timing: main() is timed (LOCOFIX_SCRIPT_TIMING)");
        }
    }
    if (const char* off = std::getenv("LOCOFIX_MOD_SCRIPT_GUARD"); off && std::strcmp(off, "0") == 0) {
        g_guard_off = true;
        patch::log("mods' scripts: the guard is off (LOCOFIX_MOD_SCRIPT_GUARD=0, a test's timing)");
        return;
    }
    const uintptr_t want[3] = {CASE_JUMP_IF, CASE_JUMP, CASE_CALL};
    const int slots[3] = {SLOT_JUMP_IF, SLOT_JUMP, SLOT_CALL};
    for (int i = 0; i < 3; ++i)
        if (*reinterpret_cast<uintptr_t*>(JUMP_TABLE + 4 * slots[i]) != want[i]) {
            patch::log("skipped the mods' scripts' guard: Script_CallFunction's jump table is not as expected");
            return;
        }
    const uint8_t loop_end[] = {0x3B, 0x5D, 0x38};   // cmp ebx, [ebp+0x38]
    const uint8_t jump[] = {0x03, 0x1C, 0x1F};       // add ebx, [edi+ebx]
    if (!patch::check(LOOP_END, loop_end, sizeof loop_end) || !patch::check(CASE_JUMP, jump, sizeof jump)) {
        patch::log("skipped the mods' scripts' guard: unexpected bytes in Script_CallFunction");
        return;
    }
    void* stubs[3] = {reinterpret_cast<void*>(&jump_if_stub), reinterpret_cast<void*>(&jump_stub), reinterpret_cast<void*>(&call_stub)};
    for (int i = 0; i < 3; ++i) patch::write(JUMP_TABLE + 4 * slots[i], &stubs[i], 4);
    patch::log("mods' scripts: the mod whose script runs when all the mods' scripts together pass %u jumps back and calls in one "
               "step is stopped", LIMIT);
}
