/* HSD TEV expressions (sysdolphin, texp.c): the nodes from which the library compiles a material's TEV stages, shared
 * by texp.c and its clang companion texp_exports.cpp.
 *
 * Names, values and layout from cbr_decomp's texp.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0); doldecomp/melee's sysdolphin uses the same names (names only, see
 * the project rules). Offsets read in this game's code (both versions), checked by static asserts in
 * texp_exports.cpp. Differences from cbr_decomp's layout: the input and type of a constant take one byte each (the
 * reference count is the byte at 0x10) and the alpha settings of a stage have a sixth byte before the swaps, so that
 * kcsel is at 0x20 [hypothesis on the name a_range: Melee's sysdolphin has one there; names only].
 *
 * HSD_TExp is a union here (as in cbr_decomp); mobj.h declares it as an opaque struct and never includes this file. */
#ifndef HSD_TEXP_H
#define HSD_TEXP_H

#include "decomp/gcsrc.h"

typedef union HSD_TExp HSD_TExp;
typedef struct HSD_TObj HSD_TObj;

/* Kind of a node (HSD_TExpType); the input selections of a stage (HSD_TEInput); the type of a constant's value
 * (HSD_TEType). */
enum {
    HSD_TE_ZERO = 0,
    HSD_TE_TEV = 1,
    HSD_TE_TEX = 2,
    HSD_TE_RAS = 3,
    HSD_TE_CNST = 4,
    HSD_TE_IMM = 5,
    HSD_TE_KONST = 6,
    HSD_TE_ALL = 7
};
enum {
    HSD_TE_END = 0,
    HSD_TE_RGB = 1,
    HSD_TE_R = 2,
    HSD_TE_G = 3,
    HSD_TE_B = 4,
    HSD_TE_A = 5,
    HSD_TE_X = 6,
    HSD_TE_0 = 7,
    HSD_TE_1 = 8,
    HSD_TE_1_8 = 9,
    HSD_TE_2_8 = 10,
    HSD_TE_3_8 = 11,
    HSD_TE_4_8 = 12,
    HSD_TE_5_8 = 13,
    HSD_TE_6_8 = 14,
    HSD_TE_7_8 = 15,
    HSD_TE_UNDEF = 0xFF
};
enum { HSD_TE_U8 = 0, HSD_TE_U16 = 1, HSD_TE_U32 = 2, HSD_TE_F32 = 3, HSD_TE_F64 = 4 };

/* GX values (Dolphin SDK GXEnum.h names). */
enum { GX_TEV_ADD = 0, GX_TEV_SUB = 1 };
enum { GX_CC_CPREV = 0, GX_CC_TEXC = 8, GX_CC_TEXA = 9, GX_CC_RASC = 10, GX_CC_RASA = 11, GX_CC_ONE = 12,
       GX_CC_HALF = 13, GX_CC_KONST = 14, GX_CC_ZERO = 15 };
enum { GX_CA_APREV = 0, GX_CA_TEXA = 4, GX_CA_RASA = 5, GX_CA_KONST = 6, GX_CA_ZERO = 7 };
enum { GX_TEV_SWAP0 = 0, GX_TEV_SWAP1 = 1, GX_TEV_SWAP2 = 2, GX_TEV_SWAP3 = 3 };
enum { GX_TEV_KCSEL_7_8 = 1, GX_TEV_KCSEL_3_4 = 2, GX_TEV_KCSEL_5_8 = 3, GX_TEV_KCSEL_3_8 = 5,
       GX_TEV_KCSEL_1_4 = 6, GX_TEV_KCSEL_1_8 = 7 };
enum { GX_TEV_KASEL_1 = 0, GX_TEV_KASEL_7_8 = 1, GX_TEV_KASEL_3_4 = 2, GX_TEV_KASEL_5_8 = 3, GX_TEV_KASEL_1_2 = 4,
       GX_TEV_KASEL_3_8 = 5, GX_TEV_KASEL_1_4 = 6, GX_TEV_KASEL_1_8 = 7 };
enum { GX_TC_LINEAR = 0 };
/* GX values used by texpdag.c (Dolphin SDK GXEnum.h names): the comparison operations of a stage, its bias and
 * its scale. */
enum { GX_TEV_COMP_R8_GT = 8, GX_TEV_COMP_R8_EQ = 9, GX_TEV_COMP_GR16_GT = 10, GX_TEV_COMP_GR16_EQ = 11,
       GX_TEV_COMP_BGR24_GT = 12, GX_TEV_COMP_BGR24_EQ = 13, GX_TEV_COMP_RGB8_GT = 14, GX_TEV_COMP_RGB8_EQ = 15,
       GX_TEV_COMP_A8_GT = 14, GX_TEV_COMP_A8_EQ = 15 };
enum { GX_TB_ZERO = 0, GX_TB_ADDHALF = 1, GX_TB_SUBHALF = 2 };
enum { GX_CS_SCALE_1 = 0, GX_CS_SCALE_2 = 1, GX_CS_SCALE_4 = 2, GX_CS_DIVIDE_2 = 3 };

/* GXColor of the GX library: four 8-bit components, red first. */
typedef struct GXColor {
    BE(u8) r;
    BE(u8) g;
    BE(u8) b;
    BE(u8) a;
} GXColor;

/* One input of a TEV stage node: how it is fed (`type`, a node kind or HSD_TE_IMM / HSD_TE_KONST), the selection
 * asked for (`sel`), the GX argument chosen for it (`arg`) and the node it comes from. */
typedef struct HSD_TEArg {
    BE(u8) type;
    BE(u8) sel;
    BE(u8) arg;
    BE(u8) padding; /* named so that a copy of an input (texpdag.c) copies it, as the original's word copies do */
    PTR(HSD_TExp) exp;
} HSD_TEArg;

/* A TEV stage node. */
typedef struct HSD_TETev {
    BE(s32) type;
    PTR(HSD_TExp) next;
    BE(s32) c_ref; /* references to the colour result */
    BE(u8) c_dst;
    BE(u8) c_op;
    BE(u8) c_clamp;
    BE(u8) c_bias;
    BE(u8) c_scale;
    BE(u8) c_range;
    BE(s32) a_ref; /* references to the alpha result */
    BE(u8) a_dst;
    BE(u8) a_op;
    BE(u8) a_clamp;
    BE(u8) a_bias;
    BE(u8) a_scale;
    BE(u8) a_range;
    BE(u8) tex_swap;
    BE(u8) ras_swap;
    BE(u8) kcsel; /* GX constant colour selection of the stage */
    BE(u8) kasel; /* GX constant alpha selection of the stage */
    HSD_TEArg c_in[4];
    HSD_TEArg a_in[4];
    PTR(HSD_TObj) tex;
    BE(u8) chan;
} HSD_TETev;

/* A constant node: the value it points to, which component(s) of it (`comp`, an HSD_TEInput) and its type, and the
 * register and component it is assigned to (HSD_TE_UNDEF while none is). */
typedef struct HSD_TECnst {
    BE(s32) type;
    PTR(HSD_TExp) next;
    PTR(void) val;
    BE(u8) comp;
    BE(u8) ctype;
    BE(u8) reg;
    BE(u8) idx;
    BE(u8) ref;
    BE(u8) range;
} HSD_TECnst;

union HSD_TExp {
    BE(s32) type;
    HSD_TETev tev;
    HSD_TECnst cnst;
};

/* Allocation state of a compilation: for each of the eight registers (0-3 the constant colours, 4-7 the colour
 * registers) the number of colour components used (3: the whole colour) and whether its alpha is used. */
typedef struct HSD_TExpRes {
    BE(s32) failed;
    BE(s32) texmap;
    BE(s32) cnst_remain;
    struct {
        BE(u8) color;
        BE(u8) alpha;
    } reg[8];
    BE(u8) c_ref[4];
    BE(u8) a_ref[4];
    BE(u8) c_use[4];
    BE(u8) a_use[4];
} HSD_TExpRes;

/* Settings of one TEV stage as the state library sets them (HSD_TevConf): GX enumerations, signed words. */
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

/* A TEV stage description (HSD_TevDesc), linked to the next stage. */
typedef struct HSD_TevDesc {
    PTR(struct HSD_TevDesc) next;
    BE(u32) flags;
    BE(u32) stage;
    BE(u32) coord;
    BE(u32) map;
    BE(u32) color;
    HSD_TevConf tevconf;
} HSD_TevDesc;

/* A compiled stage: its description and the texture it reads. */
typedef struct HSD_TExpTevDesc {
    HSD_TevDesc desc;
    PTR(HSD_TObj) tobj;
} HSD_TExpTevDesc;

/* Most stages an expression compiles to (the size of the arrays HSD_TExpCompile gives texpdag.c). */
#define HSD_TEXP_MAX_NUM 32

/* One node of the dependency graph texpdag.c builds (HSD_TExpDag). */
typedef struct HSD_TExpDag {
    PTR(HSD_TETev) tev;
    BE(u8) idx;
    BE(u8) nb_dep;
    BE(u8) nb_ref;
    BE(u8) dist;
    PTR(struct HSD_TExpDag) depend[8];
} HSD_TExpDag;

/* The texture as the TEV stages see it: only its map and coordinate source are read here. */
struct HSD_TObj {
    BE(u8) fields_before_id[0xC];
    BE(u32) id; /* GX texture map */
    BE(u8) fields_before_coord[0xA4 - 0x10];
    BE(u32) coord; /* GX texture coordinate */
};

/* The texture and the rasterised colour as inputs of a stage: marker pointer values, never dereferenced. */
#if GC_ORIGINAL_COMPILER
#define HSD_TEXP_TEX ((HSD_TExp*)-1)
#define HSD_TEXP_RAS ((HSD_TExp*)-2)
#else
#define HSD_TEXP_TEX (::gc::marker_ptr<HSD_TExp>(-1))
#define HSD_TEXP_RAS (::gc::marker_ptr<HSD_TExp>(-2))
#endif

/* Functions of the unit called before their definition. */
s32 HSD_TExpGetType(PTR(HSD_TExp) texp);
void HSD_TExpRef(PTR(HSD_TExp) texp, u8 sel);
void HSD_TExpUnref(PTR(HSD_TExp) texp, u8 sel);
void HSD_TExpSetReg(PTR(HSD_TExp) texp);

#endif /* HSD_TEXP_H */
