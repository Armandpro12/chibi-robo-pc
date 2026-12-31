// Clang companion of xobj.cpp (the shapes and the colours of the game's objects): binds the unit's data and the
// functions it calls to guest memory and guest code, compiles the unit inside a namespace, then exports its functions
// to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobj {

// 1 once globals.tsv holds the two drawing functions XObj_DrawShadow calls (draw_context_draw_ellipse and
// draw_context_draw_colored_vertices): their addresses in the European version are not proven yet.
#define XOBJ_DRAWS_SHADOW 0

#include "xobj_guest.h"
#if XOBJ_DRAWS_SHADOW
#include "float_guest.h"
#endif
#include "xobj.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(HSD_DObj, next) == 4 && offsetof(HSD_DObj, mobj) == 8 && offsetof(HSD_MObj, pe) == 0x10 &&
                  offsetof(HSD_PEDesc, dst_alpha) == 3 && offsetof(DstAlphaSettings, alpha) == 4,
              "guest layout of the HSD records");
static_assert(sizeof(ObjectShape) == 0x20 && offsetof(ObjectShape, offset_x) == 4 &&
                  offsetof(ObjectShape, angle) == 0x10 && offsetof(ObjectShape, size_x) == 0x14 &&
                  offsetof(ColorFade, target) == 0xC && offsetof(ColorFade, step) == 0x18 && sizeof(ColorFade) == 0x24,
              "guest layout of the shapes and the colours");
static_assert(offsetof(XObj, group1_object_vec) == 0xC8 && offsetof(XObj, group2_object_vec) == 0xF8 &&
                  offsetof(XObj, group3_object_vec) == 0x128 && offsetof(XObj, second_color) == 0x164 &&
                  offsetof(XObj, first_color) == 0x168 && offsetof(XObj, status) == 0x228 &&
                  offsetof(XObj, shapes) == 0x24C && offsetof(XObj, enabled_shapes) == 0x250 &&
                  offsetof(XObj, previous_enabled_shapes) == 0x254 && offsetof(XObj, shape_heights) == 0x6FC &&
                  offsetof(XObj, highest_height) == 0x77C && offsetof(XObj, selected_height) == 0x780 &&
                  offsetof(XObj, selected_shape) == 0x784 && offsetof(XObj, word_788) == 0x788 &&
                  offsetof(XObj, word_78c) == 0x78C && offsetof(XObj, float_89c) == 0x89C &&
                  offsetof(CAnmQueue, second_word) == 4 && offsetof(CAnmQueue, entries) == 8 &&
                  sizeof(AnimationQueueEntry) == 8 &&
                  offsetof(XObj, float_790) == 0x790 && offsetof(XObj, vec_b) == 0x794 &&
                  offsetof(XObj, anm_queue) == 0x80C && offsetof(XObj, float_898) == 0x898 &&
                  offsetof(XObj, color_flags) == 0x8B0 && offsetof(XObj, color_fades) == 0x8B4,
              "guest layout of XObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<Vec, BOX_CORNER_COUNT>, global_id::xobj_box_corners> box_corners_global{};
#define box_corners (*box_corners_global)
constexpr gc::global<Vec, global_id::xobj_shape_offset_template> shape_offset_template_global{};
#define shape_offset_template (*shape_offset_template_global)
constexpr gc::global<Vec, global_id::xobj_shape_size_template> shape_size_template_global{};
#define shape_size_template (*shape_size_template_global)
constexpr gc::global<BE(s8), global_id::xobj_box_corners_ready> box_corners_ready_global{};
#define box_corners_ready (*box_corners_ready_global)

// The C library's __float_nan, read by the original.
#define C_LIBRARY_NAN ::std::bit_cast<f32>(u32{0x7FFFFFFF})
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
XOBJ_GUEST(u32, __cvt_fp2unsigned, global_id::cvt_fp2unsigned)
XOBJ_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
XOBJ_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
XOBJ_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
XOBJ_GUEST(void, PSMTXMultVec, global_id::ps_mtx_mult_vec)
XOBJ_GUEST(void, PSMTXMultVecArray, global_id::ps_mtx_mult_vec_array)
XOBJ_GUEST(void, PSVECHalfAngle, global_id::ps_vec_half_angle)
XOBJ_GUEST(void, CXObj_RemoveAnimation, global_id::cx_obj_remove_animation)
XOBJ_GUEST(gc::ptr<HSD_DObj>, HSD_JObjGetDObj, global_id::hsd_jobj_get_dobj)
constexpr gc::guest_function<global_id::ps_mtx_rot_rad> PSMTXRotRad_function{};
static void PSMTXRotRad(gc::ptr<Mtx34> matrix, char axis, f32 angle) {
    gcsrc::call_guest<void>(PSMTXRotRad_function.address(), matrix, s32{axis}, angle);
}
static u32 FLOAT_TO_U32(f64 value) {
    return __cvt_fp2unsigned(value);
}

// A function that returns a CVec and takes its second vector by value, as the original calls it: the address of the
// result, then the vectors, the second one as the address of a copy.
static CVec call_vec_function(u32 address, gc::ptr<const CVec> vec, const Vec& other) {
    GC_GUEST_LOCAL(CVec, result);
    gcsrc::call_guest<void>(address, gc::address_of(result), vec, other);
    return result;
}
constexpr gc::guest_function<global_id::c_vec_add> CVec_Add_function{};
static CVec CVec_Add(gc::ptr<const CVec> vec, const Vec& other) {
    return call_vec_function(CVec_Add_function.address(), vec, other);
}

#if XOBJ_DRAWS_SHADOW
constexpr gc::global<const Vec, global_id::xobj_shadow_angles> shadow_angles_global{};
#define shadow_angles (*shadow_angles_global)
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
XOBJ_GUEST(void, CGXPixel_SetBlendMode, global_id::cgx_pixel_set_blend_mode)
XOBJ_GUEST(void, DrawContext_DrawEllipse, global_id::draw_context_draw_ellipse)
XOBJ_GUEST(void, DrawContext_DrawColoredVertices, global_id::draw_context_draw_colored_vertices)
XOBJ_GUEST(f64, sin, global_id::msl_sin)
XOBJ_GUEST(f64, cos, global_id::msl_cos)
constexpr gc::guest_function<global_id::c_vec_scale> CVec_Scale_function{};
static CVec CVec_Scale(const CVec* vec, f32 scale) {
    GC_GUEST_LOCAL(CVec, result);
    gcsrc::call_guest<void>(CVec_Scale_function.address(), gc::address_of(result), vec, scale);
    return result;
}
#endif

// CVec_Multiply: its second vector is a pointer here, and the unit's other functions call it as CVec_Add is called.
CVec CVec_Multiply(gc::ptr<const CVec> vec, gc::ptr<const Vec> other);
#define VEC_BY_VALUE gc::ptr<const Vec>
#define VALUE_OF(vec) (*(vec))
constexpr gc::guest_function<global_id::c_vec_multiply> CVec_Multiply_function{};
static CVec VEC_PRODUCT(gc::ptr<const CVec> vec, const Vec& other) {
    return call_vec_function(CVec_Multiply_function.address(), vec, other);
}

// --- the branches of the unit's switches, in the original's order ---------------------------------------------------
static s32 float_exponent_path(s32 exponent) {
    if (!gc::path::taken(exponent == 0x7F800000) && !gc::path::taken(exponent >= 0x7F800000))
        gc::path::taken(exponent == 0);
    return exponent;
}
static s32 shape_type_path(s32 type) {
    if (gc::path::taken(type == 3))
        return type;
    if (gc::path::taken(type >= 3)) {
        gc::path::taken(type == 5);
        return type;
    }
    if (!gc::path::taken(type >= 2))
        gc::path::taken(type >= 0);
    return type;
}

#include "xobj.cpp"

#undef box_corners
#undef shape_offset_template
#undef shape_size_template
#undef box_corners_ready
#undef shadow_angles
#undef MainGame

} // namespace game_xobj

GC_DECOMP_EXPORT(c_vec_multiply, game_xobj::CVec_Multiply, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_select_highest_shape, game_xobj::XObj_SelectHighestShape, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_update_shape_heights, game_xobj::XObj_UpdateShapeHeights, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_disable_shapes, game_xobj::XObj_DisableShapes, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_vec_half_angle, game_xobj::CVec_HalfAngle, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_remove_animation, game_xobj::XObj_RemoveAnimation, gc::abi::flag_none);
#if XOBJ_DRAWS_SHADOW
GC_DECOMP_EXPORT(x_obj_draw_shadow, game_xobj::XObj_DrawShadow, gc::abi::flag_path_marked);
#endif
GC_DECOMP_EXPORT(x_obj_fade_colors, game_xobj::XObj_FadeColors, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_set_dst_alpha, game_xobj::JObj_SetDstAlpha, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_reset, game_xobj::XObj_Reset, gc::abi::flag_none);
