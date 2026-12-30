// The object that plays sounds (game/xobjsound.cpp): its first state. The unit also holds the first state of the
// robot's numbers.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjsound_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjsound.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void RobotStats_Reset(RobotStats* stats);
void XObjSound_Reset(XObjSound* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}

// The sounds of the object whose model has the number 0x1D2.
AnimSfxLine sound_table_1d2[3] = {
    {2, 18.0f, 35.0f, 1, 0x0011000E, 0xFF040000},
    {3, 14.0f, 27.0f, 1, 0x0011000E, 0xFF040000},
    {-1, 0.0f, 0.0f, 0, 0, 0},
};

#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

// The numbers of a new game: the worst rank, 80 units of energy, no item.
void RobotStats_Reset(PTR(RobotStats) stats)
{
    s32 i;
    stats->first_word = 0;
    stats->second_word = 0;
    stats->rank = 1000000;
    stats->full_energy = 80.0f;
    stats->energy = stats->full_energy;
    for (i = 0; i < ROBOT_STATS_WORD_COUNT; i++) // unrolled in the original: no branch
        stats->words[i] = 0;
    for (i = 0; i < ITEM_LIST_COUNT; i++) {
        stats->items.entries[i].id = -1;
        stats->items.entries[i].count = 0;
    }
    UNROLLED_LOOP_PATH(16);
    stats->items.removes_empty = 1;
}

// Slot 36 of the vtable: the sounds depend on the object's model.
void XObjSound_Reset(PTR(XObjSound) object)
{
    XObj_Reset(object);
    object->word_990 = 0;
    object->word_994 = 0;
    switch (GC_PATH_SWITCH(object->attr_info.GetModelId(), sound_model_path)) {
    case 0x1D2:
        object->anim_sfx_lines = GC_ADDRESS_OF(sound_table_1d2[0]);
        break;
    }
}
