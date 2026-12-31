// What the robot can take (game/xobjitem.cpp): items, coins, dust. The numbers of their flags, the flags each kind
// shares, then the first state of a box and its shadow.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjitem_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjitem.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 XObjDust_GetFlagNumber(XObjDust* object);
s32 XObjCoin_GetFlagNumber(XObjCoin* object);
s32 XObjItem_GetFlagNumber(XObjItem* object);
void XObjFlags_ClearSharedFlags(XObjFlags* object);
void XObjHBox_DrawShadow(XObjHBox* object, const Vec* position, f32 strength);
void XObjHBox_Reset(XObjHBox* object);
void XObjHBox_ResetState(XObjHBox* object);

// The methods of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
void XObj_DrawShadow(XObj* object, const Vec* position, f32 strength);

// A function of another unit (game/globals.cpp), which returns a s16; the original uses its result as a whole word.
s32 Globals_GetSlotShort(s32 index);
}

#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

// The first flag of each kind of object is in a slot of the game's global values.
#define ITEM_FLAGS_SLOT 0
#define COIN_FLAGS_SLOT 1
#define DUST_FLAGS_SLOT 2

#define BOX_CONTENT_HAS_SHADOW 0x10000 // status of the object inside a box [hypothesis on the name]

static inline s32 GetFlagNumber(s32 number, s32 slot)
{
    if (GC_FALLS_THROUGH(number > 0)) {
        s32 first_flag = Globals_GetSlotShort(slot);
        return first_flag + number;
    }
    return 0;
}

// Slot 82 of the vtable: the number of the flag that says the robot took this dust, 0 if there is none.
s32 XObjDust_GetFlagNumber(PTR(XObjDust) object)
{
    return GetFlagNumber(object->flag_number, DUST_FLAGS_SLOT);
}

// Slot 82 of the vtable: the number of the flag that says the robot took this coin, 0 if there is none.
s32 XObjCoin_GetFlagNumber(PTR(XObjCoin) object)
{
    return GetFlagNumber(object->flag_number, COIN_FLAGS_SLOT);
}

// Slot 82 of the vtable: the number of the flag that says the robot took this item, 0 if there is none.
s32 XObjItem_GetFlagNumber(PTR(XObjItem) object)
{
    return GetFlagNumber(object->flag_number, ITEM_FLAGS_SLOT);
}

// Clears the flags all the objects of this kind share.
void XObjFlags_ClearSharedFlags(PTR(XObjFlags) object)
{
    PTR(CEvtFlags) flags = object->shared_data;
    for (s32 i = 0; i < EVT_FLAG_WORD_COUNT; i++)
        flags->words[i] = 0;
    UNROLLED_LOOP_PATH(4);
}

// Slot 45 of the vtable: draws the shadow of the box, at `position`, if the object inside asks for one. `strength` is
// from 0 to 1.
void XObjHBox_DrawShadow(PTR(XObjHBox) object, PTR(const Vec) position, f32 strength)
{
    if (GC_FALLS_THROUGH((object->member.object.status.flags & BOX_CONTENT_HAS_SHADOW) != 0))
        XObj_DrawShadow(object, position, strength);
}

// Slot 36 of the vtable: the first state of the whole box and of the object inside.
void XObjHBox_Reset(PTR(XObjHBox) object)
{
    XObj_Reset(object);
    object->word_980 = 0;
    object->float_984 = 0.0f;
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(object->member.object), Reset)();
    object->float_1308 = 0.0f;
    object->float_1310 = 5.0f;
}

// Slot 35 of the vtable: the first state of the box is the one of the object inside.
void XObjHBox_ResetState(PTR(XObjHBox) object)
{
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(object->member.object), ResetState)();
}

inline GC_CONSTRUCTOR_OF(CEvtFlags)
{
    GC_SET_VTABLE(CEvtFlags_vtable);
}

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_xobjitem_cpp).
#if GC_ORIGINAL_COMPILER
CEvtFlags item_shared_data;
CEvtFlags coin_shared_data;
CEvtFlags dust_shared_data;
#else
static void construct_shared_flags()
{
    GC_CONSTRUCT(CEvtFlags, shared_flags.item);
    register_global_object(GC_ADDRESS_OF(shared_flags.item), destroy_evt_flags.address(),
                           GC_ADDRESS_OF(shared_flags.item_link));
    GC_CONSTRUCT(CEvtFlags, shared_flags.coin);
    register_global_object(GC_ADDRESS_OF(shared_flags.coin), destroy_evt_flags.address(),
                           GC_ADDRESS_OF(shared_flags.coin_link));
    GC_CONSTRUCT(CEvtFlags, shared_flags.dust);
    register_global_object(GC_ADDRESS_OF(shared_flags.dust), destroy_evt_flags.address(),
                           GC_ADDRESS_OF(shared_flags.dust_link));
}
#endif
