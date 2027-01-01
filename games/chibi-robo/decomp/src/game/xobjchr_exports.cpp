// Clang companion of xobjchr.cpp (the robot's unit): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// xobjs_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobjchr {

// Not built here yet: SpiralStreaks_Draw, the European address of DrawContext_DrawEllipse is not proven (to build once
// it is: tools/decomp_callees.py).
#define CHR_DRAWS_STREAKS 0
#define CHR_UPDATES_SPIN_EFFECT 1

// The vtables come before the headers: their inline constructors store them.
#include "xobj_guest.h"

#include "main_game.h"
#include "xobjs.h"
#include "xobjchr.h"
#include "xobjchrmove.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(sizeof(XObj) == 0x980 && offsetof(XObjChr, chr_flags) == 0x980 &&
                  offsetof(XObjChr, action_kind) == 0xBAC && offsetof(XObjChr, slide_mode) == 0xBEC &&
                  offsetof(XObjChr, slide_direction) == 0xBF4 && offsetof(XObjChr, word_d3c) == 0xD3C &&
                  offsetof(XObjChr, sliding_value) == 0x158B0 && offsetof(XObjChr, was_unblocked) == 0x158B4,
              "guest layout of XObjChr");
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, rotate) == 0x1C && offsetof(HSD_JObj, scale) == 0x2C &&
                  offsetof(HSD_JObj, translate) == 0x38,
              "field offsets of HSD_JObj read in the original code");
static_assert(sizeof(CJObj) == 0x38 && offsetof(CJObj, rotate) == 0x14 && offsetof(CJObj, gc_vtable) == 0x34 &&
                  offsetof(CXObj, word_38) == 0x38 && offsetof(CXObj, group1_object_vec) == 0xC8 &&
                  offsetof(CXObj, group1_vec_b) == 0xC8 + 0x20,
              "guest layout of CJObj and CXObj");
static_assert(offsetof(XObj, status) == 0x228 && offsetof(XObj, vec_a) == 0x264 &&
                  offsetof(XObj, touched_shape) == 0x274 && offsetof(XObj, float_6f8) == 0x6F8 &&
                  offsetof(XObj, shape_heights) == 0x6FC && offsetof(XObj, selected_height) == 0x780,
              "guest layout of XObj");
static_assert(offsetof(VecGroup, vec_a) == 0x10 && offsetof(VecGroup, vec_b) == 0x20 && sizeof(VecGroup) == 0x30 &&
                  offsetof(ChrState, state) == 4 && offsetof(ChrInput, stick_x) == 0x34 &&
                  offsetof(ChrInput, stick_y) == 0x38 && offsetof(EvtCommandArguments, sound_id) == 0x14,
              "guest layout of the small types");
static_assert(sizeof(StreakPoint) == 0x18 && offsetof(StreakPoint, strength) == 0xC &&
                  offsetof(StreakPoint, angle) == 0x14 && offsetof(SpiralStreaks, streaks) == 4 &&
                  sizeof(Streak) == 0xF0 && sizeof(KeyedValues) == 0x48 && sizeof(JointPath2) == 8,
              "guest layout of the streaks and tables");
static_assert(offsetof(XObjChr, floor_object) == 0x9D4 && offsetof(XObjChr, target_action) == 0xA44 &&
                  offsetof(XObjChr, target_action_state) == 0xA48 && offsetof(XObjChr, word_ac4) == 0xAC4 &&
                  offsetof(XObjChr, object_ae0) == 0xAE0 && offsetof(XObjChr, word_b68) == 0xB68 &&
                  offsetof(XObjChr, object_b84) == 0xB84 && offsetof(XObjChr, action_object) == 0xBC8 &&
                  offsetof(XObjChr, items) == 0x9688,
              "guest layout of the robot's actions and items");
static_assert(offsetof(XObj, shapes) == 0x24C && offsetof(XObj, enabled_shapes) == 0x250 &&
                  offsetof(XObj, word_788) == 0x788 && offsetof(XObj, word_78c) == 0x78C &&
                  offsetof(ObjectShape, second_half) == 2 && offsetof(CGame, object_bc) == 0x96BC &&
                  offsetof(CGame, object_d0) == 0x96D0 && offsetof(CGame, objects) == 0x9860,
              "guest layout of what tells the kind of floor");
static_assert(offsetof(SpinEffect, strength) == 0x24 && offsetof(SpinEffect, angle) == 0x28 &&
                  offsetof(SpinEffect, phase) == 0x2C && offsetof(StageData, packed_numbers) == 8 &&
                  sizeof(JointPath5) == 0x14 && offsetof(RobotConstants, part_paths) == 0x75C,
              "guest layout of the effect, the stage's numbers and the robot's constants");
static_assert(offsetof(CGame, pixel_settings) == (VERSION == 1 ? 0x294 : 0x290) &&
                  offsetof(CGame, tev_settings) == (VERSION == 1 ? 0x298 : 0x294) &&
                  offsetof(CGame, channel_settings) == (VERSION == 1 ? 0x29C : 0x298) &&
                  offsetof(CGame, drawing_shapes) == (VERSION == 1 ? 0x2A0 : 0x29C) &&
                  offsetof(StreakPoint, color) == 0x10 && offsetof(RobotConstants, inner_disc_angles) == 0xF44 &&
                  offsetof(RobotConstants, outer_disc_angles) == 0xF50 &&
                  offsetof(RobotConstants, halo_angles) == 0xF5C && offsetof(RobotConstants, point_angles) == 0xF68,
              "guest layout of what draws the streaks");
static_assert(offsetof(XObjAttachment, shown) == 0x984, "guest layout of XObjAttachment");
static_assert(offsetof(ChrActionBase, robot) == 0 && offsetof(ChrActionBase, state) == 4 &&
                  offsetof(ChrActionBase, gc_vtable) == 8,
              "guest layout of an action");
static_assert(sizeof(ObjectShape) == 0x20 && offsetof(ObjectShape, offset_x) == 4 &&
                  offsetof(ObjectShape, size_x) == 0x14,
              "guest layout of ObjectShape");
static_assert(sizeof(ObjectGroup) == 0x1804 && offsetof(ObjectGroup, shorts) == 0x1000 &&
                  offsetof(ObjectGroup, count) == 0x1800 && offsetof(CGame, object_groups) == 0xA870 &&
                  offsetof(CGame, word_8580) == 0x8580 && offsetof(CGame, object_d0_stride) == 0x96E0 &&
                  offsetof(CGame, sound) == 0xE7E24,
              "guest layout of the game's state");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<Vec, global_id::xobjchr_shape_offset_template> shape_offset_template_global{};
constexpr gc::global<Vec, global_id::xobjchr_shape_size_template> shape_size_template_global{};
constexpr gc::global<BE(s32), global_id::xobjchr_grandchild_path_first> grandchild_path_first_global{};
constexpr gc::global<BE(s32), global_id::xobjchr_grandchild_path_second> grandchild_path_second_global{};
constexpr gc::global<StageData, global_id::xobjchr_stage_data> stageData_global{};
constexpr gc::global<RobotConstants, global_id::xobjchr_robot_constants> robot_constants_global{};
constexpr gc::global<JointPath5, global_id::xobjchr_robot_part_path> robot_part_path_global{};
#define MainGame (*MainGame_global)
#define stageData (*stageData_global)
#define robot_constants (*robot_constants_global)
#define robot_part_path (*robot_part_path_global)
#if VERSION == 1
constexpr gc::global<BE(s32), global_id::game_frames_per_second> frames_per_second_global{};
#define frames_per_second (*frames_per_second_global)
#endif
#define shape_offset_template (*shape_offset_template_global)
#define shape_size_template (*shape_size_template_global)
#define grandchild_path_first (*grandchild_path_first_global)
#define grandchild_path_second (*grandchild_path_second_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xa, global_id::xobjchr_translate> xobjchr_translate{};
constexpr text<0x7, global_id::xobjchr_file_jobj_h> xobjchr_file_jobj_h{};
constexpr text<0x5, global_id::xobjchr_jobj> xobjchr_jobj{};
constexpr text<0x7, global_id::xobjchr_rotate> xobjchr_rotate{};
constexpr text<0x6, global_id::xobjchr_scale> xobjchr_scale{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define XOBJCHR_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
XOBJCHR_GUEST(s32, Sound_IsSfxPlaying, global_id::sound_is_sfx_playing)
XOBJCHR_GUEST(f64, cos, global_id::msl_cos)
XOBJCHR_GUEST(f64, sin, global_id::msl_sin)
XOBJCHR_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
XOBJCHR_GUEST(f32, PSVECMag, global_id::ps_vec_mag)
XOBJCHR_GUEST(f32, PSVECDistance, global_id::ps_vec_distance)
XOBJCHR_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
XOBJCHR_GUEST(void, HSD_JObjSetFlagsAll, global_id::hsd_jobj_set_flags_all)
XOBJCHR_GUEST(void, HSD_JObjClearFlagsAll, global_id::hsd_jobj_clear_flags_all)
XOBJCHR_GUEST(s32, Globals_IsLoaded, global_id::globals_is_loaded)
XOBJCHR_GUEST(s32, Globals_GetSection18Value, global_id::globals_get_section18_value)
XOBJCHR_GUEST(s32, ItemList_Find, global_id::item_list_find)
XOBJCHR_GUEST(s32, ChrTarget_IsSubtype10, global_id::chr_target_is_subtype10)
XOBJCHR_GUEST(s32, ChrTarget_IsSubtype15, global_id::chr_target_is_subtype15)
XOBJCHR_GUEST(s32, ChrTarget_IsSubtype16, global_id::chr_target_is_subtype16)
XOBJCHR_GUEST(s32, ChrTarget_IsSubtype38, global_id::chr_target_is_subtype38)
XOBJCHR_GUEST(s32, ChrTarget_RaisesSpeed, global_id::chr_target_raises_speed)
XOBJCHR_GUEST(s32, XObj_GetFloorKindAt, global_id::x_obj_get_floor_kind_at)
#undef XOBJCHR_GUEST
constexpr gc::guest_function<global_id::msl_fmod> fmod_function{};
static f64 fmod(f64 value, f64 divisor) {
    return gcsrc::call_guest<f64>(fmod_function.address(), value, divisor);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The word of a float and the C library's NaN.
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define C_LIBRARY_NAN ::std::bit_cast<f32>(0x7FFFFFFFu)
#include "float_guest.h"

// slw: the low 6 bits of the count, 0 from 32 bits on (a shift of 32 bits or more is undefined in C++).
static u32 shift_left(u32 value, u32 count) {
    count &= 0x3F;
    return count < 32 ? value << count : 0;
}
#define SHIFT_LEFT(value, count) shift_left((value), static_cast<u32>(count))

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken).
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
// The same loop with a first turn known at compile time: the original has only the test at the end of each turn.
#define KNOWN_FIRST_TURN_LOOP(first_turn, condition) ((first_turn) || GC_TAKEN(condition))

// The end of a local CJObj: the destructors of the class and of its members store their vtable pointers. Only the test
// of the address of the first member is left in the original.
#define DESTROY_LOCAL_JOBJ(object) destroy_local_jobj(&(object), &(object).translate)
static void destroy_local_jobj(CJObj* object, CVec* translate) {
    object->scale.gc_construct_CVec(); // the same store as its constructor's
    object->gc_vtable = gc::ptr_cast<BE(u32)>(CJObj_vtable.address());
    object->rotate.gc_construct_CVec();
    if (GC_FALLS_THROUGH(translate != NULL))
        translate->gc_construct_CVec();
}

// The same end without the test: the original knows that the object is a local one.
#define DESTROY_LOCAL_JOBJ_UNTESTED(object) destroy_local_jobj_untested(&(object))
static void destroy_local_jobj_untested(CJObj* object) {
    object->scale.gc_construct_CVec();
    object->gc_vtable = gc::ptr_cast<BE(u32)>(CJObj_vtable.address());
    object->rotate.gc_construct_CVec();
    object->translate.gc_construct_CVec();
}

#include "xobjchr.cpp"

#undef SHIFT_LEFT

#undef FLOAT_WORD
#undef C_LIBRARY_NAN
#undef COUNTED_LOOP
#undef KNOWN_FIRST_TURN_LOOP
#undef UNROLLED_LOOP_PATH
#undef DESTROY_LOCAL_JOBJ
#undef DESTROY_LOCAL_JOBJ_UNTESTED
#undef MainGame
#undef shape_offset_template
#undef shape_size_template
#undef grandchild_path_first
#undef grandchild_path_second
#undef stageData
#undef robot_constants
#undef robot_part_path
#if VERSION == 1
#undef frames_per_second
#endif

} // namespace game_xobjchr

GC_DECOMP_EXPORT(spiral_streaks_update, game_xobjchr::SpiralStreaks_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(keyed_values_set, game_xobjchr::KeyedValues_Set, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_set_child_translate, game_xobjchr::CJObj_SetChildTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_jobj_get_grandchild_translate, game_xobjchr::CJObj_GetGrandchildTranslate, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_jobj_get_child_translate, game_xobjchr::CJObj_GetChildTranslate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(fpclassifyf, game_xobjchr::__fpclassifyf, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is_a, game_xobjchr::ChrState_IsA, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_c_vec_frc3_vec, game_xobjchr::__ct__4CVecFRC3Vec, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_b, game_xobjchr::ChrState_IsB, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_c, game_xobjchr::ChrState_IsC, gc::abi::flag_none);
GC_DECOMP_EXPORT(as_4_c_vec_frc3_vec, game_xobjchr::__as__4CVecFRC3Vec, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_d, game_xobjchr::ChrState_IsD, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_c_vec_frc4_c_vec, game_xobjchr::__ct__4CVecFRC4CVec, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_has_status_bit0, game_xobjchr::XObj_HasStatusBit0, gc::abi::flag_none);
GC_DECOMP_EXPORT(evt_command_is_sfx_playing, game_xobjchr::EvtCommand_IsSfxPlaying, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_input_get_stick_length, game_xobjchr::ChrInput_GetStickLength, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_status_clear, game_xobjchr::CStatus_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_is_vec_b_rising, game_xobjchr::VecGroup_IsVecBRising, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_object_count, game_xobjchr::CGame_GetObjectCount, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_selected_height, game_xobjchr::XObj_GetSelectedHeight, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_ay, game_xobjchr::VecGroup_SetVecAY, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_group_object_count, game_xobjchr::CGame_GetGroupObjectCount, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_chr_test_flags_a, game_xobjchr::XObjChr_TestFlagsA, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_group_short, game_xobjchr::CGame_GetGroupShort, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_touched_shape_height, game_xobjchr::XObj_GetTouchedShapeHeight, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_float6_f8, game_xobjchr::XObj_GetFloat6F8, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_distance_xz, game_xobjchr::Vec_DistanceXZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_get_word38, game_xobjchr::CXObj_GetWord38, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_group_object, game_xobjchr::CGame_GetGroupObject, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_jobj_find_child, game_xobjchr::CJObj_FindChild, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(shape_table_get_offset, game_xobjchr::ShapeTable_GetOffset, gc::abi::flag_none);
GC_DECOMP_EXPORT(shape_table_get_size, game_xobjchr::ShapeTable_GetSize, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_copy_vec_a, game_xobjchr::VecGroup_CopyVecA, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_set, game_xobjchr::Vec_Set, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_always_a, game_xobjchr::ChrState_AlwaysA, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_always_b, game_xobjchr::ChrState_AlwaysB, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is0_or6_or9, game_xobjchr::ChrState_Is0Or6Or9, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_always_c, game_xobjchr::ChrState_AlwaysC, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_always_d, game_xobjchr::ChrState_AlwaysD, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is0_or10_a, game_xobjchr::ChrState_Is0Or10A, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is0_or11, game_xobjchr::ChrState_Is0Or11, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is0_or4, game_xobjchr::ChrState_Is0Or4, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is0, game_xobjchr::ChrState_Is0, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_always_e, game_xobjchr::ChrState_AlwaysE, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_normalize, game_xobjchr::Vec_Normalize, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_e, game_xobjchr::ChrState_IsE, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_f, game_xobjchr::ChrState_IsF, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is0_or9_or10_or11, game_xobjchr::ChrState_Is0Or9Or10Or11, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is0_or10_or11, game_xobjchr::ChrState_Is0Or10Or11, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_state_is0_or10_b, game_xobjchr::ChrState_Is0Or10B, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_game_get_word8580, game_xobjchr::CGame_GetWord8580, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_chr_get_word_d3_c, game_xobjchr::XObjChr_GetWordD3C, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_entry_d0, game_xobjchr::CGame_GetEntryD0, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_by, game_xobjchr::VecGroup_SetVecBY, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_g, game_xobjchr::ChrState_IsG, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_is_blocked, game_xobjchr::CGame_IsBlocked, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_h, game_xobjchr::ChrState_IsH, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_distance, game_xobjchr::Vec_Distance, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_no_op, game_xobjchr::ChrState_NoOp, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_test_flags, game_xobjchr::CGame_TestFlags, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_y_and_vec_ay, game_xobjchr::VecGroup_SetYAndVecAY, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_with_vec_a, game_xobjchr::VecGroup_SetWithVecA, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_set_z, game_xobjchr::Vec_SetZ, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_set_x, game_xobjchr::Vec_SetX, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_bz, game_xobjchr::VecGroup_SetVecBZ, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_bx, game_xobjchr::VecGroup_SetVecBX, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_get_vec_b, game_xobjchr::VecGroup_GetVecB, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_length, game_xobjchr::Vec_Length, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_get_vec_a, game_xobjchr::VecGroup_GetVecA, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_az, game_xobjchr::VecGroup_SetVecAZ, gc::abi::flag_none);
GC_DECOMP_EXPORT(vec_group_set_vec_ax, game_xobjchr::VecGroup_SetVecAX, gc::abi::flag_none);
GC_DECOMP_EXPORT(cosf, game_xobjchr::cosf, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinf, game_xobjchr::sinf, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_i, game_xobjchr::ChrState_IsI, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_vec_a, game_xobjchr::XObj_GetVecA, gc::abi::flag_none);
GC_DECOMP_EXPORT(cx_obj_get_group1, game_xobjchr::CXObj_GetGroup1, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_object, game_xobjchr::CGame_GetObject, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_state_is_j, game_xobjchr::ChrState_IsJ, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_c_vec_ffff, game_xobjchr::__ct__4CVecFfff, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_chr_test_flags_b, game_xobjchr::XObjChr_TestFlagsB, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_is_flag1_alone_set, game_xobjchr::CGame_IsFlag1AloneSet, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_update_sliding_value, game_xobjchr::XObjChr_UpdateSlidingValue, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_reset_sliding_value, game_xobjchr::XObjChr_ResetSlidingValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_jobj_get_child_translate_copy, game_xobjchr::CJObj_GetChildTranslateCopy, gc::abi::flag_none);
GC_DECOMP_EXPORT(keyed_values_read_items, game_xobjchr::KeyedValues_ReadItems, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(keyed_values_read_stage, game_xobjchr::KeyedValues_ReadStage, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(keyed_values_update, game_xobjchr::KeyedValues_Update, gc::abi::flag_none);
GC_DECOMP_EXPORT(keyed_values_init, game_xobjchr::KeyedValues_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(spin_effect_update, game_xobjchr::SpinEffect_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_get_floor_kind, game_xobjchr::XObjChr_GetFloorKind, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_set_part_hidden, game_xobjchr::XObjChr_SetPartHidden, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_set_three_parts_hidden, game_xobjchr::XObjChr_SetThreePartsHidden,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_get_speed_factor, game_xobjchr::XObjChr_GetSpeedFactor, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_attachment_hide, game_xobjchr::XObjAttachment_Hide, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_action_set_robot, game_xobjchr::XAction_SetRobot, gc::abi::flag_none);
