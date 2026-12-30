/* HSD lists (sysdolphin/baselib/list.c): singly linked lists whose cells come from a pool of the object allocator, and
 * the set-up of the pools of both kinds of lists.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * list_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the project's supplement table
 * (games/chibi-robo/symbols/supplement.tsv), except HSD_SListAllocAndPrepend, from doldecomp/melee (names only, project
 * rules); HSD_SListAllocAndPrepend and HSD_SListRemove are [hypothesis]. The code was written from the disassembly of
 * both versions (identical in US and PAL, the addresses aside). The assertion lines are the original's, read in its
 * code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "list.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pools of the cells of the two kinds of lists. */
extern HSD_ObjAllocData slist_alloc_data;
extern HSD_ObjAllocData list_alloc_data;

/* Functions of other units and libraries this unit calls. */
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* Sets up the pools of list cells. */
void HSD_ListInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(slist_alloc_data), sizeof(HSD_SList), 4);
    HSD_ObjAllocInit(GC_ADDRESS_OF(list_alloc_data), sizeof(HSD_DList), 4);
}

/* Puts a new cell that holds `data` before the list `list`; returns the new first cell. */
PTR(HSD_SList) HSD_SListAllocAndPrepend(PTR(HSD_SList) list, PTR(void) data)
{
    PTR(HSD_SList) cell = GC_PTR_CAST(HSD_SList, HSD_ObjAlloc(GC_ADDRESS_OF(slist_alloc_data)));

    if (GC_FALLS_THROUGH(cell == NULL))
        __assert(GC_TEXT(list_file_list_c, "list.c"), 76, GC_TEXT(list_list, "list"));
    memset(cell, 0, sizeof(HSD_SList));
    cell->data = data;
    return GC_CALL(HSD_SListPrependList)(list, cell);
}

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
