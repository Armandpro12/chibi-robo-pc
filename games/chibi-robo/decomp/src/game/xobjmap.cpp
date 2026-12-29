// The object of a map (game/xobjmap.cpp): its first state.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjmap_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjmap.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjMap_Reset(XObjMap* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}
#endif

// Slot 36 of the vtable: no light, every word of the map at zero.
void XObjMap_Reset(PTR(XObjMap) object)
{
    XObj_Reset(object);
    // Both loops are unrolled in the original: no branch.
    for (s32 i = 0; i < MAP_WORD_COUNT; i++)
        object->words[i] = 0;
    object->word_9c0 = 0;
    object->light_count = 0;
    for (s32 i = 0; i < MAP_LIGHT_COUNT; i++)
        object->light_numbers[i] = -1;
}
