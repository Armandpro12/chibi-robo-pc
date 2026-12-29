/* HSD memory (sysdolphin, memory.c): types of the unit, shared by memory.c and its clang companion memory_exports.cpp.
 *
 * The names are this project's, from what the unit does with each field [hypothesis]. Layout read in this game's code
 * (both versions): offsets checked by static asserts in memory_exports.cpp. */
#ifndef HSD_MEMORY_H
#define HSD_MEMORY_H

#include "decomp/gcsrc.h"

/* The game's memory functions, which all the allocations of the library go through (0x14 bytes). */
typedef struct HSD_MemCallbacks {
    /* `size` bytes aligned on `alignment`; `heap` chooses where [hypothesis on its meaning: 0 for HSD_Alloc, 1 for the
     * allocators of class.c and objalloc.c]. */
    GC_FUNCTION_POINTER(PTR(void), alloc, (u32 size, u32 alignment, s32 heap));
    GC_FUNCTION_POINTER(void, free, (PTR(void) block));
    PTR(void) uncalled_function; /* copied, never called by the functions written so far [hypothesis: a function] */
    GC_FUNCTION_POINTER(u32, get_remain, (void)); /* bytes left */
    PTR(void) last_uncalled_function; /* as uncalled_function [hypothesis: a function] */
} HSD_MemCallbacks;

#endif /* HSD_MEMORY_H */
