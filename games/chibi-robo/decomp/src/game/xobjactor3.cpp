// A character that swings (game/xobjactor3.cpp): its first state, its movement, and what the
// program does for it when it starts.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactor3_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactor3.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActor3_ResetState(XObjActor3* actor);
void XObjActor3_Reset(XObjActor3* actor);
void XObjActor3_ResetFields(XObjActor3* actor);
void XObjActor3_Swing(XObjActor3* actor);
void __sinit_xobjactor3_cpp(void);

// The method of the base class (game/xobj.cpp), and the particles (game/cptcldust.cpp).
void XObj_Reset(XObj* object);
void ParticleSet_Init(ParticleSet* set, u8* particles, s32 stride, s32 count);

// A function of the C library.
f64 sin(f64 x);
}

extern Actor3StateMethods actor3_state_methods;
extern AnimSfxLine actor3_anim_sfx_lines[]; // inside the above, an object of its own in the original

// What the characters of this class share: the first of its kind clears them. Roles not known yet.
extern s32 actor3_shared_word_a;
extern s32 actor3_shared_word_b;

// A local vector filled with zeros from a template of the program's data.
#define ZERO_VECTOR(name) Vec name = {0.0f, 0.0f, 0.0f}

#define QUARTER(x) ((x) / 4.0f)
#endif

#define SWING_DEGREES_PER_FRAME 6
#define ACTOR3_STATUS_START 4       // [hypothesis on the name]
#define ACTOR3_PARTICLE_MODEL 0x31B // the one model with particles

static inline f32 DegreesToRadians(f32 degrees)
{
    return GC_FMULS(degrees, 0.017453292f);
}

// Slot 35 of the vtable: the first state of the character, without the XObj part.
void XObjActor3_ResetState(PTR(XObjActor3) actor)
{
    GC_CALL(XObjActor3_ResetFields)(actor);
}

// Slot 36 of the vtable: the first state of the whole object.
void XObjActor3_Reset(PTR(XObjActor3) actor)
{
    XObj_Reset(actor);
    GC_CALL(XObjActor3_ResetFields)(actor);
}

// The first state of the character's own fields. The loops of constant count are unrolled in the original: no branch.
void XObjActor3_ResetFields(PTR(XObjActor3) actor)
{
    s32 i;

    for (i = 0; i < 4; i++)
        actor->floats_b70[i] = 0.0f;
    actor->word_b80 = 0;
    actor->swing_frames = 0;
    actor->status_b8c.flags = 0;
    actor->status_b8c.flags |= ACTOR3_STATUS_START;
    actor->request = 0;
    actor->request_argument = 0;
    for (i = 0; i < 9; i++)
        actor->words_b9c[i] = 0;
    for (i = 0; i < 3; i++)
        actor->floats_bc0[i] = 0.0f;
    ZERO_VECTOR(zero);
    actor->vec_bcc.CopyFrom(zero);
    for (i = 0; i < ACTOR3_RECORD_COUNT; i++) {
        actor->records[i].second_word = 0;
        actor->records[i].first_word = 0;
    }
    if (GC_FALLS_THROUGH(actor->rank_in_kind == 0)) {
        actor3_shared_word_a = 0;
        actor3_shared_word_b = 0;
    }
    GC_VIRTUAL_CALL(actor, StartColorFade)(1, 0, 0, 0, 0.0f);
    for (i = 0; i < 3; i++)
        actor->floats_bdc[i] = 0.0f;
    actor->word_bec = 0;
    actor->floats_bf0[0] = 0.0f;
    actor->floats_bf0[1] = 0.0f;
    actor->byte_bf8 = 0;
    actor->word_bfc = 0;
    actor->float_c00 = 0.0f;
    actor->word_c04 = 0;
    actor->byte_c08 = 0;
    if (GC_FALLS_THROUGH(actor->attr_info.GetModelId() == ACTOR3_PARTICLE_MODEL)) {
        ParticleSet_Init(GC_ADDRESS_OF(actor->particle_set), GC_ADDRESS_OF(actor->particles[0]), ACTOR3_PARTICLE_SIZE,
                         ACTOR3_PARTICLE_COUNT);
        actor->anim_sfx_lines = GC_ADDRESS_OF(actor3_anim_sfx_lines[0]);
    }
    for (i = 0; i < 10; i++)
        actor->words_1dc0[i] = 0;
    actor->word_1de8 = -1;
}

// Turns the character by a quarter of the sine of an angle that goes around in 60 frames: around the x axis for the
// model 0x437, around the z axis for the others.
void XObjActor3_Swing(PTR(XObjActor3) actor)
{
    actor->swing_frames++;
    f32 swing = GC_FRSP(sin(DegreesToRadians((f32)(actor->swing_frames * SWING_DEGREES_PER_FRAME % 360))));
    if (GC_FALLS_THROUGH(actor->attr_info.GetModelId() == 0x437))
        actor->group2_object_vec.x = QUARTER(swing);
    else
        actor->group2_object_vec.z = QUARTER(swing);
}

// Runs before the game starts: copies the values of the states' methods to the table the object uses. The original,
// made by the compiler, has one copy for each word, not a loop.
void __sinit_xobjactor3_cpp(void)
{
    for (s32 i = 0; i < ACTOR3_STATE_COUNT; i++)
        actor3_state_methods.methods[i] = actor3_state_methods.values[i];
}
