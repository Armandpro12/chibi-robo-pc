// Clang companion of pslist.c (HSD particle lists): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_pslist {

#include "pslist.h"

static_assert(sizeof(HSD_Particle) == 0x9C && sizeof(ParticleBuckets) == 0x80 && offsetof(HSD_Particle, kind) == 0x4 &&
                  offsetof(HSD_Particle, link_no) == 0x1D,
              "size given to HSD_Alloc, size of the local given to memset, offsets read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<PTR(HSD_Particle), PS_NUM_LINK>, global_id::ps_particle_lists>
    ps_particle_lists_global{};
#define ps_particle_lists (*ps_particle_lists_global)
constexpr gc::global<gc::array<BE(u32), PS_NUM_LINK>, global_id::ps_particle_list_used> ps_list_dirty_global{};
#define ps_list_dirty (*ps_list_dirty_global)
constexpr gc::global<BE(u16), global_id::ps_particles_in_use> ps_particle_count_global{};
#define ps_particle_count (*ps_particle_count_global)
constexpr gc::global<PTR(HSD_Particle), global_id::ps_free_particles> ps_particle_free_global{};
#define ps_particle_free (*ps_particle_free_global)
constexpr gc::global<gc::array<PTR(HSD_Particle), PS_NUM_LINK>, global_id::ps_list_second_group>
    ps_list_second_group_global{};
#define ps_list_second_group (*ps_list_second_group_global)
constexpr gc::global<BE(u16), global_id::ps_particles_peak> ps_particle_peak_global{};
#define ps_particle_peak (*ps_particle_peak_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::hsd_pslist_file_pslist_c> pslist_file_pslist_c{};
constexpr text<0x21, global_id::hsd_pslist_activeparticle_pp_linkno_pp> pslist_activeparticle_pp_linkno_pp{};
constexpr text<0x24, global_id::hsd_pslist_linkno_0_linkno_ps_num_link> pslist_linkno_0_linkno_ps_num_link{};

// Texts the original reaches as another text + an offset only (no row of their own in globals.tsv).
#define pslist_parent_next_pp                                                                                          \
    (gc::ptr_from_guest_address<BE(u8)>(gc::guest_address(pslist_file_pslist_c.address()) + 0x30))

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define PSLIST_GUEST(result, name, id)                                                                                 \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
PSLIST_GUEST(PTR(void), HSD_Alloc, global_id::hsd_alloc)
#undef PSLIST_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The bdnz of a loop of a constant count the original unrolled without another branch.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 0; turn < turns; turn++)
        GC_TAKEN(turn + 1 < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)
// The bdnz at the end of the turn `i` of a loop up to `count`, unrolled by 4.
#define UNROLLED_TURN_PATH(i, count) ((void)((i) % 4 == 3 && GC_TAKEN((i) + 1 < (count))))

#include "pslist.c"

#undef UNROLLED_LOOP_PATH
#undef UNROLLED_TURN_PATH
#undef ps_list_second_group
#undef ps_particle_peak
#undef ps_particle_lists
#undef ps_list_dirty
#undef ps_particle_count
#undef ps_particle_free

} // namespace hsd_pslist

GC_DECOMP_EXPORT(ps_link_init, hsd_pslist::_psLinkInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_list_delete, hsd_pslist::_psListDelete, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_list_get_first, hsd_pslist::_psListGetFirst, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_list_sort_by_kind, hsd_pslist::_psListSortByKind, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ps_alloc_particle, hsd_pslist::psAllocParticle, gc::abi::flag_path_marked);
