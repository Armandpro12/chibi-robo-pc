/* HSD memory (sysdolphin/baselib/memory.c): the memory functions of the library, each a call of the function the game
 * gave for it.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * memory_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols
 * (CC0 1.0: _HSD_MemSetCallbacks, HSD_Free, HSD_Alloc, by size and order) or from the effect of the function
 * (_HSD_MemAlloc, _HSD_MemGetRemain), all [hypothesis]. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). The assertion line is the original's, read in its code; its text
 * says that the original calls the record __mem_cb. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "memory.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the memory functions in use. */
extern HSD_MemCallbacks memory_callbacks;

/* Function of another library this unit calls. */
void __assert(const char* file, s32 line, const char* expression);
#endif

/* Arguments of the allocation function for HSD_Alloc's blocks: 32-byte alignment [hypothesis on the second]. */
#define ALLOC_ALIGNMENT 32
#define ALLOC_HEAP 0

/* Sets the memory functions of the library: a copy of `*callbacks`, whose size the caller gives as a check. */
void _HSD_MemSetCallbacks(PTR(HSD_MemCallbacks) callbacks, u32 size)
{
    if (GC_FALLS_THROUGH(size != sizeof(HSD_MemCallbacks)))
        __assert(GC_TEXT(memory_file_memory_c, "memory.c"), 20,
                 GC_TEXT(memory_size_sizeof_mem_cb, "size == sizeof(__mem_cb)"));
    memory_callbacks = *callbacks;
}

/* A block of `size` bytes, with the caller's alignment and heap. */
PTR(void) _HSD_MemAlloc(u32 size, u32 alignment, s32 heap)
{
    return memory_callbacks.alloc(size, alignment, heap);
}

/* Bytes left in the game's heap. */
u32 _HSD_MemGetRemain(void)
{
    return memory_callbacks.get_remain();
}

/* Gives a block back. */
void HSD_Free(PTR(void) block)
{
    memory_callbacks.free(block);
}

/* A block of `size` bytes aligned on 32 bytes. */
PTR(void) HSD_Alloc(u32 size)
{
    return memory_callbacks.alloc(size, ALLOC_ALIGNMENT, ALLOC_HEAP);
}
