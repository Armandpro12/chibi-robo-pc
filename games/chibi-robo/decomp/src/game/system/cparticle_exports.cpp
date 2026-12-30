// Clang companion of cparticle.cpp (particle effects): binds the functions the unit calls to guest code, compiles the
// unit inside a namespace, then exports its function to the gateway (same pattern as game_exports.cpp). Never compiled
// by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cparticle {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "cparticle.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(ParticleBank, info) == 0x3B4 && offsetof(ParticleBank, generators) == 0x3C4 &&
                  sizeof(CGenerator) == 0xC && offsetof(CGenerator, id) == 0 && offsetof(CGenerator, generator) == 4,
              "guest layout of ParticleBank and CGenerator");
static_assert(offsetof(ParticleBankInfo, bank) == 2 && offsetof(ParticleBankInfo, effect_count) == 4,
              "guest layout of ParticleBankInfo");
static_assert(offsetof(HSD_Generator, lifetime) == 0x14 && offsetof(HSD_psAppSRT, translation) == 8 &&
                  offsetof(HSD_psAppSRT, rotation) == 0x14 && offsetof(HSD_psAppSRT, scale) == 0x24,
              "guest layout of the HSD library's generator and transform");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CPARTICLE_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CPARTICLE_GUEST(PTR(HSD_Generator), psCreateGeneratorFromBank, global_id::ps_create_generator_from_bank)
CPARTICLE_GUEST(PTR(HSD_psAppSRT), psAddGeneratorAppSRT_begin, global_id::ps_add_generator_app_srt_begin)
#undef CPARTICLE_GUEST

#include "cparticle.cpp"

} // namespace game_cparticle

GC_DECOMP_EXPORT(particle_bank_start_generator, game_cparticle::ParticleBank_StartGenerator,
                 gc::abi::flag_path_marked);
