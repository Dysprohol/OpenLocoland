// The worker pool (thread_pool.h; docs/dev/working.md "Threads: the worker pool"): fork-join splits of our own loops.
//
// One split at a time, from the game thread. The split's parts are numbered 0 .. parts - 1 and taken in turn by
// whoever is free - the caller and its helpers - with an interlocked counter. The caller opens `helpers` places; a
// worker takes one (an interlocked decrement while any is open) and only then reads the job. A worker that has just
// finished a split watches for a place for a short while (SPIN_US) before it sleeps on the semaphore, so the splits of
// one frame (the lights, one after another) find their helpers awake; the caller wakes as many sleepers as it opened
// places. When its own parts run out, the caller takes back the places nobody took and waits only for the workers that
// did take one - never for a worker still waking up - so when for_each returns no worker can be reading the job. A worker sets the caller's floating point state (the x87 control word, SSE's
// MXCSR) before it runs a part, so its arithmetic rounds exactly as the game thread's would. The parts' bounds depend
// on how many parts there are, never on who runs them; the users' parts give the same bytes however the range is cut.
//
// How many threads: the settings page's CORES (game/maps/script/optfields.lgc, Cores of the Players key: "0" or
// absent automatic, "1" one core), read at most four times a second, so a change on the page counts from the next
// split; automatic is the cores this process may run on, less one (left to Windows, the drawing's driver, the sound),
// at most 8 with the game's thread. LOCOFIX_POOL_THREADS=<n> overrides both (1..16, a test's count; above 8 only for
// measuring), and the test command c40098 switches between one thread and the chosen count within a run.
#include "thread_pool.h"
#include "patch.h"

#include <intrin.h>
#include <xmmintrin.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace {

constexpr int HARD_MAX = 16;                        // LOCOFIX_POOL_THREADS at most (a test's; automatic stops at 8)
constexpr SIZE_T WORKER_STACK = 256 << 10;          // reserved, not committed (STACK_SIZE_PARAM_IS_A_RESERVATION)
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland\\Players";   // the scripts' settings (player_registry.cpp)
constexpr uintptr_t CRT_RAND = 0x456efc;            // the exe's rand(): LOCOFIX_POOL_VIOLATE=1 calls it from a worker

__declspec(thread) bool t_worker = false;

struct Split {
    pool::Job job = nullptr;
    void* context = nullptr;
    int count = 0, parts = 0;
    volatile LONG next = 0;      // the next part to take
    volatile LONG open = 0;      // helpers' places not taken yet
    volatile LONG done = 0;      // helpers that took a place and are done
    unsigned short control = 0;  // the caller's x87 control word
    unsigned int mxcsr = 0;      // ... and SSE's
    volatile LONG failed[pool::MAX_PARTS] = {};   // a part that threw: run again on the caller
};
Split g_split;

HANDLE g_wake = nullptr;
volatile LONG g_sleeping = 0;    // workers asleep on g_wake (or about to be)
constexpr int SPIN_US = 200;     // how long a worker watches for the next split after one
LONGLONG g_spin_ticks = 0;
int g_workers = 0;               // made so far
bool g_in_split = false;
DWORD g_game_thread = 0;
volatile LONG g_violations = 0;
const char* volatile g_violation_what = nullptr;

// the choice
int g_override = 0;              // LOCOFIX_POOL_THREADS
bool g_test_one = false;         // c40098
int g_cores = 1;                 // this process's cores
int g_said = -1;                 // the count last logged

// check mode (LOCOFIX_TEST=1 and LOCOFIX_POOL_CHECK=1): the exe's code unreadable, its data read-only during a split
bool g_check = false;
int g_violate = 0;               // LOCOFIX_POOL_VIOLATE: 1 a worker calls the exe's rand(), 2 it calls patch::log
bool g_violated = false;         // ... once a run
bool g_jitter = false;           // LOCOFIX_POOL_JITTER=1: each part waits 0-3 ms first (other timings, same bytes)
struct Range {
    uint8_t* at = nullptr;
    SIZE_T size = 0;
    DWORD guard = 0, before = 0;
};
Range g_code, g_data;
volatile LONG g_guarded = 0;

bool env_on(const char* name) {
    char value[8] = {};
    return GetEnvironmentVariableA(name, value, sizeof value) && value[0] == '1';
}

int env_int(const char* name) {
    char value[16] = {};
    return GetEnvironmentVariableA(name, value, sizeof value) ? std::atoi(value) : 0;
}

// The Players key's Cores: 1 one core, anything else automatic.
bool one_core_chosen() {
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    char text[16] = {};
    DWORD size = sizeof text - 1, type = 0;
    const LONG r = RegQueryValueExA(key, "Cores", nullptr, &type, reinterpret_cast<BYTE*>(text), &size);
    RegCloseKey(key);
    int value = 0;
    if (r == ERROR_SUCCESS && type == REG_SZ) value = std::atoi(text);
    if (r == ERROR_SUCCESS && type == REG_DWORD && size == 4) std::memcpy(&value, text, 4);
    return value == 1;
}

bool one_core() {
    static bool value = false;
    static DWORD at = 0;
    const DWORD now = GetTickCount();
    if (at == 0 || now - at >= 250) {
        value = one_core_chosen();
        at = now ? now : 1;
    }
    return value;
}

int process_cores() {
    DWORD_PTR process = 0, system = 0;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &process, &system) || !process) return 1;
    int n = 0;
    for (; process; process &= process - 1) ++n;
    return n;
}

// ---- check mode ----

void protect(Range& r, bool on) {
    if (!r.at) return;
    DWORD old = 0;
    VirtualProtect(r.at, r.size, on ? r.guard : r.before, &old);
    if (on) r.before = old;
}

void guard(bool on) {
    if (!g_check) return;
    if (on) {
        protect(g_code, true);
        protect(g_data, true);
        InterlockedExchange(&g_guarded, 1);
    } else if (InterlockedExchange(&g_guarded, 0)) {
        protect(g_data, false);
        protect(g_code, false);
    }
}

// A line straight into LocoFix.log, for the handler below (patch::log refuses a worker).
void write_line(const char* text) {
    if (FILE* f = std::fopen((patch::log_folder() + "LocoFix.log").c_str(), "a")) {
        std::fputs(text, f);
        std::fputc('\n', f);
        std::fclose(f);
    }
}

bool inside(const Range& r, uintptr_t a) {
    return r.at && a >= reinterpret_cast<uintptr_t>(r.at) && a < reinterpret_cast<uintptr_t>(r.at) + r.size;
}

// An access to the exe's code or data during a split: the protection is taken off (so the crash report and the exe's
// own last filter can run), the place said, and the exception left to the crash log and the game's end.
LONG CALLBACK guard_fault(EXCEPTION_POINTERS* e) {
    if (!g_guarded || e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t eip = e->ContextRecord->Eip;
    const uintptr_t target = e->ExceptionRecord->NumberParameters >= 2 ? e->ExceptionRecord->ExceptionInformation[1] : 0;
    const bool write = e->ExceptionRecord->NumberParameters >= 1 && e->ExceptionRecord->ExceptionInformation[0] == 1;
    if (!inside(g_code, eip) && !inside(g_code, target) && !inside(g_data, target)) return EXCEPTION_CONTINUE_SEARCH;
    guard(false);
    // the return address on the stack: who called into the exe
    const uintptr_t caller = e->ContextRecord->Esp ? *reinterpret_cast<const uintptr_t*>(e->ContextRecord->Esp) : 0;
    char line[256];
    std::snprintf(line, sizeof line,
                  "pool: ownership broken - %s %s the exe at %08X (code at %08X, called from %08X) during a split: the game stops",
                  t_worker ? "a worker" : "the game thread inside a split", inside(g_code, eip) ? "ran" : write ? "wrote" : "read",
                  static_cast<unsigned>(target ? target : eip), static_cast<unsigned>(eip), static_cast<unsigned>(caller));
    write_line(line);
    return EXCEPTION_CONTINUE_SEARCH;
}

void find_sections() {
    auto* base = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s) {
        Range r;
        r.at = base + s->VirtualAddress;
        r.size = (s->Misc.VirtualSize + 0xfff) & ~static_cast<SIZE_T>(0xfff);
        if (std::strncmp(reinterpret_cast<const char*>(s->Name), ".text", 8) == 0) {
            r.guard = PAGE_NOACCESS;
            g_code = r;
        } else if (std::strncmp(reinterpret_cast<const char*>(s->Name), ".data", 8) == 0) {
            r.guard = PAGE_READONLY;
            g_data = r;
        }
    }
}

// ---- the split ----

void violate_once() {
    if (!g_violate || g_violated || !t_worker) return;
    g_violated = true;
    if (g_violate == 1) reinterpret_cast<int(__cdecl*)()>(CRT_RAND)();
    else patch::log("pool: a worker writes to the log (LOCOFIX_POOL_VIOLATE=2)");
}

void run_parts() {
    Split& s = g_split;
    for (;;) {
        const LONG k = InterlockedIncrement(&s.next) - 1;
        if (k >= s.parts) return;
        const int begin = static_cast<int>(static_cast<long long>(s.count) * k / s.parts);
        const int end = static_cast<int>(static_cast<long long>(s.count) * (k + 1) / s.parts);
        if (g_jitter) Sleep((static_cast<DWORD>(k) * 2654435761u >> 29) & 3);
        violate_once();
        try {
            s.job(s.context, begin, end, k);
        } catch (...) {
            InterlockedExchange(&s.failed[k], 1);
        }
    }
}

// A helper's place of the split taken, if one is open.
bool take_place() {
    for (;;) {
        const LONG k = g_split.open;
        if (k <= 0) return false;
        if (InterlockedCompareExchange(&g_split.open, k - 1, k) == k) return true;
    }
}

// A place watched for SPIN_US, then slept for (the semaphore), and watched for again.
void wait_for_place() {
    for (;;) {
        LARGE_INTEGER now, until;
        QueryPerformanceCounter(&until);
        until.QuadPart += g_spin_ticks;
        for (int i = 0;; ++i) {
            if (take_place()) return;
            _mm_pause();
            if ((i & 63) == 63) {
                QueryPerformanceCounter(&now);
                if (now.QuadPart > until.QuadPart) break;
            }
        }
        InterlockedIncrement(&g_sleeping);
        WaitForSingleObject(g_wake, INFINITE);
        InterlockedDecrement(&g_sleeping);
    }
}

DWORD WINAPI worker_main(void*) {
    t_worker = true;
    for (;;) {
        wait_for_place();
        // the caller's floating point state, so a part's numbers are those the game thread would get
        const unsigned short control = g_split.control;
        __asm fldcw control
        _mm_setcsr(g_split.mxcsr);
        run_parts();
        InterlockedIncrement(&g_split.done);
    }
}

using SetThreadDescription_t = HRESULT(WINAPI*)(HANDLE, PCWSTR);

// Up to `want` workers made (from the game thread); how many there are.
int make_workers(int want) {
    if (want > HARD_MAX - 1) want = HARD_MAX - 1;
    if (g_workers >= want) return g_workers;
    if (!g_wake) g_wake = CreateSemaphoreA(nullptr, 0, HARD_MAX, nullptr);
    if (!g_wake) return 0;
    if (!g_spin_ticks) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_spin_ticks = f.QuadPart * SPIN_US / 1000000;
    }
    static const auto describe = reinterpret_cast<SetThreadDescription_t>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetThreadDescription"));
    const int had = g_workers;
    while (g_workers < want) {
        HANDLE t = CreateThread(nullptr, WORKER_STACK, worker_main, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        if (!t) {
            patch::log("pool: no thread for worker %d (error %lu) - %d at work", g_workers + 1, GetLastError(), g_workers);
            break;
        }
        if (describe) {
            wchar_t name[32];
            std::swprintf(name, 32, L"LocoFix worker %d", g_workers + 1);
            describe(t, name);
        }
        CloseHandle(t);
        ++g_workers;
    }
    if (g_workers > had)
        patch::log("pool: %d worker%s made (this process may run on %d core%s; stacks of %u KB reserved)", g_workers,
                   g_workers == 1 ? "" : "s", g_cores, g_cores == 1 ? "" : "s", static_cast<unsigned>(WORKER_STACK >> 10));
    return g_workers;
}

}  // namespace

namespace pool {

bool on_worker() { return t_worker; }

void violation(const char* what) {
    g_violation_what = what;
    InterlockedIncrement(&g_violations);
    if (g_check) {
        char line[160];
        std::snprintf(line, sizeof line, "pool: ownership broken - %s from a worker during a split: the game stops", what);
        guard(false);
        write_line(line);
        RaiseException(0xE0504F4C, EXCEPTION_NONCONTINUABLE, 0, nullptr);   // 'POL': the crash log names the place
    }
}

int threads() {
    int n;
    if (g_override > 0) n = g_override;
    else n = one_core() ? 1 : (std::min)(MAX_THREADS, (std::max)(1, g_cores - 1));
    if (g_test_one) n = 1;
    if (n != g_said && GetCurrentThreadId() == g_game_thread) {
        g_said = n;
        patch::log("pool: %d thread%s for a split%s", n, n == 1 ? " - one core" : "s", g_override > 0 ? " (LOCOFIX_POOL_THREADS)" :
                   g_test_one ? " (test command 40098)" : n == 1 && g_cores > 1 ? " (the settings page's ONE CORE)" : "");
    }
    return n;
}

void for_each(int count, int grain, Job job, void* context) {
    if (count <= 0) return;
    if (grain < 1) grain = 1;
    const bool may_split = !t_worker && !g_in_split && GetCurrentThreadId() == g_game_thread;
    const int n = may_split ? threads() : 1;
    int parts = (std::min)({MAX_PARTS, count / grain, n * 4});
    int helpers = 0;
    if (n > 1 && parts >= 2) helpers = (std::min)({make_workers(n - 1), n - 1, parts - 1});
    if (helpers <= 0) {   // one thread: the job as one part, here
        job(context, 0, count, 0);
        return;
    }
    Split& s = g_split;
    s.job = job;
    s.context = context;
    s.count = count;
    s.parts = parts;
    s.next = 0;
    for (int k = 0; k < parts; ++k) s.failed[k] = 0;
    unsigned short control;
    __asm fnstcw control
    s.control = control;
    s.mxcsr = _mm_getcsr();
    s.done = 0;
    g_in_split = true;
    const LONG violations = g_violations;
    guard(true);
    InterlockedExchange(&s.open, helpers);   // the job is written: the places open (a full barrier)
    const LONG asleep = g_sleeping;
    if (asleep > 0) ReleaseSemaphore(g_wake, (std::min)(static_cast<LONG>(helpers), asleep), nullptr);
    run_parts();
    // the places nobody took are taken back; the workers that took one are waited for (their last part may still run)
    const LONG took = helpers - InterlockedExchange(&s.open, 0);
    for (int spins = 0; s.done != took; ++spins) {
        if (spins < 4000) _mm_pause();
        else Sleep(0);
    }
    guard(false);
    g_in_split = false;
    for (int k = 0; k < parts; ++k)   // a part that threw (no memory for its own scratch): again, here
        if (s.failed[k]) job(context, static_cast<int>(static_cast<long long>(count) * k / parts),
                             static_cast<int>(static_cast<long long>(count) * (k + 1) / parts), k);
    if (g_violations != violations)
        patch::log("pool: %ld thing%s a worker may not do (%s) - not done", g_violations - violations,
                   g_violations - violations == 1 ? "" : "s", g_violation_what ? g_violation_what : "?");
}

void test_switch() {
    g_test_one = !g_test_one;
    patch::log("test: splits on %s", g_test_one ? "one thread (the one-core path)" : "the pool");
    threads();
}

}  // namespace pool

// locofix.cpp, early: the game thread's id (the thread LocoFix is loaded on, which runs WinMain), the choice, check mode.
void install_thread_pool() {
    g_game_thread = GetCurrentThreadId();
    g_cores = process_cores();
    const int asked = env_int("LOCOFIX_POOL_THREADS");
    if (asked > 0) g_override = (std::min)(asked, HARD_MAX);
    if (env_on("LOCOFIX_TEST")) {
        g_check = env_on("LOCOFIX_POOL_CHECK");
        g_violate = env_int("LOCOFIX_POOL_VIOLATE");
        g_jitter = env_on("LOCOFIX_POOL_JITTER");
        if (g_check) {
            find_sections();
            AddVectoredExceptionHandler(1, &guard_fault);
        }
    }
    patch::log("pool: %d core%s for this process, %s%s%s%s", g_cores, g_cores == 1 ? "" : "s",
               g_override > 0 ? "LOCOFIX_POOL_THREADS" : "the settings page's choice",
               g_check ? "; check mode: the exe's code and data guarded during a split" : "",
               g_violate ? "; a deliberate violation (LOCOFIX_POOL_VIOLATE)" : "", g_jitter ? "; parts wait 0-3 ms (LOCOFIX_POOL_JITTER)" : "");
}
