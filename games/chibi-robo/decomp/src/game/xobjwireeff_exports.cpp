// Clang companion of xobjwireeff.cpp (the wire's effect and the robot's plug): binds what the unit uses to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjwireeff {

#include "xobj_guest.h"
#include "xobjwireeff.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjWireEff, word_980) == 0x980 && offsetof(XObjWireEff, word_988) == 0x988 &&
                  offsetof(XObjWireEff, word_98c) == 0x98C,
              "guest layout of XObjWireEff");
static_assert(offsetof(XObj, status) == 0x228, "guest layout of XObj");
static_assert(offsetof(Wire, points) == 0x4 && offsetof(Wire, ends) == 0xC && offsetof(Wire, end_sources) == 0x30 &&
                  offsetof(Wire, dst_alpha) == 0x64 && offsetof(Wire, flags) == 0x68 &&
                  offsetof(Wire, word_88) == 0x88 && offsetof(Wire, records) == 0x8C &&
                  offsetof(Wire, word_384) == 0x384 && offsetof(Wire, word_390) == 0x390,
              "guest layout of Wire");
static_assert(sizeof(WirePoint) == 0x30 && sizeof(WireRecord) == 0x4C, "guest layout of the parts of a wire");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

// A vector returned by value: its components, then its vtable pointer.
#define CVEC_COPY(vec) copy_of_vector(vec)
static CVec copy_of_vector(const CVec& vec) {
    CVec copy;
    copy.CopyFrom(vec);
    copy.gc_construct_CVec();
    return copy;
}

#include "xobjwireeff.cpp"

#undef CVEC_COPY

} // namespace game_xobjwireeff

GC_DECOMP_EXPORT(x_obj_wire_eff_reset, game_xobjwireeff::XObjWireEff_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(wire_get_point, game_xobjwireeff::Wire_GetPoint, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_plug_reset_state, game_xobjwireeff::XObjPlug_ResetState, gc::abi::flag_none);
