// The queen of the spiders (game/xobjspiderboss.cpp): its first state.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjspiderboss_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjspiderboss.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjSpiderBoss_Reset(XObjSpiderBoss* object);
void __sinit_xobjspiderboss_cpp(void);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);
}

extern SpiderBossTable spider_boss_table;
#endif

// Slot 36 of the vtable.
void XObjSpiderBoss_Reset(PTR(XObjSpiderBoss) object)
{
    XObj_Reset(object);
    object->anim_sfx_lines = GC_ADDRESS_OF(spider_boss_table.sounds[0]);
}

// Runs before the game starts: copies the values of the states' methods to the table the object uses. The original,
// made by the compiler, has one copy for each word, not a loop.
void __sinit_xobjspiderboss_cpp(void)
{
    for (s32 i = 0; i < SPIDER_BOSS_STATE_COUNT; i++)
        spider_boss_table.methods[i] = spider_boss_table.values[i];
}
