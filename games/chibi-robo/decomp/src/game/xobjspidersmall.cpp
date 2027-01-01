// The small spider (game/xobjspidersmall.cpp): its first state; the unit also holds the original's copy of the inline
// constructor of CStatus.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjspidersmall_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjspidersmall.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjSpiderSmall_ResetFields(XObjSpiderSmall* object);
void XObjSpiderSmall_ResetState(XObjSpiderSmall* object);

// Of game/xobjspider.cpp, which does not read the argument.
void XObjSpider_ClearSharedRecords(void* records_owner);
}

extern CGame MainGame;
extern SpiderSmallConstants spider_small_constants;

// What the small spiders share: zero-initialised data of the unit.
extern SpiderSmallEntry spider_small_entries[SPIDER_SMALL_GROUP_COUNT][SPIDER_SMALL_GROUP_SIZE];
extern u8 spider_small_records_owner[4];
extern s32 spider_small_words[2];
extern u8 spider_small_flag;
extern s32 spider_small_word;

// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)

// Sets flags of the low half of a 64-bit set: the original compiler then writes only that half back.
#define SET_LOW_FLAGS(flags, mask) ((flags) |= (mask))
#endif

// [hypothesis on the names]
#define STATUS_SMALL_SPIDER_A 0x8
#define STATUS_SMALL_SPIDER_B 0x10000000
#define SMALL_SPIDER_STATUS_RESET 0x04000000

// The first small spider also empties what they all share.
void XObjSpiderSmall_ResetFields(PTR(XObjSpiderSmall) object)
{
    PTR(SpiderSmallConstants) constants = GC_ADDRESS_OF(spider_small_constants);

    object->float_980 = 0.0f;
    object->float_984 = 0.0f;
    object->float_988 = 0.0f;
    object->float_98c = 0.1f;
    object->float_99c = 0.0f;
    object->float_9a0 = 0.0f;
    object->float_9a4 = 0.0f;
    object->word_9a8 = 0;
    object->word_9bc = 0;
    object->word_9ac = 0;
    object->word_9b0 = 0;
    object->status.flags = 0;
    object->word_9c0 = 0;
    object->float_9c4 = 1.0f;
    object->float_9c8 = 1.0f;
    Vec vec_9cc = constants->vec_9cc;
    object->vec_9cc.CopyFrom(vec_9cc);
    Vec vec_9d8 = constants->vec_9d8;
    object->vec_9d8.CopyFrom(vec_9d8);
    Vec vec_9f0 = constants->vec_9f0;
    object->vec_9f0.CopyFrom(vec_9f0);
    Vec vec_9fc = constants->vec_9fc;
    object->vec_9fc.CopyFrom(vec_9fc);
    object->float_9e4 = 0.0f;
    object->word_9ec = 3;
    object->word_9e8 = object->word_9ec;
    object->word_a30 = 0;
    object->word_a34 = 0;
    object->word_a48 = 0;
    object->float_994 = 1.0f;
    SET_LOW_FLAGS(object->XObj::status.flags, STATUS_SMALL_SPIDER_A);
    SET_LOW_FLAGS(object->XObj::status.flags, STATUS_SMALL_SPIDER_B);
    object->vecs.vec_a.Set(0.0f, 0.0f, 0.0f);
    object->vecs.vec_b.Set(0.0f, 0.0f, 0.0f);
    object->vecs.float_20 = 0.0f;
    object->vecs.float_24 = 0.0f;
    object->vecs.word_28 = 0;
    object->vecs.word_2c = 0;
    object->vecs.status.flags = 0;
    object->float_998 = 16.0f;
    if (GC_FALLS_THROUGH(object->rank_in_kind == 0)) {
        XObjSpider_ClearSharedRecords(GC_ADDRESS_OF(spider_small_records_owner));
        spider_small_words[0] = 0;
        spider_small_words[1] = 0;
        spider_small_flag = 0;
        spider_small_word = 0;
    }
    object->vecs.word_38 = 0;
    object->byte_a88 = 0xFF;
    object->float_a8c = 0.0f;
    object->float_a90 = 0.0f;
    object->word_a94 = 0;
    object->float_a98 = 0.0f;
    Vec vec_a9c = constants->vec_a9c;
    object->vec_a9c.CopyFrom(vec_a9c);
    Vec vec_a08 = constants->vec_a08;
    object->vec_a08.CopyFrom(vec_a08);
    object->float_a14 = 0.0f;
    object->float_a18 = 0.0f;
    Vec vec_a1c = constants->vec_a1c;
    object->vec_a1c.CopyFrom(vec_a1c);
    object->float_a28 = 0.0f;
    GC_VIRTUAL_CALL(object, StartColorFade)(1, 0, 0, 0, 0.0f);
    object->word_abc = 0;
    object->word_ac0 = 0;
    object->word_ac4 = 0;
    object->byte_aa8 = 0;
}

// Slot 35 of the vtable.
void XObjSpiderSmall_ResetState(PTR(XObjSpiderSmall) object)
{
    object->word_a2c = -1;
    GC_CALL(XObjSpiderSmall_ResetFields)(object);
    object->word_9ac = 0;
    object->word_9b0 = 0;
    object->word_9bc = object->word_9a8;
    object->word_9a8 = 0;
    object->status.flags |= SMALL_SPIDER_STATUS_RESET;
    object->word_aac = -1;
    object->word_ab4 = -1;
    if (GC_FALLS_THROUGH(object->rank_in_kind == 0)) {
        for (s32 i = 0; i < SPIDER_SMALL_GROUP_COUNT; i++) {
            for (s32 j = 0; j < SPIDER_SMALL_GROUP_SIZE; j++) // unrolled in the original: no branch
                spider_small_entries[i][j].word_0 = 0;
        }
        UNROLLED_LOOP_PATH(SPIDER_SMALL_GROUP_COUNT);
    }
    object->word_ab8 = MainGame.word_e5d28;
}

// Flags at zero. The constructor is inline in the other units; the original's copy is here because a function not
// decompiled yet needs its address (no function calls it) [hypothesis].
GC_CONSTRUCTOR_OF(CStatus)
{
    GC_SET_VTABLE(CStatus_vtable);
    flags = 0;
}
