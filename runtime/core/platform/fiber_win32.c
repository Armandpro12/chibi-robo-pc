/* Fibers, Windows backend (platform/gcrt_fiber.h). The only file of runtime/core/ that uses the Windows fiber API.
 *
 * Microsoft Learn (winbase.h, consulted 2026-12-14): ConvertThreadToFiberEx ("You must convert a thread into a fiber
 * before you can schedule other fibers"), CreateFiberEx (dwStackReserveSize 0: "the default reserved stack size for
 * the executable"; dwFlags 0: "the floating-point state on x86 systems is not switched"), SwitchToFiber ("saves the
 * state information of the current fiber and restores the state of the specified fiber"; SwitchToFiber(GetCurrentFiber())
 * "can cause unpredictable problems"), DeleteFiber (frees the stack; a running fiber must not be deleted), "Fibers"
 * (a fiber function that returns makes its thread exit; TLS is the thread's, FLS is per fiber; GetCurrentFiber), and
 * IsThreadAFiber (fibersapi.h, Windows Vista: a thread already converted keeps its fiber). Stack memory:
 * VirtualQuery over the stack's allocation (MEM_COMMIT regions).
 *
 * Floating-point state: dwFlags 0, and the switch itself carries the C library environment (fegetenv/fesetenv) and,
 * on x64, the SSE control and status register (MXCSR: rounding, flush-to-zero and denormals-are-zero bits that the
 * recompiled code sets from the guest's FPSCR), so the floating-point state stays one per-thread state, as without
 * fibers. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "platform/gcrt_fiber.h"

#include <fenv.h>
#include <stdlib.h>
#if defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#define GCRT_FIBER_MXCSR 1
#endif

struct GcrtFiber {
    void* handle;
    GcrtFiberEntry entry;
    void* arg;
    const void* stack_address; /* an address inside the fiber's stack (NULL until it has run) */
};

/* Floating-point state handed from the fiber that leaves to the one that resumes (one host thread runs them all). */
static fenv_t s_carry_env;
#if GCRT_FIBER_MXCSR
static unsigned int s_carry_mxcsr;
#endif

static void carry_out(void) {
    fegetenv(&s_carry_env);
#if GCRT_FIBER_MXCSR
    s_carry_mxcsr = _mm_getcsr();
#endif
}

static void carry_in(void) {
    fesetenv(&s_carry_env);
#if GCRT_FIBER_MXCSR
    _mm_setcsr(s_carry_mxcsr);
#endif
}

bool gcrt_fiber_available(void) { return true; }

GcrtFiber* gcrt_fiber_convert_current(void) {
    GcrtFiber* f = (GcrtFiber*)calloc(1, sizeof(*f));
    if (!f)
        return NULL;
    f->handle = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiberEx(f, 0);
    if (!f->handle) {
        free(f);
        return NULL;
    }
    int local = 0;
    f->stack_address = &local; /* any address of the thread's stack identifies its allocation */
    return f;
}

static VOID CALLBACK trampoline(LPVOID parameter) {
    GcrtFiber* f = (GcrtFiber*)parameter;
    int local = 0;
    f->stack_address = &local;
    carry_in();
    f->entry(f->arg);
    abort(); /* the entry must never return (the thread would exit) */
}

GcrtFiber* gcrt_fiber_create(size_t stack_reserve, GcrtFiberEntry entry, void* arg) {
    GcrtFiber* f = (GcrtFiber*)calloc(1, sizeof(*f));
    if (!f)
        return NULL;
    f->entry = entry;
    f->arg = arg;
    f->handle = CreateFiberEx(0, stack_reserve, 0, trampoline, f);
    if (!f->handle) {
        free(f);
        return NULL;
    }
    return f;
}

void gcrt_fiber_switch(GcrtFiber* to) {
    carry_out();
    SwitchToFiber(to->handle);
    carry_in();
}

void gcrt_fiber_destroy(GcrtFiber* fiber) {
    if (!fiber)
        return;
    DeleteFiber(fiber->handle);
    free(fiber);
}

bool gcrt_fiber_stack_usage(const GcrtFiber* fiber, size_t* reserved, size_t* committed) {
    if (!fiber || !fiber->stack_address)
        return false;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(fiber->stack_address, &mbi, sizeof(mbi)))
        return false;
    const char* base = (const char*)mbi.AllocationBase;
    const char* p = base;
    size_t total = 0, used = 0;
    while (VirtualQuery(p, &mbi, sizeof(mbi)) && mbi.AllocationBase == base) {
        total += mbi.RegionSize;
        if (mbi.State == MEM_COMMIT)
            used += mbi.RegionSize;
        p = (const char*)mbi.BaseAddress + mbi.RegionSize;
    }
    *reserved = total;
    *committed = used;
    return true;
}
