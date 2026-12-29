// Clang companion of random.c (HSD random numbers): binds the unit's data to guest memory, compiles random.c inside a
// namespace, then exports its functions to the gateway (option A, decisions.md 2026-12-13; same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_random {

#include "random.h"

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<PTR(BE(u32)), global_id::hsd_random_random_seed_pointer> random_seed_pointer_global{};
#define random_seed_pointer (*random_seed_pointer_global)

#include "random.c"

#undef random_seed_pointer

} // namespace hsd_random

GC_DECOMP_EXPORT(hsd_randf, hsd_random::HSD_Randf, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_randi, hsd_random::HSD_Randi, gc::abi::flag_none);
