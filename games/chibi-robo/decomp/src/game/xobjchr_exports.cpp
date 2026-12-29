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

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CJObj_vtable, global_id::game_vt_5_c_jobj, 0x13)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "main_game.h"
#include "xobjchr.h"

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
#define MainGame (*MainGame_global)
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
#undef XOBJCHR_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The word of a float, the C library's NaN, and b - a * c with one rounding (fnmsubs: the opposite of a * c - b, except
// that a NaN keeps its sign).
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define C_LIBRARY_NAN ::std::bit_cast<f32>(0x7FFFFFFFu)
static f32 single_fnmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    const f32 difference = ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
    return ::std::isnan(difference) ? difference : static_cast<f32>(::gc::fp::fneg(difference));
}

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken), and the bdnz of a loop of a constant count it unrolled.
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 0; turn < turns; turn++)
        GC_TAKEN(turn + 1 < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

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

#include "xobjchr.cpp"

#undef FLOAT_WORD
#undef C_LIBRARY_NAN
#undef COUNTED_LOOP
#undef UNROLLED_LOOP_PATH
#undef DESTROY_LOCAL_JOBJ
#undef MainGame
#undef shape_offset_template
#undef shape_size_template
#undef grandchild_path_first
#undef grandchild_path_second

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
GC_DECOMP_EXPORT(c_game_is_paused_by_flag0, game_xobjchr::CGame_IsPausedByFlag0, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_update_sliding_value, game_xobjchr::XObjChr_UpdateSlidingValue, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_chr_reset_sliding_value, game_xobjchr::XObjChr_ResetSlidingValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_jobj_get_child_translate_copy, game_xobjchr::CJObj_GetChildTranslateCopy, gc::abi::flag_none);
