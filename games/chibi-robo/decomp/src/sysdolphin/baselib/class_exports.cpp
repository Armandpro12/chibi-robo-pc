// Clang companion of class.c (HSD class system): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles class.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as dobj_exports.cpp). Never compiled by the original compiler.
//
// The functions of class.c call each other where the original does (GC_CALL: through the gateway, as the oracle
// expects) and plainly where the original inlines the callee (hsdFreeMemPiece in _hsdClassDestroy, hsdInitClassInfo
// in _hsdClassInfoInit).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_class {

#include "class.h"

static_assert(sizeof(HSD_ClassInfoHead) == 0x28 && sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_Class) == 4,
              "guest layout of the class record (sizes given to hsdInitClassInfo, header size of the copied functions)");
static_assert(offsetof(HSD_ClassInfoHead, flags) == 4 && offsetof(HSD_ClassInfoHead, library_name) == 8 &&
                  offsetof(HSD_ClassInfoHead, class_name) == 0xC && offsetof(HSD_ClassInfoHead, obj_size) == 0x10 &&
                  offsetof(HSD_ClassInfoHead, info_size) == 0x12 && offsetof(HSD_ClassInfoHead, parent) == 0x14 &&
                  offsetof(HSD_ClassInfoHead, next) == 0x18 && offsetof(HSD_ClassInfoHead, child) == 0x1C &&
                  offsetof(HSD_ClassInfoHead, nb_exist) == 0x20 && offsetof(HSD_ClassInfoHead, nb_peak) == 0x24,
              "field offsets of the class header written by hsdInitClassInfo");
static_assert(offsetof(HSD_ClassInfo, alloc) == 0x28 && offsetof(HSD_ClassInfo, init) == 0x2C &&
                  offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_ClassInfo, amnesia) == 0x38,
              "offsets of the class functions stored by _hsdClassInfoInit and called by hsdNew");
static_assert(sizeof(HSD_MemoryEntry) == 0x14 && offsetof(HSD_MemoryEntry, nb_alloc) == 4 &&
                  offsetof(HSD_MemoryEntry, nb_free) == 8 && offsetof(HSD_MemoryEntry, free_list) == 0xC &&
                  offsetof(HSD_MemoryEntry, next) == 0x10 && sizeof(PTR(HSD_MemoryEntry)) == 4,
              "guest layout of a size class of the allocator (0x14 bytes allocated by GetMemoryEntry)");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ClassInfo, global_id::hsd_class_info> hsd_class_info_global{};
constexpr gc::global<PTR(PTR(HSD_MemoryEntry)), global_id::hsd_class_memory_list> memory_list_global{};
constexpr gc::global<BE(s32), global_id::hsd_class_nb_memory_list> nb_memory_list_global{};
constexpr gc::global<PTR(HSD_Hash), global_id::hsd_class_info_hash> class_info_hash_global{};
#define hsdClass (*hsd_class_info_global)
#define memory_list (*memory_list_global)
#define nb_memory_list (*nb_memory_list_global)
#define class_info_hash (*class_info_hash_global)

// Texts the unit passes to the assertion function and to hsdInitClassInfo (GC_TEXT names of class.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<8, global_id::hsd_class_assert_file> class_file{};
constexpr text<0x38, global_id::hsd_class_assert_obj_size> assert_obj_size{};
constexpr text<0x3A, global_id::hsd_class_assert_info_size> assert_info_size{};
constexpr text<9, global_id::hsd_class_assert_idx> assert_idx{};
constexpr text<0x18, global_id::hsd_class_library_name> library_name_text{};
constexpr text<0xA, global_id::hsd_class_class_name> class_name_text{};
// hsdInitClassInfo (decompiled here) takes the two names as pointers to guest text.
#define class_library_name GC_PTR_CAST(char, GC_ADDRESS_OF(*library_name_text))
#define class_class_name GC_PTR_CAST(char, GC_ADDRESS_OF(*class_name_text))

// hsdClass's functions, stored by _hsdClassInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::hsd_class_alloc_function> class_alloc_function{};
constexpr gc::guest_function<global_id::hsd_class_init_function> class_init_function{};
constexpr gc::guest_function<global_id::hsd_class_release_function> class_release_function{};
constexpr gc::guest_function<global_id::hsd_class_destroy_function> class_destroy_function{};
constexpr gc::guest_function<global_id::hsd_class_amnesia_function> class_amnesia_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
constexpr gc::guest_function<global_id::hsd_mem_alloc> hsd_mem_alloc{};
constexpr gc::guest_function<global_id::hsd_hash_search> hsd_hash_search{};
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
// The sizes the source computes with sizeof are 64-bit here; the original passes a word.
static PTR(void) HSD_MemAlloc(u32 size, s32 alignment, s32 heap) {
    return gcsrc::call_guest<PTR(void)>(hsd_mem_alloc.address(), size, alignment, heap);
}
static PTR(void) HSD_HashSearch(PTR(HSD_Hash) hash, PTR(void) key, PTR(BE(s32)) found) {
    return gcsrc::call_guest<PTR(void)>(hsd_hash_search.address(), hash, key, found);
}
template <class D, class S> static void memcpy(D destination, S source, u32 size) {
    gcsrc::call_guest<void>(msl_memcpy.address(), destination, source, size);
}
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}
// Assertions stop the game.
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "class.c"

#undef hsdClass
#undef memory_list
#undef nb_memory_list
#undef class_info_hash
#undef class_library_name
#undef class_class_name

} // namespace hsd_class

GC_DECOMP_EXPORT(hsd_init_class_info, hsd_class::hsdInitClassInfo, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(get_memory_entry, hsd_class::GetMemoryEntry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_alloc_mem_piece, hsd_class::hsdAllocMemPiece, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_free_mem_piece, hsd_class::hsdFreeMemPiece, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_class_alloc, hsd_class::_hsdClassAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_class_init, hsd_class::_hsdClassInit, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_class_release, hsd_class::_hsdClassRelease, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_class_destroy, hsd_class::_hsdClassDestroy, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_class_amnesia, hsd_class::_hsdClassAmnesia, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_class_info_init, hsd_class::_hsdClassInfoInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_new, hsd_class::hsdNew, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_is_descendant_of, hsd_class::hsdIsDescendantOf, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_search_class_info, hsd_class::hsdSearchClassInfo, gc::abi::flag_path_marked);
