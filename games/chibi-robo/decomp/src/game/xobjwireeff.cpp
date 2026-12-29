// The wire's effect and the robot's plug (game/xobjwireeff.cpp): their first states, a point of a wire.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjwireeff_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjwireeff.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjWireEff_Reset(XObjWireEff* object);
CVec Wire_GetPoint(Wire* wire, s32 index);
void XObjPlug_ResetState(XObjPlug* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}

// A vector returned by value.
#define CVEC_COPY(vec) (vec)
#endif

#define WIRE_EFF_STATUS 0x0000000000010000ULL // roles not known yet
#define PLUG_STATUS 0x0400000000000000ULL

// Slot 36 of the vtable.
void XObjWireEff_Reset(PTR(XObjWireEff) object)
{
    XObj_Reset(object);
    object->status.flags &= ~WIRE_EFF_STATUS;
    object->word_980 = -1;
    object->word_988 = -1;
    object->word_98c = 0;
}

// Where one of the wire's points is.
CVec Wire_GetPoint(PTR(Wire) wire, s32 index)
{
    return CVEC_COPY(wire->points[index].position);
}

// Slot 35 of the vtable.
void XObjPlug_ResetState(PTR(XObjPlug) object)
{
    object->status.flags &= ~PLUG_STATUS;
}
