/* HSD joint objects (sysdolphin, jobj.c): types of the unit, shared by jobj.c and its clang companion jobj_exports.cpp.
 *
 * Names from cbr_decomp's jobj.h, fobj.h and robj.h
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and
 * doldecomp/melee's sysdolphin (names only, project rules); no code or comment copied. The class and vector types are
 * lobj.c's (lobj.h), the matrix type mtx.c's (mtx.h). Layouts read in this game's code (both versions): offsets checked
 * by static asserts in jobj_exports.cpp; the fields no function of the unit reaches yet keep their library names
 * [hypothesis]. */
#ifndef HSD_JOBJ_H
#define HSD_JOBJ_H

#include "decomp/gcsrc.h"
#include "lobj.h"
#include "mtx.h"
#include "robj.h"

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_DObj HSD_DObj;
typedef struct HSD_Spline HSD_Spline;
typedef struct HSD_DObjDesc HSD_DObjDesc;
typedef struct HSD_IDTable HSD_IDTable;

/* One animation curve (HSD_FObj of fobj.c): the encoded keys of one track, in a singly linked list. */
typedef struct HSD_FObj {
    PTR(struct HSD_FObj) next;
    PTR(BE(u8)) ad;      /* read position in the keys */
    PTR(BE(u8)) ad_head; /* first key */
    BE(u32) length;
    BE(u8) flags;
    BE(u8) op;
    BE(u8) op_intrp;
    BE(u8) obj_type; /* which property the curve animates: a track number of the animated object's kind */
} HSD_FObj;

/* The track JObjSortAnim moves to the front of a joint animation's list (TYPE_JOBJ in cbr_decomp's fobj.h)
 * [hypothesis on the meaning]. */
enum { TYPE_JOBJ = 12 };

/* An animation (HSD_AObj of aobj.c). */
struct HSD_AObj {
    BE(u32) flags;
    BE(f32) curr_frame;
    BE(f32) rewind_frame;
    BE(f32) end_frame;
    BE(f32) framerate;
    PTR(HSD_FObj) fobj; /* first curve */
    PTR(HSD_Obj) hsd_obj;
};

/* A joint (HSD_JObj, 0x88 bytes), a node of a model's joint tree. */
typedef struct HSD_JObj {
    HSD_Obj object;
    PTR(struct HSD_JObj) next; /* next child of the same parent */
    PTR(struct HSD_JObj) parent;
    PTR(struct HSD_JObj) child; /* first child; for an instance, the joint it repeats [hypothesis] */
    BE(u32) flags;              /* the JOBJ_* flags below */
    union {
        PTR(HSD_SList) ptcl;    /* with JOBJ_PTCL */
        PTR(HSD_DObj) dobj;     /* with neither JOBJ_PTCL nor JOBJ_SPLINE */
        PTR(HSD_Spline) spline; /* with JOBJ_SPLINE */
    } u;
    Quaternion rotate;
    Vec3 scale;
    Vec3 translate;
    Mtx34 mtx;
    PTR(Vec3) scl; /* the scale accumulated from the root, null when there is none [hypothesis on the meaning] */
    PTR(Mtx34) envelopemtx;
    PTR(HSD_AObj) aobj;
    PTR(HSD_RObj) robj;
    BE(u32) id;
} HSD_JObj;

/* The description of a joint in the game's files (HSD_Joint). */
typedef struct HSD_Joint {
    BE(u32) fields_not_used_here[2];
    union {
        PTR(struct HSD_Joint) joint;
        BE(u32) id; /* for an instance (JOBJ_INSTANCE): the identifier of the joint it repeats */
    } child;
    PTR(struct HSD_Joint) next;
    union {
        PTR(HSD_DObjDesc) dobjdesc; /* with neither JOBJ_PTCL nor JOBJ_SPLINE */
    } u;
    BE(u32) fields_not_used_here_b[10];
    PTR(HSD_RObjDesc) robjdesc;
} HSD_Joint;

/* Flags of a joint. JOBJ_JOINT_TYPE_MASK holds the joint's place in an inverse kinematics chain: none (0), first
 * joint, second joint or effector. JOBJ_ROOT_MASK: what kinds of display objects the joints under it hold (opaque,
 * with alpha-tested edges, translucent), JOBJ_ROOT_SHIFT bits above the flags that say it of the joint itself. */
#define JOBJ_CLASSICAL_SCALING 0x00000008u
#define JOBJ_PTCL 0x00000020u
#define JOBJ_MTX_DIRTY 0x00000040u /* its matrix has to be computed again */
#define JOBJ_INSTANCE 0x00001000u
#define JOBJ_SPLINE 0x00004000u
#define JOBJ_JOINT1 0x00200000u
#define JOBJ_JOINT2 0x00400000u
#define JOBJ_EFFECTOR 0x00600000u
#define JOBJ_JOINT_TYPE_MASK 0x00600000u
#define JOBJ_USER_DEF_MTX 0x00800000u    /* its matrix is set by the game, never computed */
#define JOBJ_MTX_INDEP_PARENT 0x01000000u /* its matrix does not depend on its parent's */
#define JOBJ_ROOT_MASK 0x70000000u
#define JOBJ_ROOT_SHIFT 10

/* Which animations the ...AnimByFlags functions act on: the joint's own (beside ROBJ_ANIM of robj.h), or all of them
 * [hypothesis on the names]. */
enum { JOBJ_ANIM = 0x1, JOBJ_EVERY_ANIM = 0x7FF };

/* A reference object (robj.c) of a kind that holds a number: a limit of a joint's angle in radians, or the length of a
 * bone [hypothesis on the name]. */
typedef struct HSD_RObjNumber {
    PTR(HSD_RObj) next;
    BE(u32) flags;
    BE(f32) number;
} HSD_RObjNumber;

/* Types of reference objects (REFTYPE_* in cbr_decomp's robj.h), in their place in the flags: another joint, a limit of
 * the joint's movement, the parameters of a bone of an inverse kinematics chain. */
#define REFTYPE_JOBJ 0x10000000u
#define REFTYPE_LIMIT 0x20000000u
#define REFTYPE_IKHINT 0x40000000u

/* Subtypes: the joint an effector follows; the least and greatest angles of the second joint of a chain [hypothesis on
 * the names, from their use in resolveIKJoint2]. */
enum { ROBJ_FOLLOWED_JOINT = 1, ROBJ_LIMIT_MIN_ANGLE = 5, ROBJ_LIMIT_MAX_ANGLE = 6 };
/* In the flags of a REFTYPE_IKHINT: the chain bends toward the positive angles [hypothesis on the name]. */
#define ROBJ_IKHINT_POSITIVE_BEND 0x4u

/* Class of the joints (HSD_JObjInfo, 0x54 bytes): the object class, then the joint's own functions. Only release_child
 * is called by this unit: the parameters of the others are those of the library's names [hypothesis]. */
typedef struct HSD_JObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, make_mtx, (PTR(HSD_JObj) jobj));
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint, PTR(HSD_JObj) parent));
    GC_FUNCTION_POINTER(void, make_pmtx, (PTR(HSD_JObj) jobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx));
    GC_FUNCTION_POINTER(void, disp, (PTR(HSD_JObj) jobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx, u32 trsp_mask,
                                     u32 rendermode));
    GC_FUNCTION_POINTER(void, release_child, (PTR(HSD_JObj) jobj));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_JObjInfo;

/* Functions of the unit called before their definition. */
void HSD_JObjUnref(PTR(HSD_JObj) jobj);
void HSD_JObjSetMtxDirtySub(PTR(HSD_JObj) jobj);

#endif /* HSD_JOBJ_H */
