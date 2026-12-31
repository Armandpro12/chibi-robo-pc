// Clang companion of ccameraactionarea.cpp (the camera of an area of the scene): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionarea {

// CCameraActionArea_Start, the only function of the unit, is not built here yet: the European address of
// GameWork_Prepare, which it calls, is not proven. To build once it is (tools/decomp_callees.py).
#define AREA_CAMERA_STARTS 0

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactionarea.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionArea, word_44) == 0x44 && offsetof(CCameraActionArea, word_54) == 0x54 &&
                  offsetof(CCameraActionArea, object) == 0x64,
              "guest layout of CCameraActionArea");
static_assert(offsetof(GameWork, word_2034) == 0x2034 && offsetof(CGame, object_bc) == 0x96BC,
              "guest layout of the game's state");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ccameraactionarea.cpp"

} // namespace game_ccameraactionarea
