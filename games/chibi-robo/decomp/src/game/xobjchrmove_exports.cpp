// Clang companion of xobjchrmove.cpp (the robot's movements): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobjchrmove {

#include "xobj_guest.h"
#include "main_game.h"
#include "xobjchrmove.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(ChrAction, robot) == 0x0 && offsetof(ChrAction, state) == 0x4 &&
                  offsetof(ChrAction, ring_wanted) == 0x2C && offsetof(ChrAction, ring_strength) == 0xB0 &&
                  offsetof(ChrAction, ring_angle_b) == 0xB8,
              "guest layout of ChrAction");
static_assert(offsetof(ChrTarget, object) == 0x20 && offsetof(ChrTarget, use) == 0x24, "guest layout of ChrTarget");
static_assert(offsetof(ChrButtons, buttons) == 0x14 && offsetof(ChrGlow, strength) == 0x10,
              "guest layout of the small types");
static_assert(offsetof(XObjChr, stops_ring) == 0xC44 && offsetof(XObjChr, tool) == 0x95D0 &&
                  offsetof(XObjChr, next_tool) == 0x95D4,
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

// Functions of other units and libraries (guest code).
// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The single result of b - a * c with one rounding, as the console computes it: the opposite of a * c - b, and a result
// that is not a number keeps its sign.
static f32 single_fnmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    const f32 difference = ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
    return ::std::isnan(difference) ? difference : static_cast<f32>(::gc::fp::fneg(difference));
}

#include "xobjchrmove.cpp"

#undef MainGame

} // namespace game_xobjchrmove

GC_DECOMP_EXPORT(chr_action_no_op, game_xobjchrmove::ChrAction_NoOp, gc::abi::flag_none);
GC_DECOMP_EXPORT(chr_action_update_ring, game_xobjchrmove::ChrAction_UpdateRing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_stop_with_tool3, game_xobjchrmove::ChrAction_StopWithTool3, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_set_speed_by_state, game_xobjchrmove::ChrAction_SetSpeedByState, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_glow_update, game_xobjchrmove::ChrGlow_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_leave_state5, game_xobjchrmove::ChrAction_LeaveState5, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_choose_ring, game_xobjchrmove::ChrAction_ChooseRing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_action_stop, game_xobjchrmove::ChrAction_Stop, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cx_obj_read_joint_groups, game_xobjchrmove::CXObj_ReadJointGroups, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype38, game_xobjchrmove::ChrTarget_IsSubtype38, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype16, game_xobjchrmove::ChrTarget_IsSubtype16, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype15, game_xobjchrmove::ChrTarget_IsSubtype15, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(chr_target_is_subtype10, game_xobjchrmove::ChrTarget_IsSubtype10, gc::abi::flag_path_marked);
