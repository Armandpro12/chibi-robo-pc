// Clang companion of cptcldust.cpp (the dust particles): binds the unit's classes to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cptcldust {

#include "xobj_guest.h"

#include "cptcldust.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CPtclOne, word_48) == 0x48 && offsetof(CPtclOne, vec_a) == 4 &&
                  offsetof(CPtclOne, gc_vtable) == 0x4C && offsetof(ParticleSet, word_0c) == 0xC &&
                  offsetof(ParticleWithReset, gc_vtable) == 0x4C,
              "guest layout of the particles");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "cptcldust.cpp"

} // namespace game_cptcldust

GC_DECOMP_EXPORT(c_ptcl_one_clear, game_cptcldust::CPtclOne_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(particle_set_clear_all, game_cptcldust::ParticleSet_ClearAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(particle_set_init, game_cptcldust::ParticleSet_Init, gc::abi::flag_path_marked);
