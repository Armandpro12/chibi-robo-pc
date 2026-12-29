// The character Tao (game/xobjactortao.cpp): three of its methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactortao_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactortao.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActorTao_ClearStateMethod(XObjActorTao* actor);
HSD_JObj* XObjActorTao_FindJoint(XObjActorTao* actor);
void XObjActorTao_ResetAction(XObjActorTao* actor);
void XObjActorTao_StateNoOp(XObjActorTao* actor);

// The method of the base class (game/xobjactor.cpp).
void XObjActor_ClearMotion(XObjActor* actor);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern StateMethod tao_first_state_method; // XObjActorTao_StateNoOp
extern JointPath4 tao_joint_path; // zero-initialised data of the unit
#endif

#include "joint_inlines.h"

#define TAO_STATUS_SPEAKS 0x2000 // [hypothesis]

// Slot 82 of the vtable: no state.
void XObjActorTao_ClearStateMethod(PTR(XObjActorTao) actor)
{
    actor->state_method = __ptmf_null;
}

// Slot 88 of the vtable: one of the character's joints, NULL if there is none.
PTR(HSD_JObj) XObjActorTao_FindJoint(PTR(XObjActorTao) actor)
{
    JointPath4 path = tao_joint_path;
    return FindJoint(actor->jobj, 4, path.steps);
}

// Slot 85 of the vtable: ends the action, and starts again from the first state.
void XObjActorTao_ResetAction(PTR(XObjActorTao) actor)
{
    actor->status.flags = 0;
    actor->actor_status.flags = 0;
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->copied_number = actor->number_b;
    actor->word_c88 = 0;
    actor->state_method = tao_first_state_method;
    XObjActor_ClearMotion(actor);
    for (s32 i = 0; i < 8; i++) // unrolled in the original: no branch
        actor->words_c[i] = 0;
    actor->voice = -1;
    actor->voice_state = 0;
    actor->voice_word = 0;
    actor->voice = 0x82;
    actor->voice_state = 1;
    actor->status.flags |= TAO_STATUS_SPEAKS;
}

// The first state: nothing to do.
void XObjActorTao_StateNoOp(PTR(XObjActorTao) actor)
{
}
