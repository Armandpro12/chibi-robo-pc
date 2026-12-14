/* Fibers, backend for platforms without one (platform/gcrt_fiber.h): nothing is available, the callers keep their
 * behavior without fibers (hle/guest_fibers.c: a thread switch due during a host call stays refused). */
#include "platform/gcrt_fiber.h"

#include <stdlib.h>

bool gcrt_fiber_available(void) { return false; }

GcrtFiber* gcrt_fiber_convert_current(void) { return NULL; }

GcrtFiber* gcrt_fiber_create(size_t stack_reserve, GcrtFiberEntry entry, void* arg) {
    (void)stack_reserve;
    (void)entry;
    (void)arg;
    return NULL;
}

void gcrt_fiber_switch(GcrtFiber* to) {
    (void)to;
    abort(); /* no fiber can exist */
}

void gcrt_fiber_destroy(GcrtFiber* fiber) { (void)fiber; }

bool gcrt_fiber_stack_usage(const GcrtFiber* fiber, size_t* reserved, size_t* committed) {
    (void)fiber;
    (void)reserved;
    (void)committed;
    return false;
}
