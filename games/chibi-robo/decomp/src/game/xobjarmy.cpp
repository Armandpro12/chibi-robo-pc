// The toys' army (game/xobjarmy.cpp): the first state of one of its soldiers, and what they share.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjarmy_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjarmy.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjArmy_Reset(XObjArmy* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}

// The null pointer to a method: the original compiler copies its own constant.
#define NO_STATE_METHOD 0

extern CGame MainGame;

// What the soldiers share: zero-initialised data of the unit. The roles of the two words are not known yet.
extern s32 army_word_a;
extern s32 army_word_b;
extern XObj* army_leader;
extern CStatus army_status;
// The sounds of the animations of the two models.
extern AnimSfxLine army_table_f7[8];
extern AnimSfxLine army_table_f8[7];
#endif

#define ARMY_LEADER_ID 0x12A
#define STATUS_STARTED 1 // [hypothesis on the name]

static inline void KeepIfLeader(PTR(XObj) object)
{
    if (GC_FALLS_THROUGH((object->status.flags & STATUS_STARTED) != 0) &&
        GC_FALLS_THROUGH(object->coord_info.coord->id == ARMY_LEADER_ID))
        army_leader = object;
}

// Slot 36 of the vtable: no state; the first soldier looks for the one the others follow [hypothesis].
void XObjArmy_Reset(PTR(XObjArmy) object)
{
    s32 i;

    XObj_Reset(object);
    army_word_a = 0;
    army_word_b = 0;
    army_status.flags = 0;
    object->state_method = NO_STATE_METHOD;
    if (GC_FALLS_THROUGH(object->rank_in_kind == 0)) {
        army_leader = NULL;
        for (i = 0; GC_FALLS_THROUGH(army_leader == NULL) && GC_TAKEN(i < MainGame.object_count); i++)
            KeepIfLeader(MainGame.objects[i]);
    }
    switch (GC_PATH_SWITCH(object->attr_info.GetModelId(), army_model_path)) {
    case 0xF7:
        object->anim_sfx_lines = GC_ADDRESS_OF(army_table_f7[0]);
        break;
    case 0xF8:
        object->anim_sfx_lines = GC_ADDRESS_OF(army_table_f8[0]);
        break;
    }
    for (i = 0; i < ARMY_RECORD_COUNT; i++) // unrolled in the original: no branch
        object->records[i].word_2c = 0;
}

// Constructed when the program starts, and registered to be destroyed when it ends: under the original compiler, by the
// function it makes for the unit's global objects (__sinit_xobjarmy_cpp).
#if GC_ORIGINAL_COMPILER
CStatus army_status;
#else
static void construct_army_status()
{
    GC_CONSTRUCT(CStatus, army_status);
    register_global_object(GC_ADDRESS_OF(army_status), destroy_status.address(), GC_ADDRESS_OF(army_status_link));
}
#endif
