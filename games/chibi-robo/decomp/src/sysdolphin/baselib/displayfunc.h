/* HSD joint drawing (sysdolphin, displayfunc.c): types and functions of the unit. Names: see displayfunc.c. The joint,
 * matrix and vector types are jobj.c's (jobj.h). Layouts read in this game's code (both versions): offsets checked by
 * static asserts in displayfunc_exports.cpp. */
#ifndef HSD_DISPLAYFUNC_H
#define HSD_DISPLAYFUNC_H

#include "decomp/gcsrc.h"
#include "jobj.h"

/* A joint whose drawing waits until the opaque ones are done (HSD_ZList, 0x48 bytes): its matrix, and its places in up
 * to three lists. The names come from what the unit's functions do with each field [hypothesis]. */
typedef struct HSD_ZList {
    Mtx34 pmtx;                         /* position matrix; the lists are sorted by its last number, the depth */
    PTR(Mtx34) vmtx;                    /* a matrix the entry owns, null if none */
    BE(u32) fields_not_used_here[2];
    PTR(struct HSD_ZList) next_texedge; /* next entry with alpha-tested edges */
    PTR(struct HSD_ZList) next_xlu;     /* next translucent entry */
    PTR(struct HSD_ZList) next;         /* next entry of all */
} HSD_ZList;

/* Flag of a joint whose matrix makes it face the viewer: it faces the eye itself, else the screen [hypothesis on the
 * name, from mkHBillBoardMtx]. */
#define JOBJ_BILLBOARD_FACES_EYE 0x00002000u

/* The type of billboard in a joint's flags, 0 for none [hypothesis on the names: only the type mkHBillBoardMtx makes is
 * decompiled]. */
#define JOBJ_BILLBOARD_MASK 0x00000E00u
#define JOBJ_BILLBOARD_TYPE1 0x00000200u
#define JOBJ_BILLBOARD_VERTICAL_AXIS 0x00000400u
#define JOBJ_BILLBOARD_TYPE3 0x00000600u
#define JOBJ_BILLBOARD_TYPE4 0x00000800u

void mkHBillBoardMtx(PTR(HSD_JObj) jobj, PTR(Mtx34) mtx, PTR(Mtx34) result);
PTR(HSD_ZList) zlist_sort(PTR(HSD_ZList) list, s32 count, s32 link_offset);
void HSD_ZListSetSortModes(s32 listing, s32 sorting);
void HSD_JObjSetSPtclCallback(PTR(void) callback);

#endif /* HSD_DISPLAYFUNC_H */
