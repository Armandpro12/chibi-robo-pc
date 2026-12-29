/* HSD lists (sysdolphin, list.c): types of the unit, shared by list.c and its clang companion list_exports.cpp.
 *
 * HSD_SList and its fields: names of aobj.h, from cbr_decomp's list.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules).
 * Offsets checked by static asserts in list_exports.cpp. */
#ifndef HSD_LIST_H
#define HSD_LIST_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* A cell of a singly linked list, holding one pointer. */
typedef struct HSD_SList {
    PTR(struct HSD_SList) next;
    PTR(void) data;
} HSD_SList;

/* A cell of a doubly linked list (0xC bytes, the size given to its pool) [hypothesis on the fields: no function of the
 * unit reads them]. */
typedef struct HSD_DList {
    PTR(struct HSD_DList) next;
    PTR(struct HSD_DList) prev;
    PTR(void) data;
} HSD_DList;

/* Function of the unit called before its definition. */
PTR(HSD_SList) HSD_SListPrependList(PTR(HSD_SList) list, PTR(HSD_SList) prev);

#endif /* HSD_LIST_H */
