// Types of game/game.cpp that no other unit uses: the interpolation of a vector that speeds up, then slows down, and
// the first settings of the display.
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_GAME_TYPES_H
#define GAME_GAME_TYPES_H

#include "cinterpolation.h"
#include "system/ccircle.h"
#include "system/cgxstate.h"
#include "system/cdraw.h"

// The three components of a vector, each with its own interpolation (0x5C bytes). A base class holds the vtable pointer
// in the original (CInterfaceVectorInterpolation).
struct CVectorEaseInOutInterpolation {
    PTR(const BE(u32)) vtable;
    EaseInOutState x;
    EaseInOutState y;
    EaseInOutState z;
    BE(s32) finished; // 1 once x and z are at their targets
};

// The structures DrawContext_SetUpForGame sets the display with, in one block of the unit's constants.
struct DisplayDefaults {
    BE(u8) fields_not_used_here[0x48];
    PixelBlend blend;
    PixelAlphaCompare alpha_compare;
    PixelZMode z_mode;
    TevDefaults tev;
    ChannelControl color0;
    ChannelControl alpha0;
};

typedef void (*VIDrawDoneCallback)(s32 idx);

#endif
