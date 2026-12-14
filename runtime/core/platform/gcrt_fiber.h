/*
 * Fibers (generic): host execution stacks switched by hand on one host thread, no preemption.
 *
 * Why: a guest thread suspended in the middle of a host call (decompiled code calling guest code, hle/guest_fibers.c)
 * keeps host frames; it needs its own host stack so that another guest thread can run meanwhile and the first one can
 * be resumed exactly where it stopped.
 *
 * One backend per platform, the only file that includes the platform's headers for this: fiber_win32.c (Windows
 * fibers), fiber_none.c elsewhere (gcrt_fiber_available() false: the callers keep their behavior without fibers).
 * Every switch carries the floating-point environment of the C library (<fenv.h>: rounding mode, exception flags)
 * from the fiber that leaves to the fiber that resumes, so it behaves as one per-thread state whatever the backend
 * saves: the guest's FPSCR is mirrored into it by the recompiled code.
 */
#ifndef GCRT_FIBER_H
#define GCRT_FIBER_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GcrtFiber GcrtFiber;
/* Fiber function: must never return (switch to another fiber instead). */
typedef void (*GcrtFiberEntry)(void* arg);

/* True if this platform has a fiber backend. */
bool gcrt_fiber_available(void);
/* The calling thread becomes a fiber (needed once before any switch); returns its handle, NULL on failure. */
GcrtFiber* gcrt_fiber_convert_current(void);
/* New fiber, not started: `entry(arg)` runs at the first switch to it. stack_reserve: bytes of address space of its
 * stack, 0 for the executable's default (the main thread's). NULL on failure. */
GcrtFiber* gcrt_fiber_create(size_t stack_reserve, GcrtFiberEntry entry, void* arg);
/* Suspends the calling fiber and resumes `to` (never the calling fiber itself). Returns when another fiber switches
 * back to the caller. */
void gcrt_fiber_switch(GcrtFiber* to);
/* Frees a fiber that is not running (its stack included). */
void gcrt_fiber_destroy(GcrtFiber* fiber);
/* Memory of a fiber's stack: address space reserved and pages committed, in bytes. False if unknown (not started yet,
 * or no backend). */
bool gcrt_fiber_stack_usage(const GcrtFiber* fiber, size_t* reserved, size_t* committed);

#ifdef __cplusplus
}
#endif

#endif
