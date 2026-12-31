// The camera of a room (game/ccameraactionmap.cpp): one method of CCameraActionMap, apart from the others, which are in
// ccameraactionmap2.cpp.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionmap_exports.cpp.
//
// Names: the class from the game's type descriptors (RTTI); the unit's name and bounds, and what the method is called,
// are [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionmap.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 CCameraActionMap_GetWord44(CCameraActionMap* action);
}
#endif

// Slot 22 of the vtable.
s32 CCameraActionMap_GetWord44(PTR(CCameraActionMap) action)
{
    return action->word_44;
}
