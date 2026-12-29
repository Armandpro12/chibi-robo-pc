// The character Mama (game/xobjactormama.cpp): three of its methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactormama_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactormama.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActorMama_ClearStateMethod(XObjActorMama* actor);
void XObjActorMama_ResetAction(XObjActorMama* actor);
void XObjActorMama_StateNoOp(XObjActorMama* actor);

// The method of the base class (game/xobjactor.cpp).
void XObjActor_ClearMotion(XObjActor* actor);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern StateMethod mama_first_state_method; // XObjActorMama_StateNoOp
#endif

#include "actor_robot.h"

// Slot 82 of the vtable: no state.
void XObjActorMama_ClearStateMethod(PTR(XObjActorMama) actor)
{
    actor->state_method = __ptmf_null;
}

// Slot 85 of the vtable: ends the action, and starts again from the first state, the robot freed.
void XObjActorMama_ResetAction(PTR(XObjActorMama) actor)
{
    FreeRobot();
    actor->status.flags = 0;
    actor->actor_status.flags = 0;
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->copied_number = actor->number_b;
    actor->word_c88 = 0;
    actor->state_method = mama_first_state_method;
    XObjActor_ClearMotion(actor);
}

// The first state: nothing to do.
void XObjActorMama_StateNoOp(PTR(XObjActorMama) actor)
{
}
