// A checking heap for the game's own blocks (tests; LOCOFIX_MP_HEAPGUARD=1, with the network mode's stress fuzzer -
// mp.cpp, LOCOFIX_MP_STRESS). The fuzzer looks for a command that makes the engine write where it should not. Most
// such writes break nothing at once - a field of the next block changes and the game runs on - so a run without an
// exception proves little. Here every block the game's C runtime takes from the Windows heap (HeapAlloc / HeapFree /
// HeapReAlloc / HeapSize through the exe's imports; its _heap_alloc uses the system heap on Windows 2000 and later,
// __active_heap 0x5d4008 == 1) gets:
// - a red zone after its end, RED bytes of 0xFD - larger than the largest class of the world (an Engine is 0xad0
//   bytes), so a method of a larger class run on a smaller object (the write lands at the larger class's offset) is
//   still inside it, as is an index a little past an array;
// - a header before it (its size and a mark; a write before the block's start damages it);
// - a quarantine when it is released: filled with 0xDD and kept, the oldest given back to Windows only when the
//   quarantine is over QUARANTINE bytes. A write into a released block changes the filling; a pointer read from one
//   is 0xDDDDDDDD and its use is an exception.
// heap_guard_check walks every living block's red zone and header and every quarantined block's filling (mp.cpp: every
// LOCOFIX_MP_HEAPCHECK steps, 64 when not given). What it finds goes to LocoFix.log with the block's address, size,
// first word (a world object's vtable) and the place of the first changed byte; the result is false and the run ends.
// Not for play: every block costs RED + 16 bytes more and the walks take time.

#include "patch.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <unordered_map>

namespace {

constexpr uintptr_t IAT_HEAP_ALLOC = 0x4750c8, IAT_HEAP_FREE = 0x4750dc, IAT_HEAP_REALLOC = 0x4750c4, IAT_HEAP_SIZE = 0x4750a8;
constexpr uintptr_t ACTIVE_HEAP = 0x5d4008;
constexpr size_t HEAD = 16, RED = 0xB00, QUARANTINE = 96u << 20;
constexpr uint32_t MARK = 0x48475244;   // "DRGH"
constexpr uint8_t RED_BYTE = 0xFD, FREED_BYTE = 0xDD;

LPVOID(WINAPI* g_alloc)(HANDLE, DWORD, SIZE_T) = nullptr;
BOOL(WINAPI* g_free)(HANDLE, DWORD, LPVOID) = nullptr;
LPVOID(WINAPI* g_realloc)(HANDLE, DWORD, LPVOID, SIZE_T) = nullptr;
SIZE_T(WINAPI* g_size)(HANDLE, DWORD, LPCVOID) = nullptr;

struct Head { uint32_t mark, size, serial, pad; };
static_assert(sizeof(Head) == HEAD, "a block's head fills the space before it");
struct Freed { uint8_t* base; HANDLE heap; size_t size; };

bool g_guard_on = false;
CRITICAL_SECTION g_lock;
std::unordered_map<const void*, HANDLE>* g_live = nullptr;   // the block the game holds -> its heap
std::deque<Freed>* g_freed = nullptr;
size_t g_freed_bytes = 0, g_live_bytes = 0;
uint32_t g_serial = 0;
unsigned g_found = 0;

// The first byte of [p, p + n) that is not `byte`, or n.
size_t first_other(const uint8_t* p, size_t n, uint8_t byte) {
    uint32_t word;
    std::memset(&word, byte, 4);
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        uint32_t v;
        std::memcpy(&v, p + i, 4);
        if (v != word) break;
    }
    for (; i < n; ++i)
        if (p[i] != byte) return i;
    return n;
}

void report(const char* what, const uint8_t* user, size_t size, size_t at, const uint8_t* bytes) {
    ++g_found;
    uint32_t first = 0;
    if (size >= 4 && what[0] != 'r') std::memcpy(&first, user, 4);   // a released block's first word is the filling
    patch::log("heap guard: %s - block %p of %u bytes (first word %08x), the first changed byte at +%d: %02x %02x %02x %02x %02x %02x %02x %02x",
               what, user, static_cast<unsigned>(size), first, static_cast<int>(at), bytes[0], bytes[1], bytes[2], bytes[3], bytes[4],
               bytes[5], bytes[6], bytes[7]);
}

// Whether the living block is whole (its header and its red zone).
bool check_live(const uint8_t* user) {
    const Head* h = reinterpret_cast<const Head*>(user - HEAD);
    if (h->mark != MARK) {
        report("written before a block's start", user, 0, -static_cast<int>(HEAD), user - HEAD);
        return false;
    }
    const size_t at = first_other(user + h->size, RED, RED_BYTE);
    if (at == RED) return true;
    report("written past a block's end", user, h->size, h->size + at, user + h->size + at);
    return false;
}

LPVOID WINAPI guard_alloc(HANDLE heap, DWORD flags, SIZE_T size) {
    uint8_t* base = static_cast<uint8_t*>(g_alloc(heap, flags & ~static_cast<DWORD>(HEAP_ZERO_MEMORY), HEAD + size + RED));
    if (!base) return nullptr;
    uint8_t* user = base + HEAD;
    EnterCriticalSection(&g_lock);
    Head* h = reinterpret_cast<Head*>(base);
    h->mark = MARK; h->size = static_cast<uint32_t>(size); h->serial = ++g_serial; h->pad = 0;
    if (flags & HEAP_ZERO_MEMORY) std::memset(user, 0, size);
    std::memset(user + size, RED_BYTE, RED);
    (*g_live)[user] = heap;
    g_live_bytes += size;
    LeaveCriticalSection(&g_lock);
    return user;
}

BOOL WINAPI guard_free(HANDLE heap, DWORD flags, LPVOID p) {
    if (!p) return g_free(heap, flags, p);
    EnterCriticalSection(&g_lock);
    auto it = g_live->find(p);
    if (it == g_live->end()) {   // a block from before the guard: as it was
        LeaveCriticalSection(&g_lock);
        return g_free(heap, flags, p);
    }
    uint8_t* user = static_cast<uint8_t*>(p);
    check_live(user);
    Head* h = reinterpret_cast<Head*>(user - HEAD);
    const size_t size = h->size;
    g_live->erase(it);
    g_live_bytes -= size;
    h->mark = ~MARK;
    std::memset(user, FREED_BYTE, size + RED);
    g_freed->push_back({user - HEAD, heap, size});
    g_freed_bytes += HEAD + size + RED;
    while (g_freed_bytes > QUARANTINE && !g_freed->empty()) {
        const Freed f = g_freed->front();
        g_freed->pop_front();
        g_freed_bytes -= HEAD + f.size + RED;
        const size_t at = first_other(f.base + HEAD, f.size + RED, FREED_BYTE);
        if (at != f.size + RED) report("released block written", f.base + HEAD, f.size, at, f.base + HEAD + at);
        g_free(f.heap, 0, f.base);
    }
    LeaveCriticalSection(&g_lock);
    return TRUE;
}

SIZE_T WINAPI guard_size(HANDLE heap, DWORD flags, LPCVOID p) {
    EnterCriticalSection(&g_lock);
    const bool ours = p && g_live->count(p);
    const SIZE_T size = ours ? reinterpret_cast<const Head*>(static_cast<const uint8_t*>(p) - HEAD)->size : 0;
    LeaveCriticalSection(&g_lock);
    return ours ? size : g_size(heap, flags, p);
}

LPVOID WINAPI guard_realloc(HANDLE heap, DWORD flags, LPVOID p, SIZE_T size) {
    EnterCriticalSection(&g_lock);
    const bool ours = p && g_live->count(p);
    const size_t old = ours ? reinterpret_cast<const Head*>(static_cast<const uint8_t*>(p) - HEAD)->size : 0;
    LeaveCriticalSection(&g_lock);
    if (!ours) return g_realloc(heap, flags, p, size);
    if (flags & HEAP_REALLOC_IN_PLACE_ONLY) return size <= old ? p : nullptr;
    void* fresh = guard_alloc(heap, flags, size);
    if (!fresh) return nullptr;
    std::memcpy(fresh, p, old < size ? old : size);
    guard_free(heap, 0, p);
    return fresh;
}

}  // namespace

// Every living and quarantined block; false when one was written where it must not be (LocoFix.log says which).
bool heap_guard_check() {
    if (!g_guard_on) return true;
    EnterCriticalSection(&g_lock);
    const unsigned before = g_found;
    for (const auto& b : *g_live)
        if (!check_live(static_cast<const uint8_t*>(b.first)) && g_found - before >= 8) break;
    for (const Freed& f : *g_freed) {
        if (g_found - before >= 8) break;
        const size_t at = first_other(f.base + HEAD, f.size + RED, FREED_BYTE);
        if (at != f.size + RED) report("released block written", f.base + HEAD, f.size, at, f.base + HEAD + at);
    }
    const bool whole = g_found == before;
    LeaveCriticalSection(&g_lock);
    return whole;
}

bool heap_guard_on() { return g_guard_on; }

void heap_guard_stats(size_t* blocks, size_t* bytes, size_t* quarantined) {
    EnterCriticalSection(&g_lock);
    *blocks = g_live->size(); *bytes = g_live_bytes; *quarantined = g_freed_bytes;
    LeaveCriticalSection(&g_lock);
}

void install_heap_guard() {
    const int active = *reinterpret_cast<const int*>(ACTIVE_HEAP);
    if (active != 1) {
        patch::log("heap guard: not installed - the game's C runtime uses its own small-block heap (__active_heap %d)", active);
        return;
    }
    InitializeCriticalSection(&g_lock);
    g_live = new std::unordered_map<const void*, HANDLE>();
    g_freed = new std::deque<Freed>();
    g_alloc = *reinterpret_cast<decltype(g_alloc)*>(IAT_HEAP_ALLOC);
    g_free = *reinterpret_cast<decltype(g_free)*>(IAT_HEAP_FREE);
    g_realloc = *reinterpret_cast<decltype(g_realloc)*>(IAT_HEAP_REALLOC);
    g_size = *reinterpret_cast<decltype(g_size)*>(IAT_HEAP_SIZE);
    g_guard_on = true;
    void* p;
    p = reinterpret_cast<void*>(&guard_alloc); patch::write(IAT_HEAP_ALLOC, &p, 4);
    p = reinterpret_cast<void*>(&guard_free); patch::write(IAT_HEAP_FREE, &p, 4);
    p = reinterpret_cast<void*>(&guard_realloc); patch::write(IAT_HEAP_REALLOC, &p, 4);
    p = reinterpret_cast<void*>(&guard_size); patch::write(IAT_HEAP_SIZE, &p, 4);
    patch::log("heap guard: on - every block of the game with %u bytes of red zone after it, %u MB of released blocks kept",
               static_cast<unsigned>(RED), static_cast<unsigned>(QUARANTINE >> 20));
}
