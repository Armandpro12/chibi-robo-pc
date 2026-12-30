// Clang companion of particle.c (HSD particle system): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

// The floating-point mode the game runs with (FPSCR[NI] set).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace hsd_particle {

#include "particle.h"

static_assert(offsetof(HSD_ParticleProgram, kind) == 0x8 && offsetof(HSD_ParticleCommandBank, first) == 0x4 &&
                  offsetof(HSD_ParticleCommandBank, count) == 0x8 &&
                  offsetof(HSD_ParticleCommandBank, programs) == 0xC &&
                  offsetof(HSD_ParticleCommandBankV0, count) == 0x4 &&
                  offsetof(HSD_ParticleCommandBankV0, programs) == 0x8,
              "field offsets of the programs and of their banks read in the original code");
static_assert(offsetof(HSD_ParticleTextureBank, groups) == 0x4 && offsetof(HSD_ParticleTextureGroup, format) == 0x4 &&
                  offsetof(HSD_ParticleTextureGroup, palette_count) == 0x14 &&
                  offsetof(HSD_ParticleTextureGroup, flags) == 0x16 &&
                  offsetof(HSD_ParticleTextureGroup, data) == 0x18 && offsetof(HSD_ParticleFormBank, groups) == 0x4 &&
                  offsetof(HSD_ParticleForm, data) == 0x4,
              "field offsets of the textures and shapes read in the original code");
static_assert(offsetof(HSD_Particle, kind) == 0x4 && offsetof(HSD_Particle, velocity) == 0x2C &&
                  sizeof(ParticleFloatBuffer) == 4,
              "field offsets of a particle read in the original code");

// The tables of the banks, in the original's order.
struct ParticleBankTables {
    PTR(void) references[PS_BANK_COUNT];
    BE(s32) texture_counts[PS_BANK_COUNT];
    PTR(PTR(HSD_ParticleTextureGroup)) textures[PS_BANK_COUNT];
    PTR(PTR(HSD_ParticleForm)) forms[PS_BANK_COUNT];
    BE(s32) program_counts[PS_BANK_COUNT];
    PTR(BE(s32)) programs[PS_BANK_COUNT];
};
static_assert(sizeof(ParticleBankTables) == 0x600, "the six tables of the banks");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<ParticleBankTables, global_id::hsd_particle_ps_bank_tables> ps_bank_tables_global{};
#define ps_bank_tables (*ps_bank_tables_global)
constexpr gc::global<gc::array<PTR(HSD_JObj), PS_PARENT_JOBJ_COUNT>, global_id::hsd_particle_ps_parent_jobjs>
    ps_parent_jobjs_global{};
#define ps_parent_jobjs (*ps_parent_jobjs_global)
constexpr gc::global<BE(u32), global_id::hsd_particle_ps_unused_state> ps_unused_state_global{};
#define ps_unused_state (*ps_unused_state_global)
constexpr gc::global<BE(u16), global_id::ps_particles_peak> ps_particle_peak_global{};
#define ps_particle_peak (*ps_particle_peak_global)
constexpr gc::global<BE(u16), global_id::ps_particles_in_use> ps_particle_count_global{};
#define ps_particle_count (*ps_particle_count_global)
constexpr gc::global<ParticleFloatBuffer, global_id::hsd_particle_ps_float_buffer> ps_float_buffer_global{};
#define ps_float_buffer (*ps_float_buffer_global)
#define ps_bank_references (ps_bank_tables.references)
#define ps_bank_texture_counts (ps_bank_tables.texture_counts)
#define ps_bank_textures (ps_bank_tables.textures)
#define ps_bank_forms (ps_bank_tables.forms)
#define ps_bank_program_counts (ps_bank_tables.program_counts)
#define ps_bank_programs (ps_bank_tables.programs)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xb, global_id::hsd_particle_file_particle_c> particle_file_particle_c{};
constexpr text<0x2d, global_id::hsd_particle_illigal_form_data_strange_number_of>
    particle_illigal_form_data_strange_number_of{};
constexpr text<0x22, global_id::hsd_particle_psinitdatabanks_unknown_version>
    particle_psinitdatabanks_unknown_version{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define PARTICLE_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
PARTICLE_GUEST(f64, cos, global_id::msl_cos)
PARTICLE_GUEST(f64, sin, global_id::msl_sin)
PARTICLE_GUEST(f64, atan2, global_id::msl_atan2)
PARTICLE_GUEST(void, OSPanic, global_id::os_panic)
PARTICLE_GUEST(void, HSD_JObjUnref, global_id::hsd_jobj_unref)
PARTICLE_GUEST(f32, HSD_Randf, global_id::hsd_randf)
PARTICLE_GUEST(s32, _psLinkInit, global_id::ps_link_init)
#undef PARTICLE_GUEST

// Constants of the C library.
#define PARTICLE_NAN ::std::bit_cast<f32>(u32{0x7FFFFFFF})
#define PARTICLE_FLT_MIN 1.1754943508222875e-38f

// Offsets made addresses, the address a word holds, the word of a float, and the locals the original leaves without a
// value for a bank of an unknown version (zero here: no program is then marked; the game stops anyway).
#define RELOCATE(word, base) ((word) += ::gc::guest_address(base))
#define POINTER_AT(type, word) ::gc::ptr_from_guest_address<type>(static_cast<u32>(::gc::load(word)))
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define UNSET(type, name) type name{}

// The branches of the switch on the version of a bank.
static u32 version_path(u32 version) {
    if (GC_TAKEN(version >= PARTICLE_BANK_V40))
        GC_TAKEN(version > PARTICLE_BANK_V43);
    else
        GC_TAKEN(version == PARTICLE_BANK_V0);
    return version;
}

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

// The condition of a loop the original tests before the first turn (falls through), then at the end of each one
// (taken).
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))

// The bdnz of a loop of a constant count the original unrolled without another branch.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 0; turn < turns; turn++)
        GC_TAKEN(turn + 1 < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

// The branches of the loop that relocates the programs, unrolled by 8 in the original: none, at most 8, then (more
// than 8) the turns of 8 (all but the last 1 to 8 programs), then the remaining ones one by one.
static void unrolled_by_8_path(s32 count) {
    if (!GC_FALLS_THROUGH(count > 0))
        return;
    s32 done = 0;
    if (!GC_TAKEN(count <= 8) && GC_FALLS_THROUGH(count - 8 > 0)) {
        for (; done < count - 8; done += 8)
            GC_TAKEN(done + 8 < count - 8);
    }
    if (GC_FALLS_THROUGH(done < count)) {
        for (; done < count; done++)
            GC_TAKEN(done + 1 < count);
    }
}
#define UNROLLED_BY_8_PATH(count) unrolled_by_8_path(count)

#include "particle.c"

#undef PARTICLE_NAN
#undef PARTICLE_FLT_MIN
#undef RELOCATE
#undef POINTER_AT
#undef FLOAT_WORD
#undef UNSET
#undef COUNTED_LOOP
#undef UNROLLED_LOOP_PATH
#undef UNROLLED_BY_8_PATH
#undef ps_bank_references
#undef ps_bank_texture_counts
#undef ps_bank_textures
#undef ps_bank_forms
#undef ps_bank_program_counts
#undef ps_bank_programs
#undef ps_bank_tables
#undef ps_parent_jobjs
#undef ps_unused_state
#undef ps_particle_peak
#undef ps_particle_count
#undef ps_float_buffer

} // namespace hsd_particle

GC_DECOMP_EXPORT(ps_init_data_bank_locate, hsd_particle::psInitDataBankLocate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_init_data_bank, hsd_particle::psInitDataBank, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_init_particle, hsd_particle::psInitParticle, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_delete_pnt_jobjwith_particle, hsd_particle::psDeletePntJObjwithParticle, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_read_unaligned_float, hsd_particle::psReadUnalignedFloat, gc::abi::flag_none);
GC_DECOMP_EXPORT(ps_deflect_particle_velocity, hsd_particle::psDeflectParticleVelocity, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_read_count, hsd_particle::psReadCount, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_get_next_particle, hsd_particle::psGetNextParticle, gc::abi::flag_reads_only);
