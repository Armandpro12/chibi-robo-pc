// The constructors of the controllers' classes (game/system/cprimitive.cpp), and a callback between them.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cprimitive_exports.cpp, which binds the unit's
// data and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. These three may
// belong to the start of cpad.cpp, the next unit, rather than to this one [hypothesis]. Names: classes from the game's
// type descriptors (RTTI); Pad_RenewCallback says what the function was seen to do [hypothesis]; HSD_PadRenewRawStatus
// is a name of doldecomp/melee's sysdolphin (names only) [hypothesis]. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cprimitive.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void Pad_RenewCallback(void);

// Function of the HSD library this unit calls.
void HSD_PadRenewRawStatus(void);
}

extern PadSet* CurrentPad;
#endif

// Chooses the current controller of this number.
#if GC_ORIGINAL_COMPILER
CPad::CPad(u8 number)
#else
void CPad::gc_construct_CPad(u8 number)
#endif
{
    GC_SET_VTABLE(CPad_vtable);
    controller = GC_ADDRESS_OF(CurrentPad->controllers[number]);
}

// Called by address only: has the HSD library read the controllers again [hypothesis].
void Pad_RenewCallback(void)
{
    HSD_PadRenewRawStatus();
}

// The constructor leaves the fields as they are.
GC_CONSTRUCTOR_OF(CPadOne)
{
    GC_SET_VTABLE(CPadOne_vtable);
}
