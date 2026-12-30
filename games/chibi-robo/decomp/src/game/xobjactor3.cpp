// A character that swings (game/xobjactor3.cpp): its movement, and what the program does for it when it starts.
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
void XObjActor3_Swing(XObjActor3* actor);
void __sinit_xobjactor3_cpp(void);

// A function of the C library.
f64 sin(f64 x);
}

extern Actor3StateMethods actor3_state_methods;

#define QUARTER(x) ((x) / 4.0f)
#endif

#define SWING_DEGREES_PER_FRAME 6

static inline f32 DegreesToRadians(f32 degrees)
{
    return GC_FMULS(degrees, 0.017453292f);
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
