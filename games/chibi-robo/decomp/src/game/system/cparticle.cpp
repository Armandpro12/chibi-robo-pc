// Particle effects (game/system/cparticle.cpp): starts a generator of a bank.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cparticle_exports.cpp, which binds the functions
// it calls to guest code.
//
// Function order: the original's; the unit holds other functions around this one, not decompiled yet. Names:
// CGenerator from the game's type descriptors (RTTI), the others from what the code does [hypothesis]. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cparticle.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
HSD_Generator* ParticleBank_StartGenerator(ParticleBank* self, u32 effect, u8 flag, const Vec* translation,
                                           const Vec* scale, const Vec* rotation, s32 keep);

HSD_Generator* psCreateGeneratorFromBank(u8 link, u16 bank, s32 effect);
HSD_psAppSRT* psAddGeneratorAppSRT_begin(HSD_Generator* generator, u8 flag);
}
#endif

// Starts the effect `effect` (its number in the low half; its third byte is given to the library as it is) in the first
// free slot, with its own transform. Returns its generator, null when there is none. A generator that ends on its own
// leaves its slot at once, unless `keep`.
PTR(HSD_Generator) ParticleBank_StartGenerator(PTR(ParticleBank) self, u32 effect, u8 flag, PTR(const Vec) translation,
                                               PTR(const Vec) scale, PTR(const Vec) rotation, s32 keep)
{
    PTR(HSD_Generator) generator = NULL;

    for (s32 i = 0; i < PARTICLE_BANK_GENERATOR_COUNT; i++) {
        if (GC_FALLS_THROUGH(self->generators[i].generator == NULL)) {
            u8 link = effect >> 16;
            s32 number = effect & 0xFFFF;
            if (GC_FALLS_THROUGH(number < self->GetEffectCount()))
                number += self->GetEffectCount();
            u16 bank = self->GetBank();
            self->generators[i].id = number;
            self->generators[i].generator = psCreateGeneratorFromBank(link, bank, number);
            if (GC_FALLS_THROUGH(self->generators[i].generator != NULL)) {
                PTR(HSD_psAppSRT) transform = psAddGeneratorAppSRT_begin(self->generators[i].generator, flag);
                if (GC_FALLS_THROUGH(transform != NULL)) {
                    transform->scale.CopyFrom(*scale);
                    transform->translation.CopyFrom(*translation);
                    transform->rotation.CopyFrom(*rotation);
                }
            }
            generator = self->generators[i].generator;
            if (GC_FALLS_THROUGH(generator != NULL) && GC_FALLS_THROUGH(!keep) &&
                GC_FALLS_THROUGH(generator->lifetime != 0)) {
                self->generators[i].id = -1;
                self->generators[i].generator = NULL;
            }
            break;
        }
        (void)GC_TAKEN(i + 1 < PARTICLE_BANK_GENERATOR_COUNT); // the original counts the turns down in CTR (bdnz)
    }
    return generator;
}
