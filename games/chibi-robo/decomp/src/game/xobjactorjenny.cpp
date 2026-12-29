// The character Jenny (game/xobjactorjenny.cpp): three of its methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactorjenny_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactorjenny.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActorJenny_ClearStateMethod(XObjActorJenny* actor);
void XObjActorJenny_ResetAction(XObjActorJenny* actor);
void XObjActorJenny_StateNoOp(XObjActorJenny* actor);

// The method of the base class (game/xobjactor.cpp).
void XObjActor_ClearMotion(XObjActor* actor);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern StateMethod jenny_first_state_method; // XObjActorJenny_StateNoOp
#endif

#include "actor_robot.h"

// Slot 82 of the vtable: no state.
void XObjActorJenny_ClearStateMethod(PTR(XObjActorJenny) actor)
{
    actor->state_method = __ptmf_null;
}

// Slot 85 of the vtable: ends the action, and starts again from the first state, the robot freed.
void XObjActorJenny_ResetAction(PTR(XObjActorJenny) actor)
{
    FreeRobot();
    actor->status.flags = 0;
    actor->status_a.flags = 0;
    actor->status_b.flags = 0;
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->copied_number = actor->number_b;
    actor->number_c88 = 0.0f;
    actor->word_c8c = 0;
    actor->byte_ca0 = 0;
    actor->state_method = jenny_first_state_method;
    XObjActor_ClearMotion(actor);
    actor->words_b[0] = 0;
    actor->words_b[1] = 0;
    for (s32 i = 0; i < 16; i++) // unrolled in the original: no branch
        actor->words_c[i] = 0;
    actor->word_after_c = 0;
    actor->word_a2c = 0;
    actor->status_a.flags &= ~8;
}

// The first state: nothing to do.
void XObjActorJenny_StateNoOp(PTR(XObjActorJenny) actor)
{
}
