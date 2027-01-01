// Clang companion of xobjattachment.cpp (the objects the robot can be equipped with): binds what the unit uses to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjattachment {

#include "xobj_guest.h"
#include "xobjattachment.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjAttachment, value) == 0x980, "guest layout of XObjAttachment");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

#include "xobjattachment.cpp"

} // namespace game_xobjattachment

GC_DECOMP_EXPORT(x_obj_attachment_reset, game_xobjattachment::XObjAttachment_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_attachment_set_value, game_xobjattachment::XObjAttachment_SetValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_attachment_reset_state, game_xobjattachment::XObjAttachment_ResetState, gc::abi::flag_none);
