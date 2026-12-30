// The object that holds a camera (game/xobjcamera.cpp): its first state.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjcamera_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjcamera.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjCamera_Reset(XObjCamera* object);
}
#endif

// Slot 36 of the vtable: the object's first state. The original does not reset the XObj part here.
void XObjCamera_Reset(PTR(XObjCamera) object)
{
    object->number = -1;
}
