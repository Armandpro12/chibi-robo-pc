// Types of game/system/cparticle.cpp: a bank of particle effects and its generators.
//
// One header for two compilers, as game.h, whose rules hold here too: names marked [hypothesis] are not the game's.
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CPARTICLE_H
#define GAME_SYSTEM_CPARTICLE_H

#include "cfile.h"
#include "../game.h"

// A particle generator of the HSD library (sysdolphin/baselib/generator.h); only what this unit reads is described.
struct HSD_Generator {
    BE(u8) fields_not_used_here[0x14];
    BE(u16) lifetime; // not zero: the generator ends on its own [hypothesis]
};

// The transform of a generator (sysdolphin/baselib/psappsrt.h).
struct HSD_psAppSRT {
    BE(u8) fields_not_used_here[8];
    Vec translation;
    Vec rotation;
    BE(u8) fields_not_used_here_b[4];
    Vec scale;
};

// What a bank holds [hypothesis on the names].
struct ParticleBankInfo {
    BE(u8) fields_not_used_here[2];
    BE(u16) bank;
    BE(s32) effect_count;
};

enum { PARTICLE_BANK_GENERATOR_COUNT = 32 };

// A bank of effects and the generators started from it; the class has no known name [hypothesis].
struct ParticleBank {
    BE(u8) fields_not_used_here[0x3B4];
    PTR(ParticleBankInfo) info;
    BE(u8) fields_not_used_here_b[0x3C4 - 0x3B8];
    CGenerator generators[PARTICLE_BANK_GENERATOR_COUNT];

    s32 GetEffectCount() const
    {
        if (GC_FALLS_THROUGH(info != NULL))
            return info->effect_count;
        return 0;
    }
    u16 GetBank() const
    {
        if (GC_FALLS_THROUGH(info != NULL))
            return info->bank;
        return 0;
    }
};

#endif
