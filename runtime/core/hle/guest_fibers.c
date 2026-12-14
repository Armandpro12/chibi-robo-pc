/* Guest fibers: one host stack per guest thread that needs one (see gcrt_guest_fibers.h).
 *
 * Runners. Each runner is a fiber whose function loops on the chassis (gcrt_cpu_run_here) and hands the stop reason
 * back to the host fiber. States: RUNNING (the one running guest code, or the last one that went back to the host),
 * PARKED (suspended inside the native OS's thread switch, holding the host frames of the nested calls of its owner
 * thread), FREE (suspended inside a thread switch with no frames to keep: resuming it simply continues its chassis
 * loop with whatever thread is current, as the single stack did after a switch), NEW (created, not started).
 *
 * A thread switch (native_os.c, outermost finish_select or enter_idle, guest state already the incoming thread's):
 *  - outgoing without nested calls, incoming without a parked runner: nothing (the plain path, continuations);
 *  - outgoing inside nested calls (all interruptible, checked beforehand by gcrt_guest_fibers_can_park): the running
 *    runner is PARKED with it, and the incoming thread's runner (if parked) or a spare runner continues;
 *  - outgoing without nested calls, incoming with a parked runner: the running runner becomes FREE and the incoming
 *    thread's runner is resumed.
 * The switch itself charges nothing: no guest cycle, tick or block is counted. The nested block budgets of a resumed
 * runner are moved forward by the blocks run elsewhere meanwhile (native_irq.c), so only its own thread's blocks
 * count against them. */
#include "hle/gcrt_guest_fibers.h"
#include "hle/gcrt_hle.h"
#include "hle/gcrt_native.h"
#include "platform/gcrt_fiber.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_RUNNERS 32u
#define MAX_LOCALS 32u
#define LOCALS_BYTES 512u

typedef enum { RUNNER_NEW, RUNNER_RUNNING, RUNNER_PARKED, RUNNER_FREE, RUNNER_DEAD } RunnerState;

typedef struct Runner {
    GcrtFiber* fiber;
    RunnerState state;
    u32 owner;           /* PARKED: the guest thread whose nested calls are on this runner */
    unsigned index;
    bool continuation;   /* its first loop continues the run in progress (created for a park) */
    double loop_start;   /* wall time at the start of its current chassis loop */
    GcrtRunLimits limits; /* limits of its current chassis loop (updated by a new top-level run) */
} Runner;

typedef struct {
    void* address;
    size_t size;
} Local;

static struct {
    bool installed, failed;
    GcrtCpu* g;
    GcrtFiber* host;
    Runner runners[MAX_RUNNERS];
    unsigned count;
    Runner* active; /* runner running guest code; NULL while the host fiber runs */
    Runner* home;   /* runner that went back to the host last: the next top-level run resumes it */
    GcrtRunLimits top;
    double top_start;
    GcrtStopReason top_reason;
    u64 parks, resumes, switches, top_runs, dead;
    Local locals[MAX_LOCALS];
    unsigned local_count;
    size_t local_bytes;
} s_gf;

static double now_seconds(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void gcrt_guest_fiber_local(void* address, size_t size) {
    for (unsigned i = 0; i < s_gf.local_count; i++)
        if (s_gf.locals[i].address == address)
            return;
    if (s_gf.local_count >= MAX_LOCALS || s_gf.local_bytes + size > LOCALS_BYTES) {
        /* Only at start-up, before any switch: refusing the fibers keeps the old, safe behavior. */
        fprintf(stderr, "gcrt guest fibers: too much host-stack state registered (%u entries, %zu bytes); fibers "
                        "off\n", s_gf.local_count + 1u, s_gf.local_bytes + size);
        s_gf.failed = true;
        return;
    }
    s_gf.locals[s_gf.local_count].address = address;
    s_gf.locals[s_gf.local_count].size = size;
    s_gf.local_count++;
    s_gf.local_bytes += size;
}

static void save_locals(unsigned char* out) {
    for (unsigned i = 0; i < s_gf.local_count; i++) {
        memcpy(out, s_gf.locals[i].address, s_gf.locals[i].size);
        memset(s_gf.locals[i].address, 0, s_gf.locals[i].size);
        out += s_gf.locals[i].size;
    }
}

static void restore_locals(const unsigned char* in) {
    for (unsigned i = 0; i < s_gf.local_count; i++) {
        memcpy(s_gf.locals[i].address, in, s_gf.locals[i].size);
        in += s_gf.locals[i].size;
    }
}

static void runner_main(void* arg) {
    Runner* me = (Runner*)arg;
    GcrtCpu* g = s_gf.g;
    bool keep_stop = me->continuation;
    for (;;) {
        s_gf.active = me;
        me->state = RUNNER_RUNNING;
        me->loop_start = now_seconds();
        me->limits = s_gf.top;
        if (s_gf.top.max_seconds > 0.0) {
            const double left = s_gf.top.max_seconds - (me->loop_start - s_gf.top_start);
            me->limits.max_seconds = left > 1e-9 ? left : 1e-9;
        }
        s_gf.top_reason = gcrt_cpu_run_here(g, &me->limits, keep_stop);
        keep_stop = false;
        s_gf.home = me;
        s_gf.active = NULL;
        gcrt_fiber_switch(s_gf.host);
    }
}

static Runner* new_runner(bool continuation) {
    if (s_gf.count >= MAX_RUNNERS)
        return NULL;
    Runner* r = &s_gf.runners[s_gf.count];
    memset(r, 0, sizeof(*r));
    r->index = s_gf.count;
    r->continuation = continuation;
    r->state = RUNNER_NEW;
    /* Reserve 0: the executable's default, the main thread's (the generated code's nested calls need its headroom). */
    r->fiber = gcrt_fiber_create(0, runner_main, r);
    if (!r->fiber)
        return NULL;
    s_gf.count++;
    return r;
}

/* A runner that can continue the run for another thread: FREE or NEW, else a new one. */
static Runner* spare_runner(const Runner* me) {
    for (unsigned i = 0; i < s_gf.count; i++) {
        Runner* r = &s_gf.runners[i];
        if (r != me && (r->state == RUNNER_FREE || r->state == RUNNER_NEW))
            return r;
    }
    return new_runner(true);
}

static Runner* parked_runner_of(u32 thread) {
    for (unsigned i = 0; i < s_gf.count; i++)
        if (s_gf.runners[i].state == RUNNER_PARKED && s_gf.runners[i].owner == thread)
            return &s_gf.runners[i];
    return NULL;
}

static bool run_hook(GcrtCpu* g, const GcrtRunLimits* limits, GcrtStopReason* reason) {
    if (s_gf.active || s_gf.failed)
        return false; /* already on a runner (a nested run): the loop runs here */
    if (!s_gf.host) {
        s_gf.host = gcrt_fiber_convert_current();
        if (!s_gf.host) {
            fprintf(stderr, "gcrt guest fibers: the host thread cannot become a fiber; fibers off\n");
            s_gf.failed = true;
            return false;
        }
    }
    s_gf.top.max_blocks = limits ? limits->max_blocks : 0;
    s_gf.top.max_seconds = limits ? limits->max_seconds : 0.0;
    s_gf.top_start = now_seconds();
    /* Runners still inside a loop (parked or free) take the new limits: the chassis measures time from the start of
     * its own loop. */
    for (unsigned i = 0; i < s_gf.count; i++) {
        Runner* r = &s_gf.runners[i];
        if (r->state != RUNNER_PARKED && r->state != RUNNER_FREE)
            continue;
        r->limits.max_blocks = s_gf.top.max_blocks;
        r->limits.max_seconds =
            s_gf.top.max_seconds > 0.0 ? s_gf.top.max_seconds + (s_gf.top_start - r->loop_start) : 0.0;
    }
    Runner* r = s_gf.home ? s_gf.home : new_runner(false);
    if (!r) {
        fprintf(stderr, "gcrt guest fibers: no runner fiber could be created; fibers off\n");
        s_gf.failed = true;
        return false;
    }
    s_gf.top_runs++;
    gcrt_fiber_switch(r->fiber);
    *reason = s_gf.top_reason;
    return true;
}

void gcrt_guest_fibers_install(GcrtCpu* g) {
    s_gf.g = g;
    const char* env = getenv("GCRT_GUEST_FIBERS"); /* =0: no fibers (diagnostic: the behavior before them) */
    if ((env && env[0] == '0') || !gcrt_fiber_available() || s_gf.failed)
        return;
    g->run_hook = run_hook;
    s_gf.installed = true;
}

bool gcrt_guest_fibers_enabled(void) { return s_gf.installed && !s_gf.failed; }

bool gcrt_guest_fibers_can_park(GcrtCpu* g) {
    (void)g;
    if (!s_gf.active)
        return false;
    const int depth = gcrt_guest_call_depth();
    if (depth <= 0 || depth != gcrt_guest_call_parkable_depth())
        return false; /* a nested level cannot be parked (a native's callback), or the switch falls due in a masked
                       * level's own code: the refusal stays */
    if (gcrt_hle_call_guest_active())
        return false; /* a run of gcrt_hle_call_guest is also on this stack, outside the depth count */
    return spare_runner(s_gf.active) != NULL;
}

/* Leaves `me` (state already set by the caller) for `to`; returns when `me` is resumed. */
static void switch_runner(GcrtCpu* g, Runner* me, Runner* to) {
    unsigned char saved[LOCALS_BYTES];
    save_locals(saved);
    const u64 blocks = g->blocks;
    to->state = RUNNER_RUNNING;
    to->owner = 0;
    s_gf.active = to;
    s_gf.switches++;
    gcrt_fiber_switch(to->fiber);
    /* Resumed: the runner that switched here set s_gf.active and our state. */
    restore_locals(saved);
    gcrt_guest_call_shift_budget(g->blocks - blocks);
}

void gcrt_guest_fibers_thread_switched(GcrtCpu* g, u32 prev, u32 next) {
    Runner* me = s_gf.active;
    if (!me)
        return;
    const bool frames = gcrt_guest_call_depth() > 0;
    Runner* target = next ? parked_runner_of(next) : NULL;
    if (!target && (!frames || next == prev))
        return; /* the plain path: the running runner goes on with the incoming thread */
    Runner* to = target ? target : spare_runner(me);
    if (!to) {
        /* gcrt_guest_fibers_can_park made sure a spare exists: not expected. The run stops, as without fibers. */
        fprintf(stderr, "gcrt guest fibers: no runner to continue after parking thread %08X; stop\n", prev);
        if (g->stop == GCRT_STOP_NONE)
            g->stop = GCRT_STOP_DEFERRED_SWITCH;
        return;
    }
    if (frames) {
        me->state = RUNNER_PARKED;
        me->owner = prev;
        s_gf.parks++;
    } else {
        me->state = RUNNER_FREE;
        me->owner = 0;
    }
    if (target)
        s_gf.resumes++;
    GCRT_TIMELINE("fiber %s %08X runner %u -> %08X runner %u%s", frames ? "park" : "leave", prev, me->index, next,
                  to->index, target ? " resume" : "");
    GCRT_NESTED_TRACE("fiber %s thread %08X runner %u depth %d -> thread %08X runner %u%s pc %08X",
                      frames ? "park" : "leave", prev, me->index, gcrt_guest_call_depth(), next, to->index,
                      target ? " resume" : "", g->state.pc);
    switch_runner(g, me, to);
}

void gcrt_guest_fibers_forget_thread(u32 thread) {
    Runner* r = parked_runner_of(thread);
    if (!r)
        return;
    /* Its frames belong to calls that will never return: the runner is never resumed (its stack is kept). */
    r->state = RUNNER_DEAD;
    r->owner = 0;
    s_gf.dead++;
}

u64 gcrt_guest_fibers_parks(void) { return s_gf.parks; }

void gcrt_guest_fibers_report(FILE* out) {
    if (!s_gf.installed) {
        fprintf(out, "guest fibers: off (%s)\n", gcrt_fiber_available() ? "GCRT_GUEST_FIBERS=0" : "no fiber backend");
        return;
    }
    size_t reserved_max = 0, committed_max = 0, committed_total = 0;
    unsigned parked = 0;
    for (unsigned i = 0; i < s_gf.count; i++) {
        size_t reserved = 0, committed = 0;
        if (gcrt_fiber_stack_usage(s_gf.runners[i].fiber, &reserved, &committed)) {
            if (reserved > reserved_max)
                reserved_max = reserved;
            if (committed > committed_max)
                committed_max = committed;
            committed_total += committed;
        }
        parked += s_gf.runners[i].state == RUNNER_PARKED;
    }
    fprintf(out,
            "guest fibers: %s; %u runners; %llu parks (thread switches during calls of decompiled code into guest "
            "code), %llu resumes, %llu runner switches, %u parked at the end, %llu abandoned; stacks: %zu KiB reserved "
            "and %zu KiB committed at most per runner, %zu KiB committed in all\n",
            s_gf.failed ? "failed" : "on", s_gf.count, (unsigned long long)s_gf.parks,
            (unsigned long long)s_gf.resumes, (unsigned long long)s_gf.switches, parked, (unsigned long long)s_gf.dead,
            reserved_max / 1024u, committed_max / 1024u, committed_total / 1024u);
}
