/* HSD reference objects (sysdolphin, robj.c): types of the unit, shared by robj.c and its clang companion
 * robj_exports.cpp. robj.h is the C++ header of the units still written in C++.
 *
 * Names from cbr_decomp's robj.h as robj.h gives them (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules).
 * Layouts read in this game's code (both versions): offsets checked by static asserts in robj_exports.cpp. */
#ifndef HSD_ROBJ_C_H
#define HSD_ROBJ_C_H

#include "decomp/gcsrc.h"
#include "objalloc.h"

/* Objects of other units, reached only through their functions. */
typedef struct HSD_AObj HSD_AObj;
typedef struct HSD_ObjData HSD_ObjData;

/* A constraint or reference attached to a joint or a world position (HSD_RObj, 0x1C bytes), one link of a list. */
typedef struct HSD_RObj {
    PTR(struct HSD_RObj) next;
    BE(u32) flags;                    /* the ROBJ_* fields below */
    BE(u32) reference_not_used_here[4]; /* what the type refers to */
    PTR(HSD_AObj) aobj;
} HSD_RObj;

/* Fields of a reference object's flags (names of robj.h) [hypothesis on the meaning of the top bit: has a type]. */
#define ROBJ_HAS_TYPE(flags) ((flags) >> 31)
#define ROBJ_TYPE_MASK 0x70000000
#define ROBJ_SUBTYPE_MASK 0x0FFFFFFF

/* Which animations the ...ByFlags functions act on: the reference objects' (beside MOBJ_ANIM and TOBJ_ANIM of mobj.h)
 * [hypothesis on the name]. */
enum { ROBJ_ANIM = 0x80 };

/* A value a reference object reads in another object (0xC bytes, the size given to its pool) [hypothesis on the role,
 * from the name of its pool]: its fields are not read by the functions of this file. */
typedef struct HSD_Rvalue {
    BE(u32) fields_not_used_here[3];
} HSD_Rvalue;

#endif /* HSD_ROBJ_C_H */
