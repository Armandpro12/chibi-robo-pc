// A camera action (game/ccameraactioneye.cpp, class CCameraActionEye): one of its methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactioneye_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactioneye.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionEye_NoOp5(CCameraActionEye* action);
}
#endif

// A virtual function with nothing to do in this class.
void CCameraActionEye_NoOp5(PTR(CCameraActionEye) action)
{
}
