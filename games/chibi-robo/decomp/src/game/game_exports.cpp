// Clang companion of game.cpp (the game's base classes): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as system/cfile_exports.cpp and wobj_exports.cpp). Never compiled by the original compiler.
//
// The classes are guest views: a constructor is an ordinary member function on guest memory (gcsrc.h, GC_CONSTRUCTOR),
// so no host object is built and no host vtable is written.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_game {

// The vtables (the game's, in its memory) come before the header: its inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CInterpolationNone_vtable, global_id::game_vt_18_c_interpolation_none, 0x7)
GAME_VTABLE(CInterpolationLinear_vtable, global_id::game_vt_20_c_interpolation_linear, 0x7)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseOutDivide_vtable, global_id::game_vt_27_c_interpolation_ease_out_divide, 0x7)
GAME_VTABLE(CObjArchive_vtable, global_id::game_vt_11_cobj_archive, 0x3)
GAME_VTABLE(CGenerator_vtable, global_id::game_vt_10_c_generator, 0x3)
GAME_VTABLE(MenuEx_vtable, global_id::game_vt_6_menu_ex, 0x3)
GAME_VTABLE(CObjVec_vtable, global_id::game_vt_7_cobj_vec, 0x3)
GAME_VTABLE(CJObj_vtable, global_id::game_vt_5_c_jobj, 0x13)
GAME_VTABLE(CoordInfo_vtable, global_id::game_vt_9_coord_info, 0x3)
GAME_VTABLE(AttrInfo_vtable, global_id::game_vt_8_attr_info, 0x3)
GAME_VTABLE(CAnmQueue_vtable, global_id::game_vt_9_c_anm_queue, 0x3)
GAME_VTABLE(CStopwatch_vtable, global_id::game_vt_10_c_stopwatch, 0x3)
GAME_VTABLE(CColor_vtable, global_id::game_vt_6_c_color, 0x3)
GAME_VTABLE(CShadow_vtable, global_id::game_vt_7_c_shadow, 0x3)
GAME_VTABLE(CGsChannel_vtable, global_id::game_vt_10_c_gs_channel, 0x3)
GAME_VTABLE(CGsTevStage_vtable, global_id::game_vt_11_c_gs_tev_stage, 0x3)
GAME_VTABLE(CStatus64_vtable, global_id::game_vt_9_c_status64, 0x3)
GAME_VTABLE(CFbTexEff_vtable, global_id::game_vt_9_c_fb_tex_eff, 0x7)
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CTexObj_vtable, global_id::game_vt_7_c_tex_obj, 0x3)
GAME_VTABLE(CEvtData_vtable, global_id::game_vt_8_c_evt_data, 0x3)
GAME_VTABLE(CStack_vtable, global_id::game_vt_6_c_stack, 0x3)
GAME_VTABLE(CEvt_vtable, global_id::game_vt_4_c_evt, 0x3)
GAME_VTABLE(FbMirror_vtable, global_id::game_vt_8_fb_mirror, 0x7)
GAME_VTABLE(FbMirrorEx_vtable, global_id::game_vt_10_fb_mirror_ex, 0x7)
GAME_VTABLE(Cursor_vtable, global_id::game_vt_6_cursor, 0x52)
GAME_VTABLE(MenuCursor_vtable, global_id::game_vt_10_menu_cursor, 0x7F)
GAME_VTABLE(CJAnim_vtable, global_id::game_vt_6_cj_anim, 0x7)
GAME_VTABLE(XObj_vtable, global_id::game_vt_4_x_obj, 0x83)
GAME_VTABLE(CInterpolationEaseOut_vtable, global_id::game_vt_21_c_interpolation_ease_out, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CLight_vtable, global_id::game_vt_6_c_light, 0xB)
GAME_VTABLE(CSprite_vtable, global_id::game_vt_7_c_sprite, 0x4)
GAME_VTABLE(CPrimitive_vtable, global_id::game_vt_10_c_primitive, 0x5)
GAME_VTABLE(CFile_vtable, global_id::game_vt_5_c_file, 0xB)
GAME_VTABLE(CXObjIntp_vtable, global_id::game_vt_9_cx_obj_intp, 0x24)
GAME_VTABLE(CXObj_vtable, global_id::game_vt_5_cx_obj, 0x24)
GAME_VTABLE(CJArchive_vtable, global_id::game_vt_9_cj_archive, 0x7)
GAME_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
GAME_VTABLE(AnimSfx_vtable, global_id::xobjs_vt_7_anim_sfx, 0x7)
GAME_VTABLE(XObjFlags_vtable, global_id::xobjs_vt_9_x_obj_flags, 0x53)
GAME_VTABLE(XObjActor_vtable, global_id::xobjs_vt_9_x_obj_actor, 0x60)
GAME_VTABLE(XObjAttachment_vtable, global_id::xobjs_vt_14_x_obj_attachment, 0x56)
GAME_VTABLE(CPtclOne_vtable, global_id::xobjs_vt_8_c_ptcl_one, 0x6)
GAME_VTABLE(CThread_vtable, global_id::xobjs_vt_7_c_thread, 0x4)
GAME_VTABLE(CMsgQueue_vtable, global_id::xobjs_vt_9_c_msg_queue, 0x4)
GAME_VTABLE(XObjRead_vtable, global_id::xobjs_vt_8_x_obj_read, 0x8)
GAME_VTABLE(XObjReadAll_vtable, global_id::xobjs_vt_11_x_obj_read_all, 0x8)
GAME_VTABLE(XObjReadOne_vtable, global_id::xobjs_vt_11_x_obj_read_one, 0x8)
GAME_VTABLE(XObjReadAnm_vtable, global_id::xobjs_vt_11_x_obj_read_anm, 0x8)
#undef GAME_VTABLE

#include "game.h"
#include "main_game.h"
#include "xobjlight.h"
#include "xobjmap.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: where the original's constructors store the vtable pointers, and the fields the unit reaches.
static_assert(offsetof(HSD_JObj, flags) == 0x14 && offsetof(HSD_JObj, rotate) == 0x1C &&
                  offsetof(HSD_JObj, scale) == 0x2C && offsetof(HSD_JObj, translate) == 0x38,
              "field offsets of HSD_JObj read in the original code");
static_assert(sizeof(Quaternion) == 0x10 && sizeof(Mtx34) == 0x30, "guest layout of the matrix library's types");
static_assert(sizeof(Vec) == 0xC && offsetof(CVec, gc_vtable) == 0xC && sizeof(CObjVec) == 0x10, "vectors");
static_assert(offsetof(CJObj, translate) == 4 && offsetof(CJObj, rotate) == 0x14 && offsetof(CJObj, scale) == 0x24 &&
                  offsetof(CJObj, gc_vtable) == 0x34 && sizeof(CJObj) == 0x38,
              "guest layout of CJObj");
static_assert(offsetof(CXObj, archive) + offsetof(CJArchive, gc_vtable) == 0xC4 &&
                  offsetof(CXObj, group1_object_vec) == 0xC8 && offsetof(CXObj, group2_object_vec) == 0xF8 &&
                  offsetof(CXObj, group3_object_vec) == 0x128 && offsetof(CXObj, group3_vec_b) == 0x148,
              "guest layout of CXObj");
static_assert(offsetof(CXObjIntp, interpolated) == 0x1E8 && sizeof(CXObjIntp) == 0x220, "guest layout of CXObjIntp");
static_assert(offsetof(XObj, status) == 0x228 && offsetof(CStatus64, gc_vtable) == 8 &&
                  offsetof(XObj, coord_info) == 0x238 && offsetof(CoordInfo, gc_vtable) == 4 &&
                  offsetof(XObj, attr_info) == 0x240 && offsetof(AttrInfo, gc_vtable) == 8 &&
                  offsetof(XObj, vec_a) == 0x264 && offsetof(XObj, vec_b) == 0x794 && offsetof(XObj, evt) == 0x7A8 &&
                  offsetof(XObj, anm_queue) + offsetof(CAnmQueue, gc_vtable) == 0x894 &&
                  offsetof(XObj, anim) + offsetof(CJAnim, gc_vtable) == 0x978 && sizeof(XObj) == 0x980,
              "guest layout of XObj");
static_assert(offsetof(CEvt, stack_a) == 0x20 && offsetof(CEvt, stack_c) == 0x40 && offsetof(CEvt, gc_vtable) == 0x60 &&
                  offsetof(CEvtData, gc_vtable) == 8 && offsetof(CStack, gc_vtable) == 0xC,
              "guest layout of CEvt");
static_assert(sizeof(CursorHolder) == 0x980 && offsetof(MenuEx, cursor) == 0x28 && offsetof(MenuEx, gc_vtable) == 0x9B0,
              "guest layout of the cursors");
static_assert(offsetof(CCamera, vec_a) == 0x94 && offsetof(CCamera, vec_c) == 0xB4 &&
                  offsetof(CCamera, scale) == 0x118 && offsetof(CCamera, scale_matrix) == 0x128 &&
                  offsetof(CCamera, gc_vtable) == 0x190 && sizeof(CCamera) == 0x194,
              "guest layout of CCamera");
static_assert(offsetof(CCamera, vec_b) == 0xA4 && offsetof(CCamera, fov) == 0xD8 && offsetof(CCamera, float_e4) == 0xE4,
              "fields of CCamera set in the original code");
static_assert(offsetof(FbSubwin, word_124) == 0x124 && offsetof(FbSubwin, float_130) == 0x130,
              "guest layout of FbSubwin");
static_assert(offsetof(CLight, next) == 0xC && offsetof(HSD_Shadow, camera) == 4,
              "guest layout of the lists of lights");
static_assert(offsetof(CGame, word_before_flags) == (VERSION == 1 ? 0x1B10 : 0x1B0C) &&
                  offsetof(CGame, camera) == (VERSION == 1 ? 0x1CBC : 0x1CB4) &&
                  offsetof(CGame, lights) == (VERSION == 1 ? 0x1E50 : 0x1E48) &&
                  offsetof(CGame, member_14) == (VERSION == 1 ? 0x2BB0 : 0x2BA8) &&
                  offsetof(CGame, word_472c) == 0x472C && offsetof(CGame, word_4930) == 0x4930 &&
                  offsetof(CGame, object_94) == 0x9694 && offsetof(CGame, object_groups) == 0xA870 &&
                  offsetof(ObjectGroup, shorts) == 0x1000 && offsetof(ObjectGroup, count) == 0x1800,
              "fields of CGame read in the original code");
static_assert(offsetof(XObjMap, light_count) == 0xB84 && offsetof(XObjMap, lights) == 0xB88 &&
                  offsetof(XObjLight, light_count) == 0x980 && offsetof(XObjLight, lights) == 0x984,
              "guest layout of the objects that hold lights");
static_assert(offsetof(CLight, vec_a) == 0xD8 && offsetof(CLight, interest) == 0xE8 &&
                  offsetof(CLight, vec_b) == 0xF8 && offsetof(CLight, color_a) == 0x108 &&
                  offsetof(CLight, color_b) == 0x110 &&
                  offsetof(CLight, shadow) + offsetof(CShadow, hsd_shadow) == 0x15C &&
                  offsetof(CLight, shadow) + offsetof(CShadow, in_use) == 0x160 &&
                  offsetof(CLight, shadow) + offsetof(CShadow, camera) == 0x1B8 &&
                  offsetof(CLight, shadow) + offsetof(CShadow, gc_vtable) == 0x350 &&
                  offsetof(CLight, gc_vtable) == 0x354,
              "guest layout of CLight and CShadow");
static_assert(offsetof(CTexObj, gc_vtable) == 0xFC && offsetof(CSprite, gc_vtable) == 0x264, "guest layout of CSprite");
static_assert(offsetof(CFbTexEff, texture) == 0x1C && offsetof(CFbTexEff, gc_vtable) == 0x120 &&
                  offsetof(FbMirror, camera) == 0x128,
              "guest layout of FbMirror");
static_assert(offsetof(CGsTevStage, gc_vtable) == 0x94 && offsetof(CStopwatch, gc_vtable) == 0x38 &&
                  offsetof(CGenerator, gc_vtable) == 8,
              "guest layout of the small classes");
static_assert(offsetof(CObjArchive, file) == 0x44 && offsetof(CObjArchive, loaded) == 0x130 &&
                  offsetof(CObjArchive, gc_vtable) == 0x134,
              "guest layout of CObjArchive");
static_assert(offsetof(CInterfaceInterpolation, gc_vtable) == 0 && offsetof(CInterpolationEaseOutDivide, value) == 4 &&
                  offsetof(CInterpolationEaseOutDivide, divisor) == 0xC,
              "guest layout of the interpolations");
static_assert(offsetof(CCameraAction, vec_b) == 0x10 && offsetof(CCameraAction, vec_c) == 0x20 &&
                  offsetof(CCameraAction, float_a) == 0x30 && offsetof(CCameraAction, result) == 0x38 &&
                  offsetof(GameWork, camera_area_distance) == 0x10 && sizeof(GameRecord) == 0x18,
              "guest layout of the camera actions and of the game's records");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<GameRecord, global_id::game_game_record> game_record_global{};
constexpr gc::global<Vec, global_id::game_vec_zero_template> vec_zero_template_global{};
constexpr gc::global<GameWork, global_id::game_game_work> game_work_global{};
constexpr gc::global<gc::array<BE(u32), 8>, global_id::game_aram_block_table> aram_block_table{};
#define game_record (*game_record_global)
#define vec_zero_template (*vec_zero_template_global)
#define game_work (*game_work_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xa, global_id::game_translate> game_translate{};
constexpr text<0x7, global_id::game_file_jobj_h> game_file_jobj_h{};
constexpr text<0x5, global_id::game_jobj> game_jobj{};
constexpr text<0x6, global_id::game_scale> game_scale{};
constexpr text<0x7, global_id::game_rotate> game_rotate{};
constexpr text<0x5, global_id::game_qp> game_qp{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define GAME_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
GAME_GUEST(void, delete_object, global_id::dl_f_pv)
GAME_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
GAME_GUEST(void, PSVECAdd, global_id::ps_vec_add)
GAME_GUEST(void, PSVECScale, global_id::ps_vec_scale)
GAME_GUEST(s32, DVDChangeDir, global_id::dvd_change_dir)
GAME_GUEST(s32, DVDSetAutoFatalMessaging, global_id::dvd_set_auto_fatal_messaging)
GAME_GUEST(u32, ARInit, global_id::ar_init)
GAME_GUEST(void, ARQInit, global_id::arq_init)
GAME_GUEST(void, HSD_LObjSetInterest, global_id::hsd_lobj_set_interest)
GAME_GUEST(void, HSD_LObjSetPosition, global_id::hsd_lobj_set_position)
GAME_GUEST(void, HSD_CObjSetFov, global_id::hsd_cobj_set_fov)
GAME_GUEST(void, HSD_CObjSetScissorx4, global_id::hsd_cobj_set_scissorx4)
GAME_GUEST(void, HSD_CObjSetViewportfx4, global_id::hsd_cobj_set_viewportfx4)
GAME_GUEST(void, HSD_CObjSetProjectionType, global_id::hsd_cobj_set_projection_type)
GAME_GUEST(void, HSD_ShadowSetActive, global_id::hsd_shadow_set_active)
GAME_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
GAME_GUEST(void, HSD_VIDrawDoneXFB, global_id::hsd_vi_draw_done_xfb)
GAME_GUEST(s32, EulerToQuat, global_id::euler_to_quat)
#undef GAME_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "game.cpp"

// __dt__5CJObjFv: the original compiler makes it from the destructors of CJObj and CVec, which do nothing themselves.
// Each class's destructor stores its own vtable, then its members' run, last member first, each one behind a test of
// its address that never fails; the memory is given back when the second parameter is positive (a `delete`).
static void destroy_CVec(PTR(CVec) vec) {
    if (GC_FALLS_THROUGH(vec != NULL))
        GC_CONSTRUCT(CVec, *vec); // the same store as its constructor's
}

// __dt__4CVecFv, made by the original compiler too: the same steps for a vector alone.
static PTR(CVec) destroy_CVec_and_free(PTR(CVec) vec, s16 free_memory) {
    if (GC_FALLS_THROUGH(vec != NULL)) {
        GC_CONSTRUCT(CVec, *vec);
        if (GC_FALLS_THROUGH(free_memory > 0))
            delete_object(vec);
    }
    return vec;
}

static PTR(CJObj) destroy_CJObj(PTR(CJObj) object, s16 free_memory) {
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->gc_vtable = gc::ptr_cast<BE(u32)>(CJObj_vtable.address());
        destroy_CVec(gc::address_of(object->scale));
        destroy_CVec(gc::address_of(object->rotate));
        destroy_CVec(gc::address_of(object->translate));
        if (GC_FALLS_THROUGH(free_memory > 0))
            delete_object(object);
    }
    return object;
}

#undef game_record
#undef vec_zero_template
#undef game_work

} // namespace game_game

using namespace game_game;
using gcsrc::constructor_entry;

GC_DECOMP_EXPORT(dt_4_c_vec_fv, game_game::destroy_CVec_and_free, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_game_get_mode8, game_game::CGame_GetMode8, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(get_motion_camera, game_game::GetMotionCamera, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_word_before_flags, game_game::CGame_GetWordBeforeFlags, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_camera, game_game::CGame_GetCamera, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_member14, game_game::CGame_GetMember14, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_no_op46, game_game::XObj_NoOp46, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_light_set_position, game_game::CLight_SetPosition, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_vec_a4, game_game::CCamera_SetVecA4, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_vec_add, game_game::CVec_Add, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_vec_scale, game_game::CVec_Scale, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_list_active_objects, game_game::CGame_ListActiveObjects, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_game_select_lights, game_game::CGame_SelectLights, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_set_scissor, game_game::CCamera_SetScissor, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_viewport, game_game::CCamera_SetViewport, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_fade_no_op1, game_game::CScrnFade_NoOp1, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_fov, game_game::CCamera_SetFov, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_float_e4, game_game::CCamera_SetFloatE4, gc::abi::flag_none);
GC_DECOMP_EXPORT(fb_subwin_clear, game_game::FbSubwin_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_vec94, game_game::CCamera_SetVec94, gc::abi::flag_none);
GC_DECOMP_EXPORT(fb_mirror_no_op1, game_game::FbMirror_NoOp1, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_area_get_global_distance,
                 game_game::CCameraActionArea_GetGlobalDistance, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_anim_no_op1, game_game::CCameraActionAnim_NoOp1, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_default_no_op5, game_game::CCameraActionDefault_NoOp5, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_anim_no_op6, game_game::CCameraActionAnim_NoOp6, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_set_vec_a, game_game::CCameraAction_SetVecA, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_set_vec_b, game_game::CCameraAction_SetVecB, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_set_vec_c, game_game::CCameraAction_SetVecC, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_set_float30, game_game::CCameraAction_SetFloat30, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_set_float34, game_game::CCameraAction_SetFloat34, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_return_zero18, game_game::CCameraAction_ReturnZero18, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_get_result, game_game::CCameraAction_GetResult, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_get_constant20, game_game::CCameraAction_GetConstant20, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_return_zero21, game_game::CCameraAction_ReturnZero21, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_interpolation_ease_out_divide_start,
                 game_game::CInterpolationEaseOutDivide_Start, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_interpolation_ease_out_divide_update,
                 game_game::CInterpolationEaseOutDivide_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_interpolation_ease_out_divide_get_value,
                 game_game::CInterpolationEaseOutDivide_GetValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(dt_5_c_jobj_fv, game_game::destroy_CJObj, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_set_translate, game_game::CJObj_SetTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_set_scale_xyz, game_game::CJObj_SetScaleXYZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_set_scale, game_game::CJObj_SetScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_set_rotation, game_game::CJObj_SetRotation, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_10_fb_mirror_ex_fv,
                 constructor_entry<&FbMirrorEx::gc_construct_FbMirrorEx>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_18_c_interpolation_none_fv,
                 constructor_entry<&CInterpolationNone::gc_construct_CInterpolationNone>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_27_c_interpolation_ease_out_divide_fv,
                 constructor_entry<&CInterpolationEaseOutDivide::gc_construct_CInterpolationEaseOutDivide>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_21_c_interpolation_ease_out_fv,
                 constructor_entry<&CInterpolationEaseOut::gc_construct_CInterpolationEaseOut>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_20_c_interpolation_linear_fv,
                 constructor_entry<&CInterpolationLinear::gc_construct_CInterpolationLinear>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_23_c_interpolation_ease_in_out_fv,
                 constructor_entry<&CInterpolationEaseInOut::gc_construct_CInterpolationEaseInOut>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_7_c_tex_obj_fv, constructor_entry<&CTexObj::gc_construct_CTexObj>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_7_c_sprite_fv, constructor_entry<&CSprite::gc_construct_CSprite>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_12_cursor_holder_fv,
                 constructor_entry<&CursorHolder::gc_construct_CursorHolder>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_6_cursor_fv, constructor_entry<&Cursor::gc_construct_Cursor>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_x_obj_fv, constructor_entry<&XObj::gc_construct_XObj>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_9_cx_obj_intp_fv, constructor_entry<&CXObjIntp::gc_construct_CXObjIntp>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_5_cx_obj_fv, constructor_entry<&CXObj::gc_construct_CXObj>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_11_cobj_archive_fv,
                 constructor_entry<&CObjArchive::gc_construct_CObjArchive>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_c_vec_fv, constructor_entry<&CVec::gc_construct_CVec>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_generator_fv,
                 constructor_entry<&CGenerator::gc_construct_CGenerator>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_5_c_file_fv, constructor_entry<&CFile::gc_construct_CFile>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_6_menu_ex_fv, constructor_entry<&MenuEx::gc_construct_MenuEx>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_menu_cursor_fv,
                 constructor_entry<&MenuCursor::gc_construct_MenuCursor>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_6_c_light_fv, constructor_entry<&CLight::gc_construct_CLight>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_stopwatch_fv,
                 constructor_entry<&CStopwatch::gc_construct_CStopwatch>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_7_c_camera_fv, constructor_entry<&CCamera::gc_construct_CCamera>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_10_c_gs_channel_fv,
                 constructor_entry<&CGsChannel::gc_construct_CGsChannel>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_11_c_gs_tev_stage_fv,
                 constructor_entry<&CGsTevStage::gc_construct_CGsTevStage>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_game_cpp, game_game::construct_game_record, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_light_set_interest, game_game::CLight_SetInterest, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_scale, game_game::CCamera_SetScale, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_vec_b4, game_game::CCamera_SetVecB4, gc::abi::flag_none);
GC_DECOMP_EXPORT(init_dvd, game_game::init_dvd, gc::abi::flag_none);
GC_DECOMP_EXPORT(init_aram, game_game::init_aram, gc::abi::flag_none);
GC_DECOMP_EXPORT(vi_draw_done_xfb, game_game::vi_draw_done_xfb, gc::abi::flag_none);
