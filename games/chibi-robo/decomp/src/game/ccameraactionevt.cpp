// The camera moved by an event (game/ccameraactionevt.cpp): how it starts, and the list of
// its interpolations.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionevt_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionevt.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionEvt_Start(CCameraActionEvt* action, const CCamera* camera);
void CCameraActionEvt_ListInterpolations(CCameraActionEvt* action);
}
#endif

#define EVT_FLAGS_RESET 7u // [hypothesis on the name]

// Slot 4 of the vtable: starts from where a camera is, without any move.
void CCameraActionEvt_Start(PTR(CCameraActionEvt) action, PTR(const CCamera) camera)
{
    GC_VIRTUAL_CALL(action, SetVecAFrom)(GC_ADDRESS_OF(camera->vec_a));
    GC_VIRTUAL_CALL(action, SetVecBFrom)(GC_ADDRESS_OF(camera->vec_b));
    GC_VIRTUAL_CALL(action, SetFloat30)(camera->float_e4);
    GC_VIRTUAL_CALL(action, SetFloat34)(camera->fov);
    GC_VIRTUAL_CALL(action, SetVecCFrom)(GC_ADDRESS_OF(camera->vec_c));
    action->result = 0;
    action->flags &= ~EVT_FLAGS_RESET;
    action->word_40 = 0;
    action->vec_a_move = NULL;
    action->vec_b_move = NULL;
    action->words_4c[0] = 0;
    action->words_4c[1] = 0;
    action->words_4c[2] = 0;
}

static inline void ListVectorInterpolations(VectorInterpolations& moves)
{
    moves.by_kind[0] = GC_ADDRESS_OF(moves.linear);
    moves.by_kind[1] = GC_ADDRESS_OF(moves.ease_out);
    moves.by_kind[2] = GC_ADDRESS_OF(moves.ease_in_out);
}

static inline void ListNumberInterpolations(NumberInterpolations& moves)
{
    moves.by_kind[0] = GC_ADDRESS_OF(moves.linear);
    moves.by_kind[1] = GC_ADDRESS_OF(moves.ease_out);
    moves.by_kind[2] = GC_ADDRESS_OF(moves.ease_in_out);
}

// Slot 5 of the vtable.
void CCameraActionEvt_ListInterpolations(PTR(CCameraActionEvt) action)
{
    ListVectorInterpolations(action->vec_a_moves);
    ListVectorInterpolations(action->vec_b_moves);
    ListNumberInterpolations(action->number_moves_a);
    ListNumberInterpolations(action->number_moves_b);
    ListVectorInterpolations(action->vec_c_moves);
    action->word_40 = 0;
}
