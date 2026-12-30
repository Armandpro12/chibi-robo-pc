// The small spider (game/xobjspidersmall.cpp): the unit holds the original's copy of the inline constructor of CStatus.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjspidersmall_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjspidersmall.h"

// Flags at zero. The constructor is inline in the other units; the original's copy is here because a function not
// decompiled yet needs its address (no function calls it) [hypothesis].
GC_CONSTRUCTOR_OF(CStatus)
{
    GC_SET_VTABLE(CStatus_vtable);
    flags = 0;
}
