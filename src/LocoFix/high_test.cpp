// The large-address test build (docs/dev/large-address.md). Compiled with the define LOCOFIX_HIGH_TEST=1 (given to the
// compiler through the CL environment variable, as LOCOFIX_SAVE_TEST; build.py and release.py never set it), and run
// with an exe made large-address-aware (build.py --large-address on), LocoFix takes, first thing when it loads, all
// the address space below 2 GB that is still free and the room left in the heaps there, so that every allocation from
// then on - the game's objects, the level, the scripts, the pictures, Direct3D's and the sound's buffers - gets an
// address at or above 0x80000000: what Windows' AllocationPreference (top-down) does for a whole machine, here for
// this process alone and from LocoFix's start (what the C runtime allocated before it stays low; the log counts it).
// A signed comparison or a sign test of such an address anywhere in the exe, LocoFix or a library then goes wrong at
// once instead of only on a big map. Without the define the file is empty; a build without the exe's flag says so in
// the log and changes nothing (below 2 GB is all such a process has).
#include <windows.h>
#include <cstdint>
#include <vector>

#include "patch.h"

#if LOCOFIX_HIGH_TEST

namespace {

constexpr uintptr_t TWO_GB = 0x80000000u;
constexpr uintptr_t GRANULE = 0x10000;
constexpr size_t HEAP_FILL_LIMIT = 256u << 20;   // a heap filled with more than this below 2 GB: stop (it says so)

struct HighState {
    const char* why_not = nullptr;   // the test not done, and why
    size_t low_private_before = 0;   // private memory committed below 2 GB before LocoFix's start
    size_t reserved = 0;             // the free space taken below 2 GB
    int blocks = 0;
    size_t heap_filled = 0;          // the heaps' room below 2 GB taken by fillers
    int heaps = 0, heaps_high = 0;   // the heaps, and those whose next block came out at or above 2 GB
} g_high;

std::vector<void*>* g_fillers = nullptr;   // the fillers' addresses (left out of the count of what lies low)

bool is_large_address_aware() {
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(GetModuleHandleA(nullptr));
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(reinterpret_cast<uint8_t*>(dos) + dos->e_lfanew);
    return (nt->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
}

// Every free region below 2 GB reserved (no access): no VirtualAlloc, heap segment, mapped file, thread stack or DLL
// can be placed there any more.
void reserve_low() {
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = GRANULE; a < TWO_GB && VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m);) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(m.BaseAddress), end = base + m.RegionSize;
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE) g_high.low_private_before += m.RegionSize;
        if (m.State == MEM_FREE) {
            const uintptr_t from = (base + GRANULE - 1) & ~(GRANULE - 1), to = end < TWO_GB ? end : TWO_GB;
            if (to > from && VirtualAlloc(reinterpret_cast<void*>(from), to - from, MEM_RESERVE, PAGE_NOACCESS)) {
                g_high.reserved += to - from;
                ++g_high.blocks;
            }
        }
        if (end <= a) break;
        a = end;
    }
}

// Each heap's room below 2 GB used up by blocks never freed: big ones, then smaller, until a block comes out at or
// above 2 GB (the heap has grown a segment there); that one is given back.
void fill_heaps() {
    HANDLE heaps[64];
    const DWORD n = GetProcessHeaps(64, heaps);
    g_fillers = new std::vector<void*>();
    g_fillers->reserve(1 << 16);
    for (DWORD i = 0; i < n && i < 64; ++i) {
        ++g_high.heaps;
        size_t taken = 0;
        bool high = false;
        for (size_t size : {size_t(64) << 10, size_t(4) << 10, size_t(256), size_t(16)}) {
            for (;;) {
                void* p = HeapAlloc(heaps[i], 0, size);
                if (!p) break;
                if (reinterpret_cast<uintptr_t>(p) >= TWO_GB) {
                    HeapFree(heaps[i], 0, p);
                    high = true;
                    break;
                }
                if (g_fillers->size() < g_fillers->capacity()) g_fillers->push_back(p);
                taken += size;
                if (taken > HEAP_FILL_LIMIT) break;
            }
            if (taken > HEAP_FILL_LIMIT) break;
        }
        g_high.heap_filled += taken;
        if (high) ++g_high.heaps_high;
    }
}

}  // namespace

// DllMain's first call, before anything of LocoFix allocates.
void high_test_start() {
    if (!is_large_address_aware()) {
        g_high.why_not = "the exe is not large-address-aware (build.py --large-address on)";
        return;
    }
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    if (reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress) < TWO_GB) {
        g_high.why_not = "this Windows gives the process 2 GB only";
        return;
    }
    reserve_low();
    fill_heaps();
}

// After the version line: what was done.
void high_test_log_start() {
    if (g_high.why_not) {
        patch::log("high-memory test: NOT DONE - %s", g_high.why_not);
        return;
    }
    patch::log("high-memory test: THE HIGH-MEMORY TEST BUILD - %.1f MB of private memory was below 2 GB before LocoFix; "
               "%.0f MB of free space there reserved in %d blocks; %.1f MB of the heaps' room there filled, %d of %d heaps "
               "now give blocks above 2 GB", g_high.low_private_before / 1048576.0, g_high.reserved / 1048576.0, g_high.blocks,
               g_high.heap_filled / 1048576.0, g_high.heaps_high, g_high.heaps);
}

// Where the heaps' blocks are now (test map: loaded, the end of the process): above 2 GB, below it (the fillers left
// out), and the private memory committed on each side.
void high_test_report(const char* when) {
    if (g_high.why_not) return;
    size_t low_busy = 0, high_busy = 0, low_count = 0, high_count = 0;
    HANDLE heaps[64];
    const DWORD n = GetProcessHeaps(64, heaps);
    for (DWORD i = 0; i < n && i < 64; ++i) {
        if (!HeapLock(heaps[i])) continue;
        PROCESS_HEAP_ENTRY e = {};
        while (HeapWalk(heaps[i], &e)) {
            if (!(e.wFlags & PROCESS_HEAP_ENTRY_BUSY)) continue;
            if (reinterpret_cast<uintptr_t>(e.lpData) >= TWO_GB) {
                high_busy += e.cbData;
                ++high_count;
            } else {
                low_busy += e.cbData;
                ++low_count;
            }
        }
        HeapUnlock(heaps[i]);
    }
    const size_t fillers = g_fillers ? g_fillers->size() : 0;
    low_busy = low_busy > g_high.heap_filled ? low_busy - g_high.heap_filled : 0;
    low_count = low_count > fillers ? low_count - fillers : 0;
    size_t low_private = 0, high_private = 0;
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = GRANULE; VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m);) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(m.BaseAddress), end = base + m.RegionSize;
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE) (base >= TWO_GB ? high_private : low_private) += m.RegionSize;
        if (end <= a) break;
        a = end;
    }
    patch::log("high-memory test (%s): heap blocks above 2 GB %zu (%.1f MB), below %zu (%.1f MB, the fillers left out); "
               "private memory above %.0f MB, below %.0f MB (the fillers in it)", when, high_count, high_busy / 1048576.0,
               low_count, low_busy / 1048576.0, high_private / 1048576.0, low_private / 1048576.0);
}

#else

void high_test_start() {}
void high_test_log_start() {}
void high_test_report(const char*) {}

#endif
