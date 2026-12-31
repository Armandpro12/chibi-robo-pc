// The place of the primitives that have no centre of their own (game/system/cprimitive.cpp), then the four controllers:
// their set-up, their update and the constructors of their classes.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cprimitive_exports.cpp, which binds the unit's
// data and the functions it calls to guest memory and guest code.
//
// Function order: the original's. The functions of the controllers may belong to the start of cpad.cpp, the next unit,
// rather than to this one [hypothesis]. Names: classes from the game's type descriptors (RTTI); the others say what the
// function was seen to do [hypothesis]; HSD_... are names of doldecomp/melee's sysdolphin (names only) [hypothesis].
// Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cprimitive.h"
#include "primitive_place.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void Primitive_Init(PrimitiveTransform* transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z,
                    f32 angle_x, f32 angle_y, f32 angle_z);
void Pad_RenewCallback(void);
void PadSet_Update(PadSet* self, s32 frames);
void PadSet_Init(PadSet* self);

// Functions of the HSD library this unit calls, and its state.
void HSD_PadRenewRawStatus(void);
void HSD_PadRenewMasterStatus(void);
void HSD_PadRenewGameStatus(void);
void HSD_PadInit(u8 queue_size, PadQueueEntry* queue, u16 rumble_list_count, PadRumbleNode* rumble_list);
void HSD_PadSetQueueType(s32 type);
void HSD_VISetUserPostRetraceCallback(void (*callback)(void));
extern PadLibrary pad_library_data;
}

extern PadSet* CurrentPad;
#endif

#define PAD_QUEUE_TYPE 1 // what is lost when the queue of reads is full (sysdolphin/baselib/controller.h)
#define PI_OVER_6 0.5235987901687622f

// Slot 1 of the classes whose vtable follows the place at once (cube, cylinder, line, some solids): gives the primitive
// its place; the angles are in radians.
void Primitive_Init(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z,
                    f32 angle_x, f32 angle_y, f32 angle_z)
{
    InitTransform(transform, x, y, z, scale_x, scale_y, scale_z, angle_x, angle_y, angle_z);
}

// Chooses the current controller of this number.
#if GC_ORIGINAL_COMPILER
CPad::CPad(u8 number)
#else
void CPad::gc_construct_CPad(u8 number)
#endif
{
    GC_SET_VTABLE(CPad_vtable);
    controller = GC_ADDRESS_OF(CurrentPad->controllers[number]);
}

// Called by address only: has the HSD library read the controllers again [hypothesis].
void Pad_RenewCallback(void)
{
    HSD_PadRenewRawStatus();
}

// Takes the HSD library's next read of the controllers, then updates each one (`frames`: the frames gone since the
// update before).
void PadSet_Update(PTR(PadSet) self, s32 frames)
{
    HSD_PadRenewMasterStatus();
    HSD_PadRenewGameStatus();
    for (u8 i = 0; GC_TAKEN(i < PAD_COUNT); i++)
        GC_VIRTUAL_CALL(&self->controllers[i], Update)(frames);
}

// Starts the HSD library's controllers with the game's settings, then the four controllers.
void PadSet_Init(PTR(PadSet) self)
{
    s32 i;

    HSD_PadInit(1, self->queue, 4, self->rumble_lists);
    pad_library_data.stick_to_buttons_off = 0;
    pad_library_data.stick_button_threshold = 50;
    pad_library_data.stick_button_overlap = PI_OVER_6;
    pad_library_data.clamp_off = 0;
    pad_library_data.stick_shift = 1;
    pad_library_data.stick_max = 80;
    pad_library_data.stick_min = 10;
    pad_library_data.stick_scale = 70;
    pad_library_data.analog_lr_shift = 1;
    pad_library_data.analog_lr_max = 200;
    pad_library_data.analog_lr_min = 10;
    pad_library_data.analog_lr_scale = 190;
    HSD_PadSetQueueType(PAD_QUEUE_TYPE);
    HSD_VISetUserPostRetraceCallback(GC_GUEST_FUNCTION(pad_renew_callback_function, Pad_RenewCallback));
    for (i = 0; i < PAD_COUNT; i++) {
        GC_VIRTUAL_CALL(&self->controllers[i], Init)(i);
        (void)GC_TAKEN(i + 1 < PAD_COUNT);
    }
}

// The constructor leaves the fields as they are.
GC_CONSTRUCTOR_OF(CPadOne)
{
    GC_SET_VTABLE(CPadOne_vtable);
}
