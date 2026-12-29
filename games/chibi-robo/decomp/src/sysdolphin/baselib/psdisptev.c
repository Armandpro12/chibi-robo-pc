/* HSD particle display (sysdolphin/baselib/psdisptev.c): the TEV set-up of particle drawing.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * psdisptev_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from doldecomp/melee (names
 * only, project rules); cbr_decomp's psdisptev.c (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, names only, project rules) declares psSetupTevInvalidState without a body.
 * The name of the data is this project's. The code was written from the disassembly of both versions (identical in US
 * and PAL, the addresses aside). */

#include "decomp/gcsrc.h"
#include "psdisptev.h"

#if GC_ORIGINAL_COMPILER
/* The TEV set-up last made for particles, -1 when none is known [hypothesis on the meaning: the function that makes the
 * set-up compares its argument with this word and stores it]. */
extern s32 ps_current_tev_setup;

/* Functions of the GX library this unit calls. */
void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 color);
void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg);
void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg);
void GXSetTevSwapMode(s32 stage, s32 ras_swap, s32 tex_swap);
#endif

/* Sets what the three TEV stages of particle drawing have in common: the first texture and the rasterized colour as
 * inputs, a plain clamped addition as operation, no component swap. */
void psSetupTevCommon(void)
{
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE2, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
}

/* Forgets the particle TEV set-up, so that the next one is made again. */
void psSetupTevInvalidState(void)
{
    ps_current_tev_setup = -1;
}
