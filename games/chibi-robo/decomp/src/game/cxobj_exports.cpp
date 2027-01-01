// Clang companion of cxobj.cpp (the joint of a game object): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cxobj {

#define CXOBJ_DRAWS_NOTICE 1 // NoticeScreen_Draw

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
GAME_VTABLE(CTexObj_vtable, global_id::game_vt_7_c_tex_obj, 0x3)
#undef GAME_VTABLE

#include "cxobj.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CXObj, translate) == 4 && offsetof(CXObj, rotate) == 0x14 && offsetof(CXObj, scale) == 0x24 &&
                  offsetof(CXObj, group1_object_vec) == 0xC8 && offsetof(CXObj, group1_vec_a) == 0xD8 &&
                  offsetof(CXObj, group2_object_vec) == 0xF8 && offsetof(CXObj, group2_vec_a) == 0x108 &&
                  offsetof(CXObj, group3_object_vec) == 0x128 && offsetof(CXObj, group3_vec_a) == 0x138,
              "guest layout of CXObj");
static_assert(offsetof(HSD_JObj, flags) == 0x14 && offsetof(HSD_JObj, rotate) == 0x1C &&
                  offsetof(HSD_JObj, scale) == 0x2C && offsetof(HSD_JObj, translate) == 0x38,
              "guest layout of HSD_JObj");
static_assert(offsetof(XObj, anm_queue) == 0x80C && offsetof(VecHistory, last) == 0x1F4 && sizeof(VecHistory) == 0x200,
              "guest layout of XObj and VecHistory");
static_assert(offsetof(NoticeScreen, textures) == 0xD0 && offsetof(NoticeScreen, texture) == 0xF0 &&
                  offsetof(NoticeScreen, opacity) == 0x1F4 && offsetof(NoticeScreen, angle) == 0x1F8 &&
                  sizeof(TextureEntry) == 8 && offsetof(TextureTable, entries) == 8,
              "guest layout of the picture over the screen");
static_assert(offsetof(CGame, pixel_settings) == (VERSION == 1 ? 0x294 : 0x290) &&
                  offsetof(CGame, tev_settings) == (VERSION == 1 ? 0x298 : 0x294) &&
                  offsetof(CTexObj, matrices) == 0x3C && sizeof(CTexObj::matrices) == 0xC0 &&
                  offsetof(CTexObj, gc_vtable) == 0xFC,
              "guest layout of the game's state and of CTexObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
constexpr gc::global<Vec, global_id::cxobj_vec_zero_translate> vec_zero_translate_global{};
constexpr gc::global<Vec, global_id::cxobj_vec_zero_cursor_scale> vec_zero_cursor_scale_global{};
constexpr gc::global<Vec, global_id::cxobj_vec_zero_scale> vec_zero_scale_global{};
#define vec_zero_translate (*vec_zero_translate_global)
#define vec_zero_cursor_scale (*vec_zero_cursor_scale_global)
#define vec_zero_scale (*vec_zero_scale_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x25, global_id::cxobj_jobj_flags_jobj_use_quaternion> cxobj_jobj_flags_jobj_use_quaternion{};
constexpr text<0xa, global_id::cxobj_translate> cxobj_translate{};
constexpr text<0x7, global_id::cxobj_file_jobj_h> cxobj_file_jobj_h{};
constexpr text<0x5, global_id::cxobj_jobj> cxobj_jobj{};
constexpr text<0x6, global_id::cxobj_scale> cxobj_scale{};
constexpr text<0x7, global_id::cxobj_rotate> cxobj_rotate{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CXOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CXOBJ_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
CXOBJ_GUEST(s32, EulerToQuat, global_id::euler_to_quat)
CXOBJ_GUEST(u32, __cvt_fp2unsigned, global_id::cvt_fp2unsigned)
CXOBJ_GUEST(f64, sin, global_id::msl_sin)
CXOBJ_GUEST(u16, GXGetTexObjWidth, global_id::gx_get_tex_obj_width)
CXOBJ_GUEST(u16, GXGetTexObjHeight, global_id::gx_get_tex_obj_height)
CXOBJ_GUEST(void, DrawContext_Prepare, global_id::draw_context_prepare)
CXOBJ_GUEST(void, DrawContext_DrawTexture, global_id::draw_context_draw_texture)
CXOBJ_GUEST(void, CGXTev_SetPreset, global_id::cgx_tev_set_preset)
CXOBJ_GUEST(void, CGXPixel_SetZMode, global_id::cgx_pixel_set_z_mode)
CXOBJ_GUEST(void, CGXPixel_SetAlphaCompare, global_id::cgx_pixel_set_alpha_compare)
CXOBJ_GUEST(void, CGXPixel_SetBlendMode, global_id::cgx_pixel_set_blend_mode)
CXOBJ_GUEST(void, CGXPixel_SetAlphaUpdate, global_id::cgx_pixel_set_alpha_update)
CXOBJ_GUEST(void, CGXPixel_SetColorUpdate, global_id::cgx_pixel_set_color_update)
CXOBJ_GUEST(gc::ptr<CTexObj>, CTexObj_InitFromEntry, global_id::c_tex_obj_init_from_entry)
#undef CXOBJ_GUEST

// A float to an unsigned word, given in a double register.
static u32 FLOAT_TO_U32(f64 value) {
    return __cvt_fp2unsigned(value);
}

// The assignment of a texture: every field but the vtable pointer. The original copies the matrices in a loop, two
// words at each turn.
static void copy_texture(CTexObj& texture, gc::ptr<const CTexObj> source) {
    const auto vtable = texture.gc_vtable;
    texture = *source;
    texture.gc_vtable = vtable;
    constexpr u32 turns = sizeof(CTexObj::matrices) / 8;
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define COPY_TEXTURE(texture, source) copy_texture((texture), (source))

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "cxobj.cpp"

#undef COPY_TEXTURE
#undef MainGame
#undef vec_zero_translate
#undef vec_zero_cursor_scale
#undef vec_zero_scale

} // namespace game_cxobj

GC_DECOMP_EXPORT(cursor_set_scale_xyz, game_cxobj::Cursor_SetScaleXYZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cursor_set_scale, game_cxobj::Cursor_SetScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_no_op35, game_cxobj::XObj_NoOp35, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_return_second_argument62, game_cxobj::XObj_ReturnSecondArgument62, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_anm_queue_word, game_cxobj::XObj_GetAnmQueueWord, gc::abi::flag_none);
GC_DECOMP_EXPORT(cx_obj_set_rotation_y, game_cxobj::CXObj_SetRotationY, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_rotation_z, game_cxobj::CXObj_SetRotationZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_translate_xyz, game_cxobj::CXObj_SetTranslateXYZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_translate, game_cxobj::CXObj_SetTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_rotation, game_cxobj::CXObj_SetRotation, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(notice_screen_draw, game_cxobj::NoticeScreen_Draw, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(vec_history_clear, game_cxobj::VecHistory_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(cx_obj_set_scale_xyz, game_cxobj::CXObj_SetScaleXYZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_scale, game_cxobj::CXObj_SetScale, gc::abi::flag_path_marked);
