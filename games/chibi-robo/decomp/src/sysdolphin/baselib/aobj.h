/* HSD animation objects (sysdolphin, aobj.c): types of the unit, shared by aobj.c and its clang companion
 * aobj_exports.cpp.
 *
 * Names from cbr_decomp's aobj.h, object.h, list.h, cobj.h, lobj.h, wobj.h, robj.h, dobj.h, mobj.h, tobj.h, pobj.h,
 * jobj.h and fog.h (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and
 * doldecomp/melee's sysdolphin (names only, project rules). Layouts read in this game's code (both versions): the
 * offsets the unit uses are checked by static asserts in aobj_exports.cpp; the objects of other units are described
 * only up to the fields this unit reads, the rest kept as named blocks it never touches. */
#ifndef HSD_AOBJ_H
#define HSD_AOBJ_H

#include "decomp/gcsrc.h"

struct HSD_ClassInfo;

/* Header of every HSD class object: its class. */
typedef struct HSD_Class {
    PTR(struct HSD_ClassInfo) class_info;
} HSD_Class;

/* Header of the reference-counted HSD objects. HSD_OBJ_NOREF: a count that is not counted (never released). */
typedef struct HSD_Obj {
    HSD_Class parent;
    BE(u16) ref_count;
    BE(u16) ref_count_individual;
} HSD_Obj;
enum { HSD_OBJ_NOREF = 0xFFFF };

/* A singly linked list cell holding one pointer. */
typedef struct HSD_SList {
    PTR(struct HSD_SList) next;
    PTR(void) data;
} HSD_SList;

/* Allocation record of a pool of same-sized objects (objalloc.c): only its address is used here. */
typedef struct HSD_ObjAllocData {
    BE(u32) fields_not_used_here[7];
} HSD_ObjAllocData;

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_FObj HSD_FObj;
typedef struct HSD_FObjDesc HSD_FObjDesc;
typedef struct HSD_Joint HSD_Joint;
typedef struct HSD_IDTable HSD_IDTable;
typedef struct HSD_ObjData HSD_ObjData;

/* Flags of an animation (HSD_AObj.flags). */
enum {
    AOBJ_REWINDED = 1 << 26,   /* the last step went past the end and looped back */
    AOBJ_FIRST_PLAY = 1 << 27, /* the next step plays the current frame without advancing */
    AOBJ_NO_UPDATE = 1 << 28,  /* the curves are stepped without calling the object's update function */
    AOBJ_LOOP = 1 << 29,       /* loops back to the rewind frame at the end */
    AOBJ_NO_ANIM = 1 << 30     /* stopped: never stepped again until requested */
};

/* An animation: its playing state and its curves, one per animated property of `hsd_obj`. */
typedef struct HSD_AObj {
    BE(u32) flags;
    BE(f32) curr_frame;
    BE(f32) rewind_frame;
    BE(f32) end_frame;
    BE(f32) framerate;
    PTR(HSD_FObj) fobj;   /* first curve */
    PTR(HSD_Obj) hsd_obj; /* object the animation drives (a joint), referenced */
} HSD_AObj;

/* Description of an animation in the game's files. The object it drives is given by the address of its joint
 * description, which is also that joint's key in the ID table. */
typedef struct HSD_AObjDesc {
    BE(u32) flags;
    BE(f32) end_frame;
    PTR(HSD_FObjDesc) fobjdesc;
    union {
        BE(u32) id;
        PTR(HSD_Joint) joint;
    } obj;
} HSD_AObjDesc;

/* The kinds of HSD objects (HSD_Type), and their bits in a mask of kinds (1 << (kind - 1)). */
typedef enum HSD_Type {
    AOBJ_TYPE = 1,
    COBJ_TYPE = 2,
    DOBJ_TYPE = 3,
    FOBJ_TYPE = 4,
    FOG_TYPE = 5,
    JOBJ_TYPE = 6,
    LOBJ_TYPE = 7,
    MOBJ_TYPE = 8,
    POBJ_TYPE = 9,
    ROBJ_TYPE = 10,
    TOBJ_TYPE = 11,
    WOBJ_TYPE = 12
} HSD_Type;

typedef enum HSD_TypeMask {
    COBJ_MASK = 1 << (COBJ_TYPE - 1),
    DOBJ_MASK = 1 << (DOBJ_TYPE - 1),
    FOG_MASK = 1 << (FOG_TYPE - 1),
    JOBJ_MASK = 1 << (JOBJ_TYPE - 1),
    LOBJ_MASK = 1 << (LOBJ_TYPE - 1),
    MOBJ_MASK = 1 << (MOBJ_TYPE - 1),
    POBJ_MASK = 1 << (POBJ_TYPE - 1),
    ROBJ_MASK = 1 << (ROBJ_TYPE - 1),
    TOBJ_MASK = 1 << (TOBJ_TYPE - 1),
    WOBJ_MASK = 1 << (WOBJ_TYPE - 1)
} HSD_TypeMask;

/* How HSD_ForeachAnim calls its function on each animation: always with the animation (A), then the object (O), the
 * object's kind (T), and the extra argument as a float (F), a pointer (V) or a word (U). */
typedef enum AObj_Arg_Type {
    AOBJ_ARG_A,
    AOBJ_ARG_AF,
    AOBJ_ARG_AV,
    AOBJ_ARG_AU,
    AOBJ_ARG_AO,
    AOBJ_ARG_AOF,
    AOBJ_ARG_AOV,
    AOBJ_ARG_AOU,
    AOBJ_ARG_AOT,
    AOBJ_ARG_AOTF,
    AOBJ_ARG_AOTV,
    AOBJ_ARG_AOTU
} AObj_Arg_Type;
enum { AOBJ_ARG_COUNT = AOBJ_ARG_AOTU + 1 };

/* The extra argument of HSD_ForeachAnim's function. */
typedef union callbackArg {
    BE(f32) f;
    BE(u32) d;
    PTR(void) v;
} callbackArg;

/* --- the objects that hold animations (other units), up to the fields this unit reads ---------------------------- */

/* A list of constraints (robj.c). */
typedef struct HSD_RObj {
    PTR(struct HSD_RObj) next;
    BE(u32) flags;
    BE(u8) constraint_not_used_here[0x10];
    PTR(HSD_AObj) aobj;
} HSD_RObj;

/* A world position (wobj.c): a camera's eye or interest, a light's position or interest. */
typedef struct HSD_WObj {
    HSD_Obj parent;
    BE(u32) flags;
    BE(f32) pos[3];
    PTR(HSD_AObj) aobj;
    PTR(HSD_RObj) robj;
} HSD_WObj;

/* A camera (cobj.c). */
typedef struct HSD_CObj {
    HSD_Obj parent;
    BE(u32) flags;
    BE(f32) viewport[4];
    BE(u16) scissor[4];
    PTR(HSD_WObj) eyepos;
    PTR(HSD_WObj) interest;
    BE(u8) projection_and_view_not_used_here[0x58]; /* up vector, near, far, projection, view matrix */
    PTR(HSD_AObj) aobj;
} HSD_CObj;

/* A light (lobj.c), in a list. */
typedef struct HSD_LObj {
    HSD_Obj parent;
    BE(u16) flags;
    BE(u16) priority;
    PTR(struct HSD_LObj) next;
    BE(u8) colors_not_used_here[8];
    PTR(HSD_WObj) position;
    PTR(HSD_WObj) interest;
    BE(u8) parameters_not_used_here[0x28]; /* spot and attenuation parameters, shininess, view-space vector */
    PTR(HSD_AObj) aobj;
} HSD_LObj;

/* A texture of a material (tobj.c), in a list. */
typedef struct HSD_TObj {
    HSD_Obj parent;
    PTR(struct HSD_TObj) next;
    BE(u8) settings_not_used_here[0x58]; /* texture map, coordinates, transform, wrap, filter, image, palette */
    PTR(HSD_AObj) aobj;
} HSD_TObj;

/* A material (mobj.c). */
typedef struct HSD_MObj {
    HSD_Class parent;
    BE(u32) rendermode;
    PTR(HSD_TObj) tobj;
    PTR(void) mat;
    PTR(void) pe;
    PTR(HSD_AObj) aobj;
} HSD_MObj;

/* A polygon set (pobj.c), in a list. In this game it has an animation of its own after the union (the word at 0x18,
 * read here as the animation [hypothesis on its name: from its use only]). */
typedef struct HSD_PObj {
    HSD_Class parent;
    PTR(struct HSD_PObj) next;
    PTR(void) verts;
    BE(u16) flags;
    BE(u16) n_display;
    PTR(BE(u8)) display;
    PTR(void) u;
    PTR(HSD_AObj) aobj;
} HSD_PObj;

/* A display object (dobj.c), in a list: a material and its polygons. */
typedef struct HSD_DObj {
    HSD_Class parent;
    PTR(struct HSD_DObj) next;
    PTR(HSD_MObj) mobj;
    PTR(HSD_PObj) pobj;
    PTR(HSD_AObj) aobj;
} HSD_DObj;

/* A joint (jobj.c), in a tree. */
typedef struct HSD_JObj {
    HSD_Obj object;
    PTR(struct HSD_JObj) next;
    PTR(struct HSD_JObj) parent;
    PTR(struct HSD_JObj) child;
    BE(u32) flags;
    union {
        PTR(HSD_SList) ptcl;
        PTR(HSD_DObj) dobj; /* when neither JOBJ_PTCL nor JOBJ_SPLINE is set */
        PTR(void) spline;
    } u;
    BE(u8) transform_not_used_here[0x60]; /* rotation, scale, translation, matrices */
    PTR(HSD_AObj) aobj;
    PTR(HSD_RObj) robj;
} HSD_JObj;

/* Joint flags read here: the meaning of the union, and an instance (it shares its children with another joint). */
enum { JOBJ_PTCL = 1 << 5, JOBJ_INSTANCE = 1 << 12, JOBJ_SPLINE = 1 << 14 };

/* Fog (fog.c). */
typedef struct HSD_Fog {
    HSD_Obj parent;
    BE(u32) type;
    PTR(void) fog_adj;
    BE(f32) start;
    BE(f32) end;
    BE(u32) color;
    PTR(HSD_AObj) aobj;
} HSD_Fog;

/* --- functions given by the caller ---------------------------------------------------------------------------- */
/* The object's update function given to an animation step (guest code: only passed on to the curves here), and
 * HSD_ForeachAnim's function, called with one of the argument lists of AObj_Arg_Type. */
#if GC_ORIGINAL_COMPILER
typedef void (*HSD_ObjUpdateFunc)(void* object, u32 type, HSD_ObjData* value);
typedef void (*AObjCallbackA)(HSD_AObj* aobj);
typedef void (*AObjCallbackAF)(HSD_AObj* aobj, f32 value);
typedef void (*AObjCallbackAV)(HSD_AObj* aobj, void* value);
typedef void (*AObjCallbackAU)(HSD_AObj* aobj, u32 value);
typedef void (*AObjCallbackAO)(HSD_AObj* aobj, void* object);
typedef void (*AObjCallbackAOT)(HSD_AObj* aobj, void* object, HSD_Type type);
typedef void (*AObjCallbackAOF)(HSD_AObj* aobj, void* object, f32 value);
typedef void (*AObjCallbackAOV)(HSD_AObj* aobj, void* object, void* value);
typedef void (*AObjCallbackAOU)(HSD_AObj* aobj, void* object, u32 value);
typedef void (*AObjCallbackAOTF)(HSD_AObj* aobj, void* object, HSD_Type type, f32 value);
typedef void (*AObjCallbackAOTV)(HSD_AObj* aobj, void* object, HSD_Type type, void* value);
typedef void (*AObjCallbackAOTU)(HSD_AObj* aobj, void* object, HSD_Type type, u32 value);
typedef void (*AObjEndCallback)(void);
#else
/* A guest function whose address the source holds as a data pointer, called through the gateway with the signature
 * of the C cast that the source applies to it ((AObjCallbackAF)func). */
template <class F> struct aobj_guest_code;
template <class R, class... P> struct aobj_guest_code<R(P...)> {
    u32 address;
    explicit aobj_guest_code(gc::ptr<void> pointer) : address(gc::guest_address(pointer)) {}
    R operator()(P... args) const { return gc::abi::call_address<R, P...>(address, args...); }
};
typedef PTR(void) HSD_ObjUpdateFunc;
typedef aobj_guest_code<void(PTR(HSD_AObj))> AObjCallbackA;
typedef aobj_guest_code<void(PTR(HSD_AObj), f32)> AObjCallbackAF;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void))> AObjCallbackAV;
typedef aobj_guest_code<void(PTR(HSD_AObj), u32)> AObjCallbackAU;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void))> AObjCallbackAO;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), HSD_Type)> AObjCallbackAOT;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), f32)> AObjCallbackAOF;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), PTR(void))> AObjCallbackAOV;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), u32)> AObjCallbackAOU;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), HSD_Type, f32)> AObjCallbackAOTF;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), HSD_Type, PTR(void))> AObjCallbackAOTV;
typedef aobj_guest_code<void(PTR(HSD_AObj), PTR(void), HSD_Type, u32)> AObjCallbackAOTU;
typedef aobj_guest_code<void()> AObjEndCallback;
#endif

#endif /* HSD_AOBJ_H */
