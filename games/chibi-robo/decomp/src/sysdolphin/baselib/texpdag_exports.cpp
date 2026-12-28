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

// Operation of the stage an input reads (SimplifySrc): none, above it (never), then addition.
static s32 operation_path(s32 operation) {
    if (GC_TAKEN(operation == HSD_TE_UNDEF))
        return operation;
    if (GC_TAKEN(operation > HSD_TE_UNDEF))
        return operation;
    GC_TAKEN(operation == GX_TEV_ADD);
    return operation;
}
// Kind of the fourth input of a pass-through stage (SimplifySrc): raster colour, above it (immediate), then stage,
// above it (texture).
static s32 input_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_RAS))
        return type;
    if (GC_TAKEN(type > HSD_TE_RAS)) {
        GC_TAKEN(type == HSD_TE_IMM);
        return type;
    }
    if (GC_TAKEN(type == HSD_TE_TEV))
        return type;
    GC_TAKEN(type > HSD_TE_TEV);
    return type;
}
// Kind of an input (SimplifyThis): raster colour, above it, then texture (at least 2).
static s32 source_kind_path(s32 type) {
    if (GC_TAKEN(type == HSD_TE_RAS))
        return type;
    if (GC_TAKEN(type > HSD_TE_RAS))
        return type;
    GC_TAKEN(type >= HSD_TE_TEX);
    return type;
}
// Alpha operation of a stage (SimplifyThis): A8_GT, above it (A8_EQ below 16), comparisons (2 and above, 8 to 13),
// then addition and subtraction (at least 0).
static s32 alpha_operation_path(s32 operation) {
    if (GC_TAKEN(operation == GX_TEV_COMP_A8_GT))
        return operation;
    if (GC_TAKEN(operation > GX_TEV_COMP_A8_GT)) {
        GC_TAKEN(operation >= 16);
        return operation;
    }
    if (GC_TAKEN(operation >= 2)) {
        GC_TAKEN(operation >= GX_TEV_COMP_R8_GT);
        return operation;
    }
    GC_TAKEN(operation >= GX_TEV_ADD);
    return operation;
}
// Half steps of two biases added (SimplifyByMerge): 0, above it (1 below 2), then -1.
static s32 half_steps_path(s32 steps) {
    if (GC_TAKEN(steps == 0))
        return steps;
    if (GC_TAKEN(steps > 0)) {
        GC_TAKEN(steps >= 2);
        return steps;
    }
    GC_TAKEN(steps >= -1);
    return steps;
}
// Scale of a stage (SimplifyByMerge): times 4, above it (divide by 2 below 4), then times 1, then times 2 (above 0).
static s32 scale_halves_path(s32 scale) {
    if (GC_TAKEN(scale == GX_CS_SCALE_4))
        return scale;
    if (GC_TAKEN(scale > GX_CS_SCALE_4)) {
        GC_TAKEN(scale >= 4);
        return scale;
    }
    if (GC_TAKEN(scale == GX_CS_SCALE_1))
        return scale;
    GC_TAKEN(scale > GX_CS_SCALE_1);
    return scale;
}
// Halves of two scales multiplied (SimplifyByMerge): 4, above it (8), then 2, above it (3), then 1 (at least 1).
static s32 halves_path(s32 halves) {
    if (GC_TAKEN(halves == 4))
        return halves;
    if (GC_TAKEN(halves > 4)) {
        GC_TAKEN(halves == 8);
        return halves;
    }
    if (GC_TAKEN(halves == 2))
        return halves;
    if (GC_TAKEN(halves > 2))
        return halves;
    GC_TAKEN(halves >= 1);
    return halves;
}

// CalcDistance (texpdag.c, CALC_DISTANCE_INPUT): the original inlines two levels of its own recursion.
// distance_depth is the depth of the copy that runs in the current call from the gateway: the copies at depth 0 and 1
// run the next level inline (a plain C++ call, its branches on this call's walk); the copy at depth 2 calls
// CalcDistance as the original does (through the gateway, which starts a new walk at depth 0).
static thread_local s32 distance_depth = 0;
constexpr s32 distance_inlined_depth = 2;
static void CalcDistance(PTR(PTR(HSD_TExp)) tevs, PTR(BE(s32)) dist, PTR(HSD_TExp) tev, s32 num, s32 d);
static void distance_of_input(PTR(PTR(HSD_TExp)) tevs, PTR(BE(s32)) dist, PTR(HSD_TExp) tev, s32 num, s32 d) {
    const s32 depth = distance_depth;
    if (depth == distance_inlined_depth) {
        distance_depth = 0;
        GC_CALL(CalcDistance)(tevs, dist, tev, num, d);
    } else {
        distance_depth = depth + 1;
        CalcDistance(tevs, dist, tev, num, d);
    }
    distance_depth = depth;
}
#define CALC_DISTANCE_INPUT(tevs, dist, tev, num, d) distance_of_input((tevs), (dist), (tev), (num), (d))

// HSD_TExpMakeDag's local arrays, in guest memory (GC_GUEST_LOCAL).
using DagStages = gc::array<PTR(HSD_TExp), HSD_TEXP_MAX_NUM>;
using DagDistances = gc::array<BE(s32), HSD_TEXP_MAX_NUM>;
// The branches of the loop that fills its distances, unrolled by 8 in the original: none to fill, at most 8, then (more
// than 8) the turns of 8 (all but the last 1 to 8 distances), then the remaining distances one by one.
static void distance_fill_path(s32 num) {
    if (!GC_FALLS_THROUGH(num > 0))
        return;
    s32 filled = 0;
    if (!GC_TAKEN(num <= 8) && GC_FALLS_THROUGH(num - 8 > 0)) {
        for (; filled < num - 8; filled += 8)
            GC_TAKEN(filled + 8 < num - 8);
    }
    if (GC_FALLS_THROUGH(filled < num)) {
        for (; filled < num; filled++)
            GC_TAKEN(filled + 1 < num);
    }
}
#define DISTANCE_FILL_PATH(num) distance_fill_path(num)

#include "texpdag.c"

#undef DISTANCE_FILL_PATH

#undef CALC_DISTANCE_INPUT

#undef stage_colour_arg
#undef stage_colour_alpha_arg
#undef stage_alpha_arg
#undef zero_input

// Functions of texp.c (declared in texp.h): guest code, reached through their guest addresses (the gateway runs their
// decompiled versions where those are enabled).
s32 HSD_TExpGetType(PTR(HSD_TExp) texp) {
    return gcsrc::call_guest<s32>(hsd_texp_get_type.address(), texp);
}
void HSD_TExpRef(PTR(HSD_TExp) texp, u8 sel) {
    gcsrc::call_guest<void>(hsd_texp_ref.address(), texp, sel);
}
void HSD_TExpUnref(PTR(HSD_TExp) texp, u8 sel) {
    gcsrc::call_guest<void>(hsd_texp_unref.address(), texp, sel);
}

} // namespace hsd_texpdag

GC_DECOMP_EXPORT(texpdag_assign_reg, hsd_texpdag::assign_reg, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texpdag_calc_distance, hsd_texpdag::CalcDistance, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_make_dag, hsd_texpdag::HSD_TExpMakeDag, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texpdag_simplify_this, hsd_texpdag::SimplifyThis, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texpdag_simplify_by_merge, hsd_texpdag::SimplifyByMerge, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(texpdag_simplify_extra, hsd_texpdag::TExpSimplifyExtra, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_texp_simplify2, hsd_texpdag::HSD_TExpSimplify2, gc::abi::flag_path_marked);
