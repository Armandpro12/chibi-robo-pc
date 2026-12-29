/* HSD lists (sysdolphin/baselib/list.c): singly linked lists whose cells come from a pool of the object allocator.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * list_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the project's supplement table
 * (games/chibi-robo/symbols/supplement.tsv); HSD_SListRemove is [hypothesis]. The code was written from the disassembly
 * of both versions (identical in US and PAL, the addresses aside). The assertion line is the original's, read in its
 * code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "list.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pool of the list cells. */
extern HSD_ObjAllocData slist_alloc_data;

/* Functions of other units and libraries this unit calls. */
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* Puts the cell `prev` before the list `list`; returns the new first cell, `prev`. */
PTR(HSD_SList) HSD_SListPrependList(PTR(HSD_SList) list, PTR(HSD_SList) prev)
{
    if (GC_FALLS_THROUGH(prev == NULL))
        __assert(GC_TEXT(list_file_list_c, "list.c"), 202, GC_TEXT(list_prev, "prev"));
    prev->next = list;
    return prev;
}

/* Frees the first cell of a list (not what it points at); returns the rest of the list. Null for an empty list. */
PTR(HSD_SList) HSD_SListRemove(PTR(HSD_SList) list)
{
    if (GC_FALLS_THROUGH(list != NULL)) {
        PTR(HSD_SList) next = list->next;

        HSD_ObjFree(GC_ADDRESS_OF(slist_alloc_data), list);
        return next;
    }
    return NULL;
}
