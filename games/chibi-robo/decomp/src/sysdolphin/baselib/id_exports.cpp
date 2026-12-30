// Clang companion of id.c (HSD identifier table): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_id {

#include "id.h"

static_assert(sizeof(IDEntry) == 0xC && sizeof(HSD_IDTable) == 0x194 && offsetof(IDEntry, id) == 0x4 &&
                  offsetof(IDEntry, data) == 0x8,
              "guest layout of an entry and of a table, read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_id_id_alloc_data> id_alloc_data_global{};
#define id_alloc_data (*id_alloc_data_global)
constexpr gc::global<HSD_IDTable, global_id::hsd_id_default_table> id_default_table_global{};
#define id_default_table (*id_default_table_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x5, global_id::hsd_id_file_id_c> id_file_id_c{};
constexpr text<0x6, global_id::hsd_id_entry> id_entry{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define ID_GUEST(result, name, id)                                                                                     \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
ID_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
ID_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef ID_GUEST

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

constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}

#include "id.c"

#undef id_alloc_data
#undef id_default_table

} // namespace hsd_id

GC_DECOMP_EXPORT(hsd_id_init_alloc_data, hsd_id::HSD_IDInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_id_setup, hsd_id::HSD_IDSetup, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_id_insert_to_table, hsd_id::HSD_IDInsertToTable, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_id_remove_by_id_from_table, hsd_id::HSD_IDRemoveByIDFromTable, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_id_get_data_from_table, hsd_id::HSD_IDGetDataFromTable, gc::abi::flag_path_marked);
