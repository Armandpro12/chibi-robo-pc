// Types of game/cptcldust.cpp: the particles of the dust.
//
// One header for two compilers, as game.h, whose rules hold here too: names marked [hypothesis] are not the game's; the
// particle's class (CPtclOne) is in xobjs.h. Written from the disassembly of both versions; the layouts are the same in
// US and PAL.
#ifndef GAME_CPTCLDUST_H
#define GAME_CPTCLDUST_H

#include "xobjs.h"

// An array of particles of one class, whose size is only known here by `stride` [hypothesis on the name].
struct ParticleSet {
    PTR(BE(u8)) particles;
    BE(s32) stride;
    BE(s32) count;
    BE(s32) word_0c; // cleared by ParticleSet_Init, role not known yet
};

// A particle seen by ParticleSet_Init: the classes derived from CPtclOne each have their own slot 1.
class ParticleWithReset {
public:
    BE(u8) fields_not_used_here[0x4C];
    GC_VTABLE_POINTER

#if GC_ORIGINAL_COMPILER
    virtual ~ParticleWithReset();
#endif
    GC_VIRTUAL(Reset, 1) void Reset(); // [hypothesis on the name]
};

#endif
