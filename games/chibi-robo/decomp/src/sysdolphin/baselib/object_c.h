/* HSD reference-counted objects (sysdolphin, object.c): types of the unit, shared by object.c, its clang companion
 * object_exports.cpp and the units whose class derives from this one. The C++ units see HSD_Obj through object.h.
 *
 * Names from cbr_decomp's object.h (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/
 * baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no code or comment copied. The class
 * record is class.c's (class.h). lobj.h and mobj.h describe the same header for their own units: a unit includes one
 * of them only. */
#ifndef HSD_OBJECT_C_H
#define HSD_OBJECT_C_H

#include "decomp/gcsrc.h"
#include "class.h"

/* Header of the reference-counted HSD objects (8 bytes). */
typedef struct HSD_Obj {
    HSD_Class parent;
    BE(u16) ref_count;
    BE(u16) ref_count_individual;
} HSD_Obj;

#endif /* HSD_OBJECT_C_H */
