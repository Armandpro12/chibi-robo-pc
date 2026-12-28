/* HSD render state (sysdolphin/baselib/tev.c): TEV stages in use, TEV colour registers, colour channels and texture
 * coordinate generators.
 *
 * One source for two compilers (matching pilot P1, option A, decisions.md 2026-12-13): the console's original
 * compiler checks it gives the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed
 * executable through tev_exports.cpp, which binds the data and the GX calls below to guest memory and guest code.
 * The unit's data are never defined here: declared extern, they are the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's tev.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names
 * only, project rules); no code or comment copied. The code was written from the disassembly of both versions. */
#include "decomp/gcsrc.h"
#include "tev.h"

#if GC_ORIGINAL_COMPILER
/* The unit's zero-initialized data (.bss): defined here, as in the original, so that the compiler addresses them from
 * one base. */
static HSD_ObjAllocData render_alloc_data;
static HSD_ObjAllocData tevreg_alloc_data;
static HSD_ObjAllocData chan_alloc_data;

/* The unit's initialized and small data (the game's, in its memory). */
extern TevReg tev_reg[4];
extern s32 prev_num_chans;
extern s32 num_tex_gens;
extern s32 current_tev;
extern HSD_Chan prev_ch[4];
extern HSD_Chan invalid_prev_ch[4];
extern s32 prev_amb_invalid[2];
extern s32 prev_mat_invalid[2];

/* Functions of other units and of the GX library this unit calls. */
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 align);
void GXSetNumChans(u8 count);
void GXSetChanAmbColor(s32 chan, GXColor color);
void GXSetChanMatColor(s32 chan, GXColor color);
void GXSetChanCtrl(s32 chan, u8 enable, s32 amb_src, s32 mat_src, s32 light_mask, s32 diff_fn, s32 attn_fn);
void GXSetNumTexGens(u8 count);
void GXSetNumTevStages(u8 count);
void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 color);
void GXSetTevOp(s32 stage, s32 mode);
void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg);
void GXSetTevColorIn(s32 stage, s32 a, s32 b, s32 c, s32 d);
void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg);
void GXSetTevAlphaIn(s32 stage, s32 a, s32 b, s32 c, s32 d);
void GXSetTevSwapMode(s32 stage, s32 ras_swap, s32 tex_swap);
void GXSetTevKColorSel(s32 stage, s32 sel);
void GXSetTevKAlphaSel(s32 stage, s32 sel);
void GXSetTevColorS10(s32 reg, GXColorS10 color);
void* memcpy(void* destination, const void* source, u32 size);
void __assert(const char* file, s32 line, const char* expression);

/* A failed assertion of this unit at `line` (the original's line numbers, in its code). */
#define HSD_ASSERT_FAILED(line) __assert(__FILE__, line, "0")
#endif

/* Sets up the allocation records of render objects, TEV registers and colour channels (object sizes 0x1C, 0x14,
 * 0x30, word-aligned) [hypothesis on which record is which: from the names]. */
void HSD_RenderInitAllocData(void)
{
    HSD_ObjAllocInit(&render_alloc_data, 0x1C, 4);
    HSD_ObjAllocInit(&tevreg_alloc_data, 0x14, 4);
    HSD_ObjAllocInit(&chan_alloc_data, 0x30, 4);
}

/* Records `color` as the colour last given to the GX library for `chan` in `recorded`, and says whether it changed:
 * a channel pair (GX_COLOR0A0, GX_COLOR1A1) records the whole colour, a colour channel alone its red, green and blue
 * bytes (the recorded alpha is kept), an alpha channel alone its alpha byte. */
static int HSD_RecordChannelColor(s32 chan, HSD_ChanColor* recorded, HSD_ChanColor* color)
{
    if (GC_TAKEN(chan == GX_COLOR0A0) || GC_FALLS_THROUGH(chan == GX_COLOR1A1)) {
        if (GC_TAKEN(color->rgba == recorded->rgba))
            return 0;
        recorded->rgba = color->rgba;
    } else if (GC_TAKEN(chan == GX_COLOR0) || GC_FALLS_THROUGH(chan == GX_COLOR1)) {
        if (GC_TAKEN(((color->rgba ^ recorded->rgba) & 0xFFFFFF00) == 0))
            return 0;
        recorded->rgba = (color->rgba & 0xFFFFFF00) | (recorded->rgba & 0xFF);
    } else {
        if (GC_TAKEN(color->color.a == recorded->color.a))
            return 0;
        recorded->color.a = color->color.a;
    }
    return 1;
}

/* Gives the GX library the settings of one colour channel, only those that differ from the settings last given:
 * its ambient and material colours when they come from the register, then its lighting control. After an
 * invalidation (HSD_StateInvalidateColorChannel), the colours are given whole to the channel pair. */
void HSD_SetupChannel(PTR(HSD_Chan) ch)
{
    s32 chan;
    s32 record;    /* record of the channel's lighting control: chan & 3 */
    s32 pair;      /* record of the channel pair's colours: chan & 1 */

    if (GC_TAKEN(ch == NULL))
        return;
    if (GC_FALLS_THROUGH(ch->chan == GX_COLOR_NULL))
        return;
    chan = ch->chan;
    record = chan & 3;
    pair = chan & 1;

    if (GC_FALLS_THROUGH(ch->enable != 0) && GC_FALLS_THROUGH(ch->amb_src == GX_SRC_REG)) {
        if (GC_FALLS_THROUGH(prev_amb_invalid[pair] != 0)) {
            prev_amb_invalid[pair] = 0;
            GXSetChanAmbColor(GX_COLOR0A0 + pair, ch->amb_color.color);
            prev_ch[pair].amb_color.rgba = ch->amb_color.rgba;
        } else if (HSD_RecordChannelColor(chan, &prev_ch[pair].amb_color, &ch->amb_color)) {
            GXSetChanAmbColor(chan, ch->amb_color.color);
        }
    }

    if (GC_FALLS_THROUGH(ch->mat_src == GX_SRC_REG)) {
        if (GC_FALLS_THROUGH(prev_mat_invalid[pair] != 0)) {
            prev_mat_invalid[pair] = 0;
            GXSetChanMatColor(GX_COLOR0A0 + pair, ch->mat_color.color);
            prev_ch[pair].mat_color.rgba = ch->mat_color.rgba;
        } else if (HSD_RecordChannelColor(chan, &prev_ch[pair].mat_color, &ch->mat_color)) {
            GXSetChanMatColor(chan, ch->mat_color.color);
        }
    }

    if (GC_TAKEN(ch->enable != prev_ch[record].enable) || GC_TAKEN(ch->amb_src != prev_ch[record].amb_src)
        || GC_TAKEN(ch->mat_src != prev_ch[record].mat_src) || GC_TAKEN(ch->light_mask != prev_ch[record].light_mask)
        || GC_TAKEN(ch->diff_fn != prev_ch[record].diff_fn)
        || GC_FALLS_THROUGH(ch->attn_fn != prev_ch[record].attn_fn)) {
        GXSetChanCtrl(chan, ch->enable, ch->amb_src, ch->mat_src, ch->light_mask, ch->diff_fn, ch->attn_fn);
        prev_ch[record].enable = ch->enable;
        prev_ch[record].amb_src = ch->amb_src;
        prev_ch[record].mat_src = ch->mat_src;
        prev_ch[record].light_mask = ch->light_mask;
        prev_ch[record].diff_fn = ch->diff_fn;
        prev_ch[record].attn_fn = ch->attn_fn;
        if (GC_TAKEN(chan == GX_COLOR0A0) || GC_FALLS_THROUGH(chan == GX_COLOR1A1)) {
            /* the pair also sets the alpha channel's control (records 2 and 3) */
            prev_ch[record + 2].enable = ch->enable;
            prev_ch[record + 2].amb_src = ch->amb_src;
            prev_ch[record + 2].mat_src = ch->mat_src;
            prev_ch[record + 2].light_mask = ch->light_mask;
            prev_ch[record + 2].diff_fn = ch->diff_fn;
            prev_ch[record + 2].attn_fn = ch->attn_fn;
        }
    }
}

/* Turns off the lighting of a colour channel in the GX library if it is on (enable and light mask cleared, the
 * sources and functions kept); for a channel pair, the alpha channel's record too [hypothesis on the role and the
 * name: no equivalent in cbr_decomp or melee]. */
void HSD_StateDisableChannelLighting(s32 chan)
{
    s32 record = chan & 3;

    switch (GC_PATH_SWITCH(chan, disable_channel_lighting_path)) {
    case GX_COLOR0A0:
    case GX_COLOR1A1:
        if (GC_TAKEN(prev_ch[record].enable != 0) || GC_FALLS_THROUGH(prev_ch[record + 2].enable != 0)) {
            s32 amb_src;
            s32 mat_src;
            s32 diff_fn;
            s32 attn_fn;
            prev_ch[record + 2].enable = 0;
            prev_ch[record].enable = 0;
            prev_ch[record + 2].light_mask = 0;
            prev_ch[record].light_mask = 0;
            /* the alpha channel takes the colour channel's sources and functions */
            amb_src = prev_ch[record].amb_src;
            mat_src = prev_ch[record].mat_src;
            diff_fn = prev_ch[record].diff_fn;
            attn_fn = prev_ch[record].attn_fn;
            prev_ch[record + 2].amb_src = amb_src;
            prev_ch[record + 2].mat_src = mat_src;
            prev_ch[record + 2].diff_fn = diff_fn;
            prev_ch[record + 2].attn_fn = attn_fn;
            GXSetChanCtrl(chan, 0, amb_src, mat_src, 0, diff_fn, attn_fn);
        }
        break;
    default:
        if (GC_FALLS_THROUGH(prev_ch[record].enable != 0)) {
            prev_ch[record].enable = 0;
            prev_ch[record].light_mask = 0;
            GXSetChanCtrl(chan, 0, prev_ch[record].amb_src, prev_ch[record].mat_src, 0, prev_ch[record].diff_fn,
                          prev_ch[record].attn_fn);
        }
        break;
    }
}

/* Sets the number of colour channels in the GX library, unless it is already the count last set; then records it. */
void HSD_StateSetNumChans(s32 count)
{
    if (GC_FALLS_THROUGH(prev_num_chans != count)) {
        GXSetNumChans(count);
        prev_num_chans = count;
    }
}

/* Sets up every colour channel of a list, then gives the GX library the number of channels used. */
void HSD_SetupChannelAll(PTR(HSD_Chan) chan)
{
    s32 count = 0;
    while (GC_TAKEN(chan != NULL)) { /* original: tested at the bottom, bne back to the body */
        s32 channel_count = GC_CALL(HSD_Channel2Num)(chan->chan);
        if (GC_FALLS_THROUGH(channel_count > count))
            count = channel_count;
        GC_CALL(HSD_SetupChannel)(chan);
        chan = chan->next;
    }
    HSD_StateSetNumChans((u8)count);
}

/* Records that texture coordinate `coord` is generated: the generator count becomes at least the number of
 * coordinates up to it. */
void HSD_StateRegisterTexGen(s32 coord)
{
    s32 count = GC_CALL(HSD_TexCoordID2Num)(coord);
    if (GC_FALLS_THROUGH(count > num_tex_gens))
        num_tex_gens = count;
}

/* Gives the GX library the number of texture coordinate generators registered, then counts again from zero. */
void HSD_StateSetNumTexGens(void)
{
    GXSetNumTexGens(num_tex_gens);
    num_tex_gens = 0;
}

/* Resets the TEV stage count: no stage assigned. */
void HSD_StateInitTev(void)
{
    current_tev = 0;
}

/* Number of TEV stages assigned since the last reset. */
s32 HSD_StateGetNumTevStages(void)
{
    return current_tev;
}

/* Assigns the next TEV stage: counts it and returns its stage identifier. */
u32 HSD_StateAssignTev(void)
{
    return GC_CALL(HSD_Index2TevStage)(current_tev++);
}

/* Gives the GX library the number of TEV stages assigned, then counts again from zero. */
void HSD_StateSetNumTevStages(void)
{
    GXSetNumTevStages(current_tev);
    current_tev = 0;
}

/* Gives the GX library the settings of one TEV stage: its inputs, then either a preset combiner (no flag) or the
 * full colour and alpha combiners, swap tables and constant selections. */
void HSD_SetupTevStage(PTR(HSD_TevDesc) desc)
{
    GXSetTevOrder(desc->stage, desc->coord, desc->map, desc->color);
    if (GC_FALLS_THROUGH(desc->flags == 0)) {
        GXSetTevOp(desc->stage, desc->u.tevmode);
        GXSetTevSwapMode(desc->stage, GX_TEV_SWAP0, GX_TEV_SWAP0);
    } else {
        GXSetTevColorOp(desc->stage, desc->u.tevconf.clr_op, desc->u.tevconf.clr_bias, desc->u.tevconf.clr_scale,
                        desc->u.tevconf.clr_clamp, desc->u.tevconf.clr_out_reg);
        GXSetTevColorIn(desc->stage, desc->u.tevconf.clr_a, desc->u.tevconf.clr_b, desc->u.tevconf.clr_c,
                        desc->u.tevconf.clr_d);
        GXSetTevAlphaOp(desc->stage, desc->u.tevconf.alpha_op, desc->u.tevconf.alpha_bias,
                        desc->u.tevconf.alpha_scale, desc->u.tevconf.alpha_clamp, desc->u.tevconf.alpha_out_reg);
        GXSetTevAlphaIn(desc->stage, desc->u.tevconf.alpha_a, desc->u.tevconf.alpha_b, desc->u.tevconf.alpha_c,
                        desc->u.tevconf.alpha_d);
        GXSetTevSwapMode(desc->stage, desc->u.tevconf.ras_swap, desc->u.tevconf.tex_swap);
        GXSetTevKColorSel(desc->stage, desc->u.tevconf.kcsel);
        GXSetTevKAlphaSel(desc->stage, desc->u.tevconf.kasel);
    }
}

/* Sets up every TEV stage of a list, then gives the GX library the number of stages used (the highest stage plus
 * one). */
void HSD_SetupTevStageAll(PTR(HSD_TevDesc) desc)
{
    s32 count = 0;
    while (GC_TAKEN(desc != NULL)) { /* original: tested at the bottom, bne back to the body */
        s32 stage_count = GC_CALL(HSD_TevStage2Num)(desc->stage);
        if (GC_FALLS_THROUGH(stage_count > count))
            count = stage_count;
        HSD_SetupTevStage(desc);
        desc = desc->next;
    }
    current_tev = count;
    HSD_StateSetNumTevStages();
}

/* Number of colour channels a GX channel identifier stands for: 1 for colour 0, alpha 0 or both, 2 for colour 1,
 * alpha 1 or both, 0 for the null channel. Any other identifier fails an assertion. */
s32 HSD_Channel2Num(s32 channel)
{
    switch (GC_PATH_SWITCH(channel, channel_to_num_path)) {
    case GX_COLOR0:
        return 1;
    case GX_COLOR1:
        return 2;
    case GX_ALPHA0:
        return 1;
    case GX_ALPHA1:
        return 2;
    case GX_COLOR0A0:
        return 1;
    case GX_COLOR1A1:
        return 2;
    case GX_COLOR_NULL:
        return 0;
    }
    HSD_ASSERT_FAILED(722);
    return 0;
}

/* TEV stage identifier of the stage at `index` (0 to 15): the identifiers GX_TEVSTAGE0 to GX_TEVSTAGE15 are 0 to 15.
 * An index past the last stage fails an assertion. Name: melee's HSD_Index2TevStage, the function whose assertion
 * line maps to this one's with the same offset as the unit's three other assertions (notes/decomp.md). */
u32 HSD_Index2TevStage(u32 index)
{
    switch (GC_PATH_JUMP_TABLE(index, GX_MAX_TEVSTAGE)) {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        return 4;
    case 5:
        return 5;
    case 6:
        return 6;
    case 7:
        return 7;
    case 8:
        return 8;
    case 9:
        return 9;
    case 10:
        return 10;
    case 11:
        return 11;
    case 12:
        return 12;
    case 13:
        return 13;
    case 14:
        return 14;
    case 15:
        return 15;
    }
    HSD_ASSERT_FAILED(775);
    return GX_MAX_TEVSTAGE - 1; /* the last stage */
}

/* Number of TEV stages up to and including a stage identifier (1 to 16). An identifier past the last stage fails an
 * assertion. */
u32 HSD_TevStage2Num(u32 stage)
{
    switch (GC_PATH_JUMP_TABLE(stage, GX_MAX_TEVSTAGE)) {
    case 0:
        return 1;
    case 1:
        return 2;
    case 2:
        return 3;
    case 3:
        return 4;
    case 4:
        return 5;
    case 5:
        return 6;
    case 6:
        return 7;
    case 7:
        return 8;
    case 8:
        return 9;
    case 9:
        return 10;
    case 10:
        return 11;
    case 11:
        return 12;
    case 12:
        return 13;
    case 13:
        return 14;
    case 14:
        return 15;
    case 15:
        return 16;
    }
    HSD_ASSERT_FAILED(859);
    return 0;
}

/* GX TEV register of TEV register record `index`: records 0 to 2 are registers 0 to 2, record 3 the previous-stage
 * register. */
static s32 HSD_Index2TevReg(s32 index)
{
    switch (GC_PATH_SWITCH(index, index_to_tev_reg_path)) {
    case 0:
        return GX_TEVREG0;
    case 1:
        return GX_TEVREG1;
    case 2:
        return GX_TEVREG2;
    case 3:
        return GX_TEVPREV;
    }
    return GX_TEVREG0;
}

/* Gives the GX library every TEV colour register whose value changed since, and marks it set. */
void HSD_SetTevRegAll(void)
{
    u32 index = 0;
    do { /* original: the bound is tested at the bottom only (the first test is known true) */
        if (GC_FALLS_THROUGH(tev_reg[index].c != 0)) {
            GXSetTevColorS10(HSD_Index2TevReg(index), tev_reg[index].color);
            tev_reg[index].c = 0;
        }
        index++;
    } while (GC_TAKEN(index < 4));
}

/* Number of texture coordinates up to and including a coordinate identifier: the identifier plus one for coordinates
 * 0 to 7, 0 for the null coordinate. Any other identifier fails an assertion. */
s32 HSD_TexCoordID2Num(s32 coord)
{
    switch (GC_PATH_SWITCH(coord, tex_coord_id_to_num_path)) {
    case GX_TEXCOORD0:
        return 1;
    case GX_TEXCOORD1:
        return 2;
    case GX_TEXCOORD2:
        return 3;
    case GX_TEXCOORD3:
        return 4;
    case GX_TEXCOORD4:
        return 5;
    case GX_TEXCOORD5:
        return 6;
    case GX_TEXCOORD6:
        return 7;
    case GX_TEXCOORD7:
        return 8;
    case GX_TEXCOORD_NULL:
        return 0;
    }
    HSD_ASSERT_FAILED(1076);
    return 0;
}

/* Forgets every colour channel setting last given to the GX library, so that the next set-up sets them all again:
 * the "unknown" settings over the recorded ones, the ambient and material colours unknown, the channel count -1. */
void HSD_StateInvalidateColorChannel(void)
{
    /* one record per channel: colour 0, colour 1, alpha 0, alpha 1 */
    memcpy(prev_ch, invalid_prev_ch, 4 * sizeof(HSD_Chan));
    prev_amb_invalid[0] = 1;
    prev_amb_invalid[1] = 1;
    prev_mat_invalid[0] = 1;
    prev_mat_invalid[1] = 1;
    prev_num_chans = -1;
}

/* Forgets the TEV stages assigned (the same store as HSD_StateInitTev, a separate function in the original). */
void HSD_StateInvalidateTevStage(void)
{
    current_tev = 0;
}

/* Marks the four TEV colour registers as not to be set again. */
void HSD_StateInvalidateTevRegister(void)
{
    s32 index;
    for (index = 0; index < 4; index++)
        tev_reg[index].c = 0;
}

/* Forgets the texture coordinate generators set. */
void HSD_StateInvalidateTexCoordGen(void)
{
    num_tex_gens = 0;
}
