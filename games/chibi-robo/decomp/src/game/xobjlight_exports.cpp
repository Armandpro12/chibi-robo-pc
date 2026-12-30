// Clang companion of xobjlight.cpp (the object that holds lights): binds what the unit uses to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjlight {

#include "xobj_guest.h"
#include "xobjlight.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjLight, light_count) == 0x980 && offsetof(XObjLight, lights) == 0x984 &&
                  offsetof(XObjLight, light_numbers) == 0x2444,
              "guest layout of XObjLight");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "xobjlight.cpp"

} // namespace game_xobjlight

GC_DECOMP_EXPORT(x_obj_light_reset, game_xobjlight::XObjLight_Reset, gc::abi::flag_none);
