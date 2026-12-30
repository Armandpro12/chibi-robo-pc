/* HSD identifier table (sysdolphin, id.c): types of the unit, shared by id.c and its clang companion id_exports.cpp.
 *
 * Names of the types and fields: cbr_decomp's id.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, names only, project rules). Offsets checked by static asserts in
 * id_exports.cpp. */
#ifndef HSD_ID_H
#define HSD_ID_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* Number of lists of a table; the list of an identifier is its remainder by this number. */
#define ID_TABLE_LISTS 101

/* A registered identifier, in a list of the entries of the same remainder. */
typedef struct IDEntry {
    PTR(struct IDEntry) next;
    BE(u32) id;
    PTR(void) data;
} IDEntry;

typedef struct HSD_IDTable {
    PTR(IDEntry) table[ID_TABLE_LISTS];
} HSD_IDTable;

#endif /* HSD_ID_H */
