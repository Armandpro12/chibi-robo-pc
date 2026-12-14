/* Guest fibers (generic): one host stack per guest thread that needs one (hle/guest_fibers.c).
 *
 * The guest code runs on "runner" fibers, never on the host's own stack: gcrt_cpu_run called by the host (top level)
 * switches to a runner, which runs the chassis loop and switches back with the stop reason. When the native OS
 * switches threads while the outgoing thread is inside calls of decompiled code into guest code
 * (gcrt_guest_call_interruptible, every nested level interruptible or a parkable masked call of the decompilation
 * oracle under an interruptible one, gcrt_guest_call_masked_parkable), that thread keeps its runner, with the host
 * frames of the calls ("parked"), and another runner continues the chassis loop for the incoming thread. When a parked
 * thread is selected again, its runner is resumed where it stopped. A switch without host frames on either side keeps
 * the plain path (no fiber switch). No guest cycle is charged for a fiber switch.
 *
 * State that belongs to a host stack (depths of nested calls, current decompiled path...) is registered with
 * gcrt_guest_fiber_local: a runner that leaves saves it on its own stack, clears it for the next one, and puts it back
 * when it resumes.
 *
 * Without a fiber backend (platform/gcrt_fiber.h), or with GCRT_GUEST_FIBERS=0, nothing changes: such a switch stays
 * refused (native_os.c select_thread, GCRT_STOP_DEFERRED_SWITCH). */
#ifndef GCRT_GUEST_FIBERS_H
#define GCRT_GUEST_FIBERS_H

#include "cpu/gcrt_cpu.h"

#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Installs the run hook of the chassis if fibers are available and not disabled (GCRT_GUEST_FIBERS=0). */
void gcrt_guest_fibers_install(GcrtCpu* g);
/* True once installed (the next top-level run goes to a runner). */
bool gcrt_guest_fibers_enabled(void);
/* Registers `size` bytes at `address` as state of the current host stack (see above). Zero is the value of a runner
 * that starts. Idempotent for the same address. */
void gcrt_guest_fiber_local(void* address, size_t size);
/* Native OS: a thread switch falls due during a nested call. True if the outgoing thread can be parked (the innermost
 * nested level is an interruptible call and every level may be parked, gcrt_guest_call_parkable_depth; no other host
 * run in progress; a spare runner exists). */
bool gcrt_guest_fibers_can_park(GcrtCpu* g);
/* Native OS: the current thread changed from `prev` to `next` (0: idle), the processor state is already `next`'s.
 * Parks the running runner if `prev` has host frames on it, resumes `next`'s runner if it has one. Returns when the
 * calling runner is resumed. */
void gcrt_guest_fibers_thread_switched(GcrtCpu* g, u32 prev, u32 next);
/* Native OS: `thread` starts anew (OSCreateThread): a runner it still owned is never resumed. */
void gcrt_guest_fibers_forget_thread(u32 thread);
/* Threads parked so far during a nested call (each park is a thread switch in the middle of a call of decompiled code
 * into guest code); read by the decompilation oracle around a compared call. */
u64 gcrt_guest_fibers_parks(void);
void gcrt_guest_fibers_report(FILE* out);

#ifdef __cplusplus
}
#endif

#endif
