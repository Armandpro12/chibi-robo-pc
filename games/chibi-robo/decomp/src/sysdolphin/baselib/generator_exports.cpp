// Clang companion of generator.c (HSD particle generators): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

// The floating-point mode the game runs with (FPSCR[NI] set).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace hsd_generator {

#include "generator.h"
#include "particle.h"
#include "psappsrt.h"

static_assert(sizeof(HSD_Generator) == 0x94 && offsetof(HSD_Generator, id) == 0x1C &&
                  offsetof(HSD_Generator, appsrt) == 0x54,
              "guest layout of a generator, read in the original code");
static_assert(offsetof(HSD_Generator, kind) == 4 && offsetof(HSD_Generator, rate) == 8 &&
                  offsetof(HSD_Generator, pending) == 0xC && offsetof(HSD_Generator, first_cleared_word) == 0x10 &&
                  offsetof(HSD_Generator, first_half_word) == 0x14 && offsetof(HSD_Generator, type) == 0x16 &&
                  offsetof(HSD_Generator, bank) == 0x18 && offsetof(HSD_Generator, link_no) == 0x19 &&
                  offsetof(HSD_Generator, texture_group) == 0x1A && offsetof(HSD_Generator, second_half_word) == 0x1E &&
                  offsetof(HSD_Generator, commands) == 0x20 && offsetof(HSD_Generator, position) == 0x24 &&
                  offsetof(HSD_Generator, velocity) == 0x30 && offsetof(HSD_Generator, first_number) == 0x3C &&
                  offsetof(HSD_Generator, second_number) == 0x40 && offsetof(HSD_Generator, fifth_number) == 0x44 &&
                  offsetof(HSD_Generator, third_number) == 0x48 && offsetof(HSD_Generator, fourth_number) == 0x4C &&
                  offsetof(HSD_Generator, second_cleared_word) == 0x50 &&
                  offsetof(HSD_Generator, third_cleared_word) == 0x58 && offsetof(HSD_Generator, shape) == 0x60,
              "field offsets of a generator read in psCreateGeneratorFromBank");
static_assert(offsetof(GeneratorBox, axes) == 0xC && offsetof(GeneratorBox, negative_sides) == 0x30 &&
                  offsetof(GeneratorDirection, azimuth) == 0xC && offsetof(GeneratorDirection, second_number) == 0x10,
              "field offsets of the shapes read in psCreateGeneratorFromBank");
static_assert(offsetof(HSD_GeneratorProgram, texture_group) == 2 &&
                  offsetof(HSD_GeneratorProgram, first_half_word) == 4 &&
                  offsetof(HSD_GeneratorProgram, second_half_word) == 6 && offsetof(HSD_GeneratorProgram, kind) == 8 &&
                  offsetof(HSD_GeneratorProgram, first_number) == 0xC &&
                  offsetof(HSD_GeneratorProgram, second_number) == 0x10 &&
                  offsetof(HSD_GeneratorProgram, velocity) == 0x14 &&
                  offsetof(HSD_GeneratorProgram, third_number) == 0x20 &&
                  offsetof(HSD_GeneratorProgram, fourth_number) == 0x24 &&
                  offsetof(HSD_GeneratorProgram, rate) == 0x28 &&
                  offsetof(HSD_GeneratorProgram, fifth_number) == 0x2C &&
                  offsetof(HSD_GeneratorProgram, shape_numbers) == 0x30 &&
                  offsetof(HSD_GeneratorProgram, commands) == 0x3C,
              "field offsets of the program of a generator read in the original code");
static_assert(offsetof(HSD_ParticleTextureGroup, flags) == 0x16 && offsetof(HSD_psAppSRT, cleared_word) == 4 &&
                  offsetof(HSD_psAppSRT, second_cleared_byte) == 0x72,
              "field offsets of a group of textures and of a transform read in the original code");

// The tables of the banks (particle.c), in the original's order.
struct GeneratorBankTables {
    BE(u8) tables_not_used_here[0x200];
    PTR(PTR(HSD_ParticleTextureGroup)) textures[PS_BANK_COUNT];
    BE(u8) table_not_used_here[0x100];
    BE(s32) program_counts[PS_BANK_COUNT];
    PTR(PTR(HSD_GeneratorProgram)) programs[PS_BANK_COUNT];
};
static_assert(sizeof(GeneratorBankTables) == 0x600, "the six tables of the banks");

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

constexpr gc::global<BE(u16), global_id::hsd_generator_ps_generator_last_id> ps_generator_last_id_global{};
#define ps_generator_last_id (*ps_generator_last_id_global)
constexpr gc::global<GeneratorBankTables, global_id::hsd_particle_ps_bank_tables> ps_bank_tables_global{};
#define ps_bank_textures (ps_bank_tables_global->textures)
#define ps_bank_program_counts (ps_bank_tables_global->program_counts)
#define ps_bank_programs (ps_bank_tables_global->programs)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_alloc> hsd_alloc{};
static PTR(void) HSD_Alloc(u32 size) { return gcsrc::call_guest<PTR(void)>(hsd_alloc.address(), size); }
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define GENERATOR_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
GENERATOR_GUEST(f64, atan2, global_id::msl_atan2)
GENERATOR_GUEST(f32, HSD_Randf, global_id::hsd_randf)
GENERATOR_GUEST(PTR(HSD_psAppSRT), psAddGeneratorAppSRT_begin, global_id::ps_add_generator_app_srt_begin)
#undef GENERATOR_GUEST

// Constants of the C library.
#define GENERATOR_NAN ::std::bit_cast<f32>(u32{0x7FFFFFFF})
#define GENERATOR_FLT_MIN 1.1754943508222875e-38f
#define GENERATOR_FLT_EPSILON 1.1920928955078125e-07f

// The word of a float, the two words of the unit that hold an address, and the addresses the source stores.
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define GENERATOR_PLACE(word) ::gc::ptr_from_guest_address<PTR(HSD_Generator)>(::gc::load(word))
#define CALL_WITH_GENERATOR(word, generator) ::gc::abi::call_address<void>(::gc::load(word), (generator))
#define ADDRESS_OF_GENERATOR(generator) ::gc::guest_address(generator)
#define PROGRAM_COMMANDS(program) GC_ADDRESS_OF((program)->commands[0])

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

#include "generator.c"

#undef PROGRAM
#undef GENERATOR_NAN
#undef GENERATOR_FLT_MIN
#undef GENERATOR_FLT_EPSILON
#undef FLOAT_WORD
#undef GENERATOR_PLACE
#undef CALL_WITH_GENERATOR
#undef ADDRESS_OF_GENERATOR
#undef PROGRAM_COMMANDS
#undef ps_generator_last_id
#undef ps_bank_textures
#undef ps_bank_program_counts
#undef ps_bank_programs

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
GC_DECOMP_EXPORT(ps_create_generator_from_bank, hsd_generator::psCreateGeneratorFromBank, gc::abi::flag_path_marked);
