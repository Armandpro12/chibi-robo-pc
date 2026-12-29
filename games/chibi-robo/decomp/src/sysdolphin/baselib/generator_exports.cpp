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
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_state98> ps_generator_state98_global{};
#define ps_generator_state98 (*ps_generator_state98_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_state9_c> ps_generator_state9C_global{};
#define ps_generator_state9C (*ps_generator_state9C_global)
constexpr gc::global<PTR(HSD_Generator), global_id::hsd_generator_ps_generator_used> ps_generator_used_global{};
#define ps_generator_used (*ps_generator_used_global)
constexpr gc::global<PTR(HSD_Generator), global_id::hsd_generator_ps_generator_free> ps_generator_free_global{};
#define ps_generator_free (*ps_generator_free_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_state_a8> ps_generator_stateA8_global{};
#define ps_generator_stateA8 (*ps_generator_stateA8_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_state_ac> ps_generator_stateAC_global{};
#define ps_generator_stateAC (*ps_generator_stateAC_global)
constexpr gc::global<BE(u32), global_id::hsd_generator_ps_generator_state_b0> ps_generator_stateB0_global{};
#define ps_generator_stateB0 (*ps_generator_stateB0_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define GENERATOR_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
GENERATOR_GUEST(PTR(void), HSD_Alloc, global_id::hsd_alloc)
#undef GENERATOR_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

#include "generator.c"

#undef ps_generator_peak
#undef ps_generator_count
#undef ps_generator_state98
#undef ps_generator_state9C
#undef ps_generator_used
#undef ps_generator_free
#undef ps_generator_stateA8
#undef ps_generator_stateAC
#undef ps_generator_stateB0

} // namespace hsd_generator

GC_DECOMP_EXPORT(ps_init_generator, hsd_generator::psInitGenerator, gc::abi::flag_path_marked);
