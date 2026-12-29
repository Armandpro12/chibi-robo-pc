// Clang companion of cheap.cpp (the game's memory heap): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cheap {

#include "cheap.h"

static_assert(sizeof(HeapBlock) == 0x90 && offsetof(HeapBlock, start) == 4 && offsetof(HeapBlock, size) == 8 &&
                  offsetof(HeapBlock, name) == 0xC && offsetof(HeapBlock, kept_whole) == 0x8C,
              "guest layout of HeapBlock");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<HeapBlock, HEAP_BLOCK_COUNT>, global_id::cheap_heap_blocks> heap_blocks_global{};
constexpr gc::global<PTR(char), global_id::cheap_heap_top> heap_top_global{};
constexpr gc::global<PTR(char), global_id::cheap_heap_bottom> heap_bottom_global{};
constexpr gc::global<BE(s32), global_id::cheap_heap_block_count> heap_block_count_global{};
#define heap_blocks (*heap_blocks_global)
#define heap_top (*heap_top_global)
#define heap_bottom (*heap_bottom_global)
#define heap_block_count (*heap_block_count_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x3c, global_id::cheap_mm_alloc_alloc_size_must_be_32byte> cheap_mm_alloc_alloc_size_must_be_32byte{};
constexpr text<0x7, global_id::cheap_subd> cheap_subd{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CHEAP_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CHEAP_GUEST(void, OSReport, global_id::os_report)
CHEAP_GUEST(PTR(void), OSGetArenaHi, global_id::os_get_arena_hi)
CHEAP_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
CHEAP_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
CHEAP_GUEST(void, HeapReport, global_id::heap_report)
CHEAP_GUEST(s32, HSD_ObjGetHeapRemain, global_id::hsd_obj_get_heap_remain)
#undef CHEAP_GUEST

// The destination is always the name of a block: its address, not a copy of the array.
constexpr gc::guest_function<global_id::msl_strcpy> strcpy_function{};
template <class S> static void strcpy(BE(char) (&destination)[0x80], S source) {
    gcsrc::call_guest<void>(strcpy_function.address(), &destination[0], source);
}

// A loop on `count` entries: tested once before its first turn (branch taken when there is none), then bdnz.
static bool counted_loop(s32 i, s32 count) {
    return i == 0 ? !gc::path::taken(count <= 0) : gc::path::taken(i < count);
}
#define COUNTED_LOOP(i, count) counted_loop((i), (count))
// The bdnz at the end of the turn `i` of a loop on the whole table, unrolled by `turns`.
#define UNROLLED_TURN_PATH(i, turns)                                                                                   \
    ((void)((i) % (turns) == (turns) - 1 && gc::path::taken((i) + 1 < HEAP_BLOCK_COUNT)))

#include "cheap.cpp"

#undef UNROLLED_TURN_PATH
#undef COUNTED_LOOP
#undef heap_blocks
#undef heap_top
#undef heap_bottom
#undef heap_block_count

} // namespace game_cheap

GC_DECOMP_EXPORT(heap_set_block_name, game_cheap::HeapSetBlockName, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(heap_get_block_name, game_cheap::HeapGetBlockName, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(heap_merge_free_blocks, game_cheap::HeapMergeFreeBlocks, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(heap_free_block, game_cheap::HeapFreeBlock, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(heap_alloc_named, game_cheap::HeapAllocNamed, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(heap_init, game_cheap::HeapInit, gc::abi::flag_path_marked);
