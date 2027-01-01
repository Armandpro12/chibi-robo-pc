// Dust particles (game/cptcldust.cpp): frees one particle, or all those of a set; makes a set.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cptcldust_exports.cpp.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: CPtclOne
// from the game's type descriptors (RTTI), ParticleSet is [hypothesis]; Class_Method names say what the function was
// seen to do [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cptcldust.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CPtclOne_Clear(CPtclOne* particle);
void ParticleSet_ClearAll(ParticleSet* set);
void ParticleSet_Init(ParticleSet* set, u8* particles, s32 stride, s32 count);
}
#endif

static inline void ClearParticle(PTR(CPtclOne) particle)
{
    particle->in_use = 0;
    particle->word_48 = 0;
}

// Frees the particle.
void CPtclOne_Clear(PTR(CPtclOne) particle)
{
    ClearParticle(particle);
}

// Frees the particles in use of the set.
void ParticleSet_ClearAll(PTR(ParticleSet) set)
{
    for (s32 i = 0; GC_TAKEN(i < set->count); i++) {
        PTR(CPtclOne) particle = GC_PTR_CAST(CPtclOne, set->particles + i * set->stride);
        if (GC_FALLS_THROUGH(particle->in_use))
            ClearParticle(particle);
    }
}

// Makes a set of the particles of an array, then resets each one.
void ParticleSet_Init(PTR(ParticleSet) set, PTR(BE(u8)) particles, s32 stride, s32 count)
{
    set->particles = particles;
    set->stride = stride;
    set->count = count;
    set->word_0c = 0;
    for (s32 i = 0; GC_TAKEN(i < count); i++) {
        PTR(ParticleWithReset) particle = GC_PTR_CAST(ParticleWithReset, set->particles + i * set->stride);
        GC_VIRTUAL_CALL(particle, Reset)();
    }
}
