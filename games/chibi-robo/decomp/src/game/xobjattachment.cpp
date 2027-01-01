// The objects the robot can be equipped with (game/xobjattachment.cpp): the first state they share.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjattachment_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjattachment.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjAttachment_Reset(XObjAttachment* object);
void XObjAttachment_ResetState(XObjAttachment* object);
void XObjAttachment_SetValue(XObjAttachment* object, s32 value);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}
#endif

// Slot 36 of the vtable: the base class's.
void XObjAttachment_Reset(PTR(XObjAttachment) object)
{
    XObj_Reset(object);
}

// Slot 82 of the vtable.
void XObjAttachment_SetValue(PTR(XObjAttachment) object, s32 value)
{
    object->value = value;
}

// Slot 35 of the vtable: the value goes back to zero, then the class's own function does the rest.
void XObjAttachment_ResetState(PTR(XObjAttachment) object)
{
    object->value = 0;
    GC_VIRTUAL_CALL(object, OnReset)();
}
