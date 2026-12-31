// Clang companion of ccameraactionchase.cpp (the camera that follows an object): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionchase {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactionchase.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionChase, number_44) == 0x44 && offsetof(CCameraActionChase, number_48) == 0x48,
              "guest layout of CCameraActionChase");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The virtual call that gets two vectors by value: the addresses of two copies, in the frame of the call.
static void start_vector_move(const PTR(CInterfaceVectorInterpolation)& interpolation, const Vec& from, const Vec& to,
                              f32 duration) {
    gc::abi::guest_frame frame;
    const PTR(const Vec) from_copy = gc::abi::frame_argument(frame, from);
    const PTR(const Vec) to_copy = gc::abi::frame_argument(frame, to);
    const u32 function = interpolation->gc_vtable[2 + CInterfaceVectorInterpolation::gc_vtable_slot_Start];
    const PTR(CInterfaceVectorInterpolation) self = interpolation;
    frame.enter();
    gc::abi::call_address<void>(function, self, from_copy, to_copy, duration);
}
#define START_VECTOR_MOVE(interpolation, from, to, duration) start_vector_move(interpolation, from, to, duration)

#include "ccameraactionchase.cpp"
#undef START_VECTOR_MOVE

} // namespace game_ccameraactionchase

GC_DECOMP_EXPORT(c_camera_action_chase_reset_numbers,
                 game_ccameraactionchase::CCameraActionChase_ResetNumbers, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_evt_move_vec_b,
                 game_ccameraactionchase::CCameraActionEvt_MoveVecB, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_evt_move_vec_a,
                 game_ccameraactionchase::CCameraActionEvt_MoveVecA, gc::abi::flag_path_marked);
