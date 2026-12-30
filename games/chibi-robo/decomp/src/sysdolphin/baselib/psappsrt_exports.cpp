// Clang companion of psappsrt.c (HSD particle transforms): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_psappsrt {

#include "psappsrt.h"

static_assert(offsetof(HSD_psAppSRT, cleared_word) == 0x4 && offsetof(HSD_psAppSRT, translation) == 0x8 &&
                  offsetof(HSD_psAppSRT, rotation) == 0x14 && offsetof(HSD_psAppSRT, scale) == 0x24 &&
                  offsetof(HSD_psAppSRT, flag) == 0x30 && offsetof(HSD_psAppSRT, cleared_byte) == 0x31 &&
                  offsetof(HSD_psAppSRT, used_count) == 0x32 && offsetof(HSD_psAppSRT, second_cleared_word) == 0x6C &&
                  offsetof(HSD_psAppSRT, generator_id) == 0x70 && offsetof(HSD_psAppSRT, second_cleared_byte) == 0x72,
              "field offsets of a transform read in the original code");
static_assert(offsetof(HSD_Generator, id) == 0x1C && offsetof(HSD_Generator, appsrt) == 0x54 &&
                  offsetof(HSD_Particle, appsrt) == 0x90,
              "field offsets of a generator and of a particle read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<BE(u16), global_id::hsd_psappsrt_ps_appsrt_peak> ps_appsrt_peak_global{};
#define ps_appsrt_peak (*ps_appsrt_peak_global)
constexpr gc::global<BE(u16), global_id::hsd_psappsrt_ps_appsrt_count> ps_appsrt_count_global{};
#define ps_appsrt_count (*ps_appsrt_count_global)
constexpr gc::global<PTR(HSD_psAppSRT), global_id::hsd_psappsrt_ps_appsrt_free> ps_appsrt_free_global{};
#define ps_appsrt_free (*ps_appsrt_free_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define PSAPPSRT_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
PSAPPSRT_GUEST(PTR(void), HSD_Alloc, global_id::hsd_alloc)
#undef PSAPPSRT_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

#include "psappsrt.c"

#undef ps_appsrt_peak
#undef ps_appsrt_count
#undef ps_appsrt_free

} // namespace hsd_psappsrt

GC_DECOMP_EXPORT(ps_init_app_srt, hsd_psappsrt::psInitAppSRT, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_add_generator_app_srt_begin, hsd_psappsrt::psAddGeneratorAppSRT_begin,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_attach_particle_app_srt, hsd_psappsrt::psAttachParticleAppSRT, gc::abi::flag_path_marked);
