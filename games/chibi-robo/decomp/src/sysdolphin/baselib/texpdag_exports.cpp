// Clang companion of texpdag.c (HSD TEV expression graph): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles texpdag.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as texp_exports.cpp). Never compiled by the original compiler.
//
// Exported: the functions whose every conditional branch of the original is marked (flag_path_marked); the others
// stay disabled in functions.tsv (reasons there) and are not exported.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_texpdag {

#include "texp.h"

static_assert(sizeof(HSD_TEArg) == 8 && offsetof(HSD_TETev, c_in) == 0x24 && offsetof(HSD_TETev, a_in) == 0x44 &&
                  offsetof(HSD_TETev, tex) == 0x64 && offsetof(HSD_TETev, chan) == 0x68,
              "field offsets of HSD_TETev read by texpdag.c");
static_assert(sizeof(HSD_TExpDag) == 0x28 && offsetof(HSD_TExpDag, depend) == 8,
              "HSD_TExpDag: list[i] is 0x28 bytes apart in the original");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
using argument_row = gc::array<BE(u32), 4>;
constexpr gc::global<argument_row, global_id::hsd_texpdag_stage_colour_arg> stage_colour_arg_global{};
constexpr gc::global<argument_row, global_id::hsd_texpdag_stage_colour_alpha_arg> stage_colour_alpha_arg_global{};
constexpr gc::global<argument_row, global_id::hsd_texpdag_stage_alpha_arg> stage_alpha_arg_global{};
constexpr gc::global<HSD_TEArg, global_id::hsd_texpdag_zero_input> zero_input_global{};
#define stage_colour_arg (*stage_colour_arg_global)
#define stage_colour_alpha_arg (*stage_colour_alpha_arg_global)
#define stage_alpha_arg (*stage_alpha_arg_global)
#define zero_input (*zero_input_global)

// Texts the unit passes to the assertion function (GC_TEXT names of texpdag.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xA, global_id::hsd_texpdag_assert_file> texpdag_file{};
constexpr text<0x24, global_id::hsd_texpdag_assert_root> texpdag_assert_root{};
constexpr text<0x13, global_id::hsd_texpdag_assert_max> texpdag_assert_max{};
constexpr text<8, global_id::hsd_texpdag_assert_input> texpdag_assert_input{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
constexpr gc::guest_function<global_id::hsd_texp_get_type_call> hsd_texp_get_type{};
constexpr gc::guest_function<global_id::hsd_texpdag_ref_call> hsd_texp_ref{};
constexpr gc::guest_function<global_id::hsd_texpdag_unref_call> hsd_texp_unref{};
constexpr gc::guest_function<global_id::hsd_texpdag_simplify_by_merge_call> simplify_by_merge{};
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};

// memset is given sizeof (a 64-bit size_t here); the original passes a word.
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}
// Assertions stop the game.
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The original's branches of its switches (GC_PATH_SWITCH), in its order (signed compares of the byte read).
// Kind of the node a stage adds (TExpSimplifyExtra): a stage, anything else.
static s32 stage_kind_path(s32 type) {
    GC_TAKEN(type == HSD_TE_TEV);
    return type;
}
// Bias of a stage: subtract a half, above it, then add a half (at least 1).
static s32 bias_path(s32 bias) {
    if (GC_TAKEN(bias == GX_TB_SUBHALF))
        return bias;
    if (GC_TAKEN(bias > GX_TB_SUBHALF))
        return bias;
    GC_TAKEN(bias >= GX_TB_ADDHALF);
    return bias;
}
// Scale of a stage: times 4, above it (divide by 2 below 4), then times 2 (at least 1).
static s32 scale_path(s32 scale) {
    if (GC_TAKEN(scale == GX_CS_SCALE_4))
        return scale;
    if (GC_TAKEN(scale > GX_CS_SCALE_4)) {
        GC_TAKEN(scale >= 4);
        return scale;
    }
    GC_TAKEN(scale >= GX_CS_SCALE_2);
    return scale;
}
// Kind of the input a pass-through stage passes on (HSD_TExpSimplify2): constant colour, above it, then immediate.
static s32 pass_through_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_KONST))
        return type;
    if (GC_TAKEN(type > HSD_TE_KONST))
        return type;
    GC_TAKEN(type >= HSD_TE_IMM);
    return type;
}

#include "texpdag.c"

#undef stage_colour_arg
#undef stage_colour_alpha_arg
#undef stage_alpha_arg
#undef zero_input

// Functions of texp.c (declared in texp.h) and the one of this unit not written yet: guest code, reached through
// their guest addresses (the gateway runs their decompiled versions where those are enabled).
s32 HSD_TExpGetType(PTR(HSD_TExp) texp) {
    return gcsrc::call_guest<s32>(hsd_texp_get_type.address(), texp);
}
void HSD_TExpRef(PTR(HSD_TExp) texp, u8 sel) {
    gcsrc::call_guest<void>(hsd_texp_ref.address(), texp, sel);
}
void HSD_TExpUnref(PTR(HSD_TExp) texp, u8 sel) {
    gcsrc::call_guest<void>(hsd_texp_unref.address(), texp, sel);
}
s32 SimplifyByMerge(PTR(HSD_TExp) texp) {
    return gcsrc::call_guest<s32>(simplify_by_merge.address(), texp);
}

} // namespace hsd_texpdag

GC_DECOMP_EXPORT(texpdag_simplify_extra, hsd_texpdag::TExpSimplifyExtra, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_simplify2, hsd_texpdag::HSD_TExpSimplify2, gc::abi::flag_path_marked);
