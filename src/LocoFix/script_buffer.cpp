// The script compiler's code buffer: larger, and a script that would not fit is stopped before it writes past it.
//
// Script_Compile (0x4388e0) writes a script's bytecode into one buffer of 0x3e800 = 256000 bytes (crt_new) and
// checks its size only after the whole compile ("byte code size", logged, and the compile goes on): the opcodes are
// written at `code[codeSize]` by some 120 places of the compiler, none of which looks at the end, so a script with
// more code wrote past the buffer into the game's heap. The largest seen is about 147000 bytes (a campaign map with
// the editor's runner); a map's script with the mods' scripts joined to it (mods_scripts.cpp) comes nearer.
//
// Now the buffer is 1 MB of its own pages (VirtualAlloc), followed by 64 KB of address space that is reserved and
// never committed: the compiler writes its code in order, so the first byte past the end lands there and faults
// before anything is overwritten. A vectored handler of ours (it runs before every other handler) knows the
// address and turns the fault into the compiler's own error - Script_CompileError (code 10: "<bytes> bytes of code
// at most - the script is larger" in error.log with the file and line, as for any compile error) and then the
// compiler's exit. On a check's thread (script_check.cpp: the editor's check, the custom maps' guard, the mods'
// scripts' checks) the hook of exit ends only that thread, so the map is refused with that line and the game goes
// on; a level loaded without a check (an original mission, far below the limit) ends the game as every other
// compile error does - the engine's way, where before it went on with its heap overwritten.
//
// Patched: the buffer's crt_new in Script_Compile, the two crt_delete that free it (Script_Compile after the code is
// cut to its size; Script_Release, for a compile that stops on a check's thread or makes no code), and the size
// test after the compile (0x3e800 -> the new size). The code a script ends with is the engine's: cut to its size
// with crt_new as before, so nothing else sees a difference - the LoadScript line and the bytecode are the same.
#include "patch.h"

#include <cstdint>

void script_bounds_compiled(uint8_t* script);   // script_bounds.cpp

namespace {

constexpr uintptr_t SCRIPT_COMPILE = 0x4388e0;        // int __thiscall Script_Compile(Script*, char** file)
constexpr uintptr_t CODE_NEW_CALL = 0x43896e;         // call crt_new(0x3e800): the code buffer
constexpr uintptr_t CUT_DELETE_CALL = 0x438c45;       // call crt_delete(code): the buffer, after the code is cut
constexpr uintptr_t RELEASE_DELETE_CALL = 0x43881f;   // Script_Release: call crt_delete(code)
constexpr uintptr_t SIZE_TEST = 0x438bed;             // cmp eax, 0x3e800 (after the compile)
constexpr uintptr_t CRT_NEW = 0x456b11;
constexpr uintptr_t CRT_DELETE = 0x456a00;
constexpr uintptr_t CRT_EXIT = 0x456f85;              // hooked by script_check.cpp: a check's thread ends alone
constexpr uintptr_t SCRIPT_COMPILE_ERROR = 0x438f70;  // void __thiscall Script_CompileError(Script*, int, char*, int)
constexpr size_t SCRIPT_NAME = 0x30;
constexpr uint32_t OLD_SIZE = 0x3e800;
constexpr uint32_t CODE_SIZE = 0x100000;   // 1 MB
constexpr uint32_t GUARD = 0x10000;        // reserved, never committed: the first write past the code faults here

using New_t = void*(__cdecl*)(size_t);
using Delete_t = void(__cdecl*)(void*);
using Compile_t = int(__fastcall*)(uint8_t* script, void* edx, char** file);
using CompileError_t = void(__fastcall*)(uint8_t* script, void* edx, int code, const char* text, int value);

Compile_t g_compile = nullptr;

// One compile runs at a time (the game's main thread, or a check's thread while the main thread waits for it).
uint8_t* g_compiling = nullptr;   // the Script of the compile that runs
struct Buffer {
    uint8_t* base;
    uint8_t* script;
};
constexpr int BUFFERS = 4;   // a compile stopped on a check's thread keeps its buffer until the check releases it
Buffer g_buffers[BUFFERS] = {};
SRWLOCK g_lock = SRWLOCK_INIT;
uint8_t* g_stopped = nullptr;   // the Script whose compile ran out of room
// error.log: "LOGIC '<file>' line <n>" and "1048576 bytes of code at most - the script is larger"
constexpr char TOO_LARGE[] = "bytes of code at most - the script is larger";

int __fastcall compile(uint8_t* script, void* edx, char** file) {
    g_compiling = script;
    const int result = g_compile(script, edx, file);
    g_compiling = nullptr;
    script_bounds_compiled(script);   // its variables' slots: what an index may reach (script_bounds.cpp)
    return result;
}

void* __cdecl code_new(size_t size) {
    if (size != OLD_SIZE) return reinterpret_cast<New_t>(CRT_NEW)(size);
    auto* base = static_cast<uint8_t*>(VirtualAlloc(nullptr, CODE_SIZE + GUARD, MEM_RESERVE, PAGE_NOACCESS));
    if (base && !VirtualAlloc(base, CODE_SIZE, MEM_COMMIT, PAGE_READWRITE)) {
        VirtualFree(base, 0, MEM_RELEASE);
        base = nullptr;
    }
    if (!base) {
        patch::log("script buffer: no %u bytes for a script's code - the game's own buffer instead", CODE_SIZE);
        return reinterpret_cast<New_t>(CRT_NEW)(size);
    }
    AcquireSRWLockExclusive(&g_lock);
    Buffer* slot = nullptr;
    for (Buffer& b : g_buffers)
        if (!b.base) slot = &b;
    if (slot) *slot = {base, g_compiling};
    ReleaseSRWLockExclusive(&g_lock);
    if (!slot) {   // never seen: more buffers alive than compiles can be
        VirtualFree(base, 0, MEM_RELEASE);
        return reinterpret_cast<New_t>(CRT_NEW)(size);
    }
    return base;
}

void __cdecl code_delete(void* p) {
    bool ours = false;
    AcquireSRWLockExclusive(&g_lock);
    for (Buffer& b : g_buffers)
        if (p && b.base == p) {
            b = {};
            ours = true;
        }
    ReleaseSRWLockExclusive(&g_lock);
    if (ours)
        VirtualFree(p, 0, MEM_RELEASE);
    else
        reinterpret_cast<Delete_t>(CRT_DELETE)(p);
}

// Where the handler sends the compile that ran out of room: the compiler's error, then its exit.
void __cdecl stop_compile() {
    uint8_t* script = g_stopped;
    const char* name = script ? *reinterpret_cast<const char**>(script + SCRIPT_NAME) : nullptr;
    patch::log("script buffer: %s needs more than %u bytes of code - its compile stops there with the compiler's error",
               name ? name : "a script", CODE_SIZE);
    if (script) reinterpret_cast<CompileError_t>(SCRIPT_COMPILE_ERROR)(script, nullptr, 10, TOO_LARGE, CODE_SIZE);
    reinterpret_cast<void(__cdecl*)(int)>(CRT_EXIT)(1);
    ExitThread(1);   // not reached: exit does not come back
}

LONG CALLBACK overflow(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->NumberParameters < 2) return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t at = r->ExceptionInformation[1];
    uint8_t* script = nullptr;
    bool hit = false;
    AcquireSRWLockShared(&g_lock);
    for (const Buffer& b : g_buffers) {
        const uintptr_t end = reinterpret_cast<uintptr_t>(b.base) + CODE_SIZE;
        if (b.base && at >= end && at < end + GUARD) {
            script = b.script;
            hit = true;
        }
    }
    ReleaseSRWLockShared(&g_lock);
    if (!hit) return EXCEPTION_CONTINUE_SEARCH;
    // the write did not happen; the compiler's frames above stay as they are (its exit never comes back to them)
    CONTEXT* c = e->ContextRecord;
    g_stopped = script;
    c->Esp = (c->Esp - 64) & ~static_cast<DWORD>(15);
    c->Esp -= 4;
    *reinterpret_cast<DWORD*>(static_cast<uintptr_t>(c->Esp)) = 0;   // a return address nothing uses
    c->Eip = static_cast<DWORD>(reinterpret_cast<uintptr_t>(&stop_compile));
    return EXCEPTION_CONTINUE_EXECUTION;
}

bool patch_call(uintptr_t at, uintptr_t was, void* to, const char* what) {
    uint8_t expected[5] = {0xE8};
    const int32_t rel = static_cast<int32_t>(was - (at + 5));
    std::memcpy(expected + 1, &rel, 4);
    if (!patch::check(at, expected, sizeof expected)) {
        patch::log("skipped the script buffer's %s @ %08X: unexpected bytes", what, static_cast<unsigned>(at));
        return false;
    }
    patch::write_call(at, nullptr, 0, to, 5);
    return true;
}

}  // namespace

uint32_t script_code_capacity() { return CODE_SIZE; }

// After install_crash_log (crash_log.cpp) and install_script_check: the vectored handler added later runs first.
void install_script_buffer() {
    const uint8_t push_size[] = {0x68, 0x00, 0xE8, 0x03, 0x00, 0x8B, 0xF0};   // push 0x3e800 / mov esi,eax
    const uint8_t size_test[] = {0x3D, 0x00, 0xE8, 0x03, 0x00};                // cmp eax,0x3e800
    const uint8_t compile_bytes[] = {0x6A, 0xFF, 0x68, 0x5E, 0x3E, 0x47, 0x00};   // push -1 / push 0x473e5e
    if (!patch::check(CODE_NEW_CALL - sizeof push_size, push_size, sizeof push_size) ||
        !patch::check(SIZE_TEST, size_test, sizeof size_test)) {
        patch::log("skipped the script buffer: unexpected bytes in Script_Compile");
        return;
    }
    g_compile = reinterpret_cast<Compile_t>(
        patch::hook(SCRIPT_COMPILE, compile_bytes, sizeof compile_bytes, reinterpret_cast<void*>(&compile), "Script_Compile"));
    if (!g_compile) return;
    // the frees first: a buffer of ours must never reach crt_delete
    if (!patch_call(CUT_DELETE_CALL, CRT_DELETE, reinterpret_cast<void*>(&code_delete), "free after the cut") ||
        !patch_call(RELEASE_DELETE_CALL, CRT_DELETE, reinterpret_cast<void*>(&code_delete), "free in Script_Release"))
        return;
    if (!AddVectoredExceptionHandler(1, &overflow)) {
        patch::log("skipped the script buffer: no exception handler");
        return;
    }
    if (!patch_call(CODE_NEW_CALL, CRT_NEW, reinterpret_cast<void*>(&code_new), "allocation")) return;
    uint8_t test[5] = {0x3D};
    std::memcpy(test + 1, &CODE_SIZE, 4);
    patch::write(SIZE_TEST, test, sizeof test);
    patch::log("script buffer: a script's code may take %u bytes (the engine's %u), and one larger is stopped before it writes past them",
               CODE_SIZE, OLD_SIZE);
}
