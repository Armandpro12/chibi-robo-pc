// Clang companion of xobjspidersmall.cpp (the small spider): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjspidersmall {

#include "xobj_guest.h"
#include "xobjspidersmall.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(sizeof(CStatus) == 8 && offsetof(CStatus, gc_vtable) == 4, "guest layout of CStatus");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "xobjspidersmall.cpp"

} // namespace game_xobjspidersmall

GC_DECOMP_EXPORT(ct_7_c_status_fv,
                 gcsrc::constructor_entry<&game_xobjspidersmall::CStatus::gc_construct_CStatus>::call,
                 gc::abi::flag_none);
