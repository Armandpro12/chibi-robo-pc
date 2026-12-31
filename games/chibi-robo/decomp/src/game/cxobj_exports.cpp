// Clang companion of cxobj.cpp (the joint of a game object): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cxobj {

// NoticeScreen_Draw is not built here yet: the European addresses of two drawing functions it calls are not proven.
#define CXOBJ_DRAWS_NOTICE 0

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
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
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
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
#undef CXOBJ_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "cxobj.cpp"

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
GC_DECOMP_EXPORT(vec_history_clear, game_cxobj::VecHistory_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(cx_obj_set_scale_xyz, game_cxobj::CXObj_SetScaleXYZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_scale, game_cxobj::CXObj_SetScale, gc::abi::flag_path_marked);
