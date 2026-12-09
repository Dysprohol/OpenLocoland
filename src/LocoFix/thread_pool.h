// The worker pool: a loop of ours split over the processor's cores, fork-join only (docs/dev/working.md "Threads:
// the worker pool").
//
// for_each(count, grain, job) splits 0..count into contiguous parts, runs them on the pool's workers and on the
// calling thread, and returns when every part is done: nothing of the job runs after the call returns, nothing is
// queued between frames, no thread is detached. The workers are made once, at the first split that can use them (a
// game that never splits makes none), as many as the cores less one, at most 7 (with the game's thread 8 at once),
// each with a small reserved stack, named "LocoFix worker <n>" for a debugger. With one thread - one core, the
// settings page's ONE CORE, the test switch - the very same job runs on the caller as one part from 0 to count: the
// one-core path is not a second implementation.
//
// THE RULE: what a job may touch. A job runs on a worker WHILE THE GAME THREAD WAITS for it. It may
// - read the inputs it was handed, which nothing changes while the split runs (arrays of ours, a GRID copy, the
//   depth or picture memory the caller locked and handed over), and constant tables;
// - write only its own part of the outputs it was handed: the elements of its own index range, never an element
//   another part may write (no two parts write one byte), and never a value the loop reads back elsewhere;
// - use its own stack, and memory of LocoFix's own C++ heap (std::vector inside the job; LocoFix's runtime is the
//   multithreaded one) - best kept out of a job's inner loop.
// It may NEVER: call any function of the exe (its C runtime: malloc, new, rand, _ftol, strings, files - the exe's
// runtime is the single-threaded one, its heap has no lock), read or write the engine's globals or objects (the game
// thread reads them before the split and hands the job plain numbers), call Direct3D, DirectDraw, our drawing layer,
// DirectSound, a window, GDI or the registry, write a file, or call patch::log (a job keeps its findings in its
// output, the caller logs them after the join), or touch the profiler's counters (the caller times the whole call).
// A job's part must give the same bytes whichever thread runs it and however the range is cut: it depends only on its
// index range and the inputs, so the result is the same with 1 thread or 8 (the editor's saved picture is compared
// byte for byte both ways). A part may be run again from its start on the caller (a part that threw): it must not
// read what it wrote itself.
//
// The check: every worker carries a thread-local mark (on_worker), and patch::log refuses to write from a worker
// (violation). In check mode (LOCOFIX_POOL_CHECK=1, test mode) the exe's code is made unreadable and its data
// read-only while a split runs, so a job that calls the engine or writes its globals stops at once with
// "pool: ownership broken" in LocoFix.log and the crash report naming the place.
#pragma once

namespace pool {

constexpr int MAX_THREADS = 8;    // the game's thread and 7 workers at most (32-bit: every thread costs address space)
constexpr int MAX_PARTS = 64;     // a split never has more parts than this: per-part results fit an array of it

// The job: the indexes begin <= i < end, part number `part` (0 .. MAX_PARTS - 1, for a per-part result).
using Job = void (*)(void* context, int begin, int end, int part);

// Runs job over 0..count in parts of at least `grain` indexes (fewer parts when count is small: a split costs some
// microseconds). Call it from the game thread; from inside a job, or with one thread, it runs the job inline.
void for_each(int count, int grain, Job job, void* context);

template <typename F> void for_each(int count, int grain, F& f) {
    for_each(count, grain, [](void* c, int b, int e, int p) { (*static_cast<F*>(c))(b, e, p); }, &f);
}

// The threads a split uses now (1: everything on the caller): the settings page's choice and the cores.
int threads();

// This thread is one of the pool's workers.
bool on_worker();

// Something a job may not do was done (patch::log from a worker): counted, said by the caller after the join; in
// check mode it stops the game.
void violation(const char* what);

// test.cpp's c40098: one thread / the automatic count, switched (for timing pairs in one run).
void test_switch();

}  // namespace pool
