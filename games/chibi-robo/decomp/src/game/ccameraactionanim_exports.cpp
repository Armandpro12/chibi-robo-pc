// Clang companion of ccameraactionanim.cpp (the camera that does what an animated one does): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionanim {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactionanim.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionAnim, camera) == 0x40 && offsetof(CCameraActionAnim, object) == 0x44,
              "guest layout of CCameraActionAnim");
static_assert(offsetof(XObjCamera, status) == 0x228 && offsetof(XObjCamera, camera) == 0x980,
              "guest layout of XObjCamera");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ccameraactionanim.cpp"

} // namespace game_ccameraactionanim

GC_DECOMP_EXPORT(c_camera_action_anim_set_object,
                 game_ccameraactionanim::CCameraActionAnim_SetObject, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_anim_forget_object,
                 game_ccameraactionanim::CCameraActionAnim_ForgetObject, gc::abi::flag_none);
