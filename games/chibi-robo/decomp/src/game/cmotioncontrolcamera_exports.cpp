// Clang companion of cmotioncontrolcamera.cpp (the camera moved by a camera action): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cmotioncontrolcamera {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "cmotioncontrolcamera.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CMotionControlCamera, fov) == 0xD8 && offsetof(CMotionControlCamera, action) == 0x1D0,
              "guest layout of CMotionControlCamera");
static_assert(offsetof(CGame, camera_actions) == 0xE7DEC, "guest layout of CGame");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The game's floating-point mode, and its single quotient.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#define MOTION_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

// The game's data, in its memory.
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

#include "cmotioncontrolcamera.cpp"

#undef MainGame
#undef MOTION_FDIVS
#undef GC_FP_MODE

} // namespace game_cmotioncontrolcamera

GC_DECOMP_EXPORT(c_motion_control_camera_get_fov_ratio,
                 game_cmotioncontrolcamera::CMotionControlCamera_GetFovRatio, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_motion_control_camera_is_action,
                 game_cmotioncontrolcamera::CMotionControlCamera_IsAction, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_motion_control_camera_call_action_slot6,
                 game_cmotioncontrolcamera::CMotionControlCamera_CallActionSlot6, gc::abi::flag_path_marked);
