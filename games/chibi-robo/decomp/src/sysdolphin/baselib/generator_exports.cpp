// Clang companion of generator.c (HSD particle generators): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_generator {

#include "generator.h"

static_assert(sizeof(HSD_Generator) == 0x94 && offsetof(HSD_Generator, id) == 0x1C &&
                  offsetof(HSD_Generator, appsrt) == 0x54,
              "guest layout of a generator, read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<BE(u16), global_id::hsd_generator_ps_generator_peak> ps_generator_peak_global{};
#define ps_generator_peak (*ps_generator_peak_global)
constexpr gc::global<BE(u16), global_id::hsd_generator_ps_generator_count> ps_generator_count_global{};
#define ps_generator_count (*ps_generator_count_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_cleared_word0> ps_generator_cleared_word0_global{};
#define ps_generator_cleared_word0 (*ps_generator_cleared_word0_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_cleared_word1> ps_generator_cleared_word1_global{};
#define ps_generator_cleared_word1 (*ps_generator_cleared_word1_global)
constexpr gc::global<PTR(HSD_Generator), global_id::hsd_generator_ps_generator_used> ps_generator_used_global{};
#define ps_generator_used (*ps_generator_used_global)
constexpr gc::global<PTR(HSD_Generator), global_id::hsd_generator_ps_generator_free> ps_generator_free_global{};
#define ps_generator_free (*ps_generator_free_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_cleared_word2> ps_generator_cleared_word2_global{};
#define ps_generator_cleared_word2 (*ps_generator_cleared_word2_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_cleared_word3> ps_generator_cleared_word3_global{};
#define ps_generator_cleared_word3 (*ps_generator_cleared_word3_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_cleared_word4> ps_generator_cleared_word4_global{};
#define ps_generator_cleared_word4 (*ps_generator_cleared_word4_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_alloc> hsd_alloc{};
static PTR(void) HSD_Alloc(u32 size) { return gcsrc::call_guest<PTR(void)>(hsd_alloc.address(), size); }
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

#include "generator.c"

#undef ps_generator_peak
#undef ps_generator_count
#undef ps_generator_cleared_word0
#undef ps_generator_cleared_word1
#undef ps_generator_used
#undef ps_generator_free
#undef ps_generator_cleared_word2
#undef ps_generator_cleared_word3
#undef ps_generator_cleared_word4

} // namespace hsd_generator

GC_DECOMP_EXPORT(ps_init_generator, hsd_generator::psInitGenerator, gc::abi::flag_path_marked);
