// Clang companion of xobjchrmove.cpp (the robot's movements): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobjchrmove {

// ChrHalos_Draw and ChrGlow_Draw are not built here yet: the European addresses of DrawContext_DrawEllipse (both) and
// DrawContext_DrawColoredVertices (the second) are not proven. To build once they are (tools/decomp_callees.py).
#define CHR_RESETS_ACTION 1
#define CHR_DRAWS_HALOS 0
#define CHR_DRAWS_GLOW 0

#include "xobj_guest.h"
#include "main_game.h"
#include "xobjchrmove.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(ChrAction, robot) == 0x0 && offsetof(ChrAction, state) == 0x4 &&
                  offsetof(ChrAction, gc_vtable) == 0x8 && offsetof(ChrAction, ring_wanted) == 0x2C &&
                  offsetof(ChrAction, vec_30) == 0x30 && offsetof(ChrAction, vec_3c) == 0x3C &&
                  offsetof(ChrAction, ring_circles) == 0x48 && sizeof(ChrRingCircle) == 0x34 &&
                  offsetof(ChrAction, ring_strength) == 0xB0 && offsetof(ChrAction, ring_angle_b) == 0xB8 &&
                  offsetof(ChrAction, number_bc) == 0xBC,
              "guest layout of ChrAction");
static_assert(offsetof(ChrTargetAction, target) == 0x20 && offsetof(ChrTargetAction, state_number) == 0x2C &&
                  offsetof(ChrTargetAction, short_48) == 0x48 && offsetof(ChrTargetAction, word_60) == 0x60 &&
                  offsetof(ChrTargetAction, word_6c) == 0x6C && offsetof(ChrTargetAction, word_74) == 0x74,
              "guest layout of ChrTargetAction");
static_assert(offsetof(ChrTarget, object) == 0x20 && offsetof(ChrTarget, use) == 0x24, "guest layout of ChrTarget");
static_assert(offsetof(ChrHalos, groups) == 0x30 && sizeof(ChrHaloGroup) == 0xD84 &&
                  offsetof(ChrHaloGroup, halos) == 0xB4 && sizeof(ChrHalo) == 0x18 &&
                  offsetof(ChrHalo, strength) == 0xC && offsetof(ChrHalo, radius) == 0x10 &&
                  offsetof(ChrHalo, color) == 0x14 && offsetof(ChrGlow, position) == 0x4 &&
                  sizeof(ColoredVertex) == 0x10 && sizeof(GlowBand) == 0x320,
              "guest layout of the halos and of the glow");
static_assert(offsetof(CGame, current_camera) == (VERSION == 1 ? 0x48 : 0x44) &&
                  offsetof(CGame, pixel_settings) == (VERSION == 1 ? 0x294 : 0x290) &&
                  offsetof(CCamera, view_matrix) == 0xE8,
              "guest layout of the game's state and of CCamera");
static_assert(offsetof(ChrButtons, held_buttons) == 0x4 && offsetof(ChrButtons, buttons) == 0x14 &&
                  offsetof(ChrButtons, stick_x) == 0x34 && offsetof(ChrButtons, stick_y) == 0x38 &&
                  offsetof(ObjectAttribute, type) == 0x14 &&
                  offsetof(ObjectAttribute, subtype) == 0x16 && offsetof(ChrGlow, strength) == 0x10,
              "guest layout of the small types");
static_assert(offsetof(XObjChr, stops_ring) == 0xC44 && offsetof(XObjChr, tool) == 0x95D0 &&
                  offsetof(XObjChr, next_tool) == 0x95D4 && offsetof(XObjChr, linked_object) == 0x9E4 &&
                  offsetof(XObjChr, word_ac4) == 0xAC4 && offsetof(XObjChr, word_b14) == 0xB14,
              "guest layout of XObjChr");
static_assert(offsetof(XObj, animation) == 0x158 && offsetof(XObj, status) == 0x228 &&
                  offsetof(XObj, attr_info) == 0x240,
              "guest layout of XObj");
static_assert(offsetof(CXObj, group1_object_vec) == 0xC8 && offsetof(CXObj, group2_object_vec) == 0xF8 &&
                  offsetof(CXObj, group3_object_vec) == 0x128,
              "guest layout of CXObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::xobjchrmove_file_jobj_h> jobj_h_file{};
constexpr text<5, global_id::xobjchrmove_jobj> jobj_h_jobj{};
constexpr text<7, global_id::xobjchrmove_rotate> jobj_h_rotate{};

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// Functions of other units (guest code).
XOBJ_GUEST(void, ScreenRing_SetColors, global_id::screen_ring_set_colors)

#include "float_guest.h"

// The word of a float and the C library's NaN.
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define C_LIBRARY_NAN ::std::bit_cast<f32>(0x7FFFFFFFu)

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

#include "xobjchrmove.cpp"

#undef MainGame
#undef FLOAT_WORD
#undef C_LIBRARY_NAN

} // namespace game_xobjchrmove

GC_DECOMP_EXPORT(chr_action_no_op, game_xobjchrmove::ChrAction_NoOp, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_action_update_ring, game_xobjchrmove::ChrAction_UpdateRing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_stop_with_tool3, game_xobjchrmove::ChrAction_StopWithTool3, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_reset, game_xobjchrmove::ChrAction_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_action_set_speed_by_state, game_xobjchrmove::ChrAction_SetSpeedByState, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_glow_update, game_xobjchrmove::ChrGlow_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_leave_state2_or5_or16, game_xobjchrmove::ChrAction_LeaveState2Or5Or16,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_leave_state5, game_xobjchrmove::ChrAction_LeaveState5, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_choose_ring, game_xobjchrmove::ChrAction_ChooseRing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_stop, game_xobjchrmove::ChrAction_Stop, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_read_joint_groups, game_xobjchrmove::CXObj_ReadJointGroups, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_leave_state4_or12_or15, game_xobjchrmove::ChrAction_LeaveState4Or12Or15,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype38, game_xobjchrmove::ChrTarget_IsSubtype38, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype16, game_xobjchrmove::ChrTarget_IsSubtype16, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype15, game_xobjchrmove::ChrTarget_IsSubtype15, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype10, game_xobjchrmove::ChrTarget_IsSubtype10, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_release_target, game_xobjchrmove::ChrAction_ReleaseTarget, gc::abi::flag_path_marked);
