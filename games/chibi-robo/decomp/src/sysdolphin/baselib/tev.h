/* HSD render state (sysdolphin, tev.c): types of the unit, shared by tev.c and its clang companion tev_exports.cpp.
 * Names from cbr_decomp's tev.c and tev.h (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0)
 * and doldecomp/melee's sysdolphin (names only, project rules); layouts read in this game's code (both versions). */
#ifndef HSD_TEV_H
#define HSD_TEV_H

#include "decomp/gcsrc.h"

/* GXColorS10 of the GX library: four signed 16-bit components. */
typedef struct GXColorS10 {
    BE(s16) r;
    BE(s16) g;
    BE(s16) b;
    BE(s16) a;
} GXColorS10;

/* One TEV colour register as last set: its value and whether it must be set again (`c`, non-zero) [hypothesis on the
 * meaning: HSD_SetTevRegAll sets the register only when `c` is non-zero, then clears it]. */
typedef struct TevReg {
    GXColorS10 color;
    BE(s32) c;
} TevReg;

/* The colour/alpha combiner settings of a TEV stage (HSD_TevConf). Offsets as HSD_SetupTevStage reads them. */
typedef struct HSD_TevConf {
    BE(u32) clr_op;
    BE(u32) clr_a;
    BE(u32) clr_b;
    BE(u32) clr_c;
    BE(u32) clr_d;
    BE(u32) clr_scale;
    BE(u32) clr_bias;
    BE(u8) clr_clamp;
    BE(u32) clr_out_reg;
    BE(u32) alpha_op;
    BE(u32) alpha_a;
    BE(u32) alpha_b;
    BE(u32) alpha_c;
    BE(u32) alpha_d;
    BE(u32) alpha_scale;
    BE(u32) alpha_bias;
    BE(u8) alpha_clamp;
    BE(u32) alpha_out_reg;
    BE(u32) mode;
    BE(u32) ras_swap;
    BE(u32) tex_swap;
    BE(u32) kcsel;
    BE(u32) kasel;
} HSD_TevConf;

/* A TEV stage description, in a list (HSD_TevDesc). With no flag, only the GX preset combiner `tevmode` is used
 * (GXSetTevOp); with flags, the full settings of `tevconf` [hypothesis on the meaning of flags: from this test]. */
typedef struct HSD_TevDesc {
    PTR(struct HSD_TevDesc) next;
    BE(u32) flags;
    BE(u32) stage;
    BE(u32) coord;
    BE(u32) map;
    BE(u32) color;
    union {
        BE(u32) tevmode;
        HSD_TevConf tevconf;
    } u;
} HSD_TevDesc;

/* GXColor of the GX library: four 8-bit components, red first. */
typedef struct GXColor {
    BE(u8) r;
    BE(u8) g;
    BE(u8) b;
    BE(u8) a;
} GXColor;

/* A colour also read as one word (red in the high byte), as HSD_SetupChannel compares and merges colours. */
typedef union HSD_ChanColor {
    GXColor color;
    BE(u32) rgba;
} HSD_ChanColor;

/* A colour channel description, in a list (HSD_Chan); also the record of the settings last given to the GX library
 * for each channel (prev_ch of tev.c). Field names: cbr_decomp's tev.h and doldecomp/melee (names only). */
typedef struct HSD_Chan {
    PTR(struct HSD_Chan) next;
    BE(s32) chan;
    BE(u32) flags;
    HSD_ChanColor amb_color;
    HSD_ChanColor mat_color;
    BE(u8) enable;
    BE(s32) amb_src;
    BE(s32) mat_src;
    BE(s32) light_mask;
    BE(s32) diff_fn;
    BE(s32) attn_fn;
    BE(u32) reserved; /* not read by this unit [hypothesis: padding or a field of other units] */
} HSD_Chan;

/* Allocation records of the unit's three object kinds (HSD_ObjAllocData, 0x2C bytes each, contents not read here):
 * one block, so that the original compiler addresses them from one base as it does for data of its own unit. */
typedef struct HSD_ObjAllocData {
    BE(u32) words[11];
} HSD_ObjAllocData;
typedef struct TevAllocData {
    HSD_ObjAllocData render;
    HSD_ObjAllocData tevreg;
    HSD_ObjAllocData chan;
} TevAllocData;

/* Values of the GX library's enumerations used here (Dolphin SDK names; values as the original compares them). */
enum {
    GX_COLOR0 = 0,
    GX_COLOR1 = 1,
    GX_ALPHA0 = 2,
    GX_ALPHA1 = 3,
    GX_COLOR0A0 = 4,
    GX_COLOR1A1 = 5,
    GX_COLOR_NULL = 0xFF
};
enum {
    GX_TEXCOORD0 = 0,
    GX_TEXCOORD1 = 1,
    GX_TEXCOORD2 = 2,
    GX_TEXCOORD3 = 3,
    GX_TEXCOORD4 = 4,
    GX_TEXCOORD5 = 5,
    GX_TEXCOORD6 = 6,
    GX_TEXCOORD7 = 7,
    GX_TEXCOORD_NULL = 0xFF
};
enum {
    GX_TEVPREV = 0,
    GX_TEVREG0 = 1,
    GX_TEVREG1 = 2,
    GX_TEVREG2 = 3
};
enum { GX_TEV_SWAP0 = 0 };
enum { GX_SRC_REG = 0 };
enum { GX_MAX_TEVSTAGE = 16 };

/* Functions of the unit called before their definition. */
s32 HSD_Channel2Num(s32 channel);
u32 HSD_Index2TevStage(u32 index);
u32 HSD_TevStage2Num(u32 stage);
s32 HSD_TexCoordID2Num(s32 coord);

#endif /* HSD_TEV_H */
