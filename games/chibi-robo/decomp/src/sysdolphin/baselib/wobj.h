/* HSD world positions (sysdolphin, wobj.c): types of the unit, shared by wobj.c and its clang companion
 * wobj_exports.cpp. The C++ units not yet in one source for both compilers see HSD_WObj through wobj_cpp.h.
 *
 * Names from cbr_decomp's wobj.h, aobj.h and jobj.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no
 * code or comment copied. The class and vector types are lobj.c's (lobj.h). Layouts read in this game's code (both
 * versions): offsets checked by static asserts in wobj_exports.cpp. */
#ifndef HSD_WOBJ_H
#define HSD_WOBJ_H

#include "decomp/gcsrc.h"
#include "lobj.h"

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_FObj HSD_FObj;
typedef struct HSD_RObj HSD_RObj;
typedef struct HSD_RObjDesc HSD_RObjDesc;
typedef struct HSD_RObjAnimJoint HSD_RObjAnimJoint;
typedef struct HSD_Spline HSD_Spline;

/* An animation (HSD_AObj of aobj.c). */
struct HSD_AObj {
    BE(u32) flags;
    BE(f32) curr_frame;
    BE(f32) rewind_frame;
    BE(f32) end_frame;
    BE(f32) framerate;
    PTR(HSD_FObj) fobj;
    PTR(HSD_Obj) hsd_obj; /* object the animation follows: here the joint that holds the path */
};

/* A joint (HSD_JObj of jobj.c), up to its matrix. */
typedef struct HSD_JObj {
    HSD_Obj object;
    PTR(struct HSD_JObj) next;
    PTR(struct HSD_JObj) parent;
    PTR(struct HSD_JObj) child;
    BE(u32) flags;
    union {
        PTR(HSD_Spline) spline; /* the path, for a joint that holds one */
    } u;
    BE(u32) fields_not_used_here[10];
    BE(f32) mtx[3][4];
} HSD_JObj;

/* Flags of a joint: its matrix has to be computed again; its matrix is set by the game, never computed. */
enum { JOBJ_MTX_DIRTY = 1 << 6, JOBJ_USER_DEF_MTX = 1 << 23 };

/* A world position (HSD_WObj, 0x20 bytes): a camera's eye or interest, a light's position or interest. */
struct HSD_WObj {
    HSD_Obj parent;
    BE(u32) flags;
    Vec3 pos;
    PTR(HSD_AObj) aobj; /* its own animation */
    PTR(HSD_RObj) robj; /* its constraints */
};

/* Flags of a world position [hypothesis on the names]: the position was read on a path and is still in the space of
 * the joint that holds it; the position changed since the matrices that use it were computed. */
enum { WOBJ_POSITION_ON_PATH = 1 << 0, WOBJ_POSITION_CHANGED = 1 << 1 };

/* Description of a world position in the game's files: class name, position, constraints. */
struct HSD_WObjDesc {
    PTR(char) class_name;
    Vec3 pos;
    PTR(HSD_RObjDesc) robjdesc;
};

/* The animation of a world position: its own, then its constraints'. */
struct HSD_WObjAnim {
    PTR(HSD_AObjDesc) aobjdesc;
    PTR(HSD_RObjAnimJoint) robjanim;
};

/* The animated properties of a world position (`type` of the update function): the place on the path (0 to 1), then
 * each coordinate. */
enum { HSD_A_W_PATH = 4, HSD_A_W_TRAX = 5, HSD_A_W_TRAY = 6, HSD_A_W_TRAZ = 7 };

/* Class of the world positions (HSD_WObjInfo, 0x44 bytes): the object class, the description loader, then the
 * animation update function (this game's addition after `load`, as in HSD_LObjInfo and HSD_MObjInfo). */
typedef struct HSD_WObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_WObj) wobj, PTR(HSD_WObjDesc) desc));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_WObjInfo;

/* Functions of the unit called before their definition. */
void HSD_WObjSetPosition(PTR(HSD_WObj) wobj, PTR(Vec3) pos);
void HSD_WObjSetPositionX(PTR(HSD_WObj) wobj, f32 x);
void HSD_WObjSetPositionY(PTR(HSD_WObj) wobj, f32 y);
void HSD_WObjSetPositionZ(PTR(HSD_WObj) wobj, f32 z);
PTR(HSD_WObj) HSD_WObjAlloc(void);

#endif /* HSD_WOBJ_H */
