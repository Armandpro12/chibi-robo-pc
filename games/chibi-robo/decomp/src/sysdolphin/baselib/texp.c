/* HSD TEV expressions (sysdolphin/baselib/texp.c): the nodes a material builds to describe its TEV stages (stages,
 * constants, the texture and the rasterised colour), their reference counts, the assignment of constants to the
 * constant and colour registers, and the compilation of an expression into TEV stage descriptions.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * texp_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (its lookup tables, its texts) are program data, defined for the original compiler only; clang reads the game's, in
 * its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names, logic and the order of the
 * unit from cbr_decomp's texp.c (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib,
 * CC0 1.0), whose C this file reuses and adapts to this game's code; doldecomp/melee's sysdolphin has the same names
 * (names only, project rules). The code was checked against the disassembly of both versions (identical in US and
 * PAL, the addresses aside). Differences from cbr_decomp found there: the layouts of texp.h, the assertion lines (the
 * original's, read in its code), HSD_TExpCompile without HSD_TExpRef calls of its own (inlined), and HSD_TExpSetReg,
 * which cbr_decomp has only as assembly, written here from the disassembly. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw: the
 * console compiler is told so here rather than in the zone's option set (decisions.md 2026-12-15). clang never sees
 * it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "texp.h"

#if GC_ORIGINAL_COMPILER
/* Functions of other units and libraries this unit calls. */
void* hsdAllocMemPiece(s32 size);
void hsdFreeMemPiece(void* piece, s32 size);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
void HSD_Panic(const char* file, s32 line, const char* message);
void GXPixModeSync(void);
void GXSetTevColor(u32 id, GXColor color);
void GXSetTevKColor(u32 id, GXColor color);
void HSD_StateInvalidate(s32 state);
void HSD_StateAssignTev(void);
void HSD_SetupTevStage(HSD_TevDesc* desc);
u32 HSD_Index2TevStage(s32 index);
s32 HSD_TExpMakeDag(HSD_TExp* root, HSD_TExpDag* list);
void HSD_TExpSchedule(s32 num, HSD_TExpDag* list, HSD_TExp** result, HSD_TExpRes* resource);
s32 HSD_TExpSimplify(HSD_TExp* texp);
s32 HSD_TExpSimplify2(HSD_TExp* texp);
#endif

/* A failed assertion of this unit at `line` (the original's line): `text` names the text of its condition. The
 * original branches over the call when the condition holds (GC_TAKEN). */
#define TEXP_ASSERT(line, text, condition)                                                                            \
    (GC_TAKEN(condition) ? (void)0 : __assert(GC_TEXT(texp_file, "texp.c"), line, GC_TEXT(text, #condition)))
#define TEXP_ASSERT_MSG(line, text, literal, condition)                                                               \
    (GC_TAKEN(condition) ? (void)0 : __assert(GC_TEXT(texp_file, "texp.c"), line, GC_TEXT(text, literal)))
/* An assertion that always fails (`assert(0)` in a case that must not happen): the original calls without a test. */
#define TEXP_FAIL(line, text) __assert(GC_TEXT(texp_file, "texp.c"), line, GC_TEXT(text, "0"))

#if GC_ORIGINAL_COMPILER
/* HSD_TExpUnref's kind of a node and its recursive call. The original inlines two levels of its own recursion: the
 * copies at depth 0 and 1 inline HSD_TExpGetType, those at depth 2 call it and call HSD_TExpUnref. Plain calls here;
 * the clang companion (texp_exports.cpp) follows the depth to mark the original's branches and make its calls. */
#define TEXP_UNREF_TYPE(texp) HSD_TExpGetType(texp)
#define TEXP_UNREF_INPUT(texp, sel) HSD_TExpUnref(texp, sel)
/* HSD_TExpSetupTev's call of HSD_TExpSetReg (the clang companion calls the game's code: HSD_TExpSetReg is not enabled
 * there, functions.tsv). */
#define TEXP_SET_REG(texp) HSD_TExpSetReg(texp)
/* HSD_TExpCompile's references to the root's colour and alpha: HSD_TExpRef inlined with a constant selection, so
 * without its test of the selection (marked so by the clang companion). */
#define TEXP_REF_ROOT(texp, sel) HSD_TExpRef(texp, sel)

/* The local arrays HSD_TExpCompile gives HSD_TExpMakeDag and HSD_TExpSchedule. */
typedef HSD_TExp* TExpOrder[HSD_TEXP_MAX_NUM];
typedef HSD_TExpDag TExpDagList[HSD_TEXP_MAX_NUM];
#endif

/* Kind of a node: zero for no node, texture or raster for the two marker pointers, otherwise the node's own type. */
s32 HSD_TExpGetType(PTR(HSD_TExp) texp)
{
    if (GC_FALLS_THROUGH(texp == NULL))
        return HSD_TE_ZERO;
    if (GC_FALLS_THROUGH(texp == HSD_TEXP_TEX))
        return HSD_TE_TEX;
    if (GC_FALLS_THROUGH(texp == HSD_TEXP_RAS))
        return HSD_TE_RAS;
    return texp->type;
}

/* Counts one more reference to the node: to the colour or the alpha result of a stage (`sel`), or to a constant.
 * Other kinds keep no count. */
void HSD_TExpRef(PTR(HSD_TExp) texp, u8 sel)
{
    switch (GC_PATH_SWITCH(HSD_TExpGetType(texp), ref_kind_path)) {
    case HSD_TE_TEV:
        if (GC_FALLS_THROUGH(sel == HSD_TE_RGB))
            texp->tev.c_ref += 1;
        else
            texp->tev.a_ref += 1;
        break;
    case HSD_TE_CNST:
        texp->cnst.ref += 1;
        break;
    }
}

/* HSD_TExpRef as the original inlines it in the input functions (HSD_TExpColorInSub, HSD_TExpAlphaInSub), where its
 * last kind test branches to the stage's counts (input_ref_kind_path) instead of to the end. */
static inline void TExpRefInput(PTR(HSD_TExp) texp, u8 sel)
{
    switch (GC_PATH_SWITCH(HSD_TExpGetType(texp), input_ref_kind_path)) {
    case HSD_TE_TEV:
        if (GC_FALLS_THROUGH(sel == HSD_TE_RGB))
            texp->tev.c_ref += 1;
        else
            texp->tev.a_ref += 1;
        break;
    case HSD_TE_CNST:
        texp->cnst.ref += 1;
        break;
    }
}

/* Drops one reference to the node. A stage left without any reference drops those it holds on its eight inputs. */
void HSD_TExpUnref(PTR(HSD_TExp) texp, u8 sel)
{
    s32 i;

    switch (GC_PATH_SWITCH(TEXP_UNREF_TYPE(texp), input_ref_kind_path)) {
    case HSD_TE_TEV:
        if (GC_FALLS_THROUGH(sel == HSD_TE_RGB)) {
            if (GC_FALLS_THROUGH(texp->tev.c_ref != 0))
                texp->tev.c_ref -= 1;
        } else {
            if (GC_FALLS_THROUGH(texp->tev.a_ref != 0))
                texp->tev.a_ref -= 1;
        }
        if (GC_FALLS_THROUGH(texp->tev.c_ref == 0) && GC_FALLS_THROUGH(texp->tev.a_ref == 0)) {
            for (i = 0; i < 4; i++) {
                TEXP_UNREF_INPUT(texp->tev.c_in[i].exp, texp->tev.c_in[i].sel);
                TEXP_UNREF_INPUT(texp->tev.a_in[i].exp, texp->tev.a_in[i].sel);
                GC_TAKEN(i + 1 < 4);
            }
        }
        break;
    case HSD_TE_CNST:
        if (GC_FALLS_THROUGH(texp->cnst.ref != 0))
            texp->cnst.ref -= 1;
        break;
    }
}

/* A new stage node, from the memory pieces. (Not `inline`: the original's strings follow the order of a plain static
 * function.) */
static PTR(HSD_TExp) TevAlloc(void)
{
    PTR(HSD_TExp) texp = GC_PTR_CAST(HSD_TExp, hsdAllocMemPiece(sizeof(HSD_TETev)));
    TEXP_ASSERT(63, texp_assert_texp, texp);
    return texp;
}

/* A new constant node, from the memory pieces. */
static inline PTR(HSD_TExp) CnstAlloc(void)
{
    PTR(HSD_TExp) texp = GC_PTR_CAST(HSD_TExp, hsdAllocMemPiece(sizeof(HSD_TECnst)));
    TEXP_ASSERT(71, texp_assert_texp, texp);
    return texp;
}

/* Gives a stage or constant node back to the memory pieces. */
static inline void HSD_TExpFree(PTR(HSD_TExp) texp)
{
    switch (GC_PATH_SWITCH(HSD_TExpGetType(texp), input_ref_kind_path)) {
    case HSD_TE_TEV:
        hsdFreeMemPiece(texp, sizeof(HSD_TETev));
        break;
    case HSD_TE_CNST:
        hsdFreeMemPiece(texp, sizeof(HSD_TECnst));
        break;
    }
}

/* Frees the nodes of the list of kind `type` (HSD_TE_ALL: every kind): all of them if `all`, otherwise only those
 * left without references (stages without references first drop theirs). Returns the list's new head. */
PTR(HSD_TExp) HSD_TExpFreeList(PTR(HSD_TExp) texp_list, s32 type, s32 all)
{
    PTR(HSD_TExp)* link; /* where the current node is linked from: the list's head or the previous node's `next` */
    PTR(HSD_TExp) texp;
    PTR(HSD_TExp) next;

    link = &texp_list;
    if (GC_FALLS_THROUGH(all != 0)) {
        while (GC_TAKEN(*link != NULL)) {
            if (GC_TAKEN(type == HSD_TE_ALL) || GC_FALLS_THROUGH(type == (*link)->type)) {
                switch (GC_PATH_SWITCH((*link)->type, input_ref_kind_path)) {
                case HSD_TE_TEV:
                    next = (*link)->tev.next;
                    HSD_TExpFree(*link);
                    *link = next;
                    continue;
                case HSD_TE_CNST:
                    next = (*link)->cnst.next;
                    HSD_TExpFree(*link);
                    *link = next;
                    continue;
                default:
                    TEXP_FAIL(220, texp_assert_zero);
                    break;
                }
            }
            link = &(*link)->tev.next;
        }
    } else {
        if (GC_TAKEN(type == HSD_TE_ALL) || GC_FALLS_THROUGH(type == HSD_TE_TEV)) {
            for (texp = texp_list; GC_TAKEN(texp != NULL); texp = texp->tev.next) {
                GC_TAKEN(texp->type == HSD_TE_TEV); /* the only test of the switch below */
                switch (texp->type) {
                case HSD_TE_TEV:
                    /* The original tests the colour count twice and never the alpha count. */
                    if (GC_FALLS_THROUGH(texp->tev.c_ref == 0) && GC_FALLS_THROUGH(texp->tev.c_ref == 0)) {
                        GC_CALL(HSD_TExpUnref)(texp, HSD_TE_RGB);
                        GC_CALL(HSD_TExpUnref)(texp, HSD_TE_A);
                    }
                    break;
                }
            }
        }
        while (GC_TAKEN(*link != NULL)) {
            if (GC_TAKEN(type == HSD_TE_ALL) || GC_FALLS_THROUGH(type == (*link)->type)) {
                switch (GC_PATH_SWITCH((*link)->type, input_ref_kind_path)) {
                case HSD_TE_TEV:
                    if (GC_FALLS_THROUGH((*link)->tev.c_ref == 0) && GC_FALLS_THROUGH((*link)->tev.a_ref == 0)) {
                        next = (*link)->tev.next;
                        HSD_TExpFree(*link);
                        *link = next;
                        continue;
                    }
                    break;
                case HSD_TE_CNST:
                    if (GC_FALLS_THROUGH((*link)->cnst.ref == 0)) {
                        next = (*link)->cnst.next;
                        HSD_TExpFree(*link);
                        *link = next;
                        continue;
                    }
                    break;
                default:
                    TEXP_FAIL(268, texp_assert_zero);
                    break;
                }
            }
            link = &(*link)->tev.next;
        }
    }
    return texp_list;
}

/* A new stage node, every setting undefined (0xFF) and no input, put at the head of the list. */
PTR(HSD_TExp) HSD_TExpTev(PTR(PTR(HSD_TExp)) texp_list)
{
    PTR(HSD_TExp) texp;
    s32 i;

    TEXP_ASSERT_MSG(295, texp_assert_list, "texp_list", texp_list);
    texp = TevAlloc();
    memset(texp, 0xFF, sizeof(HSD_TETev));
    texp->tev.type = HSD_TE_TEV;
    texp->tev.next = *texp_list;
    *texp_list = texp;
    texp->tev.c_ref = 0;
    texp->tev.a_ref = 0;
    texp->tev.tex = NULL;
    for (i = 0; i < 4; i++) {
        texp->tev.c_in[i].exp = NULL;
        texp->tev.a_in[i].exp = NULL;
    }
    return texp;
}

/* The constant node of the list for this value and component(s), made and put at the head of the list if there is
 * none yet; none for the constant zero (HSD_TE_0). */
PTR(HSD_TExp) HSD_TExpCnst(PTR(void) val, s32 comp, s32 type, PTR(PTR(HSD_TExp)) texp_list)
{
    PTR(HSD_TExp) texp;

    TEXP_ASSERT_MSG(362, texp_assert_list, "texp_list", texp_list);
    for (texp = *texp_list; GC_TAKEN(texp != NULL); texp = texp->cnst.next) {
        if (GC_FALLS_THROUGH(texp->type == HSD_TE_CNST) && GC_FALLS_THROUGH(texp->cnst.val == val) &&
            GC_FALLS_THROUGH(texp->cnst.comp == comp)) {
            TEXP_ASSERT(369, texp_assert_ctype, texp->cnst.ctype == type);
            return texp;
        }
    }
    if (GC_FALLS_THROUGH(comp == HSD_TE_0))
        return NULL;
    texp = CnstAlloc();
    texp->cnst.type = HSD_TE_CNST;
    texp->cnst.next = *texp_list;
    *texp_list = texp;
    texp->cnst.ref = 0;
    texp->cnst.val = val;
    texp->cnst.comp = (u8)comp;
    texp->cnst.ctype = (u8)type;
    texp->cnst.reg = HSD_TE_UNDEF;
    texp->cnst.idx = HSD_TE_UNDEF;
    texp->cnst.range = 0;
    return texp;
}

/* Sets the colour operation of a stage; bias and scale only apply to the add and subtract operations. */
void HSD_TExpColorOp(PTR(HSD_TExp) texp, s32 op, s32 bias, s32 scale, u8 clamp)
{
    TEXP_ASSERT(410, texp_assert_texp, texp);
    TEXP_ASSERT(411, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    texp->tev.c_op = (u8)op;
    texp->tev.c_clamp = clamp ? 1 : 0;
    if (GC_TAKEN(op == GX_TEV_ADD) || GC_FALLS_THROUGH(op == GX_TEV_SUB)) {
        texp->tev.c_bias = (u8)bias;
        texp->tev.c_scale = (u8)scale;
    } else {
        texp->tev.c_bias = 0;
        texp->tev.c_scale = 0;
    }
}

/* Sets the alpha operation of a stage, as HSD_TExpColorOp does the colour's. */
void HSD_TExpAlphaOp(PTR(HSD_TExp) texp, s32 op, s32 bias, s32 scale, u8 clamp)
{
    TEXP_ASSERT(436, texp_assert_texp, texp);
    TEXP_ASSERT(437, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    texp->tev.a_op = (u8)op;
    texp->tev.a_clamp = clamp ? 1 : 0;
    if (GC_TAKEN(op == GX_TEV_ADD) || GC_FALLS_THROUGH(op == GX_TEV_SUB)) {
        texp->tev.a_bias = (u8)bias;
        texp->tev.a_scale = (u8)scale;
    } else {
        texp->tev.a_bias = 0;
        texp->tev.a_scale = 0;
    }
}

/* Feeds colour input `idx` of the stage with `sel` of `exp`: a fixed value (zero, one, a half, or a multiple of 1/8
 * through the stage's constant colour selection), or a node, whose reference it takes (a stage or constant), or
 * whose swap it records (texture, raster). The node the input had before loses its reference. */
void HSD_TExpColorInSub(PTR(HSD_TETev) tev, s32 sel, PTR(HSD_TExp) exp, s32 idx)
{
    HSD_TEArg prev;
    u8 ksel;
    u8 swap;

    prev = tev->c_in[idx];
    tev->c_in[idx].type = (u8)HSD_TExpGetType(exp);
    tev->c_in[idx].sel = (u8)sel;
    tev->c_in[idx].exp = exp;
    tev->c_in[idx].arg = HSD_TE_UNDEF;

    switch (GC_PATH_SWITCH(sel, colour_selection_path)) {
    case HSD_TE_0:
        tev->c_in[idx].arg = GX_CC_ZERO;
        tev->c_in[idx].type = HSD_TE_ZERO;
        tev->c_in[idx].exp = NULL;
        break;
    case HSD_TE_1:
        tev->c_in[idx].arg = GX_CC_ONE;
        tev->c_in[idx].type = HSD_TE_IMM;
        tev->c_in[idx].exp = NULL;
        break;
    case HSD_TE_4_8:
        tev->c_in[idx].arg = GX_CC_HALF;
        tev->c_in[idx].type = HSD_TE_IMM;
        tev->c_in[idx].exp = NULL;
        break;
    case HSD_TE_1_8:
    case HSD_TE_2_8:
    case HSD_TE_3_8:
    case HSD_TE_5_8:
    case HSD_TE_6_8:
    case HSD_TE_7_8:
        tev->c_in[idx].arg = GX_CC_KONST;
        switch (GC_PATH_JUMP_TABLE(sel - HSD_TE_1_8, 7)) {
        case HSD_TE_1_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_1_8;
            break;
        case HSD_TE_2_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_1_4;
            break;
        case HSD_TE_3_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_3_8;
            break;
        case HSD_TE_5_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_5_8;
            break;
        case HSD_TE_6_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_3_4;
            break;
        case HSD_TE_7_8 - HSD_TE_1_8:
            ksel = GX_TEV_KCSEL_7_8;
            break;
        default:
            TEXP_FAIL(500, texp_assert_zero);
            break;
        }
        /* The original stops when the selection is the one already set, and keeps the old one when it differs. */
        if (GC_FALLS_THROUGH(tev->kcsel == HSD_TE_UNDEF))
            tev->kcsel = ksel;
        else if (GC_FALLS_THROUGH(tev->kcsel == ksel))
            HSD_Panic(GC_TEXT(texp_file, "texp.c"), 505,
                      GC_TEXT(texp_panic_konst, "tev can't select multiple konst input.\n"));
        tev->c_in[idx].type = HSD_TE_KONST;
        break;
    default:
        switch (GC_PATH_SWITCH(tev->c_in[idx].type, input_kind_path)) {
        case HSD_TE_ZERO:
            tev->c_in[idx].type = HSD_TE_ZERO;
            tev->c_in[idx].sel = HSD_TE_0;
            tev->c_in[idx].arg = GX_CC_ZERO;
            break;
        case HSD_TE_TEV:
            TEXP_ASSERT_MSG(521, texp_assert_tev_sel, "sel == HSD_TE_RGB || sel == HSD_TE_A",
                            GC_TAKEN(sel == HSD_TE_RGB) || GC_FALLS_THROUGH(sel == HSD_TE_A));
            TEXP_ASSERT_MSG(523, texp_assert_tev_rgb_clamp, "idx == 3 || sel != HSD_TE_RGB || exp->tev.c_clamp",
                            GC_TAKEN(idx == 3) || GC_TAKEN(sel != HSD_TE_RGB) ||
                                GC_FALLS_THROUGH(exp->tev.c_clamp != 0));
            TEXP_ASSERT_MSG(524, texp_assert_tev_a_clamp, "idx == 3 || sel != HSD_TE_A || exp->tev.a_clamp",
                            GC_TAKEN(idx == 3) || GC_TAKEN(sel != HSD_TE_A) ||
                                GC_FALLS_THROUGH(exp->tev.a_clamp != 0));
            TExpRefInput(tev->c_in[idx].exp, tev->c_in[idx].sel);
            break;
        case HSD_TE_CNST:
            tev->c_in[idx].sel = exp->cnst.comp;
            TExpRefInput(tev->c_in[idx].exp, tev->c_in[idx].sel);
            break;
        case HSD_TE_TEX:
            /* One component is read through a swap that copies it to the three colours. */
            swap = HSD_TE_UNDEF;
            switch (GC_PATH_SWITCH(sel, component_path)) {
            case HSD_TE_RGB:
                tev->c_in[idx].arg = GX_CC_TEXC;
                swap = GX_TEV_SWAP0;
                break;
            case HSD_TE_R:
                tev->c_in[idx].arg = GX_CC_TEXC;
                swap = GX_TEV_SWAP1;
                break;
            case HSD_TE_G:
                tev->c_in[idx].arg = GX_CC_TEXC;
                swap = GX_TEV_SWAP2;
                break;
            case HSD_TE_B:
                tev->c_in[idx].arg = GX_CC_TEXC;
                swap = GX_TEV_SWAP3;
                break;
            case HSD_TE_A:
                tev->c_in[idx].arg = GX_CC_TEXA;
                break;
            default:
                TEXP_FAIL(559, texp_assert_zero);
                break;
            }
            if (GC_FALLS_THROUGH(tev->tex_swap == HSD_TE_UNDEF))
                tev->tex_swap = swap;
            else
                TEXP_ASSERT_MSG(564, texp_assert_tex_swap, "swap == HSD_TE_UNDEF || tev->tex_swap == swap",
                                GC_TAKEN(swap == HSD_TE_UNDEF) || GC_FALLS_THROUGH(tev->tex_swap == swap));
            break;
        case HSD_TE_RAS:
            swap = HSD_TE_UNDEF;
            switch (GC_PATH_SWITCH(sel, component_path)) {
            case HSD_TE_RGB:
                tev->c_in[idx].arg = GX_CC_RASC;
                swap = GX_TEV_SWAP0;
                break;
            case HSD_TE_R:
                tev->c_in[idx].arg = GX_CC_RASC;
                swap = GX_TEV_SWAP1;
                break;
            case HSD_TE_G:
                tev->c_in[idx].arg = GX_CC_RASC;
                swap = GX_TEV_SWAP2;
                break;
            case HSD_TE_B:
                tev->c_in[idx].arg = GX_CC_RASC;
                swap = GX_TEV_SWAP3;
                break;
            case HSD_TE_A:
                tev->c_in[idx].arg = GX_CC_RASA;
                break;
            default:
                TEXP_FAIL(607, texp_assert_zero);
                break;
            }
            if (GC_FALLS_THROUGH(tev->ras_swap == HSD_TE_UNDEF))
                tev->ras_swap = swap;
            else
                TEXP_ASSERT_MSG(612, texp_assert_ras_swap, "swap == HSD_TE_UNDEF || tev->ras_swap == swap",
                                GC_TAKEN(swap == HSD_TE_UNDEF) || GC_FALLS_THROUGH(tev->ras_swap == swap));
            break;
        default:
            TEXP_FAIL(630, texp_assert_zero);
            break;
        }
    }
    GC_CALL(HSD_TExpUnref)(prev.exp, prev.sel);
}

/* Feeds the four colour inputs of a stage. */
void HSD_TExpColorIn(PTR(HSD_TExp) texp, s32 sel_a, PTR(HSD_TExp) exp_a, s32 sel_b, PTR(HSD_TExp) exp_b, s32 sel_c,
                     PTR(HSD_TExp) exp_c, s32 sel_d, PTR(HSD_TExp) exp_d)
{
    TEXP_ASSERT(693, texp_assert_texp, texp);
    TEXP_ASSERT(694, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    GC_CALL(HSD_TExpColorInSub)(GC_ADDRESS_OF(texp->tev), sel_a, exp_a, 0);
    GC_CALL(HSD_TExpColorInSub)(GC_ADDRESS_OF(texp->tev), sel_b, exp_b, 1);
    GC_CALL(HSD_TExpColorInSub)(GC_ADDRESS_OF(texp->tev), sel_c, exp_c, 2);
    GC_CALL(HSD_TExpColorInSub)(GC_ADDRESS_OF(texp->tev), sel_d, exp_d, 3);
}

/* Feeds alpha input `idx` of the stage with `sel` of `exp`, as HSD_TExpColorInSub does a colour input: a fixed
 * value through the stage's constant alpha selection, or a node. */
void HSD_TExpAlphaInSub(PTR(HSD_TETev) tev, s32 sel, PTR(HSD_TExp) exp, s32 idx)
{
    HSD_TEArg prev;
    u8 ksel;

    prev = tev->a_in[idx];
    tev->a_in[idx].sel = (u8)sel;
    tev->a_in[idx].exp = exp;
    tev->a_in[idx].type = (u8)HSD_TExpGetType(exp);
    tev->a_in[idx].arg = HSD_TE_UNDEF;

    switch (GC_PATH_SWITCH(sel, alpha_selection_path)) {
    case HSD_TE_0:
        tev->a_in[idx].type = HSD_TE_ZERO;
        tev->a_in[idx].arg = GX_CA_ZERO;
        tev->a_in[idx].exp = NULL;
        break;
    case HSD_TE_1:
    case HSD_TE_1_8:
    case HSD_TE_2_8:
    case HSD_TE_3_8:
    case HSD_TE_4_8:
    case HSD_TE_5_8:
    case HSD_TE_6_8:
    case HSD_TE_7_8:
        tev->a_in[idx].exp = NULL;
        tev->a_in[idx].arg = GX_CA_KONST;
        switch (GC_PATH_JUMP_TABLE(sel - HSD_TE_1_8, 7)) {
        case HSD_TE_1_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_1_8;
            break;
        case HSD_TE_2_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_1_4;
            break;
        case HSD_TE_3_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_3_8;
            break;
        case HSD_TE_4_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_1_2;
            break;
        case HSD_TE_5_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_5_8;
            break;
        case HSD_TE_6_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_3_4;
            break;
        case HSD_TE_7_8 - HSD_TE_1_8:
            ksel = GX_TEV_KASEL_7_8;
            break;
        default: /* HSD_TE_1 */
            ksel = GX_TEV_KASEL_1;
            break;
        }
        if (GC_FALLS_THROUGH(tev->kasel == HSD_TE_UNDEF))
            tev->kasel = ksel;
        else
            TEXP_ASSERT(750, texp_assert_kasel, tev->kasel == ksel);
        tev->a_in[idx].type = HSD_TE_KONST;
        break;
    default:
        switch (GC_PATH_SWITCH(tev->a_in[idx].type, input_kind_path)) {
        case HSD_TE_ZERO:
            tev->a_in[idx].exp = NULL;
            tev->a_in[idx].type = HSD_TE_ZERO;
            tev->a_in[idx].sel = HSD_TE_0;
            tev->a_in[idx].arg = GX_CA_ZERO;
            break;
        case HSD_TE_TEV:
            TEXP_ASSERT(773, texp_assert_sel_a, sel == HSD_TE_A);
            TEXP_ASSERT_MSG(774, texp_assert_a_clamp, "idx == 3 || exp->tev.a_clamp",
                            GC_TAKEN(idx == 3) || GC_FALLS_THROUGH(exp->tev.a_clamp != 0));
            TExpRefInput(tev->a_in[idx].exp, tev->a_in[idx].sel);
            break;
        case HSD_TE_CNST:
            /* One branch for the whole condition, then the assertion's own test. */
            TEXP_ASSERT_MSG(778, texp_assert_cnst_sel, "sel == HSD_TE_A || sel == HSD_TE_X",
                            GC_TAKEN(sel == HSD_TE_A || sel == HSD_TE_X));
            TEXP_ASSERT(779, texp_assert_cnst_comp, exp->cnst.comp == HSD_TE_X);
            tev->a_in[idx].sel = HSD_TE_X;
            TExpRefInput(tev->a_in[idx].exp, tev->a_in[idx].sel);
            break;
        case HSD_TE_TEX:
            TEXP_ASSERT(784, texp_assert_sel_a, sel == HSD_TE_A);
            tev->a_in[idx].arg = GX_CA_TEXA;
            break;
        case HSD_TE_RAS:
            TEXP_ASSERT(788, texp_assert_sel_a, sel == HSD_TE_A);
            tev->a_in[idx].arg = GX_CA_RASA;
            break;
        default:
            TEXP_FAIL(792, texp_assert_zero);
            break;
        }
    }
    GC_CALL(HSD_TExpUnref)(prev.exp, prev.sel);
}

/* Feeds the four alpha inputs of a stage. */
void HSD_TExpAlphaIn(PTR(HSD_TExp) texp, s32 sel_a, PTR(HSD_TExp) exp_a, s32 sel_b, PTR(HSD_TExp) exp_b, s32 sel_c,
                     PTR(HSD_TExp) exp_c, s32 sel_d, PTR(HSD_TExp) exp_d)
{
    TEXP_ASSERT(823, texp_assert_texp, texp);
    TEXP_ASSERT(824, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    GC_CALL(HSD_TExpAlphaInSub)(GC_ADDRESS_OF(texp->tev), sel_a, exp_a, 0);
    GC_CALL(HSD_TExpAlphaInSub)(GC_ADDRESS_OF(texp->tev), sel_b, exp_b, 1);
    GC_CALL(HSD_TExpAlphaInSub)(GC_ADDRESS_OF(texp->tev), sel_c, exp_c, 2);
    GC_CALL(HSD_TExpAlphaInSub)(GC_ADDRESS_OF(texp->tev), sel_d, exp_d, 3);
}

/* Sets the texture and the colour channel a stage reads (GX_COLOR_NULL, 0xFF: none). */
void HSD_TExpOrder(PTR(HSD_TExp) texp, PTR(HSD_TObj) tex, s32 chan)
{
    TEXP_ASSERT(839, texp_assert_texp, texp);
    TEXP_ASSERT(840, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    texp->tev.tex = tex;
    if (GC_FALLS_THROUGH(chan == 0xFF)) {
        texp->tev.chan = 0xFF;
        return;
    }
    texp->tev.chan = (u8)chan;
}

#if GC_ORIGINAL_COMPILER
/* The GX arguments of the alpha, then of the colour, of colour registers 4-7 for a colour input (GX_CC_A0, _A1, _A2,
 * _APREV; GX_CC_C0...), and of their alpha for an alpha input (GX_CA_A0...). */
u32 register_alpha_args[4] = { 3, 5, 7, 1 };
u32 register_colour_args[4] = { 2, 4, 6, 0 };
u32 register_alpha_input_args[4] = { 1, 2, 3, 0 };
/* The constant colour selections of constant registers 0-3: one component (red, green, blue, alpha:
 * GX_TEV_KCSEL_K0_R...), then the whole colour (GX_TEV_KCSEL_K0...); then the constant alpha selections of one
 * component (GX_TEV_KASEL_K0_R...). */
u32 konst_component_colour_sel[4][4] = {
    { 0x10, 0x14, 0x18, 0x1C }, { 0x11, 0x15, 0x19, 0x1D }, { 0x12, 0x16, 0x1A, 0x1E }, { 0x13, 0x17, 0x1B, 0x1F }
};
u32 konst_colour_sel[4] = { 0x0C, 0x0D, 0x0E, 0x0F };
u32 konst_component_alpha_sel[4][4] = {
    { 0x10, 0x14, 0x18, 0x1C }, { 0x11, 0x15, 0x19, 0x1D }, { 0x12, 0x16, 0x1A, 0x1E }, { 0x13, 0x17, 0x1B, 0x1F }
};
#endif

/* Feeds colour input `idx` of the stage from a colour register (4-7): the one its constant is assigned to, or the
 * first free one, then reserved in `res` (its alpha for a one-component constant, its colour otherwise). 0 on
 * success, -1 if the constant is assigned to a constant register (0-3) or no colour register is free. */
s32 AssignColorReg(PTR(HSD_TETev) tev, s32 idx, PTR(HSD_TExpRes) res)
{
    PTR(HSD_TECnst) cnst;
    s32 i;

    cnst = GC_ADDRESS_OF(tev->c_in[idx].exp->cnst);
    if (GC_FALLS_THROUGH(cnst->reg != HSD_TE_UNDEF)) {
        if (GC_FALLS_THROUGH(cnst->reg < 4))
            return -1;
        tev->c_in[idx].type = HSD_TE_IMM;
        if (GC_FALLS_THROUGH(cnst->comp == HSD_TE_X))
            tev->c_in[idx].arg = (u8)register_alpha_args[cnst->reg - 4];
        else
            tev->c_in[idx].arg = (u8)register_colour_args[cnst->reg - 4];
        return 0;
    }
    if (GC_FALLS_THROUGH(cnst->comp == HSD_TE_X)) {
        for (i = 4; i < 8; i++) {
            if (GC_FALLS_THROUGH(res->reg[i].alpha == 0)) {
                res->reg[i].alpha = 1;
                cnst->reg = (u8)i;
                cnst->idx = 3; /* the register's alpha */
                tev->c_in[idx].type = HSD_TE_IMM;
                tev->c_in[idx].arg = (u8)register_alpha_args[i - 4];
                return 0;
            }
            GC_TAKEN(i + 1 < 8);
        }
    } else {
        for (i = 4; i < 8; i++) {
            if (GC_FALLS_THROUGH(res->reg[i].color == 0)) {
                res->reg[i].color = 3;
                cnst->reg = (u8)i;
                cnst->idx = 0;
                tev->c_in[idx].type = HSD_TE_IMM;
                tev->c_in[idx].arg = (u8)register_colour_args[i - 4];
                return 0;
            }
            GC_TAKEN(i + 1 < 8);
        }
    }
    return -1;
}

/* Feeds alpha input `idx` of the stage from the alpha of a colour register (4-7), as AssignColorReg does a colour
 * input (inlined in the original). */
static inline s32 AssignAlphaReg(PTR(HSD_TETev) tev, s32 idx, PTR(HSD_TExpRes) res)
{
    PTR(HSD_TECnst) cnst;
    s32 i;

    cnst = GC_ADDRESS_OF(tev->a_in[idx].exp->cnst);
    if (GC_FALLS_THROUGH(cnst->reg != HSD_TE_UNDEF)) {
        if (GC_FALLS_THROUGH(cnst->reg < 4))
            return -1;
        tev->a_in[idx].type = HSD_TE_IMM;
        tev->a_in[idx].arg = (u8)register_alpha_input_args[cnst->reg - 4];
        return 0;
    }
    for (i = 4; i < 8; i++) {
        if (GC_FALLS_THROUGH(res->reg[i].alpha == 0)) {
            res->reg[i].alpha = 1;
            cnst->reg = (u8)i;
            cnst->idx = 3; /* the register's alpha */
            tev->a_in[idx].type = HSD_TE_IMM;
            tev->a_in[idx].arg = (u8)register_alpha_input_args[i - 4];
            return 0;
        }
        GC_TAKEN(i + 1 < 8);
    }
    return -1;
}

/* Feeds colour input `idx` of the stage from a constant register (0-3) through the stage's constant colour
 * selection: the register its constant is assigned to, or one reserved in `res`. A one-component constant takes the
 * alpha of register 1-3 if one is free, otherwise the next free colour component of register 0-3; a colour constant
 * takes the first register 0-3 whose colour is unused. 0 on success, -1 if the constant is assigned to a colour
 * register (4-7) or nothing is free. */
s32 AssignColorKonst(PTR(HSD_TETev) tev, s32 idx, PTR(HSD_TExpRes) res)
{
    PTR(HSD_TECnst) cnst;
    s32 i;

    cnst = GC_ADDRESS_OF(tev->c_in[idx].exp->cnst);
    if (GC_FALLS_THROUGH(cnst->reg != HSD_TE_UNDEF)) {
        if (GC_FALLS_THROUGH(cnst->reg >= 4))
            return -1;
        if (GC_FALLS_THROUGH(cnst->comp == HSD_TE_X)) {
            tev->kcsel = (u8)konst_component_colour_sel[cnst->reg][cnst->idx];
            tev->c_in[idx].type = HSD_TE_KONST;
            tev->c_in[idx].arg = GX_CC_KONST;
        } else {
            tev->kcsel = (u8)konst_colour_sel[cnst->reg];
            tev->c_in[idx].type = HSD_TE_KONST;
            tev->c_in[idx].arg = GX_CC_KONST;
        }
        return 0;
    }
    if (GC_FALLS_THROUGH(cnst->comp == HSD_TE_X)) {
        for (i = 1; i < 4; i++) {
            if (GC_FALLS_THROUGH(res->reg[i].alpha == 0)) {
                res->reg[i].alpha = 1;
                cnst->reg = (u8)i;
                cnst->idx = 3; /* the register's alpha */
                tev->kcsel = (u8)konst_component_colour_sel[cnst->reg][cnst->idx];
                tev->c_in[idx].type = HSD_TE_KONST;
                tev->c_in[idx].arg = GX_CC_KONST;
                return 0;
            }
            GC_TAKEN(i + 1 < 4);
        }
        for (i = 0; i < 4; i++) {
            if (GC_FALLS_THROUGH(res->reg[i].color < 3)) {
                cnst->reg = (u8)i;
                cnst->idx = res->reg[i].color++;
                tev->kcsel = (u8)konst_component_colour_sel[cnst->reg][cnst->idx];
                tev->c_in[idx].type = HSD_TE_KONST;
                tev->c_in[idx].arg = GX_CC_KONST;
                return 0;
            }
            GC_TAKEN(i + 1 < 4);
        }
    } else {
        for (i = 0; i < 4; i++) {
            if (GC_FALLS_THROUGH(res->reg[i].color == 0)) {
                res->reg[i].color = 3;
                cnst->reg = (u8)i;
                cnst->idx = 0;
                tev->kcsel = (u8)konst_colour_sel[cnst->reg];
                tev->c_in[idx].type = HSD_TE_KONST;
                tev->c_in[idx].arg = GX_CC_KONST;
                return 0;
            }
            GC_TAKEN(i + 1 < 4);
        }
    }
    return -1;
}

/* Feeds alpha input `idx` of the stage from one component of a constant register (0-3) through the stage's constant
 * alpha selection: the register its constant is assigned to, or the alpha of a free register 1-3, or the next free
 * colour component of register 0-3. 0 on success, -1 if the constant is assigned to a colour register (4-7) or
 * nothing is free. */
s32 AssignAlphaKonst(PTR(HSD_TETev) tev, s32 idx, PTR(HSD_TExpRes) res)
{
    PTR(HSD_TECnst) cnst;
    s32 i;

    cnst = GC_ADDRESS_OF(tev->a_in[idx].exp->cnst);
    if (GC_FALLS_THROUGH(cnst->reg != HSD_TE_UNDEF)) {
        if (GC_FALLS_THROUGH(cnst->reg >= 4))
            return -1;
        tev->kasel = (u8)konst_component_alpha_sel[cnst->reg][cnst->idx];
        tev->a_in[idx].type = HSD_TE_KONST;
        tev->a_in[idx].arg = GX_CA_KONST;
        return 0;
    }
    for (i = 1; i < 4; i++) {
        if (GC_FALLS_THROUGH(res->reg[i].alpha == 0)) {
            res->reg[i].alpha = 1;
            cnst->reg = (u8)i;
            cnst->idx = 3; /* the register's alpha */
            tev->kasel = (u8)konst_component_alpha_sel[cnst->reg][cnst->idx];
            tev->a_in[idx].type = HSD_TE_KONST;
            tev->a_in[idx].arg = GX_CA_KONST;
            return 0;
        }
        GC_TAKEN(i + 1 < 4);
    }
    for (i = 0; i < 4; i++) {
        if (GC_FALLS_THROUGH(res->reg[i].color < 3)) {
            cnst->reg = (u8)i;
            cnst->idx = res->reg[i].color++;
            tev->kasel = (u8)konst_component_alpha_sel[cnst->reg][cnst->idx];
            tev->a_in[idx].type = HSD_TE_KONST;
            tev->a_in[idx].arg = GX_CA_KONST;
            return 0;
        }
        GC_TAKEN(i + 1 < 4);
    }
    return -1;
}

/* True if the stage's colour only passes input d through (add, a = b = 0, no bias, no scale). */
static inline s32 IsThroughColor(PTR(HSD_TExp) texp)
{
    s32 r0, r1, r2, result;

    result = 0, r2 = 0, r1 = 0, r0 = 0;
    if (GC_FALLS_THROUGH(texp->tev.c_op == GX_TEV_ADD) && GC_FALLS_THROUGH(texp->tev.c_in[0].sel == HSD_TE_0))
        r0 = 1;
    if (r0 && GC_FALLS_THROUGH(texp->tev.c_in[1].sel == HSD_TE_0))
        r1 = 1;
    if (r1 && GC_FALLS_THROUGH(texp->tev.c_bias == 0))
        r2 = 1;
    if (r2 && GC_FALLS_THROUGH(texp->tev.c_scale == 0))
        result = 1;
    return result;
}

/* True if the stage's alpha only passes input d through. */
static inline s32 IsThroughAlpha(PTR(HSD_TExp) texp)
{
    s32 r0, r1, r2, result;

    result = 0, r2 = 0, r1 = 0, r0 = 0;
    if (GC_FALLS_THROUGH(texp->tev.a_op == GX_TEV_ADD) && GC_FALLS_THROUGH(texp->tev.a_in[0].sel == HSD_TE_0))
        r0 = 1;
    if (r0 && GC_FALLS_THROUGH(texp->tev.a_in[1].sel == HSD_TE_0))
        r1 = 1;
    if (r1 && GC_FALLS_THROUGH(texp->tev.a_bias == 0))
        r2 = 1;
    if (r2 && GC_FALLS_THROUGH(texp->tev.a_scale == 0))
        result = 1;
    return result;
}

/* Assigns a register to every constant input of a stage whose results are used: a constant register through the
 * stage's constant selection when it is free, otherwise a colour register (input d of a pass-through stage tries a
 * colour register first). 0 on success, a negative value if nothing is left. The first loops of each part test their
 * bound at the end of an iteration (GC_TAKEN(i + 1 < 4)); the last ones, entered with i = 4, test it first. */
s32 TExpAssignReg(PTR(HSD_TExp) texp, PTR(HSD_TExpRes) res)
{
    s32 i;
    s32 val;
    PTR(HSD_TETev) tev;

    tev = GC_ADDRESS_OF(texp->tev);
    if (GC_FALLS_THROUGH(tev->c_ref > 0)) {
        if (GC_FALLS_THROUGH(tev->kcsel != HSD_TE_UNDEF)) {
            for (i = 0; i < 4; i++) {
                if (GC_FALLS_THROUGH(tev->c_in[i].type == HSD_TE_CNST) &&
                    GC_FALLS_THROUGH((val = GC_CALL(AssignColorReg)(tev, i, res)) < 0)) {
                    TEXP_ASSERT_MSG(1149, texp_assert_val, "val >= 0", val >= 0);
                    return val;
                }
                GC_TAKEN(i + 1 < 4);
            }
        } else {
            if (GC_FALLS_THROUGH(IsThroughColor(texp)) && GC_FALLS_THROUGH(tev->c_in[3].type == HSD_TE_CNST)) {
                if (GC_FALLS_THROUGH(GC_CALL(AssignColorReg)(tev, 3, res) < 0) &&
                    GC_FALLS_THROUGH((val = GC_CALL(AssignColorKonst)(tev, 3, res)) < 0)) {
                    TEXP_ASSERT_MSG(1161, texp_assert_val, "val >= 0", val >= 0);
                    return val;
                }
            } else {
                for (i = 0; i < 4; i++) {
                    if (GC_FALLS_THROUGH(tev->c_in[i].type == HSD_TE_CNST)) {
                        if (GC_FALLS_THROUGH(GC_CALL(AssignColorKonst)(tev, i, res) < 0) &&
                            GC_FALLS_THROUGH((val = GC_CALL(AssignColorReg)(tev, i, res)) < 0)) {
                            TEXP_ASSERT_MSG(1174, texp_assert_val, "val >= 0", val >= 0);
                            return val;
                        }
                    }
                    GC_TAKEN(i + 1 < 4);
                }
                for (; GC_TAKEN(i < 4); i++) {
                    if (GC_FALLS_THROUGH(tev->c_in[i].type == HSD_TE_CNST) &&
                        GC_FALLS_THROUGH((val = GC_CALL(AssignColorReg)(tev, i, res)) < 0)) {
                        TEXP_ASSERT_MSG(1183, texp_assert_val, "val >= 0", val >= 0);
                        return val;
                    }
                }
            }
        }
    }
    if (GC_FALLS_THROUGH(tev->a_ref > 0)) {
        if (GC_FALLS_THROUGH(tev->kasel != HSD_TE_UNDEF)) {
            for (i = 0; i < 4; i++) {
                if (GC_FALLS_THROUGH(tev->a_in[i].type == HSD_TE_CNST) &&
                    GC_FALLS_THROUGH((val = AssignAlphaReg(tev, i, res)) < 0)) {
                    TEXP_ASSERT_MSG(1199, texp_assert_val, "val >= 0", val >= 0);
                    return val;
                }
                GC_TAKEN(i + 1 < 4);
            }
        } else {
            if (GC_FALLS_THROUGH(IsThroughAlpha(texp)) && GC_FALLS_THROUGH(tev->a_in[3].type == HSD_TE_CNST)) {
                if (GC_FALLS_THROUGH(AssignAlphaReg(tev, 3, res) < 0) &&
                    GC_FALLS_THROUGH((val = GC_CALL(AssignAlphaKonst)(tev, 3, res)) < 0)) {
                    TEXP_ASSERT_MSG(1211, texp_assert_val, "val >= 0", val >= 0);
                    return val;
                }
            } else {
                for (i = 0; i < 4; i++) {
                    if (GC_FALLS_THROUGH(tev->a_in[i].type == HSD_TE_CNST)) {
                        if (GC_FALLS_THROUGH(GC_CALL(AssignAlphaKonst)(tev, i, res) < 0) &&
                            GC_FALLS_THROUGH((val = AssignAlphaReg(tev, i, res)) < 0)) {
                            TEXP_ASSERT_MSG(1224, texp_assert_val, "val >= 0", val >= 0);
                            return val;
                        }
                    }
                    GC_TAKEN(i + 1 < 4);
                }
                for (; GC_TAKEN(i < 4); i++) {
                    if (GC_FALLS_THROUGH(tev->a_in[i].type == HSD_TE_CNST) &&
                        GC_FALLS_THROUGH((val = AssignAlphaReg(tev, i, res)) < 0)) {
                        TEXP_ASSERT_MSG(1233, texp_assert_val, "val >= 0", val >= 0);
                        return val;
                    }
                }
            }
        }
    }
    return 0;
}

#if GC_ORIGINAL_COMPILER
/* The output register of a stage by its destination: GX_TEVREG0, GX_TEVREG1, GX_TEVREG2, GX_TEVPREV. */
u32 stage_output_register[4] = { 1, 2, 3, 0 };
#endif

/* A stage setting, or `undefined_value` when it was never set (HSD_TE_UNDEF). */
static inline u32 TExpSetting(u8 value, u32 undefined_value)
{
    u32 setting = value;

    if (GC_FALLS_THROUGH(setting == HSD_TE_UNDEF))
        setting = undefined_value;
    return setting;
}

/* Fills the description of one compiled stage from its node: the texture and channel it reads, its swaps and
 * constant selections, then its colour and alpha settings. A result nobody uses becomes "add zero to the previous
 * stage's result" (or to zero for the first such stage: `init_cprev`, `init_aprev`). */
void TExp2TevDesc(PTR(HSD_TExp) texp, PTR(HSD_TExpTevDesc) desc, PTR(BE(s32)) init_cprev, PTR(BE(s32)) init_aprev)
{
    PTR(HSD_TETev) tev;
    PTR(HSD_TevDesc) tevdesc;

    TEXP_ASSERT(1289, texp_assert_texp, texp);
    TEXP_ASSERT(1290, texp_assert_desc, desc);
    TEXP_ASSERT(1291, texp_assert_is_tev, HSD_TExpGetType(texp) == HSD_TE_TEV);
    tev = GC_ADDRESS_OF(texp->tev);
    tevdesc = GC_ADDRESS_OF(desc->desc);
    tevdesc->next = NULL;
    tevdesc->flags = 1;
    desc->tobj = tev->tex;
    if (GC_FALLS_THROUGH(tev->tex == NULL)) {
        tevdesc->coord = HSD_TE_UNDEF;
        tevdesc->map = HSD_TE_UNDEF;
    }
    tevdesc->color = TExpSetting(tev->chan, HSD_TE_UNDEF);
    tevdesc->tevconf.ras_swap = TExpSetting(tev->ras_swap, 0);
    tevdesc->tevconf.tex_swap = TExpSetting(tev->tex_swap, 0);
    tevdesc->tevconf.kcsel = TExpSetting(tev->kcsel, 0);
    tevdesc->tevconf.kasel = TExpSetting(tev->kasel, 0);

    if (GC_TAKEN(tev->c_op == HSD_TE_UNDEF) ||
        (GC_FALLS_THROUGH(tev->c_ref == 0) && GC_FALLS_THROUGH(tev->a_op != 8) && GC_FALLS_THROUGH(tev->a_op != 9) &&
         GC_FALLS_THROUGH(tev->a_op != 0xA) && GC_FALLS_THROUGH(tev->a_op != 0xB) &&
         GC_FALLS_THROUGH(tev->a_op != 0xC) && GC_FALLS_THROUGH(tev->a_op != 0xD))) {
        tevdesc->tevconf.clr_op = GX_TEV_ADD;
        tevdesc->tevconf.clr_a = GX_CC_ZERO;
        tevdesc->tevconf.clr_b = GX_CC_ZERO;
        tevdesc->tevconf.clr_c = GX_CC_ZERO;
        if (GC_FALLS_THROUGH(*init_cprev != 0)) {
            *init_cprev = 0;
            tevdesc->tevconf.clr_d = GX_CC_ZERO;
        } else {
            tevdesc->tevconf.clr_d = GX_CC_CPREV;
        }
        tevdesc->tevconf.clr_scale = 0;
        tevdesc->tevconf.clr_bias = 0;
        tevdesc->tevconf.clr_clamp = 0;
        tevdesc->tevconf.clr_out_reg = 0;
    } else {
        tevdesc->tevconf.clr_op = tev->c_op;
        tevdesc->tevconf.clr_a = TExpSetting(tev->c_in[0].arg, GX_CC_ZERO);
        tevdesc->tevconf.clr_b = TExpSetting(tev->c_in[1].arg, GX_CC_ZERO);
        tevdesc->tevconf.clr_c = TExpSetting(tev->c_in[2].arg, GX_CC_ZERO);
        tevdesc->tevconf.clr_d = TExpSetting(tev->c_in[3].arg, GX_CC_ZERO);
        tevdesc->tevconf.clr_scale = TExpSetting(tev->c_scale, 0);
        tevdesc->tevconf.clr_bias = TExpSetting(tev->c_bias, 0);
        tevdesc->tevconf.clr_clamp = tev->c_clamp != 0 ? 1 : 0;
        TEXP_ASSERT(1354, texp_assert_c_dst, tev->c_dst != HSD_TE_UNDEF);
        tevdesc->tevconf.clr_out_reg = stage_output_register[tev->c_dst];
        if (GC_FALLS_THROUGH(tevdesc->tevconf.clr_out_reg == 0))
            *init_cprev = 0;
    }

    if (GC_TAKEN(tev->a_op == HSD_TE_UNDEF) || GC_FALLS_THROUGH(tev->a_ref == 0)) {
        tevdesc->tevconf.alpha_op = GX_TEV_ADD;
        tevdesc->tevconf.alpha_a = GX_CA_ZERO;
        tevdesc->tevconf.alpha_b = GX_CA_ZERO;
        tevdesc->tevconf.alpha_c = GX_CA_ZERO;
        if (GC_FALLS_THROUGH(*init_aprev != 0)) {
            *init_aprev = 0;
            tevdesc->tevconf.alpha_d = GX_CA_ZERO;
        } else {
            tevdesc->tevconf.alpha_d = GX_CA_APREV;
        }
        tevdesc->tevconf.alpha_scale = 0;
        tevdesc->tevconf.alpha_bias = 0;
        tevdesc->tevconf.alpha_clamp = 0;
        tevdesc->tevconf.alpha_out_reg = 0;
    } else {
        tevdesc->tevconf.alpha_op = tev->a_op;
        tevdesc->tevconf.alpha_a = TExpSetting(tev->a_in[0].arg, GX_CA_ZERO);
        tevdesc->tevconf.alpha_b = TExpSetting(tev->a_in[1].arg, GX_CA_ZERO);
        tevdesc->tevconf.alpha_c = TExpSetting(tev->a_in[2].arg, GX_CA_ZERO);
        tevdesc->tevconf.alpha_d = TExpSetting(tev->a_in[3].arg, GX_CA_ZERO);
        tevdesc->tevconf.alpha_scale = TExpSetting(tev->a_scale, 0);
        tevdesc->tevconf.alpha_bias = TExpSetting(tev->a_bias, 0);
        tevdesc->tevconf.alpha_clamp = tev->a_clamp != 0 ? 1 : 0;
        TEXP_ASSERT(1390, texp_assert_a_dst, tev->a_dst != HSD_TE_UNDEF);
        tevdesc->tevconf.alpha_out_reg = stage_output_register[tev->a_dst];
        if (GC_FALLS_THROUGH(tevdesc->tevconf.alpha_out_reg == 0))
            *init_aprev = 0;
    }
    tevdesc->tevconf.mode = GX_TC_LINEAR;
}

#if GC_ORIGINAL_COMPILER
/* The registers HSD_TExpSetReg loads: constant colours 0-3 (GX_KCOLOR0...), colour registers 4-6 (GX_TEVREG0...). */
u32 colour_register_id[7] = { 0, 1, 2, 3, 1, 2, 3 };
#endif

/* A colour component computed from a constant's value, clamped to [0, 255]. */
static inline s32 HSD_ClampColorByte(s32 value)
{
    if (value > 255)
        return 255;
    return value < 0 ? 0 : value;
}

/* Loads the registers the constants of the list are assigned to: the constant colours (0-3) with GXSetTevKColor and
 * the colour registers (4-6) with GXSetTevColor, each from the values of its constants (a whole colour, or one
 * component), converted to bytes from their type (floats scaled by 255). */
void HSD_TExpSetReg(PTR(HSD_TExp) clist)
{
    GXColor color[8];
    GXColor rgb;
    u32 done;
    s32 i;
    s32 red;
    s32 green;
    s32 blue;
    u8 value;
    PTR(HSD_TECnst) cnst;

    done = 0;
    for (; clist != NULL; clist = clist->cnst.next) {
        TEXP_ASSERT(1414, texp_assert_clist_type, clist->type == HSD_TE_CNST);
        cnst = GC_ADDRESS_OF(clist->cnst);
        if (cnst->reg >= 8)
            continue;
        done |= 1 << cnst->reg;
        if (cnst->comp == HSD_TE_RGB) {
            switch (cnst->ctype) {
            case HSD_TE_U8:
                /* The colour of the value, the register's alpha kept. */
                rgb = *GC_PTR_CAST(GXColor, cnst->val);
                rgb.a = color[cnst->reg].a;
                color[cnst->reg] = rgb;
                break;
            case HSD_TE_U32: {
                PTR(BE(u32)) words = GC_PTR_CAST(BE(u32), cnst->val);
                color[cnst->reg].r = words[0] < 0x100 ? (u32)words[0] : 0xFF;
                color[cnst->reg].g = words[1] < 0x100 ? (u32)words[1] : 0xFF;
                color[cnst->reg].b = words[2] < 0x100 ? (u32)words[2] : 0xFF;
                break;
            }
            default:
                switch (cnst->ctype) {
                case HSD_TE_U16:
                    red = GC_PTR_CAST(BE(u16), cnst->val)[0];
                    green = GC_PTR_CAST(BE(u16), cnst->val)[1];
                    blue = GC_PTR_CAST(BE(u16), cnst->val)[2];
                    break;
                case HSD_TE_F32:
                    red = GC_FCTIWZ(GC_FMULS(255.0F, GC_PTR_CAST(BE(f32), cnst->val)[0]));
                    green = GC_FCTIWZ(GC_FMULS(255.0F, GC_PTR_CAST(BE(f32), cnst->val)[1]));
                    blue = GC_FCTIWZ(GC_FMULS(255.0F, GC_PTR_CAST(BE(f32), cnst->val)[2]));
                    break;
                default:
                    red = GC_FCTIWZ(GC_FMUL(255.0, GC_PTR_CAST(BE(f64), cnst->val)[0]));
                    green = GC_FCTIWZ(GC_FMUL(255.0, GC_PTR_CAST(BE(f64), cnst->val)[1]));
                    blue = GC_FCTIWZ(GC_FMUL(255.0, GC_PTR_CAST(BE(f64), cnst->val)[2]));
                    break;
                }
                color[cnst->reg].r = (u8)HSD_ClampColorByte(red);
                color[cnst->reg].g = (u8)HSD_ClampColorByte(green);
                color[cnst->reg].b = (u8)HSD_ClampColorByte(blue);
                break;
            }
        } else {
            switch (cnst->ctype) {
            case HSD_TE_U8:
                value = *GC_PTR_CAST(BE(u8), cnst->val);
                break;
            case HSD_TE_U16:
                value = (u8)HSD_ClampColorByte(*GC_PTR_CAST(BE(u16), cnst->val));
                break;
            case HSD_TE_U32:
                value = (u8)HSD_ClampColorByte(*GC_PTR_CAST(BE(s32), cnst->val));
                break;
            case HSD_TE_F32:
                value = (u8)HSD_ClampColorByte(GC_FCTIWZ(GC_FMULS(255.0F, *GC_PTR_CAST(BE(f32), cnst->val))));
                break;
            default:
                value = (u8)HSD_ClampColorByte(GC_FCTIWZ(GC_FMUL(255.0, *GC_PTR_CAST(BE(f64), cnst->val))));
                break;
            }
            if (cnst->reg < 4) {
                switch (cnst->idx) {
                case 0:
                    color[cnst->reg].r = value;
                    break;
                case 1:
                    color[cnst->reg].g = value;
                    break;
                case 2:
                    color[cnst->reg].b = value;
                    break;
                default:
                    color[cnst->reg].a = value;
                    break;
                }
            } else if (cnst->idx == 3) {
                color[cnst->reg].a = value;
            } else {
                color[cnst->reg].r = value;
                color[cnst->reg].g = value;
                color[cnst->reg].b = value;
            }
        }
    }

    if (done != 0) {
        GXPixModeSync();
        for (i = 0; i < 4; i++) {
            if (done & (1 << i))
                GXSetTevKColor(colour_register_id[i], color[i]);
        }
        for (i = 4; i < 7; i++) {
            if (done & (1 << i))
                GXSetTevColor(colour_register_id[i], color[i]);
        }
        HSD_StateInvalidate(0x10);
        GXPixModeSync();
    }
}

/* Loads the constants' registers, then sets up each compiled stage, with the map and coordinates of its texture. */
void HSD_TExpSetupTev(PTR(HSD_TExpTevDesc) tevdesc, PTR(HSD_TExp) texp)
{
    TEXP_SET_REG(texp);
    for (; GC_TAKEN(tevdesc != NULL); tevdesc = GC_PTR_CAST(HSD_TExpTevDesc, tevdesc->desc.next)) {
        if (GC_FALLS_THROUGH(tevdesc->tobj != NULL)) {
            tevdesc->desc.map = tevdesc->tobj->id;
            tevdesc->desc.coord = tevdesc->tobj->coord;
        }
        HSD_StateAssignTev();
        HSD_SetupTevStage(GC_ADDRESS_OF(tevdesc->desc));
    }
}

/* Compiles the expression `texp` into TEV stage descriptions (`*tevdesc`, in order): simplifies it, orders its stages
 * by their dependencies, assigns the constants to registers, then describes each stage. The stages are freed from
 * the list, and the constants nobody references. Returns the number of stages. */
s32 HSD_TExpCompile(PTR(HSD_TExp) texp, PTR(PTR(HSD_TExpTevDesc)) tevdesc, PTR(PTR(HSD_TExp)) texp_list)
{
    s32 num;
    s32 i;
    s32 val;
    GC_GUEST_LOCAL(HSD_TExpRes, res);
    GC_GUEST_LOCAL(TExpOrder, order);
    GC_GUEST_LOCAL(TExpDagList, list);
    GC_GUEST_LOCAL(BE(s32), init_cprev);
    GC_GUEST_LOCAL(BE(s32), init_aprev);
    PTR(HSD_TExpTevDesc) tdesc;

    init_cprev = 1;
    init_aprev = 1;
    TEXP_ASSERT(1616, texp_assert_tevdesc, tevdesc);
    TEXP_ASSERT_MSG(1617, texp_assert_list, "texp_list", texp_list);
    memset(GC_ADDRESS_OF(res), 0, sizeof(HSD_TExpRes));
    TEXP_REF_ROOT(texp, HSD_TE_RGB);
    TEXP_REF_ROOT(texp, HSD_TE_A);
    HSD_TExpSimplify(texp);

    num = HSD_TExpMakeDag(texp, GC_ADDRESS_OF(list[0]));
    HSD_TExpSchedule(num, GC_ADDRESS_OF(list[0]), GC_ADDRESS_OF(order[0]), GC_ADDRESS_OF(res));
    for (i = 0; GC_TAKEN(i < num); i++) { /* tested at the bottom only, as the next two loops */
        val = GC_CALL(TExpAssignReg)(order[i], GC_ADDRESS_OF(res));
        TEXP_ASSERT_MSG(1649, texp_assert_val, "val >= 0", val >= 0);
    }
    for (i = num - 1; GC_TAKEN(i >= 0); i--)
        HSD_TExpSimplify2(order[i]);

    num = HSD_TExpMakeDag(texp, GC_ADDRESS_OF(list[0]));
    HSD_TExpSchedule(num, GC_ADDRESS_OF(list[0]), GC_ADDRESS_OF(order[0]), GC_ADDRESS_OF(res));
    *tevdesc = NULL;
    for (i = 0; GC_TAKEN(i < num); i++) {
        tdesc = GC_PTR_CAST(HSD_TExpTevDesc, hsdAllocMemPiece(sizeof(HSD_TExpTevDesc)));
        tdesc->desc.stage = HSD_Index2TevStage(i);
        GC_CALL(TExp2TevDesc)(order[num - i - 1], tdesc, GC_ADDRESS_OF(init_cprev), GC_ADDRESS_OF(init_aprev));
        tdesc->desc.next = GC_PTR_CAST(HSD_TevDesc, *tevdesc);
        *tevdesc = tdesc;
    }
    *texp_list = GC_CALL(HSD_TExpFreeList)(*texp_list, HSD_TE_TEV, 1);
    *texp_list = GC_CALL(HSD_TExpFreeList)(*texp_list, HSD_TE_CNST, 0);
    return num;
}

/* Frees a list of compiled stages. */
void HSD_TExpFreeTevDesc(PTR(HSD_TExpTevDesc) tdesc)
{
    PTR(HSD_TExpTevDesc) next;

    while (GC_TAKEN(tdesc != NULL)) {
        next = GC_PTR_CAST(HSD_TExpTevDesc, tdesc->desc.next);
        hsdFreeMemPiece(tdesc, sizeof(HSD_TExpTevDesc));
        tdesc = next;
    }
}
