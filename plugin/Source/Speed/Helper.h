/* UltraSam - helper threads for work of ours over our own data (docs/PERF.md item 4; the owner, 2026-11-27: "save the
 * processors"). Sam's engine draws and thinks on one thread; his frame waits on everything we do on it. A job here runs
 * beside it: asked by the main thread, joined by it before anything the job reads or writes is touched again. Nothing
 * of Sam's is called from a job (his world, his memory's structures, GL - all his thread's), only our own arithmetic
 * over our own arrays.
 *
 * Its workers, each a thread of its own, one job at a time each (asking a worker another joins its one before): the
 * effects' build (D-061) and the gun's skinning (PERF.md item 16) side by side, neither waiting on the other. Without a
 * worker's thread (it couldn't be made) its job runs right where it's asked, as before. A job runs with the asking
 * thread's floating point settings (x87's control word, SSE's MXCSR) - what it works out is what the main thread would. */
#ifndef ULTRASAM_HELPER_H
#define ULTRASAM_HELPER_H

namespace helper {

enum Worker { WORKER_EFFECTS = 0, WORKER_GUN, WORKER_COUNT };

// fn(pv) on the worker's thread, from now (its job before joined first); no thread - here, now.
void Start(void (*pfnJob)(void *), void *pvJob, Worker w = WORKER_EFFECTS);
// The worker's job asked, done: waited for if it isn't yet. The time waited (s, 0: none).
double Join(Worker w = WORKER_EFFECTS);
// A job of the worker's asked and not joined.
BOOL Busy(Worker w = WORKER_EFFECTS);
// The threads let go (the plugin's end): their jobs joined first.
void Shutdown(void);
CTString Status(void);

}; // namespace

#endif
