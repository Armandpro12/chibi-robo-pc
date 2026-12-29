// Clang companion of list.c (HSD lists): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_list {

#include "list.h"

static_assert(sizeof(HSD_SList) == 8 && offsetof(HSD_SList, next) == 0, "guest layout of a list cell");
static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of the pool of list cells");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_list_slist_alloc_data> slist_alloc_data_global{};
#define slist_alloc_data (*slist_alloc_data_global)

// Texts the unit passes to the assertion function (GC_TEXT names of list.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x7, global_id::hsd_list_file_list_c> list_file_list_c{};
constexpr text<0x5, global_id::hsd_list_prev> list_prev{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define LIST_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
LIST_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef LIST_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "list.c"

#undef slist_alloc_data

} // namespace hsd_list

GC_DECOMP_EXPORT(hsd_slist_prepend_list, hsd_list::HSD_SListPrependList, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_slist_remove, hsd_list::HSD_SListRemove, gc::abi::flag_path_marked);
