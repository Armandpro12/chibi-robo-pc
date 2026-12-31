// The camera of an area of the scene (game/ccameraactionarea.cpp): how it starts.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionarea_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionarea.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionArea_Start(CCameraActionArea* action);

// Not decompiled yet; named by its use here [hypothesis].
void GameWork_Prepare(GameWork* work);
}

extern CGame MainGame;
extern GameWork game_work;
// CCameraActionArea_Start is compiled (see ccameraactionarea_exports.cpp).
#define AREA_CAMERA_STARTS 1
#endif

#if AREA_CAMERA_STARTS
// Slot 3 of the vtable.
void CCameraActionArea_Start(PTR(CCameraActionArea) action)
{
    GameWork_Prepare(GC_ADDRESS_OF(game_work));
    action->word_5c = 1;
    action->word_60 = 1;
    action->word_4c = 0;
    action->word_58 = action->word_54 = game_work.word_2034;
    action->object = MainGame.object_bc;
    action->word_44 = 0;
    action->word_48 = 0;
}
#endif
