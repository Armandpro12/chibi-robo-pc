/* HSD cameras (sysdolphin, cobj.c): types of the unit, shared by cobj.c and its clang companion cobj_exports.cpp.
 *
 * Names from cbr_decomp's cobj.h (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib,
 * CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no code or comment copied. The class and
 * vector types are lobj.c's (lobj.h), the world positions wobj.c's (wobj.h). Layouts read in this game's code (both
 * versions): offsets checked by static asserts in cobj_exports.cpp; the fields no function of the unit reaches yet keep
 * cbr_decomp's names [hypothesis]. */
#ifndef HSD_COBJ_H
#define HSD_COBJ_H

#include "decomp/gcsrc.h"

/* lobj.h declares the part of a camera the lights read under the camera's own name: it takes another name here, where
 * the whole camera is declared. This header therefore comes before any other of the library. */
#define HSD_CObj HSD_CObjSeenByLights
#include "lobj.h"
#undef HSD_CObj
#include "wobj.h"

/* A camera's viewport, in pixels; the same with whole coordinates, as HSD_CObjSetViewport gets it. */
typedef struct HSD_CObjViewport {
    BE(f32) left;
    BE(f32) right;
    BE(f32) top;
    BE(f32) bottom;
} HSD_CObjViewport;

typedef struct HSD_CObjViewportS16 {
    BE(s16) left;
    BE(s16) right;
    BE(s16) top;
    BE(s16) bottom;
} HSD_CObjViewportS16;

/* A camera's scissor box, in pixels. */
typedef struct HSD_CObjScissor {
    BE(u16) left;
    BE(u16) right;
    BE(u16) top;
    BE(u16) bottom;
} HSD_CObjScissor;

/* The sides of a camera's viewing volume (frustum and orthographic projections). */
typedef struct HSD_CObjBox {
    BE(f32) top;
    BE(f32) bottom;
    BE(f32) left;
    BE(f32) right;
} HSD_CObjBox;

/* A 3x4 matrix of the pool of matrices (the record mtx.h calls Mtx34, row after row). */
typedef struct HSD_CObjMtx {
    BE(f32) rows[3][4];
} HSD_CObjMtx;

/* A camera (HSD_CObj, 0x8C bytes). */
typedef struct HSD_CObj {
    HSD_Obj parent;
    BE(u32) flags;
    HSD_CObjViewport viewport;
    HSD_CObjScissor scissor;
    PTR(HSD_WObj) eyepos;
    PTR(HSD_WObj) interest;
    union {
        BE(f32) roll;
        Vec3 up;
    } u;
    BE(f32) near_plane;
    BE(f32) far_plane;
    union {
        struct {
            BE(f32) fov;
            BE(f32) aspect;
        } perspective;
        HSD_CObjBox frustum;
        HSD_CObjBox ortho;
    } projection_param;
    BE(u8) projection_type; /* one of the PROJ_* values below */
    BE(f32) view_mtx[3][4];
    PTR(HSD_AObj) aobj;
    PTR(HSD_CObjMtx) inverse_view_mtx; /* inverse of view_mtx, null until it is asked for */
} HSD_CObj;

/* Projection types. */
enum { PROJ_PERSPECTIVE = 1, PROJ_FRUSTUM = 2, PROJ_ORTHO = 3 };

/* Flags of a camera: its viewing matrix has to be computed again [hypothesis on the name]; the kept inverse of
 * that matrix has to be computed again (HSD_CObjGetInvViewingMtxPtrDirect does it and clears the flag). */
#define COBJ_MTX_DIRTY 0x40000000u
#define COBJ_INVERSE_VIEW_MTX_DIRTY 0x80000000u

/* Description of a camera in the game's files, reached only by its address. */
typedef struct HSD_CObjDesc HSD_CObjDesc;

/* Class of the cameras (HSD_CObjInfo, 0x44 bytes): the object class, the description loader, then the animation update
 * function (this game's addition after `load`, as in HSD_WObjInfo). */
typedef struct HSD_CObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_CObj) cobj, PTR(HSD_CObjDesc) desc));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_CObjInfo;

/* Function of the unit called with GC_CALL before its definition. */
void HSD_CObjClearFlags(PTR(HSD_CObj) cobj, u32 flags);

#endif /* HSD_COBJ_H */
