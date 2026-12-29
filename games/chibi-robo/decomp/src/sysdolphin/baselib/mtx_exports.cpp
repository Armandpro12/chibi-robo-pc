// Clang companion of mtx.c (HSD matrix helpers): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
//
// The vectors and the matrix the unit gives to the matrix library are locals of guest memory (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_mtx {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "mtx.h"
#include "objalloc.h"

static_assert(sizeof(Vec3) == 0xC && sizeof(Mtx34) == 0x30,
              "guest layout of the pooled records (sizes given to HSD_ObjAllocInit)");
static_assert(offsetof(Vec3, y) == 4 && offsetof(Vec3, z) == 8, "field offsets of Vec3 read in the original code");
static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of a pool");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_mtx_vec_alloc_data> vec_alloc_data_global{};
#define vec_alloc_data (*vec_alloc_data_global)
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_mtx_mtx_alloc_data> mtx_alloc_data_global{};
#define mtx_alloc_data (*mtx_alloc_data_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x6, global_id::hsd_mtx_file_mtx_c> mtx_file_mtx_c{};
constexpr text<0x4, global_id::hsd_mtx_vec> mtx_vec{};
constexpr text<0x4, global_id::hsd_mtx_mtx> mtx_mtx{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define MTX_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
MTX_GUEST(f64, cos, global_id::msl_cos)
MTX_GUEST(f64, sin, global_id::msl_sin)
MTX_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
MTX_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
MTX_GUEST(void, PSMTXQuat, global_id::ps_mtx_quat)
MTX_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
MTX_GUEST(void, PSVECScale, global_id::ps_vec_scale)
MTX_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
MTX_GUEST(f32, PSVECSquareMag, global_id::ps_vec_square_mag)
MTX_GUEST(f32, PSVECMag, global_id::ps_vec_mag)
MTX_GUEST(f32, PSVECDotProduct, global_id::ps_vec_dot_product)
MTX_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product)
MTX_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
MTX_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef MTX_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The original's branches of HSD_MtxGetRotationMtx's switches (GC_PATH_SWITCH), in its order.
// The first axis: x or y, else z.
static s8 first_axis_path(s8 axis) {
    if (GC_TAKEN(axis == 'x'))
        return axis;
    if (GC_TAKEN(axis >= 'x')) {
        GC_TAKEN(axis >= 'y' + 1);
        return axis;
    }
    if (GC_TAKEN(axis == 'Y'))
        return axis;
    if (GC_TAKEN(axis >= 'Y'))
        return axis;
    GC_TAKEN(axis >= 'X');
    return axis;
}
// The second axis: one letter, in lower then in upper case, else the other axis.
template <char Lower, char Upper> static s8 second_axis_path(s8 axis) {
    if (GC_TAKEN(axis == Lower))
        return axis;
    if (GC_TAKEN(axis >= Lower))
        return axis;
    GC_TAKEN(axis == Upper);
    return axis;
}
#define second_axis_x_path second_axis_path<'x', 'X'>
#define second_axis_y_path second_axis_path<'y', 'Y'>
#define second_axis_z_path second_axis_path<'z', 'Z'>

#include "mtx.c"

#undef second_axis_x_path
#undef second_axis_y_path
#undef second_axis_z_path
#undef vec_alloc_data
#undef mtx_alloc_data

} // namespace hsd_mtx

GC_DECOMP_EXPORT(hsd_mtx_get_rotation_mtx, hsd_mtx::HSD_MtxGetRotationMtx, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mtx_get_translation, hsd_mtx::HSD_MtxGetTranslation, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mtx_get_scale, hsd_mtx::HSD_MtxGetScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mk_rotation_mtx, hsd_mtx::HSD_MkRotationMtx, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mtx_srt, hsd_mtx::HSD_MtxSRT, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mtx_srt_quat, hsd_mtx::HSD_MtxSRTQuat, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vec_alloc, hsd_mtx::HSD_VecAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vec_free, hsd_mtx::HSD_VecFree, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mtx_alloc, hsd_mtx::HSD_MtxAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mtx_free, hsd_mtx::HSD_MtxFree, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vec_init_alloc_data, hsd_mtx::HSD_VecInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mtx_init_alloc_data, hsd_mtx::HSD_MtxInitAllocData, gc::abi::flag_none);
