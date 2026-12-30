// Clang companion of xobjcamera.cpp (the object that holds a camera): binds what the unit uses to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjcamera {

#include "xobj_guest.h"
#include "xobjcamera.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjCamera, number) == 0xB14, "guest layout of XObjCamera");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "xobjcamera.cpp"

} // namespace game_xobjcamera

GC_DECOMP_EXPORT(x_obj_camera_reset, game_xobjcamera::XObjCamera_Reset, gc::abi::flag_none);
