// The leticker (game/xobjleticker.cpp): its first state, and what the camera does for it.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjleticker_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjleticker.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjLeticker_Reset(XObjLeticker* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern AnimSfxLine leticker_table[2]; // the sounds of its animations
#endif

// Slot 36 of the vtable: no state, no voice, every number at zero.
void XObjLeticker_Reset(PTR(XObjLeticker) object)
{
    XObj_Reset(object);
    object->word_998 = 0;
    object->state_method = __ptmf_null;
    object->word_99c = 0;
    object->word_9b4 = 0;
    object->number_9f8 = 0.0f;
    object->number_a00 = 0.0f;
    object->byte_a2c = 1;
    object->byte_a2d = 0;
    object->word_a30 = 0;
    object->word_a38 = 0;
    object->number_a28 = 0.0f;
    object->short_9b8 = -1;
    object->short_9d8 = -1;
    object->anim_sfx_lines = GC_ADDRESS_OF(leticker_table[0]);
}

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_xobjleticker_cpp).
#if GC_ORIGINAL_COMPILER
CCameraActionLeticker leticker_camera_action;
#else
static void construct_camera_action()
{
    GC_CONSTRUCT(CCameraActionLeticker, leticker_camera_action);
    register_global_object(GC_ADDRESS_OF(leticker_camera_action), destroy_camera_action.address(),
                           GC_ADDRESS_OF(leticker_camera_action_link));
}
#endif
