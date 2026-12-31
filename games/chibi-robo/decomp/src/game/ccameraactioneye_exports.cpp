// Clang companion of ccameraactioneye.cpp (a camera action): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactioneye {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactioneye.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionEye, gc_vtable) == 0x3C, "guest layout of CCameraActionEye");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ccameraactioneye.cpp"

} // namespace game_ccameraactioneye

GC_DECOMP_EXPORT(c_camera_action_eye_no_op5, game_ccameraactioneye::CCameraActionEye_NoOp5, gc::abi::flag_none);
