// Clang companion of xobjmap.cpp (the object of a map): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjmap {

#include "xobj_guest.h"
#include "xobjmap.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjMap, words) == 0x980 && offsetof(XObjMap, light_count) == 0xB84 &&
                  offsetof(XObjMap, lights) == 0xB88 && offsetof(XObjMap, light_numbers) == 0x2648,
              "guest layout of XObjMap");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

#include "xobjmap.cpp"

} // namespace game_xobjmap

GC_DECOMP_EXPORT(x_obj_map_reset, game_xobjmap::XObjMap_Reset, gc::abi::flag_none);
