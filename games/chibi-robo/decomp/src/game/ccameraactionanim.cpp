// The camera that does what an animated camera object does (game/ccameraactionanim.cpp): the choice of the object.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionanim_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionanim.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionAnim_SetObject(CCameraActionAnim* action, XObjCamera* object);
void CCameraActionAnim_ForgetObject(CCameraActionAnim* action);
}
#endif

#define OBJECT_STATUS_ACTIVE 1 // [hypothesis on the name]

// An object that is not active is not taken.
void CCameraActionAnim_SetObject(PTR(CCameraActionAnim) action, PTR(XObjCamera) object)
{
    if (GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0)) {
        action->object = object;
        action->camera = GC_ADDRESS_OF(object->camera);
    } else {
        action->object = NULL;
        action->camera = NULL;
    }
}

// Slot 5 of the vtable. The camera's address stays.
void CCameraActionAnim_ForgetObject(PTR(CCameraActionAnim) action)
{
    action->object = NULL;
}
