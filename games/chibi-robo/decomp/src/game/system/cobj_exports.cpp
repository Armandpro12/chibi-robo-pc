// Clang companion of cobj.cpp (the objects of a scene): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode): single-precision results are computed as the console does in it.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cobj {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "cobj.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, rotate) == 0x1C && offsetof(HSD_JObj, scale) == 0x2C &&
                  offsetof(HSD_JObj, translate) == 0x38,
              "guest layout of HSD_JObj");
static_assert(offsetof(CXObj, jobj) == 0 && offsetof(CXObj, translate) == 4 && offsetof(CXObj, rotate) == 0x14 &&
                  offsetof(CXObj, scale) == 0x24 && offsetof(CXObj, gc_vtable) == 0x34 &&
                  offsetof(CXObj, word_38) == 0x38 && offsetof(CXObj, word_3c) == 0x3C &&
                  offsetof(CXObj, group1_vec_a) == 0xD8 && offsetof(CXObj, group1_vec_b) == 0xE8 &&
                  offsetof(CXObj, group3_vec_a) == 0x138 && offsetof(CXObj, group3_vec_b) == 0x148 &&
                  offsetof(CXObj, archive) == 0x48 &&
                  offsetof(CXObj, group1_object_vec) == 0xC8 && offsetof(CXObj, group2_object_vec) == 0xF8 &&
                  offsetof(CXObj, group2_vec_a) == 0x108 && offsetof(CXObj, group2_vec_b) == 0x118 &&
                  offsetof(CXObj, group3_object_vec) == 0x128,
              "guest layout of CXObj");
static_assert(offsetof(CXObjIntp, animation) == 0x158 && offsetof(CXObjIntp, float_15c) == 0x15C &&
                  offsetof(CXObjIntp, float_160) == 0x160 && offsetof(CXObjIntp, second_color) == 0x164 &&
                  offsetof(CXObjIntp, first_color) == 0x168 && offsetof(CXObjIntp, has_joint_values) == 0x16C &&
                  offsetof(CXObjIntp, joint_values) == 0x170 && sizeof(JointValue) == 0xC &&
                  offsetof(CXObjIntp, interpolated) == 0x1E8,
              "guest layout of CXObjIntp");
static_assert(offsetof(CJArchive, archive) == 0 && offsetof(CJArchive, joint) == 0x18 &&
                  offsetof(CJArchive, joint_animations) == 0x1C && offsetof(CJArchive, material_animations) == 0x20 &&
                  offsetof(CJArchive, shape_animations) == 0x24 && offsetof(CJArchive, scene_camera) == 0x28 &&
                  offsetof(CJArchive, scene_lights) == 0x2C && offsetof(CJArchive, scene_fog) == 0x4C &&
                  offsetof(CJArchive, animation_count) == 0x50 &&
                  offsetof(CJArchive, camera_animation_count) == 0x54 &&
                  offsetof(CJArchive, light_animation_counts) == 0x58 &&
                  offsetof(CJArchive, fog_animation_count) == 0x78 && offsetof(CJArchive, gc_vtable) == 0x7C &&
                  sizeof(CJArchive) == 0x80,
              "guest layout of CJArchive");
static_assert(offsetof(MovingVec, target) == 0x10 && offsetof(MovingVec, speed) == 0x20, "guest layout of MovingVec");
static_assert(offsetof(JointTurn, kind) == 2 && offsetof(JointTurn, step) == 0xC &&
                  offsetof(JointTurn, object) == 0x10 && sizeof(JointTurn) == 0x1C,
              "guest layout of JointTurn");
static_assert(offsetof(HSD_DObj, mobj) == 8 && offsetof(HSD_DObj, pobj) == 0xC && sizeof(SceneModel) == 0x10 &&
                  sizeof(Scene) == 0x10 && offsetof(TriangleRef, matrix) == 0x14 &&
                  offsetof(SceneObject, animations) == 4 && offsetof(HSD_AnimJoint, next) == 4,
              "guest layout of the unit's records");
static_assert(sizeof(HSD_MObjInfo) == 0x54 && offsetof(HSD_MObjInfo, make_texp) == 0x44 && sizeof(XCObj) == 0x28,
              "guest layout of the class x_cobj (sizes given to hsdInitClassInfo)");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_MObjInfo, global_id::cobj_x_cobj_info> x_cobj_info_global{};
constexpr gc::global<HSD_MObjInfo, global_id::hsd_mobj_info> hsdMObj_global{};
#define x_cobj_info (*x_cobj_info_global)
#define hsdMObj (*hsdMObj_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xa, global_id::cobj_translate> jobj_h_translate{};
constexpr text<0xd, global_id::cobj_halt> cobj_halt{};
constexpr text<0x9, global_id::cobj_cobj_cpp> cobj_cobj_cpp{};
constexpr text<0xd, global_id::cobj_x_cobj_class> cobj_x_cobj_class{};
constexpr text<0x5, global_id::cobj_init> init_function_name{};
constexpr text<0x7, global_id::cobj_file_jobj_h> jobj_h_file{};
constexpr text<0x5, global_id::cobj_jobj> jobj_h_jobj{};
constexpr text<0x6, global_id::cobj_scale> jobj_h_scale{};
constexpr text<0x7, global_id::cobj_rotate> jobj_h_rotate{};
constexpr text<0x5, global_id::cobj_s_s> cobj_s_s{};
constexpr text<0x7, global_id::cobj_x_cobj> cobj_x_cobj{};
constexpr text<0x1, global_id::cobj_system_cobj_panic_prefix> system_cobj_panic_prefix{};

// The address of XCObjMakeTExp, not decompiled yet (GC_GUEST_FUNCTION).
constexpr gc::guest_function<global_id::x_cobj_make_texp_function> x_cobj_make_texp_function{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define COBJ_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
COBJ_GUEST(void, OSReport, global_id::os_report)
COBJ_GUEST(void, OSPanic, global_id::os_panic)
COBJ_GUEST(void, PSMTXMultVecArray, global_id::ps_mtx_mult_vec_array)
COBJ_GUEST(void, JObj_ResetTree, global_id::jobj_reset_tree)
COBJ_GUEST(void, CXObj_ReadJointGroups, global_id::cx_obj_read_joint_groups)
COBJ_GUEST(void, HSD_PObjClearFlags, global_id::hsd_pobj_clear_flags)
COBJ_GUEST(void, HSD_PObjSetFlags, global_id::hsd_pobj_set_flags)
COBJ_GUEST(void, HSD_MObjSetFlags, global_id::hsd_mobj_set_flags)
COBJ_GUEST(void, HSD_MObjClearFlags, global_id::hsd_mobj_clear_flags)
COBJ_GUEST(void, HSD_JObjRemoveAnimAll, global_id::hsd_jobj_remove_anim_all)
COBJ_GUEST(PTR(HSD_DObj), HSD_JObjGetDObj, global_id::hsd_jobj_get_dobj)
COBJ_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
COBJ_GUEST(s32, EulerToQuat, global_id::euler_to_quat)
COBJ_GUEST(PTR(BE(u8)), HSD_ArchiveGetPublic, global_id::hsd_archive_get_public)
COBJ_GUEST(PTR(void), HSD_ArchiveGetPublicAddress, global_id::hsd_archive_get_public_address)
#undef COBJ_GUEST

constexpr gc::guest_function<global_id::msl_atan2> msl_atan2{};
static f64 atan2(f64 y, f64 x) { return gcsrc::call_guest<f64>(msl_atan2.address(), y, x); }

// The source passes sizeof (64 bits here); the original passes a word.
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// --- what the source leaves to the companion ------------------------------------------------------------------------
// b - a * c with one rounding (fnmsubs): the opposite of a * c - b; a result that is not a number keeps its sign.
static f32 negative_multiply_subtract(f32 a, f32 c, f32 b) {
    const f32 difference = gc::fp::fmadds(GC_FP_MODE, a, c, std::isnan(b) ? f64{b} : gc::fp::fneg(b));
    return std::isnan(difference) ? difference : static_cast<f32>(gc::fp::fneg(difference));
}
#define COBJ_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define COBJ_FNMSUBS(a, c, b) negative_multiply_subtract((a), (c), (b))
#define COBJ_ADD(value, number) ((value) = GC_FADDS((value), (number)))
#define COBJ_SUBTRACT(value, number) ((value) = GC_FSUBS((value), (number)))
#define COBJ_ADD_PRODUCT(value, a, c) ((value) = COBJ_FMADDS((a), (c), (value)))
#define COBJ_SUBTRACT_PRODUCT(value, a, c) ((value) = COBJ_FNMSUBS((a), (c), (value)))

// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken); the same when the original knows that there is a first turn: no test before it.
#define COUNTED_TURN(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
#define KNOWN_FIRST_TURN(first_turn, condition) ((first_turn) || GC_TAKEN(condition))

// The branches of the original's comparisons on the name of an axis (JointTurn_Init).
static s32 axis_path(s32 axis) {
    if (GC_TAKEN(axis == 'x'))
        return axis;
    if (GC_TAKEN(axis >= 'x')) {
        if (!GC_TAKEN(axis == 'z'))
            GC_TAKEN(axis >= 'z');
        return axis;
    }
    if (GC_TAKEN(axis == 'Y'))
        return axis;
    if (GC_TAKEN(axis >= 'Y')) {
        GC_TAKEN(axis >= 'Z' + 1);
        return axis;
    }
    GC_TAKEN(axis >= 'X');
    return axis;
}

// Defined after the functions that call them.
u8 CXObj_UpdateScale(PTR(CXObj) object, u32 frames);
u8 CXObj_UpdateTranslate(PTR(CXObj) object, u32 frames);
u8 CXObj_UpdateRotation(PTR(CXObj) object, u32 frames);

#include "cobj.cpp"

#undef MOVE_TOWARD
#undef COBJ_ADD
#undef COBJ_SUBTRACT
#undef COBJ_ADD_PRODUCT
#undef COBJ_SUBTRACT_PRODUCT
#undef COBJ_FMADDS
#undef COBJ_FNMSUBS
#undef COUNTED_TURN
#undef KNOWN_FIRST_TURN
#undef x_cobj_info
#undef hsdMObj

} // namespace game_cobj

GC_DECOMP_EXPORT(joint_turn_update, game_cobj::JointTurn_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(joint_turn_init, game_cobj::JointTurn_Init, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_update_scale, game_cobj::CXObjIntp_UpdateScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_update_translate, game_cobj::CXObjIntp_UpdateTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_update_rotation, game_cobj::CXObjIntp_UpdateRotation, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_reset_joints, game_cobj::CXObjIntp_ResetJoints, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_add_joint_value, game_cobj::CXObjIntp_AddJointValue, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_remove_animation, game_cobj::CXObj_RemoveAnimation, gc::abi::flag_none);
GC_DECOMP_EXPORT(cx_obj_turn_to_y, game_cobj::CXObj_TurnToY, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_update_scale, game_cobj::CXObj_UpdateScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_update_translate, game_cobj::CXObj_UpdateTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_update_rotation, game_cobj::CXObj_UpdateRotation, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_set_jobj, game_cobj::CXObj_SetJObj, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_intp_reset, game_cobj::CXObjIntp_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_cobj_info_init, game_cobj::XCObjInfoInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(cobj_vec_update, game_cobj::CObjVec_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_clear_pobj_flags, game_cobj::JObj_ClearPObjFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_set_pobj_flags, game_cobj::JObj_SetPObjFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_clear_mobj_flags, game_cobj::JObj_ClearMObjFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_set_mobj_flags, game_cobj::JObj_SetMObjFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cj_archive_find_anim_joint, game_cobj::CJArchive_FindAnimJoint, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cj_archive_set_scene, game_cobj::CJArchive_SetScene, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(count_one, game_cobj::CountOne, gc::abi::flag_none);
GC_DECOMP_EXPORT(triangle_ref_get_vertices, game_cobj::TriangleRef_GetVertices, gc::abi::flag_path_marked);
