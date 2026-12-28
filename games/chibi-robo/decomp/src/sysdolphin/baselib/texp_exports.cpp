// Clang companion of texp.c (HSD TEV expressions): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles texp.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as mobj_exports.cpp). Never compiled by the original compiler.
//
// Exported: the functions whose every conditional branch of the original is marked (flag_path_marked); the others
// stay disabled in functions.tsv (reasons there) and are not exported.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_texp {

#include "texp.h"

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the products of HSD_TExpSetReg (GC_FMULS,
// GC_FMUL) are computed as the console does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

static_assert(sizeof(GXColor) == 4, "GXColor is passed by value in one word");
static_assert(offsetof(HSD_TObj, id) == 0xC && offsetof(HSD_TObj, coord) == 0xA4,
              "field offsets of HSD_TObj read by HSD_TExpSetupTev");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
using lookup_row = gc::array<BE(u32), 4>;
constexpr gc::global<lookup_row, global_id::hsd_texp_register_alpha_args> register_alpha_args_global{};
constexpr gc::global<lookup_row, global_id::hsd_texp_register_colour_args> register_colour_args_global{};
constexpr gc::global<lookup_row, global_id::hsd_texp_register_alpha_input_args> register_alpha_input_args_global{};
constexpr gc::global<gc::array<lookup_row, 4>, global_id::hsd_texp_konst_component_colour_sel>
    konst_component_colour_sel_global{};
constexpr gc::global<lookup_row, global_id::hsd_texp_konst_colour_sel> konst_colour_sel_global{};
constexpr gc::global<gc::array<lookup_row, 4>, global_id::hsd_texp_konst_component_alpha_sel>
    konst_component_alpha_sel_global{};
constexpr gc::global<lookup_row, global_id::hsd_texp_stage_output_register> stage_output_register_global{};
constexpr gc::global<gc::array<BE(u32), 7>, global_id::hsd_texp_colour_register_id> colour_register_id_global{};
#define register_alpha_args (*register_alpha_args_global)
#define register_colour_args (*register_colour_args_global)
#define register_alpha_input_args (*register_alpha_input_args_global)
#define konst_component_colour_sel (*konst_component_colour_sel_global)
#define konst_colour_sel (*konst_colour_sel_global)
#define konst_component_alpha_sel (*konst_component_alpha_sel_global)
#define stage_output_register (*stage_output_register_global)
#define colour_register_id (*colour_register_id_global)

// Texts the unit passes to the assertion and panic functions (GC_TEXT names of texp.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_texp_assert_file> texp_file{};
constexpr text<5, global_id::hsd_texp_assert_texp> texp_assert_texp{};
constexpr text<2, global_id::hsd_texp_assert_zero> texp_assert_zero{};
constexpr text<0xA, global_id::hsd_texp_assert_list> texp_assert_list{};
constexpr text<0x19, global_id::hsd_texp_assert_ctype> texp_assert_ctype{};
constexpr text<0x24, global_id::hsd_texp_assert_is_tev> texp_assert_is_tev{};
constexpr text<0x28, global_id::hsd_texp_panic_konst> texp_panic_konst{};
constexpr text<0x25, global_id::hsd_texp_assert_tev_sel> texp_assert_tev_sel{};
constexpr text<0x32, global_id::hsd_texp_assert_tev_rgb_clamp> texp_assert_tev_rgb_clamp{};
constexpr text<0x30, global_id::hsd_texp_assert_tev_a_clamp> texp_assert_tev_a_clamp{};
constexpr text<0x2E, global_id::hsd_texp_assert_tex_swap> texp_assert_tex_swap{};
constexpr text<0x2E, global_id::hsd_texp_assert_ras_swap> texp_assert_ras_swap{};
constexpr text<0x13, global_id::hsd_texp_assert_kasel> texp_assert_kasel{};
constexpr text<0x10, global_id::hsd_texp_assert_sel_a> texp_assert_sel_a{};
constexpr text<0x1D, global_id::hsd_texp_assert_a_clamp> texp_assert_a_clamp{};
constexpr text<0x23, global_id::hsd_texp_assert_cnst_sel> texp_assert_cnst_sel{};
constexpr text<0x1B, global_id::hsd_texp_assert_cnst_comp> texp_assert_cnst_comp{};
constexpr text<9, global_id::hsd_texp_assert_val> texp_assert_val{};
constexpr text<5, global_id::hsd_texp_assert_desc> texp_assert_desc{};
constexpr text<0x1B, global_id::hsd_texp_assert_c_dst> texp_assert_c_dst{};
constexpr text<0x1B, global_id::hsd_texp_assert_a_dst> texp_assert_a_dst{};
constexpr text<0x1B, global_id::hsd_texp_assert_clist_type> texp_assert_clist_type{};
constexpr text<8, global_id::hsd_texp_assert_tevdesc> texp_assert_tevdesc{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define TEXP_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
TEXP_GUEST(void, GXPixModeSync, global_id::gx_pix_mode_sync)
TEXP_GUEST(void, GXSetTevColor, global_id::gx_set_tev_color)
TEXP_GUEST(void, GXSetTevKColor, global_id::gx_set_tev_kcolor)
TEXP_GUEST(void, HSD_StateInvalidate, global_id::hsd_state_invalidate)
TEXP_GUEST(void, HSD_StateAssignTev, global_id::hsd_state_assign_tev_call)
TEXP_GUEST(void, HSD_SetupTevStage, global_id::hsd_setup_tev_stage_call)
TEXP_GUEST(u32, HSD_Index2TevStage, global_id::hsd_index_to_tev_stage)
TEXP_GUEST(s32, HSD_TExpSimplify, global_id::hsd_texp_simplify)
TEXP_GUEST(s32, HSD_TExpSimplify2, global_id::hsd_texp_simplify2)
TEXP_GUEST(s32, HSD_TExpMakeDag, global_id::hsd_texp_make_dag)
TEXP_GUEST(void, HSD_TExpSchedule, global_id::hsd_texp_schedule)
#undef TEXP_GUEST

// The functions given a size: the source passes sizeof (a 64-bit size_t here, which the gateway would pass as a
// register pair); the original passes a word.
constexpr gc::guest_function<global_id::hsd_alloc_mem_piece> hsd_alloc_mem_piece{};
constexpr gc::guest_function<global_id::hsd_free_mem_piece> hsd_free_mem_piece{};
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
static PTR(void) hsdAllocMemPiece(s32 size) {
    return gcsrc::call_guest<PTR(void)>(hsd_alloc_mem_piece.address(), size);
}
template <class P> static void hsdFreeMemPiece(P piece, s32 size) {
    gcsrc::call_guest<void>(hsd_free_mem_piece.address(), piece, size);
}
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Assertions and panics stop the game [hypothesis for HSD_Panic: it ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// The original's branches of HSD_TExpRef's switch on the kind (GC_PATH_SWITCH), in its order (signed compares):
// constant, above constant, then anything but a stage.
static s32 ref_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_CNST))
        return type;
    if (GC_TAKEN(type > HSD_TE_CNST))
        return type;
    GC_TAKEN(type != HSD_TE_TEV);
    return type;
}

// The original's branches of the kind switches it inlines (HSD_TExpUnref at every depth, HSD_TExpRef inlined in the
// input functions), in its order (signed compares): constant, above constant, then a stage.
static s32 input_ref_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_CNST))
        return type;
    if (GC_TAKEN(type > HSD_TE_CNST))
        return type;
    GC_TAKEN(type == HSD_TE_TEV);
    return type;
}

// HSD_TExpAlphaInSub's switch on the selection: zero, below zero (a node), then past the constants (a node); the
// constants' own jump table follows (GC_PATH_JUMP_TABLE).
static s32 alpha_selection_path(s32 sel) {
    if (GC_TAKEN(sel == HSD_TE_0))
        return sel;
    if (GC_TAKEN(sel < HSD_TE_0))
        return sel;
    GC_TAKEN(sel >= HSD_TE_7_8 + 1);
    return sel;
}

// The switch of an input function on the kind of the input's node: texture, above texture (constant, then above
// constant: none of the cases, otherwise rasterised colour), then zero, then a stage (signed compare with zero).
static s32 input_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_TEX))
        return type;
    if (GC_TAKEN(type > HSD_TE_TEX)) {
        if (!GC_TAKEN(type == HSD_TE_CNST))
            GC_TAKEN(type > HSD_TE_CNST);
        return type;
    }
    if (!GC_TAKEN(type == HSD_TE_ZERO))
        GC_TAKEN(type >= 0);
    return type;
}

// HSD_TExpFreeList's switch on the kind of a node, which has one case: a stage.
static s32 stage_only_path(s32 type) {
    GC_TAKEN(type == HSD_TE_TEV);
    return type;
}

// HSD_TExpColorInSub's switch on the selection: a half, above it (constants up to 7/8, then a node), then one, above
// it (constants below a half), then zero (at least HSD_TE_0) or a node; the constants' own jump table follows
// (GC_PATH_JUMP_TABLE).
static s32 colour_selection_path(s32 sel) {
    if (GC_TAKEN(sel == HSD_TE_4_8))
        return sel;
    if (GC_TAKEN(sel > HSD_TE_4_8)) {
        GC_TAKEN(sel >= HSD_TE_7_8 + 1);
        return sel;
    }
    if (GC_TAKEN(sel == HSD_TE_1))
        return sel;
    if (!GC_TAKEN(sel > HSD_TE_1))
        GC_TAKEN(sel >= HSD_TE_0);
    return sel;
}

// HSD_TExpColorInSub's switches on the component read from a texture or raster input: green, above it (alpha, then
// above alpha: none of the cases, otherwise blue), then the whole colour, then red (above it).
static s32 component_path(s32 sel) {
    if (GC_TAKEN(sel == HSD_TE_G))
        return sel;
    if (GC_TAKEN(sel > HSD_TE_G)) {
        if (!GC_TAKEN(sel == HSD_TE_A))
            GC_TAKEN(sel > HSD_TE_A);
        return sel;
    }
    if (!GC_TAKEN(sel == HSD_TE_RGB))
        GC_TAKEN(sel > HSD_TE_RGB);
    return sel;
}

// HSD_TExpUnref (texp.c, TEXP_UNREF_TYPE and TEXP_UNREF_INPUT): the original inlines two levels of its own recursion.
// unref_depth is the depth of the copy that runs in the current call from the gateway: copies at depth 0 and 1 inline
// HSD_TExpGetType and the next level (plain C++ calls, their branches on this call's walk); the copy at depth 2 calls
// HSD_TExpGetType and HSD_TExpUnref as the original does (through the gateway, which starts a new walk at depth 0).
static thread_local s32 unref_depth = 0;
constexpr s32 unref_inlined_depth = 2;
s32 HSD_TExpGetType(PTR(HSD_TExp) texp);
void HSD_TExpUnref(PTR(HSD_TExp) texp, u8 sel);
static void unref_input(PTR(HSD_TExp) texp, u8 sel) {
    const s32 depth = unref_depth;
    if (depth == unref_inlined_depth) {
        unref_depth = 0;
        GC_CALL(HSD_TExpUnref)(texp, sel);
    } else {
        unref_depth = depth + 1;
        HSD_TExpUnref(texp, sel);
    }
    unref_depth = depth;
}
#define TEXP_UNREF_TYPE(texp)                                                                                         \
    (unref_depth == unref_inlined_depth ? GC_CALL(HSD_TExpGetType)(texp) : HSD_TExpGetType(texp))
#define TEXP_UNREF_INPUT(texp, sel) unref_input((texp), (sel))
// HSD_TExpSetReg, called by HSD_TExpSetupTev: the game's code (its row is disabled, functions.tsv).
constexpr gc::guest_function<global_id::hsd_texp_set_reg_call> hsd_texp_set_reg{};
#define TEXP_SET_REG(texp) gcsrc::call_guest<void>(hsd_texp_set_reg.address(), (texp))

// HSD_TExpRef inlined with a constant selection (HSD_TExpCompile): no branch on the selection.
static void ref_root(PTR(HSD_TExp) texp, s32 sel) {
    switch (input_ref_kind_path(HSD_TExpGetType(texp))) {
    case HSD_TE_TEV:
        if (sel == HSD_TE_RGB)
            texp->tev.c_ref += 1;
        else
            texp->tev.a_ref += 1;
        break;
    case HSD_TE_CNST:
        texp->cnst.ref += 1;
        break;
    }
}
#define TEXP_REF_ROOT(texp, sel) ref_root((texp), (sel))
// HSD_TExpCompile's local arrays, in guest memory (GC_GUEST_LOCAL).
using TExpOrder = gc::array<PTR(HSD_TExp), HSD_TEXP_MAX_NUM>;
using TExpDagList = gc::array<HSD_TExpDag, HSD_TEXP_MAX_NUM>;

#include "texp.c"

#undef TEXP_UNREF_TYPE
#undef TEXP_UNREF_INPUT
#undef TEXP_SET_REG
#undef TEXP_REF_ROOT

#undef register_alpha_args
#undef register_colour_args
#undef register_alpha_input_args
#undef konst_component_colour_sel
#undef konst_colour_sel
#undef konst_component_alpha_sel
#undef stage_output_register
#undef colour_register_id

} // namespace hsd_texp

GC_DECOMP_EXPORT(hsd_texp_get_type, hsd_texp::HSD_TExpGetType, gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_ref, hsd_texp::HSD_TExpRef, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_unref, hsd_texp::HSD_TExpUnref, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_free_list, hsd_texp::HSD_TExpFreeList, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_color_in_sub, hsd_texp::HSD_TExpColorInSub, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_setup_tev, hsd_texp::HSD_TExpSetupTev, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_compile, hsd_texp::HSD_TExpCompile, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_alpha_in_sub, hsd_texp::HSD_TExpAlphaInSub, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texp_assign_reg, hsd_texp::TExpAssignReg, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texp_to_tev_desc, hsd_texp::TExp2TevDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_tev, hsd_texp::HSD_TExpTev, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_cnst, hsd_texp::HSD_TExpCnst, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_color_op, hsd_texp::HSD_TExpColorOp, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_alpha_op, hsd_texp::HSD_TExpAlphaOp, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_order, hsd_texp::HSD_TExpOrder, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_assign_color_reg, hsd_texp::AssignColorReg, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_assign_color_konst, hsd_texp::AssignColorKonst, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_assign_alpha_konst, hsd_texp::AssignAlphaKonst, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_free_tev_desc, hsd_texp::HSD_TExpFreeTevDesc, gc::abi::flag_path_marked);
