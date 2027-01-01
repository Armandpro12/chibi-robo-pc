// Types of game/cinterpolation.cpp: the interpolation that speeds up, then slows down (CInterpolationEaseInOut).
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CINTERPOLATION_H
#define GAME_CINTERPOLATION_H

#include "game.h"

// The fields of a CInterpolationEaseInOut (0x1C bytes), which game.h declares without describing them: the value goes
// to its target with a constant acceleration during the first half of the time, then with the opposite one.
struct EaseInOutState : public CInterpolationEaseInOut {
    BE(f32) value;
    BE(f32) target;
    BE(f32) remaining_time;
    BE(f32) duration;
    BE(f32) speed;
    BE(f32) acceleration;

    GC_VIRTUAL(Update, 2) u8 Update(f32 elapsed_time); // CInterpolationEaseInOut_Update
};

#endif
