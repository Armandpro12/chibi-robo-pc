// Types of game/msg2.cpp: the thread that works on the memory card.
//
// CThread is a name of the game's type descriptors (RTTI); field names are [hypothesis]. Written from the disassembly
// of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MSG2_H
#define GAME_MSG2_H

#include "game.h"

// A thread (0x328 bytes, at an address that is a multiple of 8); the first part holds the SDK's thread, with the
// saved floating-point registers that give this alignment [hypothesis].
class CThread {
public:
    BE(f64) fields_not_used_here[0x318 / 8];
    BE(s32) cleared_word; // role not known yet
    BE(u32) fields_not_used_here_b;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CThread)
    {
        GC_SET_VTABLE(CThread_vtable);
        cleared_word = 0;
    }
    GAME_DESTRUCTOR(CThread)
};

#endif
