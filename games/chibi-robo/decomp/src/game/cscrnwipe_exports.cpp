// Clang companion of cscrnwipe.cpp (the wipes over the whole screen): binds the functions the unit calls to guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

// CScrnWipeCustom_Draw and CScrnWipe_Draw are not built here yet: the European addresses of the functions that draw
// their ellipses and their edge are not proven.
#define CSCRNWIPE_DRAWS_ELLIPSES 0

namespace game_cscrnwipe {

#include "xobj_guest.h"
#include "float_guest.h"

#include "cscrnwipe.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CScrnColor, value_b) == 0x10 && offsetof(CScrnColor, value_c) == 0x20 &&
                  offsetof(CScrnWipe, active) == 0x34 && offsetof(CScrnWipe, stops_at_target_size) == 0x38 &&
                  offsetof(CScrnWipe, center) == 0x3C && offsetof(CScrnWipe, size) == 0x44 &&
                  offsetof(CScrnWipe, target_size) == 0x4C && offsetof(CScrnWipe, size_speed) == 0x54 &&
                  offsetof(CScrnWipe, angle) == 0x5C && offsetof(CScrnWipe, angle_speed) == 0x60 &&
                  offsetof(CScrnWipeTex, texture) == 0x64 && offsetof(CScrnRoboeyes, slow_angle) == 0x64 &&
                  offsetof(CScrnRoboeyes, fast_angle) == 0x68,
              "guest layout of the wipes");
static_assert(offsetof(ScreenShake, target_amplitude) == 0x10 && offsetof(ScreenShake, amplitude_speed) == 0x20 &&
                  offsetof(ScreenShake, sign) == 0x30,
              "guest layout of ScreenShake");
static_assert(sizeof(ScreenCorners) == 0x30 && offsetof(ScreenShapes, color) == 0x48 &&
                  offsetof(ScreenShapes, depth) == 0xA8 && offsetof(ScreenShapes, wipe_color) == 0x108 &&
                  offsetof(ScreenShapes, ellipse_mask) == 0x168 && offsetof(ScreenShapes, tile_mask) == 0x1C8 &&
                  offsetof(ScreenShapes, tile_edge_positions) == 0x228 &&
                  offsetof(ScreenShapes, tile_edge_colors) == 0x300 && offsetof(ScreenShapes, texture_mask) == 0x348 &&
                  sizeof(ScreenShapes) == 0x3A8 && sizeof(EllipseEdge) == 0x820,
              "guest layout of what the wipes draw");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<const ScreenShapes, global_id::cscrnwipe_screen_shapes> screen_shapes_global{};
#define screen_shapes (*screen_shapes_global)
#if VERSION == 1
constexpr gc::global<BE(s32), global_id::game_frames_per_second> frames_per_second_global{};
#define frames_per_second (*frames_per_second_global)
#endif

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CSCRNWIPE_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CSCRNWIPE_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
CSCRNWIPE_GUEST(u32, __cvt_fp2unsigned, global_id::cvt_fp2unsigned)
CSCRNWIPE_GUEST(f64, sin, global_id::msl_sin)
CSCRNWIPE_GUEST(f64, cos, global_id::msl_cos)
CSCRNWIPE_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
CSCRNWIPE_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
CSCRNWIPE_GUEST(void, PSMTXRotRad, global_id::ps_mtx_rot_rad)
CSCRNWIPE_GUEST(void, PSMTXMultVecArray, global_id::ps_mtx_mult_vec_array)
CSCRNWIPE_GUEST(void, DrawContext_Prepare, global_id::draw_context_prepare)
CSCRNWIPE_GUEST(void, DrawContext_DrawTexture, global_id::draw_context_draw_texture)
CSCRNWIPE_GUEST(void, DrawContext_DrawRectangle, global_id::draw_context_draw_rectangle)
CSCRNWIPE_GUEST(void, DrawContext_DrawQuad, global_id::draw_context_draw_quad)
CSCRNWIPE_GUEST(void, DrawContext_DrawVertexArrays, global_id::draw_context_draw_vertex_arrays)
CSCRNWIPE_GUEST(void, CGXTev_SetPreset, global_id::cgx_tev_set_preset)
CSCRNWIPE_GUEST(void, CGXPixel_SetZBeforeTexture, global_id::cgx_pixel_set_z_before_texture)
CSCRNWIPE_GUEST(void, CGXPixel_SetDstAlpha, global_id::cgx_pixel_set_dst_alpha)
CSCRNWIPE_GUEST(void, CGXPixel_SetZMode, global_id::cgx_pixel_set_z_mode)
CSCRNWIPE_GUEST(void, CGXPixel_SetAlphaCompare, global_id::cgx_pixel_set_alpha_compare)
CSCRNWIPE_GUEST(void, CGXPixel_SetBlendMode, global_id::cgx_pixel_set_blend_mode)
CSCRNWIPE_GUEST(void, CGXPixel_SetAlphaUpdate, global_id::cgx_pixel_set_alpha_update)
CSCRNWIPE_GUEST(void, CGXPixel_SetColorUpdate, global_id::cgx_pixel_set_color_update)
#undef CSCRNWIPE_GUEST
constexpr gc::guest_function<global_id::msl_fmod> fmod_function{};
static f64 fmod(f64 value, f64 divisor) {
    return gcsrc::call_guest<f64>(fmod_function.address(), value, divisor);
}

static u32 FLOAT_TO_U32(f64 value) {
    return __cvt_fp2unsigned(value);
}
// A float to a byte given to a function: the original gives the whole word of the conversion.
#define FLOAT_TO_BYTE(x) GC_FCTIWZ(x)

// The single result of a * c - b (fmsubs), with one rounding (see float_guest.h).
static f32 single_fmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    return ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
}

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void copy_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define COPY_LOOP_PATH(turns) copy_loop_path(turns)

void CScrnWipe_Update(PTR(CScrnWipe) wipe, u32 frames); // called before its definition

#include "cscrnwipe.cpp"

#undef COPY_LOOP_PATH
#undef FLOAT_TO_BYTE
#undef frames_per_second
#undef screen_shapes

} // namespace game_cscrnwipe

GC_DECOMP_EXPORT(c_scrn_roboeyes_update, game_cscrnwipe::CScrnRoboeyes_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_roboeyes_clear, game_cscrnwipe::CScrnRoboeyes_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_wipe_update, game_cscrnwipe::CScrnWipe_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_wipe_start, game_cscrnwipe::CScrnWipe_Start, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_wipe_start_one_color, game_cscrnwipe::CScrnWipe_StartOneColor, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_wipe_clear, game_cscrnwipe::CScrnWipe_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_color_update, game_cscrnwipe::CScrnColor_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(screen_shake_update, game_cscrnwipe::ScreenShake_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_vec_divide, game_cscrnwipe::CVec_Divide, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_vec_subtract, game_cscrnwipe::CVec_Subtract, gc::abi::flag_none);
GC_DECOMP_EXPORT(screen_shake_clear, game_cscrnwipe::ScreenShake_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_wipe_tex_draw, game_cscrnwipe::CScrnWipeTex_Draw, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_wipe_tile_draw, game_cscrnwipe::CScrnWipeTile_Draw, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_color_draw, game_cscrnwipe::CScrnColor_Draw, gc::abi::flag_path_marked);
