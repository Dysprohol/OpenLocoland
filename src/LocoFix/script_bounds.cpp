// The script compiler's and interpreter's own bounds (docs/dev/engine.md "What a map's script may do").
//
// The compiler (Script_CompileTopLevel 0x43bc10, Script_SkipSpace 0x439040, Script_CompilePrimary 0x43a1e0):
//  - a call of a declared function (`extern Name(params) N;`) is written as ONE byte of bytecode, N itself, the
//    interpreter's opcode, and the call pushes as many values as the declaration has parameters. N under 65 is one of
//    the interpreter's own opcodes (a variable's access, a jump, a return: taken with no operand of its own), N over
//    255 is cut to its low byte, and a count lower than the function's makes it take values that are not its
//    arguments. Now a call is compiled only when the function is in script_externs_table.h with that count - every
//    declaration of the game's scripts, LocoFix's, and the engine's (tools/script_externs_table.py) - else the
//    compiler's own error, the file and line in error.log (and the editor's message, CustomMapScriptError);
//  - #include "name": the name was copied into 1024 bytes of the compiler's stack up to its closing '"' or '>', with
//    nothing but the source's end to stop it. Now its 1024th character is the compiler's error; and the file is
//    opened only when the name is a path inside the game's folder (script_paths::include_name: relative, no "..",
//    no device, at most 260 characters) - every included file, also one that includes another;
//  - a string variable's initial text (string s = "...") was read into about 4 KB of the compiler's stack up to its
//    closing quote: now one of over 4000 characters is the compiler's error;
//  - #define: its use is replaced in place, the text put IN FRONT of the read position (each source is read at
//    sourceBuffer + 0xfe2 for that), so a value longer than its name moves the position back, and one that names
//    itself or a long one moved it before the buffer and wrote there. Now the compiler's error when the text would
//    start before the buffer.
// The interpreter (Script_CallFunction 0x43c940): a variable's slot with an index - an array's element, a pointer
// variable's - is held to the script's own variables (the slots the compiler gave them: the stack's count after the
// compile, script_bounds_compiled), not the whole value stack: above them lie each call's frame - the caller's stack
// count and the return position, which the return takes back - and the values being computed. An index outside them
// uses the first value, counted in LocoFix.log. An index from one variable into another of the script's own goes on as
// before (the game's scripts may do so by mistake): LocoFix.log names the variable, the first times.
//
// The interpreter's values, frames and position (the same function):
//  - each operation takes its operands from the top of the value stack, and tested only that the count was not below
//    the call's frame - after the operation had run. A call of a function that gives no value (a script function that
//    returns none, an engine function that pushes nothing) used as a value leaves one value less: the operation then
//    took the frame's own slot under it - the caller's return position - and an operator wrote its result there, so
//    the return went to a position the script had computed (inside another instruction's operand, past the function
//    table's check). Now before every operation (the loop's top, 0x43cb37) the values it takes must be above the frame:
//    each engine function's count (script_externs_table.h, POPS), 1 or 2 for the interpreter's own. When some are
//    missing, copies of the values under the frame are put above it in their place and the operation runs on them: it
//    reads what it read before (the game's scripts get the same value), and the frame's slots stay as the call left
//    them. Counted, and the place named in LocoFix.log, the first times;
//  - each call's frame - the caller's count and the return position - is also kept here as the call (0x1e) makes it,
//    and written back into its two slots as the return (0x1f) takes them: a return goes only to a position a call
//    pushed, or (the function Script_CallFunction started) past the code's end;
//  - the code a compile makes is read through once (script_bounds_compiled): every instruction whole, every jump's
//    and call's target the start of an instruction, every variable it names one of the script's - else the
//    compiler's error. With the two above the position is always the start of one of the compiled instructions.
#include "patch.h"
#include "script_externs_table.h"
#include "script_paths.h"
#include "wait_cursor.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <string>
#include <vector>

namespace {

constexpr uintptr_t CRT_EXIT = 0x456f85;              // hooked by script_check.cpp: a check's thread ends alone
constexpr uintptr_t CRT_FOPEN = 0x457a86;
constexpr uintptr_t SCRIPT_COMPILE_ERROR = 0x438f70;  // void __thiscall Script_CompileError(Script*, int, char*, int)
using CompileError_t = void(__fastcall*)(uint8_t* script, void* edx, int code, const char* text, int value);

constexpr size_t SCRIPT_COUNT = 0x04, SCRIPT_CAPACITY = 0x08, SCRIPT_VALUES = 0x0c, SCRIPT_SYMBOL_COUNT = 0x14, SCRIPT_SYMBOLS = 0x1c;
constexpr size_t SYMBOL_SIZE = 0x18, SYMBOL_NAME = 0x00, SYMBOL_KIND = 0x04, SYMBOL_VALUE = 0x0c, SYMBOL_COUNT = 0x14;

// ---- the compiler's errors ----

std::string g_error;   // its text lives until the compile's end (one compile at a time)

[[noreturn]] void refuse(uint8_t* script, const std::string& text) {
    g_error = text;
    patch::log("script bounds: %s - the compile stops with the compiler's error", text.c_str());
    reinterpret_cast<CompileError_t>(SCRIPT_COMPILE_ERROR)(script, nullptr, 4, g_error.c_str(), 0);
    reinterpret_cast<void(__cdecl*)(int)>(CRT_EXIT)(1);
    ExitThread(1);   // not reached: exit does not come back
}

// A call of a declared function (the stub at 0x43a968): its symbol - name, number (+0xc), parameters (+0x14).
void __cdecl extern_call(uint8_t* script, const uint8_t* symbol) {
    wait_cursor_alive();   // a level's scripts compile for seconds with no file opened: the window answers Windows (wait_cursor.h)
    const int number = *reinterpret_cast<const int32_t*>(symbol + SYMBOL_VALUE);
    const int count = *reinterpret_cast<const int32_t*>(symbol + SYMBOL_COUNT);
    if (script_externs::known(number, count)) return;
    const char* name = *reinterpret_cast<const char* const*>(symbol + SYMBOL_NAME);
    char text[200];
    _snprintf_s(text, sizeof text, _TRUNCATE, "extern %s %d with %d parameters: no function of the game", name ? name : "?", number, count);
    refuse(script, text);
}

void __cdecl include_too_long(uint8_t* script) { refuse(script, "#include: a file name of 1024 characters or more"); }

// The open of an #include's file (the stub at 0x43bfea, before crt_fopen).
void __cdecl include_open(uint8_t* script, const char* name) {
    const std::string n = name ? name : "";
    if (script_paths::include_name(n)) return;
    refuse(script, "#include \"" + n.substr(0, 120) + "\": only a file inside the game's folder");
}

// A string variable's initial text (Script_CompileStringDeclaration's call at 0x43a0e2): read by
// Script_ReadStringLiteral into about 4 KB of the compiler's stack, with nothing but the source's end to stop it.
constexpr uintptr_t READ_STRING_LITERAL = 0x439970;   // int __thiscall Script_ReadStringLiteral(Script*, char* buffer)
constexpr size_t STRING_INIT_MAX = 4000;
using ReadLiteral_t = int(__fastcall*)(uint8_t* script, void* edx, char* buffer);
int __fastcall string_init(uint8_t* script, void* edx, char* buffer) {
    const char* source = *reinterpret_cast<const char* const*>(script + 0x3c);
    const char* end = *reinterpret_cast<const char* const*>(script + 0x40);
    const size_t n = script_paths::string_literal_size(source, end);
    if (n > STRING_INIT_MAX) {
        char text[120];
        _snprintf_s(text, sizeof text, _TRUNCATE, "a string variable's text of %u characters (%u at most)", static_cast<unsigned>(n),
                    static_cast<unsigned>(STRING_INIT_MAX));
        refuse(script, text);
    }
    return reinterpret_cast<ReadLiteral_t>(READ_STRING_LITERAL)(script, edx, buffer);
}

// An array's size (int a[N], string s[N] - globals, locals, parameters; Script_CompileConstInt's result, the stubs at
// 0x439cd9 and 0x439f25): the compiler took any number. One of 0 or below gives the array no slot of its own - its
// name is the next variable's, or the slot past the last one (an unindexed read there reached the call's frame), and
// `string s[0] = "x"` as a script's first variable wrote before the value stack. A huge one took memory until the
// game stopped. Now 1 to 65536 (the largest of the game's, LocoFix's and the players' scripts known: 12288), and the
// script's values 1048576 at most in all (script_paths::array_problem).
void __cdecl array_size(uint8_t* script, int n) {
    const std::string why = script_paths::array_problem(n, *reinterpret_cast<const int32_t*>(script + SCRIPT_COUNT));
    if (!why.empty()) refuse(script, why.c_str());
}

void __cdecl define_too_long(uint8_t* script) {
    refuse(script, "#define: its text goes on growing in front of itself (a name that names itself, or a long text at the file's start)");
}

// ---- the script's own variables ----

struct Vars {
    uint8_t* script = nullptr;
    int count = 0;                    // the slots of the variables (the stack's count after the compile)
    std::vector<int> end;             // end[first] = the slot after a variable of the script's, by its first slot; 0 none
    std::vector<std::string> names;   // ... and its name
};
constexpr int SCRIPTS = 8;
Vars g_vars[SCRIPTS];
int g_vars_next = 0;
SRWLOCK g_lock = SRWLOCK_INIT;

volatile long g_bad = 0, g_bad_said = 0, g_bad_last = 0, g_bad_vars = 0, g_bad_capacity = 0;
long g_past = 0;   // indexes from one variable into another of the script's own, said the first times

// The slot an indexed access of `script` may use (the stub at 0x43cbb2): `slot` when it is one of the script's own
// variables', else the first value. `operand` is the variable the code names, `op` the opcode less 0x20: a store (6)
// into a text variable (flag 1, not 4) with an index writes one character of the text itself (bounded by
// script_safety.cpp's char_write_ok), not a slot - the slot is not used then.
int __cdecl slot_of(uint8_t* script, int slot, int operand, int op) {
    if (op == 6) {
        const int capacity = *reinterpret_cast<const int32_t*>(script + SCRIPT_CAPACITY);
        const uint8_t* values = *reinterpret_cast<uint8_t* const*>(script + SCRIPT_VALUES);
        if (operand >= 0 && operand < capacity && values && (values[operand * 12] & 1) && !(values[operand * 12] & 4)) return slot;   // the interpreter's own test (0x43cc..)
    }
    int count = -1;
    const Vars* v = nullptr;
    AcquireSRWLockShared(&g_lock);
    for (const Vars& s : g_vars)
        if (s.script == script) {
            v = &s;
            count = s.count;
            break;
        }
    static long fallbacks = 0;
    if (count < 0) {   // not compiled here: as before
        count = *reinterpret_cast<const int32_t*>(script + SCRIPT_CAPACITY);
        if (++fallbacks <= 3) patch::log("script bounds: an index in a script of no known variables (%p) - held to its %d values", static_cast<void*>(script), count);
    }
    const bool ok = slot >= 0 && slot < count;
    if (ok && v && operand >= 0 && operand < static_cast<int>(v->end.size()) && v->end[operand] && (slot < operand || slot >= v->end[operand])) {
        if (++g_past <= 10)
            patch::log("script bounds: %s[%d] reaches past its own %d value(s), into another variable of the script - as before",
                       v->names[operand].c_str(), slot - operand, v->end[operand] - operand);
    }
    ReleaseSRWLockShared(&g_lock);
    if (ok) return slot;
    if (InterlockedIncrement(&g_bad) - g_bad_said == 1) {   // the first since the last line: the one nearest the variables in a loop
        g_bad_last = slot;
        g_bad_vars = count;
        g_bad_capacity = *reinterpret_cast<const int32_t*>(script + SCRIPT_CAPACITY);
    }
    return 0;
}

// ---- the interpreter's operands, frames and position ----

constexpr size_t SCRIPT_NAME = 0x30, SCRIPT_CODE = 0x34, SCRIPT_CODE_SIZE = 0x38;
constexpr uintptr_t STRING_ASSIGN = 0x4264c0;        // char** __thiscall String_Assign(char** this, char** source)
constexpr uintptr_t STRING_ASSIGN_CSTR = 0x426540;   // char** __thiscall String_AssignCStr(char** this, char* source)
constexpr uintptr_t RESERVE_STACK = 0x43e410;        // void __thiscall Script_ReserveStack(Script*, int capacity)

struct Value {   // ScriptValue: 12 bytes
    uint8_t flags;
    uint8_t pad[3];
    int32_t value;
    char* text;
};
static_assert(sizeof(Value) == 12, "ScriptValue");

// The values each opcode takes off the stack (the loop's check, below): the interpreter's own, then each engine
// function's (script_externs::TABLE's pops). The stub reads it by its address.
uint8_t g_need[256] = {};

void fill_need() {
    for (int op = 3; op <= 5; ++op) g_need[op] = 1;        // - ~ !
    for (int op = 6; op <= 0x17; ++op) g_need[op] = 2;     // the operators of two values
    g_need[0x18] = 1;                                      // if
    g_need[0x1a] = 1;                                      // a value dropped
    g_need[0x1d] = 1;                                      // iff
    g_need[0x26] = 1;                                      // =
    g_need[0x27] = 1;                                      // += and the like
    g_need[0x28] = 1;                                      // an index
    for (const script_externs::Extern& e : script_externs::TABLE) g_need[e.number] = e.pops;
}

void assign(Value& to, Value& from) {
    to.flags = from.flags;
    to.value = from.value;
    reinterpret_cast<char**(__fastcall*)(char**, void*, char**)>(STRING_ASSIGN)(&to.text, nullptr, &from.text);
}

void set_int(Value& to, int value) {
    to.flags = 2;
    to.value = value;
    static char empty[1] = {0};
    reinterpret_cast<char**(__fastcall*)(char**, void*, char*)>(STRING_ASSIGN_CSTR)(&to.text, nullptr, empty);
}

// The name of the script's function whose code holds `pc` (the symbol of kind 3 starting nearest below it).
std::string function_at(const uint8_t* script, int pc) {
    const int symbols = *reinterpret_cast<const int32_t*>(script + SCRIPT_SYMBOL_COUNT);
    const uint8_t* items = *reinterpret_cast<uint8_t* const*>(script + SCRIPT_SYMBOLS);
    const char* best = nullptr;
    int best_at = -1;
    for (int i = 0; items && i < symbols; ++i) {
        const uint8_t* s = items + i * SYMBOL_SIZE;
        if (s[SYMBOL_KIND] != 3) continue;
        const int at = *reinterpret_cast<const int32_t*>(s + SYMBOL_VALUE);
        if (at <= pc && at > best_at) {
            best_at = at;
            best = *reinterpret_cast<const char* const*>(s + SYMBOL_NAME);
        }
    }
    return best ? best : "?";
}

std::string script_name(const uint8_t* script) {
    const char* name = *reinterpret_cast<const char* const*>(script + SCRIPT_NAME);
    return name ? name : "?";
}

volatile long g_short = 0;       // operations that found values missing above the frame
long g_short_lines = 0;
volatile long g_frames_fixed = 0, g_pc_outside = 0, g_abandoned = 0;
unsigned long long g_checks = 0;  // operations checked (the stub counts them)
bool g_check_off = false;        // LOCOFIX_NO_OPERAND_CHECK=1: the loop's check left out, to measure its cost

// The stub's slow way (the loop's top): the operation at `pc` takes more values than lie above the call's frame. The
// ones missing are copied from under the frame - what the operation took before - to above it, the values above the
// frame moved up to make room; the operation then runs on them alone.
void __cdecl operands_missing(uint8_t* script, int pc, int frame) {
    int32_t& count = *reinterpret_cast<int32_t*>(script + SCRIPT_COUNT);
    const uint8_t* code = *reinterpret_cast<uint8_t* const*>(script + SCRIPT_CODE);
    const int op = code[pc];
    const int need = g_need[op];
    const int have = count - frame;
    const int missing = need - have;
    if (missing <= 0) return;
    if (count + missing > *reinterpret_cast<const int32_t*>(script + SCRIPT_CAPACITY))
        reinterpret_cast<void(__fastcall*)(uint8_t*, void*, int)>(RESERVE_STACK)(script, nullptr, count + missing);
    Value* v = *reinterpret_cast<Value**>(script + SCRIPT_VALUES);
    for (int i = count - 1; i >= frame; --i) assign(v[i + missing], v[i]);
    std::string read;
    for (int j = 0; j < missing; ++j) {
        const int from = frame - missing + j;
        if (from >= 0) assign(v[frame + j], v[from]);
        else set_int(v[frame + j], 0);
        if (j < 3) read += (j ? ", " : "") + (from >= 0 && (v[frame + j].flags & 1) ? std::string("a text") : std::to_string(v[frame + j].value));
    }
    count += missing;
    InterlockedIncrement(&g_short);
    if (++g_short_lines <= 20)
        patch::log("script bounds: %s, %s at %d: opcode %d takes %d value(s), %d above the call's frame - %d taken as before from "
                   "under it, as copies (%s; a call of a function that gives no value used as a value)",
                   script_name(script).c_str(), function_at(script, pc).c_str(), pc, op, need, have, missing, read.c_str());
}

// Each call's frame as the call made it (0x1e), per thread: a script function run from inside another (an engine
// function's event) is the same thread's, above it.
struct Frame {
    uint8_t* script;
    int frame;   // the callee's frame: the count after the two values
    int saved;   // the caller's frame (the lower value)
    int ret;     // the return position (the upper one)
};
thread_local std::vector<Frame> t_frames;

void __cdecl call_made(uint8_t* script) {
    const int count = *reinterpret_cast<const int32_t*>(script + SCRIPT_COUNT);
    const Value* v = *reinterpret_cast<Value* const*>(script + SCRIPT_VALUES);
    t_frames.push_back({script, count, v[count - 2].value, v[count - 1].value});
}

// The return (0x1f) of the function whose frame is `frame`: the two slots under it get the values its call pushed - or,
// for the function Script_CallFunction ran (no call here made its frame), the position past the code, which ends it.
void __cdecl return_taken(uint8_t* script, int frame) {
    std::vector<Frame>& f = t_frames;
    while (!f.empty() && f.back().script == script && f.back().frame > frame) {   // a run left without its returns
        f.pop_back();
        InterlockedIncrement(&g_abandoned);
    }
    Value* v = *reinterpret_cast<Value**>(script + SCRIPT_VALUES);
    if (frame < 2) return;   // not reached: every frame has its two values under it
    int ret = *reinterpret_cast<const int32_t*>(script + SCRIPT_CODE_SIZE), saved = v[frame - 2].value;
    const bool called = !f.empty() && f.back().script == script && f.back().frame == frame;
    if (called) {
        ret = f.back().ret;
        saved = f.back().saved;
        f.pop_back();
    }
    const bool same = (v[frame - 1].flags & 1) == 0 && v[frame - 1].value == ret && (v[frame - 2].flags & 1) == 0 && v[frame - 2].value == saved;
    if (!same) {
        if (InterlockedIncrement(&g_frames_fixed) <= 10)
            patch::log("script bounds: %s, %s: a return found its frame changed (position %d, frame %d) - it takes the call's own (%d, %d)",
                       script_name(script).c_str(), function_at(script, v[frame - 1].value).c_str(), v[frame - 1].value, v[frame - 2].value, ret, saved);
        v[frame - 1].flags = 2;
        v[frame - 1].value = ret;
        v[frame - 2].flags = 2;
        v[frame - 2].value = saved;
    }
}

// The position is outside the code (not reached: the compile's check and the returns above keep it inside).
void __cdecl pc_outside(uint8_t* script, int pc) {
    if (InterlockedIncrement(&g_pc_outside) <= 10)
        patch::log("script bounds: %s: the position %d is outside its code - the run ends", script_name(script).c_str(), pc);
}

// The interpreter's own time (the outermost Script_CallFunction of each thread, with the engine functions it calls),
// for the report: what the check at the loop's top costs is measured against it.
using CallFunction_t = int(__fastcall*)(uint8_t* script, void* edx, int function, void* object, int arg);
CallFunction_t g_call_function = nullptr;
thread_local int t_depth = 0;
unsigned long long g_run_cycles = 0, g_runs = 0;
// Each run's frames go with it: a run the interpreter left without its returns (an error, a stack error) leaves none for
// a later run of the same script to take for its own - t_frames is as it was before the call (the caller's below).
void frames_back(size_t size) {
    if (t_frames.size() > size) {
        InterlockedExchangeAdd(&g_abandoned, static_cast<long>(t_frames.size() - size));
        t_frames.resize(size);
    }
}
int __fastcall call_function(uint8_t* script, void* edx, int function, void* object, int arg) {
    const size_t frames = t_frames.size();
    if (t_depth++) {
        const int r = g_call_function(script, edx, function, object, arg);
        frames_back(frames);
        --t_depth;
        return r;
    }
    const unsigned long long t0 = __rdtsc();
    const int r = g_call_function(script, edx, function, object, arg);
    g_run_cycles += __rdtsc() - t0;
    ++g_runs;
    frames_back(frames);
    --t_depth;
    return r;
}

}  // namespace

// script_buffer.cpp, after a compile: the script's variables are the stack's slots the compiler gave them.
void script_bounds_compiled(uint8_t* script) {
    Vars v;
    v.script = script;
    v.count = *reinterpret_cast<const int32_t*>(script + SCRIPT_COUNT);
    v.end.assign(static_cast<size_t>(v.count > 0 ? v.count : 0), 0);
    v.names.assign(v.end.size(), std::string());
    const int symbols = *reinterpret_cast<const int32_t*>(script + SCRIPT_SYMBOL_COUNT);
    const uint8_t* items = *reinterpret_cast<uint8_t* const*>(script + SCRIPT_SYMBOLS);
    for (int i = 0; items && i < symbols; ++i) {
        const uint8_t* s = items + i * SYMBOL_SIZE;
        if (s[SYMBOL_KIND] != 1) continue;   // a variable (the script's own, kept after the compile)
        const int first = *reinterpret_cast<const int32_t*>(s + SYMBOL_VALUE);
        const int n = *reinterpret_cast<const int32_t*>(s + SYMBOL_COUNT);
        if (first < 0 || first >= v.count) continue;
        v.end[first] = first + (n > 0 ? n : 1);
        const char* name = *reinterpret_cast<const char* const*>(s + SYMBOL_NAME);
        v.names[first] = name ? name : "?";
    }
    AcquireSRWLockExclusive(&g_lock);
    Vars* slot = nullptr;
    for (Vars& s : g_vars)
        if (s.script == script) slot = &s;
    if (!slot) {
        slot = &g_vars[g_vars_next];
        g_vars_next = (g_vars_next + 1) % SCRIPTS;
    }
    const int n = v.count;
    *slot = std::move(v);
    ReleaseSRWLockExclusive(&g_lock);
    static long said = 0;
    const char* name = *reinterpret_cast<const char* const*>(script + 0x30);
    if (++said <= 40) patch::log("script bounds: %s compiled (%p): %d slots of variables", name ? name : "?", static_cast<void*>(script), n);
    // the code itself: whole instructions, jumps to their starts, its own variables - else the compile fails
    const uint8_t* code = *reinterpret_cast<uint8_t* const*>(script + SCRIPT_CODE);
    const int size = *reinterpret_cast<const int32_t*>(script + SCRIPT_CODE_SIZE);
    const std::string why = script_paths::code_problem(code, size, n);
    if (!why.empty()) refuse(script, "the compiled code: " + why);
}

// For script_safety_report at the game's end: the interpreter's checks.
void script_bounds_report(double cycles_per_ms) {
    patch::log("script bounds: the interpreter ran %llu times for %.1f ms; %llu operations checked for their values%s; %ld found some missing "
               "above the frame (copied from under it), %ld returns found their frame changed, %ld runs left without their returns, "
               "%ld positions outside the code",
               g_runs, cycles_per_ms > 0 ? static_cast<double>(g_run_cycles) / cycles_per_ms : 0.0, g_checks,
               g_check_off ? " (the check left out: LOCOFIX_NO_OPERAND_CHECK)" : "", g_short, g_frames_fixed, g_abandoned, g_pc_outside);
}

// Said from script_safety.cpp's next call of a script function.
void script_bounds_say() {
    static long lines = 0;
    const long bad = g_bad;
    if (lines >= 20 && bad - g_bad_said < 10000) return;   // a loop that meets the bound: 20 lines, then one a 10000
    if (bad != g_bad_said) {
        ++lines;
        patch::log("script safety: %ld reads or writes of an array or a pointer outside the script's variables (the first at value %ld; "
                   "%ld variables, %ld values) - turned to its first value", bad - g_bad_said, g_bad_last, g_bad_vars, g_bad_capacity);
        g_bad_said = bad;
    }
}

namespace {

uint8_t* new_stub(size_t size) { return static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)); }

struct Emit {
    uint8_t* p;
    size_t n = 0;
    void put(std::initializer_list<uint8_t> bytes) {
        for (uint8_t b : bytes) p[n++] = b;
    }
    void rel(uintptr_t target) {   // the 4 bytes of a call's or jump's target
        const uint32_t r = static_cast<uint32_t>(target - (reinterpret_cast<uintptr_t>(p) + n + 4));
        std::memcpy(p + n, &r, 4);
        n += 4;
    }
    void call(void* f) { put({0xE8}); rel(reinterpret_cast<uintptr_t>(f)); }
    void jmp(uintptr_t to) { put({0xE9}); rel(to); }
};

// A jump from `at` to the stub, `size` bytes replaced (the rest nop), after checking they are `expected`.
bool jump_to(uintptr_t at, const uint8_t* expected, size_t size, const uint8_t* stub, const char* what) {
    if (!patch::check(at, expected, size)) {
        patch::log("skipped script bounds' %s @ %08X: unexpected bytes", what, static_cast<unsigned>(at));
        return false;
    }
    uint8_t jump[16];
    jump[0] = 0xE9;
    const uint32_t r = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stub) - (at + 5));
    std::memcpy(jump + 1, &r, 4);
    for (size_t i = 5; i < size; ++i) jump[i] = 0x90;
    patch::write(at, jump, size);
    patch::log("script bounds: %s @ %08X", what, static_cast<unsigned>(at));
    return true;
}

}  // namespace

void install_script_bounds() {
    fill_need();
    {
        static const uint8_t start[] = {0x6A, 0xFF, 0x68, 0x15, 0x41, 0x47, 0x00};   // push -1; push 0x474115
        g_call_function = reinterpret_cast<CallFunction_t>(
            patch::hook(0x43c940, start, sizeof start, reinterpret_cast<void*>(&call_function), "Script_CallFunction (its time)"));
        char off[8] = {};
        g_check_off = GetEnvironmentVariableA("LOCOFIX_NO_OPERAND_CHECK", off, sizeof off) > 0 && off[0] == '1';
    }
    // the interpreter's loop top: mov ecx,[ebp+4]; cmp ecx,esi; jl <stack error> - then the operation's values above the
    // frame (ebx the position, esi the frame, ebp the Script), and the position inside the code
    {
        constexpr uintptr_t AT = 0x43cb37, BACK = 0x43cb42, STACK_ERROR = 0x43d74b, LOOP_END = 0x43d6f2;
        static const uint8_t expected[] = {0x8B, 0x4D, 0x04, 0x3B, 0xCE, 0x0F, 0x8C, 0x09, 0x0C, 0x00, 0x00};
        if (uint8_t* s = g_check_off ? nullptr : new_stub(160)) {
            Emit e{s};
            e.put({0x85, 0xDB});                         // test ebx, ebx
            e.put({0x0F, 0x88, 0, 0, 0, 0});            // js outside
            const size_t js = e.n;
            e.put({0x8B, 0x4D, 0x04});                   // mov ecx, [ebp+4]   (the count)
            e.put({0x3B, 0xCE});                         // cmp ecx, esi
            e.put({0x0F, 0x8C});                         // jl STACK_ERROR   (as before)
            e.rel(STACK_ERROR);
            e.put({0x50, 0x52});                         // push eax; push edx
            e.put({0x8B, 0x45, 0x34});                   // mov eax, [ebp+0x34]   (the code)
            e.put({0x0F, 0xB6, 0x04, 0x18});             // movzx eax, byte [eax+ebx]   (the opcode)
            e.put({0x0F, 0xB6, 0x80});                   // movzx eax, byte [eax+g_need]
            const uint32_t need = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_need));
            e.put({static_cast<uint8_t>(need), static_cast<uint8_t>(need >> 8), static_cast<uint8_t>(need >> 16), static_cast<uint8_t>(need >> 24)});
            e.put({0x8B, 0xD1});                         // mov edx, ecx
            e.put({0x2B, 0xD6});                         // sub edx, esi   (the values above the frame)
            e.put({0x3B, 0xD0});                         // cmp edx, eax
            e.put({0x7C, 0x00});                         // jl missing
            const size_t jl = e.n;
            const uint32_t checks = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_checks));
            e.put({0x83, 0x05, static_cast<uint8_t>(checks), static_cast<uint8_t>(checks >> 8), static_cast<uint8_t>(checks >> 16),
                   static_cast<uint8_t>(checks >> 24), 0x01});   // add dword [g_checks], 1
            const uint32_t high = checks + 4;
            e.put({0x83, 0x15, static_cast<uint8_t>(high), static_cast<uint8_t>(high >> 8), static_cast<uint8_t>(high >> 16),
                   static_cast<uint8_t>(high >> 24), 0x00});     // adc dword [g_checks+4], 0
            const size_t back = e.n;
            e.put({0x5A, 0x58});                         // back: pop edx; pop eax
            e.jmp(BACK);
            s[jl - 1] = static_cast<uint8_t>(e.n - jl);  // missing:
            e.put({0x60});                               // pushad
            e.put({0x56, 0x53, 0x55});                   // push esi; push ebx; push ebp
            e.call(reinterpret_cast<void*>(&operands_missing));
            e.put({0x83, 0xC4, 0x0C});                   // add esp, 12
            e.put({0x61});                               // popad
            e.put({0x8B, 0x4D, 0x04});                   // mov ecx, [ebp+4]   (the count with the copies)
            e.put({0xEB, static_cast<uint8_t>(static_cast<int>(back) - static_cast<int>(e.n + 2))});   // jmp back
            const uint32_t to_outside = static_cast<uint32_t>(e.n - js);   // outside:
            std::memcpy(s + js - 4, &to_outside, 4);
            e.put({0x60, 0x53, 0x55});                   // pushad; push ebx; push ebp
            e.call(reinterpret_cast<void*>(&pc_outside));
            e.put({0x83, 0xC4, 0x08, 0x61});             // add esp, 8; popad
            e.put({0x8B, 0x5D, 0x38});                   // mov ebx, [ebp+0x38]   (the code's end: the run ends)
            e.jmp(LOOP_END);
            jump_to(AT, expected, sizeof expected, s, "an operation's values above the call's frame, the position inside the code");
        }
    }
    // the call (0x1e), its two values pushed: mov eax,[ebp+0x34]; mov edx,[ebp+4] - the frame kept here too
    {
        constexpr uintptr_t AT = 0x43d3bd, BACK = 0x43d3c3;
        static const uint8_t expected[] = {0x8B, 0x45, 0x34, 0x8B, 0x55, 0x04};
        if (uint8_t* s = new_stub(48)) {
            Emit e{s};
            e.put({0x60, 0x55});                         // pushad; push ebp
            e.call(reinterpret_cast<void*>(&call_made));
            e.put({0x83, 0xC4, 0x04, 0x61});             // add esp, 4; popad
            e.put({0x8B, 0x45, 0x34, 0x8B, 0x55, 0x04});
            e.jmp(BACK);
            jump_to(AT, expected, sizeof expected, s, "a call's frame kept");
        }
    }
    // the return (0x1f): sub ecx,esi; cmp ecx,1 - the frame's two values written back first
    {
        constexpr uintptr_t AT = 0x43d3d3, BACK = 0x43d3d8;
        static const uint8_t expected[] = {0x2B, 0xCE, 0x83, 0xF9, 0x01};
        if (uint8_t* s = new_stub(48)) {
            Emit e{s};
            e.put({0x60, 0x56, 0x55});                   // pushad; push esi; push ebp
            e.call(reinterpret_cast<void*>(&return_taken));
            e.put({0x83, 0xC4, 0x08, 0x61});             // add esp, 8; popad
            e.put({0x2B, 0xCE, 0x83, 0xF9, 0x01});       // sub ecx, esi; cmp ecx, 1
            e.jmp(BACK);
            jump_to(AT, expected, sizeof expected, s, "a return only to its call's position");
        }
    }
    // the call of a declared function: mov eax,[ebp+0x34]; mov edx,[ebp+0x38] (then the number written as the opcode)
    {
        constexpr uintptr_t AT = 0x43a968, BACK = 0x43a96e;
        static const uint8_t expected[] = {0x8B, 0x45, 0x34, 0x8B, 0x55, 0x38};
        if (uint8_t* s = new_stub(64)) {
            Emit e{s};
            e.put({0x60});               // pushad
            e.put({0x51, 0x55});         // push ecx (the symbol); push ebp (the script)
            e.call(reinterpret_cast<void*>(&extern_call));
            e.put({0x83, 0xC4, 0x08});   // add esp, 8
            e.put({0x61});               // popad
            e.put({0x8B, 0x45, 0x34, 0x8B, 0x55, 0x38});
            e.jmp(BACK);
            jump_to(AT, expected, sizeof expected, s, "a function's call only as the game declares it");
        }
    }
    // #include's name: cmp eax,[ebp+0x40]; jae <End of file> - and 1023 characters at most
    {
        constexpr uintptr_t AT = 0x43bfbf, BACK = 0x43bfc4, END_OF_FILE = 0x43c00e;
        static const uint8_t expected[] = {0x3B, 0x45, 0x40, 0x73, 0x4A};
        if (uint8_t* s = new_stub(64)) {
            Emit e{s};
            e.put({0x3B, 0x45, 0x40});                    // cmp eax, [ebp+0x40]
            e.put({0x0F, 0x83});                          // jae END_OF_FILE
            e.rel(END_OF_FILE);
            e.put({0x81, 0xFA, 0xFF, 0x03, 0x00, 0x00});  // cmp edx, 1023
            e.put({0x0F, 0x82});                          // jb BACK
            e.rel(BACK);
            e.put({0x55});                                // push ebp
            e.call(reinterpret_cast<void*>(&include_too_long));
            jump_to(AT, expected, sizeof expected, s, "#include's name within its 1024 bytes");
        }
    }
    // #include's open: call crt_fopen(name, "rb")
    {
        constexpr uintptr_t AT = 0x43bfea;
        static const uint8_t expected[] = {0xE8, 0x97, 0xBA, 0x01, 0x00};
        if (uint8_t* s = new_stub(64)) {
            Emit e{s};
            e.put({0xFF, 0x74, 0x24, 0x04});   // push [esp+4] (the name: include_open's second)
            e.put({0x55});                     // push ebp (the script: its first)
            e.call(reinterpret_cast<void*>(&include_open));
            e.put({0x83, 0xC4, 0x08});         // add esp, 8
            e.jmp(CRT_FOPEN);                  // the call's own: crt_fopen(name, mode), back to its caller
            if (patch::check(AT, expected, sizeof expected)) {
                uint8_t call[5] = {0xE8};
                const uint32_t r = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s) - (AT + 5));
                std::memcpy(call + 1, &r, 4);
                patch::write(AT, call, sizeof call);
                patch::log("script bounds: #include's file only inside the game's folder @ %08X", static_cast<unsigned>(AT));
            } else {
                patch::log("skipped script bounds' #include's open @ %08X: unexpected bytes", static_cast<unsigned>(AT));
            }
        }
    }
    // #define's text in front of the read position: add edi,eax; mov eax,ecx; mov [edx+0x3c],edi - not before the buffer
    {
        constexpr uintptr_t AT = 0x4391df, BACK = 0x4391e6;
        static const uint8_t expected[] = {0x03, 0xF8, 0x8B, 0xC1, 0x89, 0x7A, 0x3C};
        if (uint8_t* s = new_stub(64)) {
            Emit e{s};
            e.put({0x03, 0xF8});         // add edi, eax   (the new read position)
            e.put({0x3B, 0x7A, 0x44});   // cmp edi, [edx+0x44]   (sourceBuffer)
            e.put({0x72, 0x0A});         // jb refuse
            e.put({0x8B, 0xC1});         // mov eax, ecx
            e.put({0x89, 0x7A, 0x3C});   // mov [edx+0x3c], edi
            e.jmp(BACK);
            e.put({0x52});               // refuse: push edx
            e.call(reinterpret_cast<void*>(&define_too_long));
            jump_to(AT, expected, sizeof expected, s, "#define's text within its buffer");
        }
    }
    // an array's size, just read: push 0x47e888 ("]" for Script_Expect) - eax the size; the Script in esi (int), ebp (string)
    for (int kind = 0; kind < 2; ++kind) {
        const uintptr_t at = kind == 0 ? 0x439cd9 : 0x439f25;
        static const uint8_t expected[] = {0x68, 0x88, 0xE8, 0x47, 0x00};
        if (uint8_t* s = new_stub(48)) {
            Emit e{s};
            e.put({0x60, 0x50});                         // pushad; push eax
            e.put({static_cast<uint8_t>(kind == 0 ? 0x56 : 0x55)});   // push esi / push ebp
            e.call(reinterpret_cast<void*>(&array_size));
            e.put({0x83, 0xC4, 0x08, 0x61});             // add esp, 8; popad
            e.put({0x68, 0x88, 0xE8, 0x47, 0x00});       // push 0x47e888
            e.jmp(at + 5);
            jump_to(at, expected, sizeof expected, s, kind == 0 ? "an int array's size 1-65536" : "a string array's size 1-65536");
        }
    }
    // a string variable's initial text: call Script_ReadStringLiteral -> string_init
    {
        constexpr uintptr_t AT = 0x43a0e2;
        static const uint8_t expected[] = {0xE8, 0x89, 0xF8, 0xFF, 0xFF};
        if (patch::check(AT, expected, sizeof expected)) {
            uint8_t call[5] = {0xE8};
            const uint32_t r = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&string_init) - (AT + 5));
            std::memcpy(call + 1, &r, 4);
            patch::write(AT, call, sizeof call);
            patch::log("script bounds: a string variable's text within its buffer @ %08X", static_cast<unsigned>(AT));
        } else {
            patch::log("skipped script bounds' string variable's text @ %08X: unexpected bytes", static_cast<unsigned>(AT));
        }
    }
    // the interpreter's indexed access: add esi,edi; sub edx,0x20 - an indexed one ([esp+0x14]) held to the variables
    {
        constexpr uintptr_t AT = 0x43cbb2, BACK = 0x43cbb7;
        static const uint8_t expected[] = {0x03, 0xF7, 0x83, 0xEA, 0x20};
        if (uint8_t* s = new_stub(96)) {
            Emit e{s};
            e.put({0x03, 0xF7});                     // add esi, edi   (the slot: the variable's, or a pointer's, + the index)
            e.put({0x83, 0xEA, 0x20});               // sub edx, 0x20  (the opcode, as before)
            e.put({0x83, 0x7C, 0x24, 0x14, 0x00});   // cmp dword [esp+0x14], 0   (indexed?)
            e.put({0x74, 0x00});                     // je back   (no index: the compiler's own slot)
            const size_t je = e.n;
            e.put({0x50, 0x51, 0x52});               // push eax; push ecx; push edx
            e.put({0x52});                           // push edx              (the opcode less 0x20)
            e.put({0x8B, 0x45, 0x34});               // mov eax, [ebp+0x34]   (the code)
            e.put({0xFF, 0x74, 0x18, 0x01});         // push [eax+ebx+1]      (the variable the code names)
            e.put({0x56, 0x55});                     // push esi; push ebp
            e.call(reinterpret_cast<void*>(&slot_of));
            e.put({0x83, 0xC4, 0x10});               // add esp, 16
            e.put({0x8B, 0xF0});                     // mov esi, eax
            e.put({0x5A, 0x59, 0x58});               // pop edx; pop ecx; pop eax
            s[je - 1] = static_cast<uint8_t>(e.n - je);
            e.jmp(BACK);                             // back:
            jump_to(AT, expected, sizeof expected, s, "an index within the script's own variables");
        }
    }
}
