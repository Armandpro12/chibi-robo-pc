/* HSD material objects (sysdolphin, mobj.c): types of the unit, shared by mobj.c and its clang companion
 * mobj_exports.cpp.
 *
 * Names from cbr_decomp's mobj.h, tobj.h, texp.h and class.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no
 * code or comment copied. Layouts read in this game's code (both versions): offsets checked by static asserts in
 * mobj_exports.cpp. */
#ifndef HSD_MOBJ_H
#define HSD_MOBJ_H

#include "decomp/gcsrc.h"

/* GXColor of the GX library: four 8-bit components, red first. */
typedef struct GXColor {
    BE(u8) r;
    BE(u8) g;
    BE(u8) b;
    BE(u8) a;
} GXColor;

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

/* Header of the reference-counted HSD objects. */
typedef struct HSD_Obj {
    HSD_Class parent;
    BE(u16) ref_count;
    BE(u16) ref_count_individual;
} HSD_Obj;

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_AObj HSD_AObj;
typedef struct HSD_AObjDesc HSD_AObjDesc;
typedef struct HSD_TexAnim HSD_TexAnim;
typedef struct HSD_RenderAnim HSD_RenderAnim;
typedef struct HSD_ImageDesc HSD_ImageDesc;
typedef struct HSD_TObjDesc HSD_TObjDesc;
typedef struct HSD_TExpTevDesc HSD_TExpTevDesc;
typedef struct HSD_TExp HSD_TExp;

/* Description of a texture (0x5C bytes; field names from doldecomp/melee, names only [hypothesis]: this unit only gives
 * the toon texture's description to HSD_TObjLoadDesc). */
struct HSD_TObjDesc {
    PTR(char) class_name;
    PTR(HSD_TObjDesc) next;
    BE(u32) id;  /* texture map */
    BE(u32) src; /* source of the texture coordinates (GXTexGenSrc) */
    BE(f32) rotate[3];
    BE(f32) scale[3];
    BE(f32) translate[3];
    BE(u32) wrap_s;
    BE(u32) wrap_t;
    BE(u8) repeat_s;
    BE(u8) repeat_t;
    BE(u32) blend_flags;
    BE(f32) blending;
    BE(u32) mag_filter;
    PTR(HSD_ImageDesc) imagedesc;
    PTR(void) tlutdesc;
    PTR(void) lod;
    PTR(void) tev;
};

/* Value given by an animation to an object's update function (HSD_ObjData: a float here). */
typedef struct HSD_ObjData {
    BE(f32) fv;
} HSD_ObjData;

/* A texture of a material (HSD_TObj of tobj.c, 0x5C bytes at least): the fields this unit reads or writes, the others
 * named as in cbr_decomp's tobj.h. */
typedef struct HSD_TObj {
    HSD_Obj parent;
    PTR(struct HSD_TObj) next; /* next texture of the same material */
    BE(s32) id;                /* GX texture map, TOBJ_TEXMAP_NULL if none */
    BE(u32) src;
    BE(u32) mtxid;
    BE(f32) rotate[4];
    BE(f32) scale[3];
    BE(f32) translate[3];
    BE(u32) wrap_s;
    BE(u32) wrap_t;
    BE(u8) repeat_s;
    BE(u8) repeat_t;
    BE(u32) flags;             /* coordinate source in the low four bits, then the TEX_LIGHTMAP_* flags below */
    BE(f32) blending;
    BE(u32) mag_filt;
    PTR(HSD_ImageDesc) imagedesc;
} HSD_TObj;

/* Texture coordinate source of a toon texture (flags & TOBJ_COORD_MASK), the lightmap flags, and "no texture map". */
enum {
    TOBJ_COORD_MASK = 0xF,
    TEX_COORD_TOON = 4,
    TEX_LIGHTMAP_DIFFUSE = 0x10,
    TEX_LIGHTMAP_SPECULAR = 0x20,
    TEX_LIGHTMAP_AMBIENT = 0x40,
    TEX_LIGHTMAP_EXT = 0x80,
    TOBJ_TEXMAP_NULL = 0xFF
};

/* Class of the textures (HSD_TObjInfo of tobj.c): the object class, two functions this unit does not call, then the
 * function that adds the texture's stages to a material's TEV expression. */
typedef struct HSD_TObjInfo {
    HSD_ClassInfo parent;
    BE(u32) functions_not_used_here[2];
    GC_FUNCTION_POINTER(void, make_texp, (PTR(HSD_TObj) tobj, u32 lightmap, u32 done, PTR(HSD_TExp)* colour,
                                          PTR(HSD_TExp)* alpha, PTR(PTR(HSD_TExp)) list));
} HSD_TObjInfo;

/* Colours of a material (HSD_Material, 0x14 bytes). */
typedef struct HSD_Material {
    GXColor ambient;
    GXColor diffuse;
    GXColor specular;
    BE(f32) alpha;
    BE(f32) shininess;
} HSD_Material;

/* Pixel engine settings of a material (HSD_PEDesc, 0xC bytes): blending, alpha and depth tests. */
typedef struct HSD_PEDesc {
    BE(u8) flags;
    BE(u8) ref0;
    BE(u8) ref1;
    BE(u8) dst_alpha;
    BE(u8) type;
    BE(u8) src_factor;
    BE(u8) dst_factor;
    BE(u8) logic_op;
    BE(u8) z_comp;
    BE(u8) alpha_comp0;
    BE(u8) alpha_op;
    BE(u8) alpha_comp1;
} HSD_PEDesc;

/* A material (HSD_MObj, 0x20 bytes). */
typedef struct HSD_MObj {
    HSD_Class parent;
    BE(u32) rendermode;           /* the RENDER_* flags below */
    PTR(HSD_TObj) tobj;           /* first texture */
    PTR(HSD_Material) mat;
    PTR(HSD_PEDesc) pe;           /* null: the pixel engine settings of the render mode */
    PTR(HSD_AObj) aobj;
    PTR(HSD_TExpTevDesc) tevdesc; /* TEV stages compiled from texp */
    PTR(HSD_TExp) texp;           /* the material's TEV expressions */
} HSD_MObj;

/* Render mode flags of a material (cbr_decomp's mobj.h). */
enum {
    RENDER_DIFFUSE_BITS = 3,
    RENDER_DIFFUSE_MAT = 1,
    RENDER_DIFFUSE_VTX = 2,
    RENDER_DIFFUSE = 0x4,
    RENDER_SPECULAR = 0x8,
    RENDER_TOON = 0x1000,
    RENDER_ALPHA_SHIFT = 13,
    RENDER_ALPHA_BITS = 0x6000,
    RENDER_ALPHA_MAT = 0x2000,
    RENDER_ALPHA_VTX = 0x4000,
    RENDER_SHADOW = 0x4000000
};

/* A material description of the game's files (HSD_MObjDesc). */
typedef struct HSD_MObjDesc {
    PTR(char) class_name;
    BE(u32) rendermode;
    PTR(HSD_TObjDesc) texdesc;
    PTR(HSD_Material) mat;
    PTR(void) renderdesc;
    PTR(HSD_PEDesc) pedesc;
} HSD_MObjDesc;

/* An animation description of a material (HSD_MatAnim). */
typedef struct HSD_MatAnim {
    PTR(struct HSD_MatAnim) next;
    PTR(HSD_AObjDesc) aobjdesc;
    PTR(HSD_TexAnim) texanim;
    PTR(HSD_RenderAnim) renderanim;
} HSD_MatAnim;

/* Which animations HSD_MObjRemoveAnimByFlags and HSD_MObjReqAnimByFlags act on: the material's, its textures'. */
enum { MOBJ_ANIM = 0x4, TOBJ_ANIM = 0x10 };

/* Animation tracks of a material (type given to the update function). */
enum {
    HSD_A_M_AMBIENT_R = 1,
    HSD_A_M_AMBIENT_G = 2,
    HSD_A_M_AMBIENT_B = 3,
    HSD_A_M_DIFFUSE_R = 4,
    HSD_A_M_DIFFUSE_G = 5,
    HSD_A_M_DIFFUSE_B = 6,
    HSD_A_M_SPECULAR_R = 7,
    HSD_A_M_SPECULAR_G = 8,
    HSD_A_M_SPECULAR_B = 9,
    HSD_A_M_ALPHA = 10,
    HSD_A_M_PE_REF0 = 11,
    HSD_A_M_PE_REF1 = 12,
    HSD_A_M_PE_DSTALPHA = 13
};

/* Class of the materials (HSD_MObjInfo, 0x54 bytes): the object class, then the material's functions; `update` (the
 * animation update function) is this game's addition before `unset`. */
typedef struct HSD_MObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, setup, (PTR(HSD_MObj) mobj, u32 rendermode));
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_MObj) mobj, PTR(HSD_MObjDesc) desc));
    GC_FUNCTION_POINTER(PTR(HSD_TExp), make_texp, (PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj_top,
                                                   PTR(PTR(HSD_TExp)) list));
    GC_FUNCTION_POINTER(void, setup_tev, (PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj, u32 rendermode));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
    GC_FUNCTION_POINTER(void, unset, (PTR(HSD_MObj) mobj, u32 rendermode));
} HSD_MObjInfo;

/* Inputs and value types of a TEV expression (HSD_TEInput, HSD_TEType, HSD_TExpType of cbr_decomp's texp.h). */
enum {
    HSD_TE_RGB = 1,
    HSD_TE_A = 5,
    HSD_TE_X = 6,
    HSD_TE_0 = 7,
    HSD_TE_1 = 8
};
enum { HSD_TE_U8 = 0, HSD_TE_F32 = 3 };
enum { HSD_TE_TEV = 1, HSD_TE_ALL = 7 };

/* GX values (Dolphin SDK GXEnum.h names): colour channels, the TEV add operation and its options. */
enum { GX_COLOR0A0 = 4, GX_COLOR1A1 = 5 };
enum { GX_TEV_ADD = 0, GX_TB_ZERO = 0, GX_CS_SCALE_1 = 0, GX_ENABLE = 1 };

/* The texture and the rasterized colour as inputs of a TEV stage: marker pointer values, never dereferenced. */
#if GC_ORIGINAL_COMPILER
#define HSD_TEXP_ZERO ((HSD_TExp*)0)
#define HSD_TEXP_TEX ((HSD_TExp*)-1)
#define HSD_TEXP_RAS ((HSD_TExp*)-2)
#else
#define HSD_TEXP_ZERO (::gc::ptr<HSD_TExp>(nullptr))
#define HSD_TEXP_TEX (::gc::marker_ptr<HSD_TExp>(-1))
#define HSD_TEXP_RAS (::gc::marker_ptr<HSD_TExp>(-2))
#endif

/* Functions of the unit called before their definition. */
void MObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value);
s32 MObjLoad(PTR(HSD_MObj) mobj, PTR(HSD_MObjDesc) desc);
PTR(HSD_MObj) HSD_MObjAlloc(void);
PTR(HSD_Material) HSD_MaterialAlloc(void);
void HSD_MObjCompileTev(PTR(HSD_MObj) mobj);
PTR(HSD_TExp) MObjMakeTExp(PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj_top, PTR(PTR(HSD_TExp)) list);
void MObjSetupTev(PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj, u32 rendermode);
void HSD_MObjSetup(PTR(HSD_MObj) mobj, u32 rendermode);
void HSD_MObjUnset(PTR(HSD_MObj) mobj, u32 rendermode);
void MObjRelease(PTR(HSD_Class) object);
void MObjAmnesia(PTR(HSD_ClassInfo) info);

#endif /* HSD_MOBJ_H */
