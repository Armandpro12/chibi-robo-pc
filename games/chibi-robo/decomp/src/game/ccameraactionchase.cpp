// The camera that follows an object (game/ccameraactionchase.cpp): one of its methods, and two of the
// camera moved by an event.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccameraactionchase_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccameraactionchase.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCameraActionChase_ResetNumbers(CCameraActionChase* action);
void CCameraActionEvt_MoveVecB(CCameraActionEvt* action, s32 kind, const Vec* target, f32 duration);
void CCameraActionEvt_MoveVecA(CCameraActionEvt* action, s32 kind, const Vec* target, f32 duration);
}

// Two vectors by value: the original gives the addresses of copies (the companion does it).
#define START_VECTOR_MOVE(interpolation, from, to, duration) (interpolation)->Start(from, to, duration)
#endif

// Slot 5 of the vtable.
void CCameraActionChase_ResetNumbers(PTR(CCameraActionChase) action)
{
    action->number_48 = 0.5f;
    action->number_44 = 105.0f;
}

// Moves a vector of the camera to a target in some time, by one of the kinds of interpolation; without one, or without
// time, it is there at once. Both methods work on the camera moved by an event: that they belong to this unit is
// [hypothesis].
void CCameraActionEvt_MoveVecB(PTR(CCameraActionEvt) action, s32 kind, PTR(const Vec) target, f32 duration)
{
    if (GC_TAKEN(kind == INTERPOLATION_NONE) || GC_FALLS_THROUGH(duration <= 0.0f)) {
        action->vec_b_move = NULL;
        GC_VIRTUAL_CALL(action, SetVecBFrom)(target);
    } else {
        action->vec_b_move = action->vec_b_moves.by_kind[kind];
        if (GC_FALLS_THROUGH(action->vec_b_move != NULL))
            START_VECTOR_MOVE(action->vec_b_move, action->vec_b, *target, duration);
    }
}

void CCameraActionEvt_MoveVecA(PTR(CCameraActionEvt) action, s32 kind, PTR(const Vec) target, f32 duration)
{
    if (GC_TAKEN(kind == INTERPOLATION_NONE) || GC_FALLS_THROUGH(duration <= 0.0f)) {
        action->vec_a_move = NULL;
        GC_VIRTUAL_CALL(action, SetVecAFrom)(target);
    } else {
        action->vec_a_move = action->vec_a_moves.by_kind[kind];
        if (GC_FALLS_THROUGH(action->vec_a_move != NULL))
            START_VECTOR_MOVE(action->vec_a_move, action->vec_a, *target, duration);
    }
}
