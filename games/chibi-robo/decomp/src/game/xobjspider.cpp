// The spider (game/xobjspider.cpp): its first state, what the spiders share.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjspider_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions: the same code, but the fields of the spider are 4 bytes further in PAL (see XObjSpider in xobjs.h).
#include "decomp/gcsrc.h"
#include "xobjspider.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjSpider_ClearSharedRecords(void);
void XObjSpider_Reset(XObjSpider* object);
void XObjSpider_ResetState(XObjSpider* object);
void __sinit_xobjspider_cpp(void);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);

// Of the unit, not decompiled yet.
void XObjSpider_ResetFields(XObjSpider* object);
}

extern CGame MainGame;
// XObjSpider_ResetState is compiled (see xobjspider_exports.cpp).
#define SPIDER_RESETS_STATE 1
extern SpiderTable spider_table;

// What the spiders share: zero-initialised data of the unit.
extern SpiderRecord spider_records[SPIDER_RECORD_COUNT];
extern s32 spider_record_count;
extern XObj* spider_objects[16];
extern s32 spider_object_numbers[16];
extern u8 spider_flag;
extern s32 spider_word;

// The branches of loops the original compiler unrolled (marked by the companion).
#define CLEARED_RECORDS_PATH() ((void)0)
#define UNROLLED_TURN_PATH(i, count) ((void)0)
#endif

#include "joint_inlines.h"

#define SMALL_SPIDER_MODEL 0x104 // [hypothesis on the name]
#define SMALL_SPIDER_COUNT 96
#define SPIDER_OBJECT_COUNT 16
#define SPIDER_OBJECT_ID 0x13C
#define STATUS_STARTED 1 // [hypothesis on the name]
#define SPIDER_STATUS_RESET 0x04000000 // [hypothesis on the name]

static inline void ResetSmallSpider(PTR(XObjSpiderSmall) object)
{
    if (GC_FALLS_THROUGH(object->attr_info.GetModelId() == SMALL_SPIDER_MODEL))
        object->byte_9e8 = 0;
}

// Empties the records the spiders share, and resets the small spiders.
void XObjSpider_ClearSharedRecords()
{
    spider_record_count = 0;
    for (s32 i = 0; i < SPIDER_RECORD_COUNT; i++) {
        spider_records[i].word_0 = 0;
        spider_records[i].word_10 = 0;
        spider_records[i].word_14 = 0;
    }
    CLEARED_RECORDS_PATH();
    for (s32 i = 0; i < SMALL_SPIDER_COUNT; i++) {
        ResetSmallSpider(GC_PTR_CAST(XObjSpiderSmall, MainGame.grid_base + i * MainGame.grid_stride));
        UNROLLED_TURN_PATH(i, SMALL_SPIDER_COUNT);
    }
}

// Slot 36 of the vtable; the first spider also makes the list of the objects the spiders use.
void XObjSpider_Reset(PTR(XObjSpider) object)
{
    s32 i;
    s32 count;

    XObj_Reset(object);
    object->anim_sfx_lines = GC_ADDRESS_OF(spider_table.sounds[0]);
    if (GC_FALLS_THROUGH(object->rank_in_kind == 0)) {
        for (i = 0; i < SPIDER_OBJECT_COUNT; i++) { // unrolled in the original: no branch
            spider_objects[i] = NULL;
            spider_object_numbers[i] = -1;
        }
        spider_flag = 0;
        spider_word = 0;
        count = 0;
        for (i = 0; COUNTED_LOOP(i == 0, i < MainGame.object_count); i++) {
            PTR(XObj) candidate = MainGame.objects[i];
            if (GC_FALLS_THROUGH((candidate->status.flags & STATUS_STARTED) != 0) &&
                GC_FALLS_THROUGH(candidate->coord_info.coord->id == SPIDER_OBJECT_ID)) {
                spider_objects[count] = candidate;
                count++;
                if (GC_TAKEN(count >= SPIDER_OBJECT_COUNT))
                    break;
            }
        }
    }
}

#if SPIDER_RESETS_STATE
// Slot 35 of the vtable. The word kept in word_9b8 is the one the reset has just given.
void XObjSpider_ResetState(PTR(XObjSpider) object)
{
    XObjSpider_ResetFields(object);
    object->word_9a8 = 0;
    object->word_9ac = 0;
    object->word_9b8 = object->word_9a4;
    object->word_9a4 = 0;
    object->status.flags |= SPIDER_STATUS_RESET;
}
#endif

// Runs before the game starts: copies the values of the states' methods to the table the object uses. The original,
// made by the compiler, has one copy for each word, not a loop.
void __sinit_xobjspider_cpp(void)
{
    for (s32 i = 0; i < SPIDER_STATE_COUNT; i++)
        spider_table.methods[i] = spider_table.values[i];
}
