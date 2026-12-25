// The crash log: where an exception happened, in LocoFix.log.
//
// The engine's own unhandled-exception filter (World_Construct sets it, 0x419820) writes only an
// "EXCEPTION" line with the address to error.log and ends the game. A vectored handler of ours
// sees the exception first (first chance, before any handler of the engine, ours or the CRT):
// for the codes that are bugs (an access violation, a division by zero, an illegal instruction,
// a stack overflow...) it writes to LocoFix.log the code, the address with its module and
// offset (Locoland.exe, LocoFix.dll, DDraw.dll...), for an access violation the address read or
// written, the registers and the top of the stack with each value that points into a module's
// code named the same way - enough to find the function in re/symbols.csv. It does not handle
// anything (EXCEPTION_CONTINUE_SEARCH): the game goes on as without it. At most
// MAX_REPORTS exceptions a run are written, as a handled one could repeat.
//
// A first-chance exception may still be handled; the one that ends the game reaches the last-chance
// filter, which World_Construct sets (SetUnhandledExceptionFilter through the exe's import, replaced here
// with ours: the engine's filter is called in turn, as before). That filter writes CRASH_LINE first, so the
// next start knows the run crashed (locofix.cpp keeps its log as LocoFix-crash.log; report.cpp offers a
// problem report once). A C++ std::bad_alloc gets a line of its own under it: out of memory, with the address space
// used and the largest free block.
#include "patch.h"

#include <cstdio>

// the line of an exception nothing handled: the game ends (locofix.cpp looks for it at the next start)
extern const char CRASH_LINE[] = "crash: the exception was not handled - the game ends";

namespace {

constexpr uintptr_t IAT_SetUnhandledExceptionFilter = 0x475114;
constexpr int MAX_REPORTS = 4;
constexpr int STACK_WORDS = 24;
LONG g_reports = 0;

bool is_bug(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
    case EXCEPTION_DATATYPE_MISALIGNMENT:
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
    case EXCEPTION_FLT_INVALID_OPERATION:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_STACK_OVERFLOW:
    case STATUS_HEAP_CORRUPTION:
    case STATUS_STACK_BUFFER_OVERRUN:
        return true;
    default:
        return false;
    }
}

// "Module+offset" of an address in a loaded module's image, else "".
void module_of(uintptr_t address, char* out, size_t size) {
    out[0] = '\0';
    HMODULE module = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(address), &module) || !module)
        return;
    char path[MAX_PATH];
    if (!GetModuleFileNameA(module, path, MAX_PATH)) return;
    const char* name = std::strrchr(path, '\\');
    name = name ? name + 1 : path;
    std::snprintf(out, size, "%s+%X", name, static_cast<unsigned>(address - reinterpret_cast<uintptr_t>(module)));
}

bool in_code(uintptr_t address) {
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(reinterpret_cast<void*>(address), &m, sizeof m) || m.State != MEM_COMMIT) return false;
    return (m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0 &&
           m.Type == MEM_IMAGE;
}

LONG CALLBACK log_exception(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (!is_bug(r->ExceptionCode) || InterlockedIncrement(&g_reports) > MAX_REPORTS) return EXCEPTION_CONTINUE_SEARCH;
    const CONTEXT* c = e->ContextRecord;
    const uintptr_t at = reinterpret_cast<uintptr_t>(r->ExceptionAddress);
    char where[MAX_PATH + 16];
    module_of(at, where, sizeof where);
    char access[64] = "";
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
        std::snprintf(access, sizeof access, ", %s %08X",
                      r->ExceptionInformation[0] == 1 ? "writing" : r->ExceptionInformation[0] == 8 ? "executing" : "reading",
                      static_cast<unsigned>(r->ExceptionInformation[1]));
    patch::log("crash: exception %08lX at %08X (%s)%s, first chance, thread %lu",
               static_cast<unsigned long>(r->ExceptionCode), static_cast<unsigned>(at), where, access,
               static_cast<unsigned long>(GetCurrentThreadId()));
    patch::log("crash: eax=%08lX ebx=%08lX ecx=%08lX edx=%08lX esi=%08lX edi=%08lX ebp=%08lX esp=%08lX",
               c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);
    // the top of the stack; a value pointing into a module's code is likely a return address
    const auto* stack = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(c->Esp));
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery(stack, &m, sizeof m) && m.State == MEM_COMMIT) {
        const uintptr_t end = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
        std::string line;
        for (int i = 0; i < STACK_WORDS && reinterpret_cast<uintptr_t>(stack + i + 1) <= end; ++i) {
            char word[MAX_PATH + 32];
            const uint32_t v = stack[i];
            char name[MAX_PATH + 16] = "";
            if (in_code(v)) module_of(v, name, sizeof name);
            std::snprintf(word, sizeof word, name[0] ? " %08X(%s)" : " %08X", static_cast<unsigned>(v), name);
            line += word;
            if (i % 8 == 7) {
                patch::log("crash: stack+%02X:%s", (i - 7) * 4, line.c_str());
                line.clear();
            }
        }
        if (!line.empty()) patch::log("crash: stack:%s", line.c_str());
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

// A C++ exception (MSVC's code 0xE06D7363) that can be caught as std::bad_alloc: `new` found no block of the size asked.
// Its record holds the thrown object's ThrowInfo (32-bit: plain pointers), whose list of the types it may be caught as
// names each type's decorated name. Read under __try: a record that is not what it says gives false.
bool is_bad_alloc(const EXCEPTION_RECORD* r) {
    constexpr DWORD CPP_EXCEPTION = 0xE06D7363;
    if (r->ExceptionCode != CPP_EXCEPTION || r->NumberParameters < 3 || !r->ExceptionInformation[2]) return false;
    __try {
        const auto* throw_info = reinterpret_cast<const uint8_t*>(r->ExceptionInformation[2]);
        const auto* types = *reinterpret_cast<const uint8_t* const*>(throw_info + 12);   // pCatchableTypeArray
        const int count = *reinterpret_cast<const int*>(types);
        for (int i = 0; i < count && i < 16; ++i) {
            const auto* type = reinterpret_cast<const uint8_t* const*>(types + 4)[i];   // CatchableType
            const auto* descriptor = *reinterpret_cast<const uint8_t* const*>(type + 4);   // TypeDescriptor
            if (std::strcmp(reinterpret_cast<const char*>(descriptor + 8), ".?AVbad_alloc@std@@") == 0) return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

// The address space as the crash leaves it: how much of it is used, and the largest free block (a block of that size
// is the most one allocation can still get).
void log_out_of_memory() {
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof status;
    GlobalMemoryStatusEx(&status);
    SIZE_T largest = 0;
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = 0x10000; VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m) && m.RegionSize;) {
        if (m.State == MEM_FREE && m.RegionSize > largest) largest = m.RegionSize;
        const uintptr_t next = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= a) break;
        a = next;
    }
    const double mb = 1024.0 * 1024.0;
    patch::log("crash: out of memory (std::bad_alloc) - address space used %.0f of %.0f MB, the largest free block %.0f MB",
               (status.ullTotalVirtual - status.ullAvailVirtual) / mb, status.ullTotalVirtual / mb, largest / mb);
}

LPTOP_LEVEL_EXCEPTION_FILTER g_engine_filter = nullptr;   // the one the game set (World_Construct)
using SetFilter_t = LPTOP_LEVEL_EXCEPTION_FILTER(WINAPI*)(LPTOP_LEVEL_EXCEPTION_FILTER);
SetFilter_t g_set_filter = nullptr;

LONG WINAPI last_chance(EXCEPTION_POINTERS* e) {
    static LONG once = 0;
    if (InterlockedExchange(&once, 1) == 0) {
        patch::log("%s (exception %08lX at %08X)", CRASH_LINE, static_cast<unsigned long>(e->ExceptionRecord->ExceptionCode),
                   static_cast<unsigned>(reinterpret_cast<uintptr_t>(e->ExceptionRecord->ExceptionAddress)));
        if (is_bad_alloc(e->ExceptionRecord)) log_out_of_memory();
    }
    return g_engine_filter ? g_engine_filter(e) : EXCEPTION_CONTINUE_SEARCH;
}

LPTOP_LEVEL_EXCEPTION_FILTER WINAPI set_filter(LPTOP_LEVEL_EXCEPTION_FILTER filter) {
    const LPTOP_LEVEL_EXCEPTION_FILTER previous = g_engine_filter;
    g_engine_filter = filter;
    g_set_filter(&last_chance);
    return previous;
}

}  // namespace

// The Steam exe's import of SetUnhandledExceptionFilter (after the exe is recognised).
void install_crash_marker() {
    void* current = *reinterpret_cast<void**>(IAT_SetUnhandledExceptionFilter);
    if (!current) {
        patch::log("skipped the crash marker @ %08X: no import", static_cast<unsigned>(IAT_SetUnhandledExceptionFilter));
        return;
    }
    g_set_filter = reinterpret_cast<SetFilter_t>(current);
    g_engine_filter = g_set_filter(&last_chance);   // from now on (a crash before the game sets its own too)
    void* ours = reinterpret_cast<void*>(&set_filter);
    patch::write(IAT_SetUnhandledExceptionFilter, &ours, sizeof ours);
}

void install_crash_log() {
    if (AddVectoredExceptionHandler(1, &log_exception)) patch::log("crash log: on");
}
