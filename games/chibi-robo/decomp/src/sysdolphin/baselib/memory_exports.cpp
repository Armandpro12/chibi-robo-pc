// Clang companion of memory.c (HSD memory): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_memory {

#include "memory.h"

static_assert(sizeof(HSD_MemCallbacks) == 0x14, "size of the record, checked by _HSD_MemSetCallbacks");
static_assert(offsetof(HSD_MemCallbacks, alloc) == 0 && offsetof(HSD_MemCallbacks, free) == 4 &&
                  offsetof(HSD_MemCallbacks, get_remain) == 0xC,
              "offsets of the memory functions called by the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_MemCallbacks, global_id::hsd_memory_memory_callbacks> memory_callbacks_global{};
#define memory_callbacks (*memory_callbacks_global)

// Texts the unit passes to the assertion function (GC_TEXT names of memory.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::hsd_memory_file_memory_c> memory_file_memory_c{};
constexpr text<0x19, global_id::hsd_memory_size_sizeof_mem_cb> memory_size_sizeof_mem_cb{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "memory.c"

#undef memory_callbacks

} // namespace hsd_memory

GC_DECOMP_EXPORT(hsd_mem_set_callbacks, hsd_memory::_HSD_MemSetCallbacks, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mem_alloc, hsd_memory::_HSD_MemAlloc, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mem_get_remain, hsd_memory::_HSD_MemGetRemain, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_free, hsd_memory::HSD_Free, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_alloc, hsd_memory::HSD_Alloc, gc::abi::flag_none);
