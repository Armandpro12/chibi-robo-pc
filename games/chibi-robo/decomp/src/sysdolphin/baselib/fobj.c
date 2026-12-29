/* HSD animation curves (sysdolphin/baselib/fobj.c): so far, how a curve is given back to the pool of curves.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * fobj_exports.cpp, which binds the data and the call below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the symbol supplement of this
 * project (cbr_decomp, https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main, CC0 1.0; TeamOrre/xd-decomp's
 * symbols, CC0 1.0; doldecomp/melee's sysdolphin, names only, project rules) [hypothesis]. The code was written from
 * the disassembly of both versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "fobj.h"

#if GC_ORIGINAL_COMPILER
/* The pool of curves (zero-initialised data of the unit), and the function that gives an object back (objalloc.c). */
extern HSD_ObjAllocData fobj_alloc_data;
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
#endif

/* Removes a curve (nothing if the pointer is null). */
void HSD_FObjRemove(PTR(HSD_FObj) fobj)
{
    if (GC_FALLS_THROUGH(fobj != NULL))
        GC_CALL(HSD_FObjFree)(fobj);
}

/* Gives a curve back to the pool of curves. */
void HSD_FObjFree(PTR(HSD_FObj) fobj)
{
    HSD_ObjFree(GC_ADDRESS_OF(fobj_alloc_data), fobj);
}
