/* HSD display objects (sysdolphin, dobj.c): types of the unit, shared by dobj.c and its clang companion
 * dobj_exports.cpp.
 *
 * Names from cbr_decomp's dobj.h, mobj.h and pobj.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no
 * code or comment copied. The class, material and animation types are mobj.c's (mobj.h). Layouts read in this game's
 * code (both versions): offsets checked by static asserts in dobj_exports.cpp. */
#ifndef HSD_DOBJ_H
#define HSD_DOBJ_H

#include "decomp/gcsrc.h"
#include "mobj.h"

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_PObjDesc HSD_PObjDesc;
typedef struct HSD_ShapeAnim HSD_ShapeAnim;

/* A 3x4 matrix of the matrix library (the SDK's Mtx), passed by address. */
typedef struct Mtx34 {
    BE(f32) rows[3][4];
} Mtx34;

/* A polygon object of a display object (HSD_PObj of pobj.c): the fields this unit reads. */
typedef struct HSD_PObj {
    HSD_Class parent;
    PTR(struct HSD_PObj) next; /* next polygon object of the same display object */
} HSD_PObj;

/* Class of the polygon objects (HSD_PObjInfo of pobj.c): the object class, then the function that draws one. */
typedef struct HSD_PObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, disp, (PTR(HSD_PObj) pobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx, u32 rendermode));
} HSD_PObjInfo;

/* A display object (HSD_DObj, 0x18 bytes): a material and its polygons, one link of a joint's list. */
typedef struct HSD_DObj {
    HSD_Class parent;
    PTR(struct HSD_DObj) next; /* next display object of the same joint */
    PTR(HSD_MObj) mobj;
    PTR(HSD_PObj) pobj;        /* first polygon object */
    PTR(HSD_AObj) aobj;
    BE(u32) flags;             /* the DOBJ_TRSP_* flags below */
} HSD_DObj;

/* How a display object is drawn, set from its material's blending when it is loaded (flags & DOBJ_TRSP_MASK): opaque,
 * translucent, or with alpha-tested edges [hypothesis on the names: this project's, after cbr_decomp's JOBJ_ROOT_OPA,
 * JOBJ_ROOT_XLU and JOBJ_ROOT_TEXEDGE (jobj.h), the same order 27 bits higher]. */
enum { DOBJ_TRSP_OPA = 0x2, DOBJ_TRSP_XLU = 0x4, DOBJ_TRSP_TEXEDGE = 0x8, DOBJ_TRSP_MASK = 0xE };

/* Blending flags of a material's render mode (cbr_decomp's mobj.h): no depth update, translucent. */
enum { RENDER_NO_ZUPDATE = 0x20000000, RENDER_XLU = 0x40000000 };

/* A display object description of the game's files (HSD_DObjDesc). */
typedef struct HSD_DObjDesc {
    PTR(char) class_name;
    PTR(struct HSD_DObjDesc) next;
    PTR(HSD_MObjDesc) mobjdesc;
    PTR(HSD_PObjDesc) pobjdesc;
} HSD_DObjDesc;

/* The shape animations of one display object of a joint's animation description (HSD_ShapeAnimDObj). */
typedef struct HSD_ShapeAnimDObj {
    PTR(struct HSD_ShapeAnimDObj) next;
    PTR(HSD_ShapeAnim) shapeanim;
} HSD_ShapeAnimDObj;

/* Class of the display objects (HSD_DObjInfo, 0x48 bytes): the object class, then the display object's functions;
 * `update` (the animation update function, never set by DObjInfoInit) is this game's addition after `load`. */
typedef struct HSD_DObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, disp, (PTR(HSD_DObj) dobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx, u32 rendermode));
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_DObj) dobj, PTR(HSD_DObjDesc) desc));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_DObjInfo;

/* Functions of the unit called before their definition. */
PTR(HSD_DObj) HSD_DObjLoadDesc(PTR(HSD_DObjDesc) desc);
PTR(HSD_DObj) HSD_DObjAlloc(void);

#endif /* HSD_DOBJ_H */
