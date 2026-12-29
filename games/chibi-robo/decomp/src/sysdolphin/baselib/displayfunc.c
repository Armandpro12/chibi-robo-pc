/* HSD joint drawing (sysdolphin/baselib/displayfunc.c): so far, the settings of the unit.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * displayfunc_exports.cpp, which binds the data to guest memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. HSD_ZListSetSortModes is named by its effect
 * [hypothesis]; HSD_JObjSetSPtclCallback is from TeamOrre/xd-decomp's symbols (CC0 1.0) and doldecomp/melee's
 * sysdolphin (names only, project rules) [hypothesis]. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "displayfunc.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit. */
extern void* sptcl_callback;
extern s32 zsort_listing;
extern s32 zsort_sorting;
#endif

/* Chooses how the translucent objects are sorted by depth: whether they are put in a list, and whether that list is
 * sorted [hypothesis on the two meanings: from the functions that read them]. */
void HSD_ZListSetSortModes(s32 listing, s32 sorting)
{
    zsort_listing = listing;
    zsort_sorting = sorting;
}

/* Sets the function that draws the particles of a joint [hypothesis on its role: from its name; not called here]. */
void HSD_JObjSetSPtclCallback(PTR(void) callback)
{
    sptcl_callback = callback;
}
