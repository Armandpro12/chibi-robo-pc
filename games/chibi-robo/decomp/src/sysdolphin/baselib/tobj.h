/* HSD texture objects (sysdolphin, tobj.c): types of the unit, shared by tobj.c, its clang companion tobj_exports.cpp
 * and shadow.h.
 *
 * Names from cbr_decomp's tobj.h, tev.h, texp.h and class.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no
 * code or comment copied. The class and object records are class.c's and object.c's (object.h). Layouts read in this
 * game's code (both versions): offsets checked by static asserts in tobj_exports.cpp. The TEV description is texp.h's
 * record: texp.h cannot be included here, as it describes HSD_TObj for its own use, nor tev.h, whose description
 * starts its union with another member (the initial values below need the full settings). */
#ifndef HSD_TOBJ_H
#define HSD_TOBJ_H

#include "decomp/gcsrc.h"
#include "object.h"

/* Objects of other units, reached only through their functions or by address. */
typedef struct HSD_AObj HSD_AObj;
typedef struct HSD_TExp HSD_TExp;
typedef struct HSD_TObjDesc HSD_TObjDesc;

/* A 3x4 matrix, row after row, and a 3D vector: the records of mtx.h, which cannot be included here (its lobj.h
 * describes the object header too). */
typedef struct Mtx34 {
    BE(f32) rows[3][4];
} Mtx34;
typedef struct Vec3 {
    BE(f32) x;
    BE(f32) y;
    BE(f32) z;
} Vec3;

/* The rotation of a texture: an angle around each axis, then a fourth number, as in HSD_TObj [hypothesis on its
 * role]. */
typedef struct HSD_TObjRotation {
    Vec3 angles;
    BE(f32) fourth;
} HSD_TObjRotation;

/* An image (HSD_ImageDesc, 0x18 bytes): its size in pixels, and its format (GXTexFmt, written by shadow.c). */
typedef struct HSD_ImageDesc {
    PTR(void) image_ptr;
    BE(u16) width;
    BE(u16) height;
    BE(u32) format;
    BE(u32) fields_not_used_here[3]; /* mipmap settings [hypothesis] */
} HSD_ImageDesc;

/* Value given by an animation to an object's update function (HSD_ObjData: a float here). */
typedef struct HSD_ObjData {
    BE(f32) fv;
} HSD_ObjData;

/* A palette of a texture: only its size is used here. */
typedef struct HSD_Tlut {
    BE(u32) fields_not_used_here[4];
} HSD_Tlut;

/* The level-of-detail settings of a texture: the start only [hypothesis on the name of the record]. */
typedef struct HSD_TObjLod {
    BE(u32) field_not_used_here; /* minification filter [hypothesis] */
    BE(f32) bias;
} HSD_TObjLod;

/* The TEV settings of a texture (0x20 bytes): the colours its animations change, a constant and two registers
 * [hypothesis on the roles]. */
typedef struct HSD_TObjTevColor {
    BE(u8) r;
    BE(u8) g;
    BE(u8) b;
    BE(u8) a;
} HSD_TObjTevColor;
typedef struct HSD_TObjTev {
    BE(u32) fields_not_used_here[4];
    HSD_TObjTevColor konst;
    HSD_TObjTevColor reg0;
    HSD_TObjTevColor reg1;
    BE(u32) active; /* TOBJ_TEV_ACTIVE_* and other bits */
} HSD_TObjTev;

/* HSD_TObjTev.active: the settings are used if one of these two bits is set, one for the colour and one for the alpha
 * [hypothesis on the roles]. */
enum { TOBJ_TEV_ACTIVE_MASK = 0xC0000000 };

/* A texture of a material (HSD_TObj, 0xAC bytes), one link of the material's list. */
typedef struct HSD_TObj {
    HSD_Obj parent;
    PTR(struct HSD_TObj) next; /* next texture of the same material */
    BE(s32) id;                /* GX texture map, TOBJ_TEXMAP_NULL if none */
    BE(u32) src;               /* source of the texture coordinates (GXTexGenSrc) */
    BE(u32) mtxid;             /* GX texture matrix */
    BE(f32) rotate[4];
    BE(f32) scale[3];
    BE(f32) translate[3];
    BE(u32) wrap_s;
    BE(u32) wrap_t;
    BE(u8) repeat_s;
    BE(u8) repeat_t;
    BE(u16) anim_id;           /* TOBJ_NO_ANIM_ID in a new texture [hypothesis on the name] */
    BE(u32) flags;             /* coordinate source in the low four bits, then the TEX_* flags below */
    BE(f32) blending;
    BE(u32) mag_filt;
    PTR(HSD_ImageDesc) imagedesc;
    PTR(HSD_Tlut) tlut;        /* its own palette */
    PTR(void) lod;
    PTR(HSD_AObj) aobj;
    PTR(void) imagetbl;        /* images of its animation [hypothesis] */
    PTR(PTR(HSD_Tlut)) tluttbl; /* palettes of its animation, up to a null pointer */
    BE(u8) tlut_index;           /* the palette to use among them */
    BE(u8) bytes_not_used_here[3];
    Mtx34 mtx;                 /* texture matrix (MakeTextureMtx) */
    BE(u32) coord;             /* GX texture coordinate */
    PTR(HSD_TObjTev) tev;
} HSD_TObj;

/* Texture coordinate sources (flags & TOBJ_COORD_MASK), and flags. */
enum {
    TOBJ_COORD_MASK = 0xF,
    TEX_COORD_UV = 0, /* the texture's own source */
    TEX_COORD_REFLECTION = 1,
    TEX_COORD_HILIGHT = 2,
    TEX_COORD_SHADOW = 3,
    TEX_COORD_TOON = 4,
    TEX_LIGHTMAP_SHADOW = 0x100, /* first texture of the material's shadows [hypothesis on the name] */
    TEX_BUMP = 0x1000000
};
/* HSD_TObj.flags: the kinds of light the texture applies to, the TEX_LIGHTMAP_* flags of mobj.h and the shadows'. */
enum { TEX_LIGHTMAP_MASK = 0x1F0 };
/* HSD_TObj.flags: how the colour of the texture is mixed with the colour so far, then the same for the alpha (named
 * after what TObjMakeTExp does for each one [hypothesis on the names]). */
enum {
    TEX_COLOR_OP_MASK = 0xF0000,
    TEX_COLOR_NONE = 0,
    TEX_COLOR_MIX_BY_ALPHA = 0x10000, /* from the colour so far to the texture's, by the texture's alpha */
    TEX_COLOR_MIX_BY_COLOR = 0x20000, /* the same, by the texture's colour */
    TEX_COLOR_BLEND = 0x30000,        /* the same, by HSD_TObj.blending */
    TEX_COLOR_MODULATE = 0x40000,
    TEX_COLOR_REPLACE = 0x50000,
    TEX_COLOR_PASS = 0x60000,         /* the texture's colour is not used */
    TEX_COLOR_ADD = 0x70000,
    TEX_COLOR_SUB = 0x80000
};
enum {
    TEX_ALPHA_OP_MASK = 0xF00000,
    TEX_ALPHA_NONE = 0,
    TEX_ALPHA_MIX_BY_ALPHA = 0x100000,
    TEX_ALPHA_BLEND = 0x200000,
    TEX_ALPHA_MODULATE = 0x300000,
    TEX_ALPHA_REPLACE = 0x400000,
    TEX_ALPHA_PASS = 0x500000,
    TEX_ALPHA_ADD = 0x600000,
    TEX_ALPHA_SUB = 0x700000
};
#define TEX_MTX_DIRTY 0x80000000 /* the texture matrix has to be computed again [hypothesis on the name] */
enum { TOBJ_TEXMAP_NULL = 0xFF, TOBJ_NO_ANIM_ID = 0xFFFF };

/* Which animations the ...ByFlags functions act on: the textures' (mobj.h). */
enum { TOBJ_ANIM = 0x10 };

/* The animated properties of a texture (`type` of the update function), named after the fields they change [hypothesis
 * on the names]. */
enum {
    HSD_A_T_IMAGE = 1,
    HSD_A_T_TRANSLATE_S = 2,
    HSD_A_T_TRANSLATE_T = 3,
    HSD_A_T_SCALE_S = 4,
    HSD_A_T_SCALE_T = 5,
    HSD_A_T_ROTATE_X = 6,
    HSD_A_T_ROTATE_Y = 7,
    HSD_A_T_ROTATE_Z = 8,
    HSD_A_T_BLENDING = 9,
    HSD_A_T_PALETTE = 10,
    HSD_A_T_LOD_BIAS = 11,
    HSD_A_T_KONST_R = 12,
    HSD_A_T_KONST_G = 13,
    HSD_A_T_KONST_B = 14,
    HSD_A_T_KONST_A = 15,
    HSD_A_T_REG0_R = 16,
    HSD_A_T_REG0_G = 17,
    HSD_A_T_REG0_B = 18,
    HSD_A_T_REG0_A = 19,
    HSD_A_T_REG1_R = 20,
    HSD_A_T_REG1_G = 21,
    HSD_A_T_REG1_B = 22,
    HSD_A_T_REG1_A = 23,
    HSD_A_T_BLENDING_AGAIN = 24 /* the same field as HSD_A_T_BLENDING */
};

/* Class of the textures (HSD_TObjInfo, 0x4C bytes): the object class, then the texture's functions; `update` (the
 * animation update function) is this game's addition, as in HSD_LObjInfo and HSD_MObjInfo. */
typedef struct HSD_TObjInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(void, make_mtx, (PTR(HSD_TObj) tobj));
    GC_FUNCTION_POINTER(s32, load, (PTR(HSD_TObj) tobj, PTR(HSD_TObjDesc) desc));
    GC_FUNCTION_POINTER(void, make_texp, (PTR(HSD_TObj) tobj, u32 lightmap, u32 done, PTR(HSD_TExp)* colour,
                                          PTR(HSD_TExp)* alpha, PTR(PTR(HSD_TExp)) list));
    GC_FUNCTION_POINTER(void, update, (PTR(void) object, s32 type, PTR(HSD_ObjData) value));
} HSD_TObjInfo;

/* Settings of one TEV stage as the state library sets them (HSD_TevConf). */
typedef struct HSD_TevConf {
    BE(s32) clr_op;
    BE(s32) clr_a;
    BE(s32) clr_b;
    BE(s32) clr_c;
    BE(s32) clr_d;
    BE(s32) clr_scale;
    BE(s32) clr_bias;
    BE(u8) clr_clamp;
    BE(s32) clr_out_reg;
    BE(s32) alpha_op;
    BE(s32) alpha_a;
    BE(s32) alpha_b;
    BE(s32) alpha_c;
    BE(s32) alpha_d;
    BE(s32) alpha_scale;
    BE(s32) alpha_bias;
    BE(u8) alpha_clamp;
    BE(s32) alpha_out_reg;
    BE(s32) mode;
    BE(s32) ras_swap;
    BE(s32) tex_swap;
    BE(s32) kcsel;
    BE(s32) kasel;
} HSD_TevConf;

/* A TEV stage description (HSD_TevDesc, 0x74 bytes). */
typedef struct HSD_TevDesc {
    PTR(struct HSD_TevDesc) next;
    BE(u32) flags;
    BE(u32) stage;
    BE(u32) coord;
    BE(u32) map;
    BE(u32) color;
    HSD_TevConf tevconf;
} HSD_TevDesc;

/* Inputs and value types of a TEV expression (HSD_TEInput, HSD_TEType of texp.h, which cannot be included here). */
enum { HSD_TE_RGB = 1, HSD_TE_A = 5, HSD_TE_X = 6, HSD_TE_0 = 7 };
enum { HSD_TE_F32 = 3 };

/* The texture as an input of a TEV expression: a marker pointer value, never dereferenced; and no expression. */
#if GC_ORIGINAL_COMPILER
#define HSD_TEXP_ZERO ((HSD_TExp*)0)
#define HSD_TEXP_TEX ((HSD_TExp*)-1)
#else
#define HSD_TEXP_ZERO (::gc::ptr<HSD_TExp>(nullptr))
#define HSD_TEXP_TEX (::gc::marker_ptr<HSD_TExp>(-1))
#endif

/* GX value (Dolphin SDK GXEnum.h names): coordinates that mirror the image at each repetition (wrap_s, wrap_t). */
enum { GX_MIRROR = 2 };

/* The same: the TEV stages. */
enum { GX_TEV_ADD = 0, GX_TEV_SUB = 1 };
enum { GX_CC_CPREV = 0, GX_CC_TEXC = 8, GX_CC_RASC = 10, GX_CC_ZERO = 15 };
enum { GX_CA_APREV = 0, GX_CA_ZERO = 7 };
enum { GX_TB_ZERO = 0, GX_CS_SCALE_1 = 0, GX_TEVPREV = 0, GX_TC_LINEAR = 0, GX_TEV_SWAP0 = 0 };
enum { GX_TEV_KCSEL_1 = 0, GX_TEV_KASEL_1 = 0 };
enum { GX_FALSE = 0, GX_TRUE = 1 };
enum { GX_COLOR0A0 = 4, GX_COLOR_NULL = 0xFF, GX_TEXCOORD_NULL = 0xFF, GX_TEXMAP_NULL = 0xFF };

/* The same: texture coordinate generation (coordinates, functions, sources, matrices). */
enum {
    GX_TEXCOORD0 = 0,
    GX_TEXCOORD1 = 1,
    GX_TEXCOORD2 = 2,
    GX_TEXCOORD3 = 3,
    GX_TEXCOORD4 = 4,
    GX_TEXCOORD5 = 5,
    GX_TEXCOORD6 = 6,
    GX_TEXCOORD7 = 7,
    GX_MAX_TEXCOORD = 8
};
enum {
    GX_TG_MTX3x4 = 0,
    GX_TG_MTX2x4 = 1,
    GX_TG_BUMP0 = 2,
    GX_TG_BUMP1 = 3,
    GX_TG_BUMP2 = 4,
    GX_TG_BUMP3 = 5,
    GX_TG_BUMP4 = 6,
    GX_TG_BUMP5 = 7,
    GX_TG_BUMP6 = 8,
    GX_TG_BUMP7 = 9,
    GX_TG_SRTG = 10
};
enum {
    GX_TG_POS = 0,
    GX_TG_NRM = 1,
    GX_TG_TEXCOORD0 = 12,
    GX_TG_TEXCOORD1 = 13,
    GX_TG_TEXCOORD2 = 14,
    GX_TG_TEXCOORD3 = 15,
    GX_TG_TEXCOORD4 = 16,
    GX_TG_TEXCOORD5 = 17,
    GX_TG_TEXCOORD6 = 18
};
enum { GX_PNMTX0 = 0, GX_TEXMTX0 = 30, GX_TEXMTX9 = 57, GX_IDENTITY = 60, GX_PTIDENTITY = 125 };
enum {
    GX_PTTEXMTX0 = 64,
    GX_PTTEXMTX1 = 67,
    GX_PTTEXMTX2 = 70,
    GX_PTTEXMTX3 = 73,
    GX_PTTEXMTX4 = 76,
    GX_PTTEXMTX5 = 79,
    GX_PTTEXMTX6 = 82,
    GX_PTTEXMTX7 = 85
};
enum {
    GX_TEXMAP0 = 0,
    GX_TEXMAP1 = 1,
    GX_TEXMAP2 = 2,
    GX_TEXMAP3 = 3,
    GX_TEXMAP4 = 4,
    GX_TEXMAP5 = 5,
    GX_TEXMAP6 = 6,
    GX_TEXMAP7 = 7,
    GX_MAX_TEXMAP = 8
};

/* The GX lights a bump texture can follow (the ambient light is not one). */
enum { BUMP_LIGHT_COUNT = 8 };

#endif /* HSD_TOBJ_H */
