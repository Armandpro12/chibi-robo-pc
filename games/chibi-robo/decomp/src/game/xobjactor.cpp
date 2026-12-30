// The characters' base class (game/xobjactor.cpp): its first state, its motion, a request it receives.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactor_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactor.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActor_ClearMotion(XObjActor* actor);
f32 XObjActor_GetAngleLimit(XObjActor* actor);
void XObjActor_RequestValue(XObjActor* actor, f32 value, s32 argument);
void XObjActor_ResetState(XObjActor* actor);
void XObjActor_Reset(XObjActor* actor);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}
#endif

#define ACTOR_STATUS_REQUEST 0x80 // a request waits [hypothesis]

// Stops the character.
void XObjActor_ClearMotion(PTR(XObjActor) actor)
{
    actor->motion_word_a = 0;
    actor->motion_word_b = 0;
    actor->motion_speed = 0.0f;
}

// Slot 90 of the vtable: 80 degrees, in radians.
f32 XObjActor_GetAngleLimit(PTR(XObjActor) actor)
{
    return 1.3962634f;
}

// Asks for a value, with an argument; the character takes them into account later [hypothesis].
void XObjActor_RequestValue(PTR(XObjActor) actor, f32 value, s32 argument)
{
    actor->status.flags |= ACTOR_STATUS_REQUEST;
    actor->request = 1;
    actor->requested_value = value;
    actor->request_argument = argument;
}

// The fields both resets share, before and after the vectors. Every loop is unrolled in the original: no branch.
static inline void ResetMotionFields(PTR(XObjActor) actor)
{
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->half_turn = 3.1415927f;
    actor->motion_word_a = 0;
    actor->motion_word_b = 0;
    actor->status.flags = 0;
    actor->words_a[0] = 0;
    actor->words_a[1] = 0;
    actor->factor_a = 1.0f;
    actor->factor_b = 1.0f;
}

static inline void ResetSequenceFields(PTR(XObjActor) actor)
{
    s32 i;
    actor->vec_f.Set(0.0f, 0.0f, 0.0f);
    actor->words_b[0] = 0;
    actor->words_b[1] = 0;
    actor->word_after_c = 0;
    for (i = 0; i < 16; i++)
        actor->words_c[i] = 0;
    actor->number_c = 0.0f;
    actor->number_d = 0.0f;
    for (i = 0; i < 8; i++) {
        actor->sequences[i].second_word = 0;
        actor->sequences[i].first_word = 0;
    }
}

static inline void ResetRequestFields(PTR(XObjActor) actor)
{
    actor->short_a4c = -1;
    actor->word_a50 = 0;
    actor->words_d[0] = 0;
    actor->words_d[1] = 0;
    actor->request = 0;
    actor->request_number_a = 0.0f;
    actor->request_number_b = 0.0f;
    actor->requested_value = 0.0f;
    actor->request_argument = 0;
}

// Slot 35 of the vtable: the first state of the character, without the XObj part; its sounds are forgotten too.
void XObjActor_ResetState(PTR(XObjActor) actor)
{
    ResetMotionFields(actor);
    Vec vec_c = {0.0f, 0.0f, 0.0f};
    actor->vec_c.CopyFrom(vec_c);
    Vec vec_d = {0.0f, 0.0f, 0.0f};
    actor->vec_d.CopyFrom(vec_d);
    Vec vec_e = {0.0f, 0.0f, 0.0f};
    actor->vec_e.CopyFrom(vec_e);
    Vec vec_g = {0.0f, 0.0f, 0.0f};
    actor->vec_g.CopyFrom(vec_g);
    ResetSequenceFields(actor);
    actor->anim_sfx_lines = NULL;
    ResetRequestFields(actor);
}

// Slot 36 of the vtable: the first state of the whole object.
void XObjActor_Reset(PTR(XObjActor) actor)
{
    XObj_Reset(actor);
    ResetMotionFields(actor);
    Vec vec_c = {0.0f, 0.0f, 0.0f};
    actor->vec_c.CopyFrom(vec_c);
    Vec vec_d = {0.0f, 0.0f, 0.0f};
    actor->vec_d.CopyFrom(vec_d);
    Vec vec_e = {0.0f, 0.0f, 0.0f};
    actor->vec_e.CopyFrom(vec_e);
    Vec vec_g = {0.0f, 0.0f, 0.0f};
    actor->vec_g.CopyFrom(vec_g);
    ResetSequenceFields(actor);
    ResetRequestFields(actor);
}
