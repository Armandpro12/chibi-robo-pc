// Types of game/cxobj.cpp: the joint of a game object and its transformation (CXObj, in game.h).
//
// One header for two compilers, as game.h, whose rules hold here too. Written from the disassembly of both versions;
// the layouts are the same in US and PAL.
#ifndef GAME_CXOBJ_H
#define GAME_CXOBJ_H

#include "game.h"

// A record with no vtable, which holds up to 31 vectors, then one more [hypothesis: read from its size and from what is
// cleared]; the name is [hypothesis] too.
struct VecHistory {
    BE(s32) count;
    BE(u8) fields_not_used_here[0x1F4 - 4];
    Vec last;
};

#endif
