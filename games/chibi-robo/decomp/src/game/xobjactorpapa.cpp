// The character Papa (game/xobjactorpapa.cpp): three of its methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactorpapa_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactorpapa.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActorPapa_ClearStateMethod(XObjActorPapa* actor);
void XObjActorPapa_ResetAction(XObjActorPapa* actor);
void XObjActorPapa_StateNoOp(XObjActorPapa* actor);

// The method of the base class (game/xobjactor.cpp).
void XObjActor_ClearMotion(XObjActor* actor);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern StateMethod papa_first_state_method; // XObjActorPapa_StateNoOp
#endif

#include "actor_robot.h"

// Slot 82 of the vtable: no state.
void XObjActorPapa_ClearStateMethod(PTR(XObjActorPapa) actor)
{
    actor->state_method = __ptmf_null;
}

// Slot 85 of the vtable: ends the action, and starts again from the first state, the robot freed.
void XObjActorPapa_ResetAction(PTR(XObjActorPapa) actor)
{
    FreeRobot();
    actor->status.flags = 0;
    actor->actor_status.flags = 0;
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->copied_number = actor->number_b;
    actor->word_c88 = 0;
    actor->byte_c94 = 1;
    actor->state_method = papa_first_state_method;
    XObjActor_ClearMotion(actor);
}

// The first state: nothing to do.
void XObjActorPapa_StateNoOp(PTR(XObjActorPapa) actor)
{
}
