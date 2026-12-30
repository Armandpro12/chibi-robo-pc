// Clang companion of cutil.cpp (geometry, joint trees): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cutil {

// The vtables that the inline constructors of game.h store.
#define CUTIL_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CUTIL_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CUTIL_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CUTIL_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CUTIL_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CUTIL_VTABLE

#include "cutil.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, rotate) == 0x1C && offsetof(HSD_JObj, scale) == 0x2C &&
                  offsetof(HSD_JObj, translate) == 0x38 && sizeof(HSD_JObj) == 0x44 &&
                  offsetof(AnimatedJoint, aobj) == 0x7C && sizeof(Vec) == 0xC && sizeof(Quaternion) == 0x10,
              "guest layout of a joint");
static_assert(offsetof(HSD_Joint, child) == 8 && offsetof(HSD_Joint, next) == 0xC &&
                  offsetof(HSD_Joint, rotation) == 0x14 && offsetof(HSD_Joint, scale) == 0x20 &&
                  offsetof(HSD_Joint, position) == 0x2C,
              "guest layout of the description of a joint");
static_assert(offsetof(HSD_DObj, next) == 4 && offsetof(HSD_DObj, mobj) == 8 && offsetof(HSD_DObj, pobj) == 0xC &&
                  offsetof(HSD_PObj, aobj) == 0x18 && offsetof(HSD_MObj, aobj) == 0x14 &&
                  offsetof(HSD_TObj, aobj) == 0x64,
              "guest layout of the objects of a joint");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<Vec, global_id::cutil_triangle_vertical> triangle_vertical_global{};
constexpr gc::global<Vec, global_id::cutil_quad_vertical> quad_vertical_global{};
constexpr gc::global<Vec, global_id::cutil_vertical_line_start> vertical_line_start_global{};
constexpr gc::global<Vec, global_id::cutil_vertical_line_end> vertical_line_end_global{};
#define triangle_vertical (*triangle_vertical_global)
#define quad_vertical (*quad_vertical_global)
#define vertical_line_start (*vertical_line_start_global)
#define vertical_line_end (*vertical_line_end_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x7, global_id::cutil_file_jobj_h> cutil_file_jobj_h{};
constexpr text<0x5, global_id::cutil_jobj> cutil_jobj{};
constexpr text<0x7, global_id::cutil_rotate> cutil_rotate{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CUTIL_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CUTIL_GUEST(void, Vec_Copy, global_id::vec_copy)
CUTIL_GUEST(void, PSVECAdd, global_id::ps_vec_add)
CUTIL_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
CUTIL_GUEST(void, PSVECScale, global_id::ps_vec_scale)
CUTIL_GUEST(f32, PSVECDotProduct, global_id::ps_vec_dot_product)
CUTIL_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product_2)
CUTIL_GUEST(u32, ARAlloc, global_id::ar_alloc)
CUTIL_GUEST(u32, ARGetSize, global_id::ar_get_size)
CUTIL_GUEST(PTR(HSD_TObj), HSD_MObjGetTObj, global_id::hsd_mobj_get_tobj)
CUTIL_GUEST(PTR(HSD_DObj), HSD_JObjGetDObj, global_id::hsd_jobj_get_dobj)
CUTIL_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
CUTIL_GUEST(s32, EulerToQuat, global_id::euler_to_quat)
CUTIL_GUEST(s32, QuatSlerp, global_id::quat_slerp)
#undef CUTIL_GUEST
constexpr gc::guest_function<global_id::ar_free> ARFree_function{};
static u32 ARFree(PTR(BE(u32)) size) { return gcsrc::call_guest<u32>(ARFree_function.address(), size); }

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The single results of b - a * c (fnmsubs) and of a * c - b (fmsubs), each with one rounding, as the console computes
// them: a result that is not a number keeps its sign.
static f32 single_fmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    return ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
}
static f32 single_fnmsubs(f32 a, f32 c, f32 b) {
    const f32 difference = single_fmsubs(a, c, b);
    return ::std::isnan(difference) ? difference : static_cast<f32>(::gc::fp::fneg(difference));
}

// Functions of the unit called before their definition.
void JObj_Blend(PTR(HSD_JObj) from, PTR(HSD_JObj) to, PTR(HSD_JObj) result, f32 ratio);
void JObj_CopyTransform(PTR(HSD_JObj) source, PTR(HSD_JObj) copy);

#include "cutil.cpp"

#undef triangle_vertical
#undef quad_vertical
#undef vertical_line_start
#undef vertical_line_end

} // namespace game_cutil

GC_DECOMP_EXPORT(lines_intersect_xz, game_cutil::Lines_IntersectXZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(triangle_get_edge_perpendicular, game_cutil::Triangle_GetEdgePerpendicular, gc::abi::flag_none);
GC_DECOMP_EXPORT(triangle_project_along_y, game_cutil::Triangle_ProjectAlongY, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(quad_contains_xz, game_cutil::Quad_ContainsXZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(triangle_contains_xz, game_cutil::Triangle_ContainsXZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(triangle_get_normal, game_cutil::Triangle_GetNormal, gc::abi::flag_none);
GC_DECOMP_EXPORT(jobj_blend_tree, game_cutil::JObj_BlendTree<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_blend, game_cutil::JObj_Blend, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_copy_tree, game_cutil::JObj_CopyTree<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_copy_transform, game_cutil::JObj_CopyTransform, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_reset_tree, game_cutil::JObj_ResetTree<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_mtx_dirty, game_cutil::HSD_JObjSetMtxDirty<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_reset, game_cutil::JObj_Reset<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_use_quaternion_tree, game_cutil::JObj_UseQuaternionTree<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_rotation, game_cutil::HSD_JObjSetRotation<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_get_rotation, game_cutil::HSD_JObjGetRotation<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(quaternion_copy, game_cutil::Quaternion_Copy<>, gc::abi::flag_none);
GC_DECOMP_EXPORT(jobj_use_quaternion, game_cutil::JObj_UseQuaternion<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_find_pobj_anim, game_cutil::JObj_FindPObjAnim<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_get_next, game_cutil::HSD_DObjGetNext<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_get_pobj, game_cutil::HSD_DObjGetPObj<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_find_mobj_anim, game_cutil::JObj_FindMObjAnim<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_get_mobj, game_cutil::HSD_DObjGetMObj<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_find_jobj_anim, game_cutil::JObj_FindJObjAnim<>, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(aram_get_free_size, game_cutil::ARAM_GetFreeSize, gc::abi::flag_none);
