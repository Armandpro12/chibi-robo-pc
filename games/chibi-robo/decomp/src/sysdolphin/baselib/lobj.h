/* HSD light objects (sysdolphin, lobj.c): types of the unit, shared by lobj.c and its clang companion lobj_exports.cpp.
 *
 * Names from cbr_decomp's lobj.h, cobj.h, object.h and class.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no code or comment
 * copied. Layouts read in this game's code (both versions): offsets checked by static asserts in lobj_exports.cpp. */
#ifndef HSD_LOBJ_H
#define HSD_LOBJ_H

#include "decomp/gcsrc.h"

/* A 3D vector or point. */
typedef struct Vec3 {
    BE(f32) x;
    BE(f32) y;
    BE(f32) z;
} Vec3;

/* A 3x4 matrix of the matrix library, passed as a pointer to its first row. */
typedef BE(f32) (*MtxPtr)[4];

/* GXColor of the GX library: four 8-bit components, red first. */
typedef struct GXColor {
    BE(u8) r;
    BE(u8) g;
    BE(u8) b;
    BE(u8) a;
} GXColor;

/* GXLightObj of the GX library: the light's hardware settings, private to the library (0x40 bytes, never read here). */
typedef struct GXLightObj {
    BE(u32) words[16];
} GXLightObj;

struct HSD_Class;
struct HSD_ClassInfo;

/* Run-time class description of the HSD objects: its header, then the class's functions, one pointer each (the
 * original's layout; only the fields this unit reads or writes are named by use). */
typedef struct HSD_ClassInfoHead {
    GC_FUNCTION_POINTER(void, info_init, (void));
    BE(u32) flags;
    PTR(char) library_name;
    PTR(char) class_name;
    BE(s16) obj_size;
    BE(s16) info_size;
    PTR(struct HSD_ClassInfo) parent;
    PTR(struct HSD_ClassInfo) next;
    PTR(struct HSD_ClassInfo) child;
    BE(u32) nb_exist;
    BE(u32) nb_peak;
} HSD_ClassInfoHead;

typedef struct HSD_ClassInfo {
    HSD_ClassInfoHead head;
    GC_FUNCTION_POINTER(PTR(struct HSD_Class), alloc, (PTR(struct HSD_ClassInfo) info));
    GC_FUNCTION_POINTER(s32, init, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, release, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, destroy, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, amnesia, (PTR(struct HSD_ClassInfo) info));
} HSD_ClassInfo;

/* Header of every HSD class object: its class. */
typedef struct HSD_Class {
    PTR(HSD_ClassInfo) class_info;
} HSD_Class;

/* Header of the reference-counted HSD objects. HSD_OBJ_NOREF: a count that is not counted (never released). */
typedef struct HSD_Obj {
    HSD_Class parent;
    BE(u16) ref_count;
    BE(u16) ref_count_individual;
} HSD_Obj;
enum { HSD_OBJ_NOREF = 0xFFFF };

/* Opaque objects of other units, reached only through their functions. */
typedef struct HSD_WObj HSD_WObj;
typedef struct HSD_WObjDesc HSD_WObjDesc;
typedef struct HSD_WObjAnim HSD_WObjAnim;
typedef struct HSD_AObj HSD_AObj;
typedef struct HSD_AObjDesc HSD_AObjDesc;

/* Value given by an animation to an object's update function (HSD_ObjData: a float here). */
typedef struct HSD_ObjData {
    BE(f32) fv;
} HSD_ObjData;

/* Point light parameters (cutoff and its function, reference brightness and distance and their function). The spot
 * light uses the same fields. */
typedef struct HSD_LightPoint {
    BE(f32) cutoff;
    BE(s32) point_func;
    BE(f32) ref_br;
    BE(f32) ref_dist;
    BE(s32) dist_func;
} HSD_LightPoint;

/* Raw attenuation coefficients, in the order of GXInitLightAttn's parameters: three of the angle attenuation
 * (constant, linear, quadratic terms), then three of the distance attenuation. */
typedef struct HSD_LightAttn {
    BE(f32) angle_attn_constant;
    BE(f32) angle_attn_linear;
    BE(f32) angle_attn_quadratic;
    BE(f32) dist_attn_constant;
    BE(f32) dist_attn_linear;
    BE(f32) dist_attn_quadratic;
} HSD_LightAttn;

/* A light (HSD_LObj, 0xD4 bytes). */
typedef struct HSD_LObj {
    HSD_Obj parent;
    BE(u16) flags;             /* type in the low two bits, then the LOBJ_* flags below */
    BE(u16) priority;          /* order in the current light list: the low byte is compared */
    PTR(struct HSD_LObj) next; /* next light of the same description list */
    GXColor color;
    GXColor hw_color;          /* colour last given to the GX light object */
    PTR(HSD_WObj) position;
    PTR(HSD_WObj) interest;
    union {
        HSD_LightPoint point;
        HSD_LightAttn attn;
    } u;
    BE(f32) shininess;         /* last given to the specular light object */
    Vec3 lvec;                 /* specular: light position or direction in view space */
    PTR(HSD_AObj) aobj;
    BE(s32) id;                /* GX light (one bit, GX_LIGHT0 to GX_LIGHT7, or the ambient value) */
    GXLightObj lightobj;
    BE(s32) spec_id;           /* GX light of the specular part, 0 if none */
    GXLightObj spec_lightobj;
} HSD_LObj;

/* Light types (flags & LOBJ_TYPE_MASK) and flags. */
enum {
    LOBJ_AMBIENT = 0,
    LOBJ_INFINITE = 1,
    LOBJ_POINT = 2,
    LOBJ_SPOT = 3,
    LOBJ_TYPE_MASK = 3,
    LOBJ_DIFFUSE = 0x4,
    LOBJ_SPECULAR = 0x8,
    LOBJ_ALPHA = 0x10,
    LOBJ_HIDDEN = 0x20,
    LOBJ_RAW_PARAM = 0x40,
    LOBJ_DIFF_DIRTY = 0x80,
    LOBJ_SPEC_DIRTY = 0x100
};

/* Class of the lights (HSD_LObjInfo): the object class, then the description loader and the animation update
 * function (this game's addition after `load`). */
typedef struct HSD_LObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_LObj) lobj, PTR(struct HSD_LightDesc) desc));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_LObjInfo;

/* Point light parameters of a description: reference brightness and distance, and their function. */
typedef struct HSD_LightPointDesc {
    BE(f32) ref_br;
    BE(f32) ref_dist;
    BE(s32) dist_func;
} HSD_LightPointDesc;

/* A light description of the game's files (HSD_LightDesc). */
typedef struct HSD_LightDesc {
    PTR(char) class_name;
    PTR(struct HSD_LightDesc) next;
    BE(u16) flags;
    BE(u16) attnflags;
    GXColor color;
    PTR(HSD_WObjDesc) position;
    PTR(HSD_WObjDesc) interest;
    union {
        PTR(struct HSD_LightPointDesc) point;
        PTR(HSD_LightPoint) spot; /* a spot light's parameters have the light's own layout */
        PTR(HSD_LightAttn) attn;
    } u;
} HSD_LightDesc;
enum { LOBJ_LIGHT_ATTN = 1 };

/* An animation description of a light (HSD_LightAnim). */
typedef struct HSD_LightAnim {
    PTR(struct HSD_LightAnim) next;
    PTR(HSD_AObjDesc) aobjdesc;
    PTR(HSD_WObjAnim) position_anim;
    PTR(HSD_WObjAnim) interest_anim;
} HSD_LightAnim;

/* A node of a singly linked list of the HSD library (HSD_SList). */
typedef struct HSD_SList {
    PTR(struct HSD_SList) next;
    PTR(void) data;
} HSD_SList;

/* The part of a camera (HSD_CObj of cobj.c) this unit reads: the view matrix. */
typedef struct HSD_CObj {
    HSD_Obj parent;
    BE(u32) flags;
    BE(f32) viewport[4];
    BE(u16) scissor[4];
    PTR(HSD_WObj) eyepos;
    PTR(HSD_WObj) interest;
    Vec3 up;
    BE(f32) near_plane;
    BE(f32) far_plane;
    BE(f32) projection_param[4];
    BE(u8) projection_type;
    BE(f32) view_mtx[3][4];
} HSD_CObj;

/* GX light identifiers: one bit per light, then the ambient light. */
enum {
    GX_LIGHT0 = 0x1,
    GX_LIGHT1 = 0x2,
    GX_LIGHT2 = 0x4,
    GX_LIGHT3 = 0x8,
    GX_LIGHT4 = 0x10,
    GX_LIGHT5 = 0x20,
    GX_LIGHT6 = 0x40,
    GX_LIGHT7 = 0x80,
    GX_LIGHT_AMBIENT = 0x100,
    GX_LIGHT_NULL = 0
};
/* Slots of the active light table: eight GX lights, then the ambient light. */
enum { GX_MAX_LIGHT = 9 };

/* Animation tracks of a light (type given to the update function). */
enum {
    HSD_A_L_LITC_R = 9,
    HSD_A_L_LITC_G = 10,
    HSD_A_L_LITC_B = 11,
    HSD_A_L_VIS = 12,
    HSD_A_L_A0 = 13,
    HSD_A_L_A1 = 14,
    HSD_A_L_A2 = 15,
    HSD_A_L_K0 = 16,
    HSD_A_L_K1 = 17,
    HSD_A_L_K2 = 18,
    HSD_A_L_CUTOFF = 19,
    HSD_A_L_REFDIST = 20,
    HSD_A_L_REFBRIGHT = 21,
    HSD_A_L_LITC_A = 22
};

/* Functions of the unit called before their definition. */
s32 HSD_LightID2Index(s32 id);
s32 HSD_Index2LightID(u32 index);
PTR(HSD_WObj) HSD_LObjGetPositionWObj(PTR(HSD_LObj) lobj);
PTR(HSD_WObj) HSD_LObjGetInterestWObj(PTR(HSD_LObj) lobj);
s32 HSD_LObjGetPosition(PTR(HSD_LObj) lobj, PTR(Vec3) position);
s32 HSD_LObjGetInterest(PTR(HSD_LObj) lobj, PTR(Vec3) interest);
void LObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value);
s32 LObjLoad(PTR(HSD_LObj) lobj, PTR(HSD_LightDesc) desc);
void LObjRelease(PTR(HSD_Class) object);
void LObjAmnesia(PTR(HSD_ClassInfo) info);

#endif /* HSD_LOBJ_H */
