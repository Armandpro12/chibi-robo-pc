// Clang companion of objalloc.c (HSD object allocator): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_objalloc {

#include "objalloc.h"

static_assert(sizeof(HSD_ObjAllocData) == 0x2C && sizeof(HSD_ObjHeap) == 0x10 && sizeof(HSD_ObjFreeBlock) == 4,
              "guest layout of a pool (size given to memset) and of the pools' heap");
static_assert(offsetof(HSD_ObjAllocData, limits) == 0 && offsetof(HSD_ObjAllocData, free_head) == 4 &&
                  offsetof(HSD_ObjAllocData, used_count) == 8 && offsetof(HSD_ObjAllocData, free_count) == 0xC &&
                  offsetof(HSD_ObjAllocData, used_peak) == 0x10 && offsetof(HSD_ObjAllocData, count_limit) == 0x14 &&
                  offsetof(HSD_ObjAllocData, heap_reserve) == 0x18 &&
                  offsetof(HSD_ObjAllocData, heap_count_limit) == 0x1C &&
                  offsetof(HSD_ObjAllocData, block_size) == 0x20 && offsetof(HSD_ObjAllocData, alignment) == 0x24 &&
                  offsetof(HSD_ObjAllocData, next) == 0x28,
              "field offsets of HSD_ObjAllocData read in the original code");
static_assert(offsetof(HSD_ObjHeap, current) == 4 && offsetof(HSD_ObjHeap, size) == 8 &&
                  offsetof(HSD_ObjHeap, remain) == 0xC,
              "field offsets of the pools' heap read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjHeap, global_id::hsd_objalloc_obj_heap> obj_heap_global{};
constexpr gc::global<PTR(HSD_ObjAllocData), global_id::hsd_objalloc_alloc_data_list> alloc_data_list_global{};
#define obj_heap (*obj_heap_global)
#define alloc_data_list (*alloc_data_list_global)

// Texts the unit passes to the assertion function (GC_TEXT names of objalloc.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xb, global_id::hsd_objalloc_file_objalloc_c> objalloc_file_objalloc_c{};
constexpr text<0xc, global_id::hsd_objalloc_align_32> objalloc_align_32{};
constexpr text<0x1a, global_id::hsd_objalloc_hsd_getnbbits_align_1> objalloc_hsd_getnbbits_align_1{};
constexpr text<0x5, global_id::hsd_objalloc_data> objalloc_data{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define OBJALLOC_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
OBJALLOC_GUEST(s32, HSD_GetNbBits, global_id::hsd_get_nb_bits)
OBJALLOC_GUEST(PTR(void), _HSD_MemAlloc, global_id::hsd_mem_alloc)
OBJALLOC_GUEST(u32, _HSD_MemGetRemain, global_id::hsd_mem_get_remain)
#undef OBJALLOC_GUEST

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

// `pointer` rounded up to a multiple of `alignment`, a power of two.
static PTR(BE(u8)) ALIGN_POINTER(PTR(BE(u8)) pointer, u32 alignment) {
    return gc::ptr_from_guest_address<BE(u8)>((gc::guest_address(pointer) + (alignment - 1)) & ~(alignment - 1));
}

// The branches of the loop that chains the new objects of HSD_ObjAllocAddFree, unrolled by 8 in the original: no link
// to write, at most 8, then (more than 8) the turns of 8 (all but the last 1 to 8 links), then the remaining links one
// by one.
static void chain_blocks_path(u32 links) {
    if (!GC_FALLS_THROUGH(links > 0))
        return;
    u32 written = 0;
    if (!GC_TAKEN(links <= 8) && GC_FALLS_THROUGH(links - 8 > 0)) {
        for (; written < links - 8; written += 8)
            GC_TAKEN(written + 8 < links - 8);
    }
    if (GC_FALLS_THROUGH(written < links)) {
        for (; written < links; written++)
            GC_TAKEN(written + 1 < links);
    }
}
#define CHAIN_BLOCKS_PATH(links) chain_blocks_path(links)

#include "objalloc.c"

#undef CHAIN_BLOCKS_PATH
#undef obj_heap
#undef alloc_data_list

} // namespace hsd_objalloc

GC_DECOMP_EXPORT(hsd_obj_set_heap, hsd_objalloc::HSD_ObjSetHeap, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_obj_get_heap_remain, hsd_objalloc::HSD_ObjGetHeapRemain, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_obj_alloc_add_free, hsd_objalloc::HSD_ObjAllocAddFree, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_obj_alloc, hsd_objalloc::HSD_ObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_obj_alloc_free, hsd_objalloc::HSD_ObjFree, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_obj_alloc_init, hsd_objalloc::HSD_ObjAllocInit, gc::abi::flag_path_marked);
