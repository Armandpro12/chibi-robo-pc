/* HSD object allocator (sysdolphin/baselib/objalloc.c): pools of objects of one size, each with the list of its free
 * objects. A pool grows when it is empty, from a heap of its own if the game sets one, else through the memory
 * callbacks, and may be limited by a number of objects or by what is left in the heap.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * objalloc_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (heap record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols
 * (CC0 1.0: HSD_ObjSetHeap, HSD_ObjAllocInit), cbr_decomp (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); all of them are
 * [hypothesis]: from the order and size of the functions, and HSD_ObjGetHeapRemain and _HSD_MemGetRemain from their
 * effect only. The code was written from the disassembly of both versions (identical in US and PAL, the addresses
 * aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "objalloc.h"

#if GC_ORIGINAL_COMPILER
/* The heap of the pools (none until HSD_ObjSetHeap). */
HSD_ObjHeap obj_heap = { NULL, NULL, 0xFFFFFFFF, 0xFFFFFFFF };

/* Zero-initialised data of the unit: the list of all the pools, the last one set up first. */
extern HSD_ObjAllocData* alloc_data_list;

/* Functions of other units and libraries this unit calls. */
void* _HSD_MemAlloc(u32 size, u32 alignment, s32 heap);
u32 _HSD_MemGetRemain(void);
s32 HSD_GetNbBits(u32 value);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);

/* `pointer` rounded up to a multiple of `alignment`, a power of two. */
#define ALIGN_POINTER(pointer, alignment) ((u8*)(((u32)(pointer) + ((alignment) - 1)) & ~((alignment) - 1)))
/* Marks the branches of the loop that chains the new objects, which the original unrolls by 8 (clang companion). */
#define CHAIN_BLOCKS_PATH(links) ((void)0)
#endif

/* An assertion of this unit at `line` (the original's line), with the text of its condition. */
#define OBJALLOC_ASSERT(line, condition, text)                                                                         \
    if (GC_FALLS_THROUGH(!(condition)))                                                                                \
    __assert(GC_TEXT(objalloc_file_objalloc_c, "objalloc.c"), line, text)

/* Third argument of _HSD_MemAlloc for the pools [hypothesis on the meaning: always this value, as in class.c]. */
#define OBJ_ALLOC_HEAP 1

/* The object number `index` of a run of objects of the pool `data` that starts at `block`. */
#define BLOCK_AT(data, block, index) GC_PTR_CAST(HSD_ObjFreeBlock, (block) + (data)->block_size * (index))

/* Gives the pools a heap of their own: `size` bytes at `start`, all free. */
void HSD_ObjSetHeap(u32 size, PTR(void) start)
{
    obj_heap.start = obj_heap.current = GC_PTR_CAST(BE(u8), start);
    obj_heap.size = obj_heap.remain = size;
}

/* Bytes left for the pools: in their own heap, else in the memory callbacks' heap. */
u32 HSD_ObjGetHeapRemain(void)
{
    if (GC_FALLS_THROUGH(obj_heap.start != NULL))
        return obj_heap.remain;
    return _HSD_MemGetRemain();
}

/* NonMatching (CodeWarrior): the original keeps the values of the unrolled loop in other registers. */
/* Adds `num` free objects to the pool: a new run of memory, its objects chained in order, put before the free ones.
 * When the pools' own heap has no room for them all, adds as many as it holds. Returns the number added, 0 when memory
 * runs out. */
u32 HSD_ObjAllocAddFree(PTR(HSD_ObjAllocData) data, u32 num)
{
    PTR(BE(u8)) block_end;
    PTR(BE(u8)) heap_end;
    u32 size;
    u32 i;
    PTR(BE(u8)) block;
    u32 excess;
    u32 available;
    PTR(HSD_ObjFreeBlock) entry;

    OBJALLOC_ASSERT(238, data != NULL, GC_TEXT(objalloc_data, "data"));

    size = data->block_size * num;
    if (GC_FALLS_THROUGH(obj_heap.start != NULL)) {
        heap_end = obj_heap.start + obj_heap.size;
        block = ALIGN_POINTER(obj_heap.current, data->alignment);
        if (GC_FALLS_THROUGH(block > heap_end))
            return 0;
        available = heap_end - block;
        if (GC_FALLS_THROUGH(available < size)) {
            excess = available % data->block_size;
            size = available - excess;
        }
        num = size / data->block_size;
        if (GC_FALLS_THROUGH(num == 0))
            return 0;
        block_end = block + size;
        obj_heap.current = block_end;
        obj_heap.remain = heap_end - block_end;
    } else {
        block = GC_PTR_CAST(BE(u8), _HSD_MemAlloc(size, data->alignment, OBJ_ALLOC_HEAP));
        if (GC_FALLS_THROUGH(block == NULL))
            return 0;
    }

    CHAIN_BLOCKS_PATH(num - 1);
    for (i = 0; i < num - 1; i++) {
        entry = BLOCK_AT(data, block, i);
        entry->next = BLOCK_AT(data, block, i + 1);
    }
    entry = BLOCK_AT(data, block, i);
    entry->next = data->free_head;
    data->free_head = GC_PTR_CAST(HSD_ObjFreeBlock, block);
    data->free_count += num;
    return num;
}

/* An object of the pool: the first free one, after adding one when there is none. Null when a limit of the pool is
 * reached or when memory runs out. A pool limited by the heap may hold no more objects than it has when the heap gets
 * nearly full, until memory is given back. */
PTR(void) HSD_ObjAlloc(PTR(HSD_ObjAllocData) data)
{
    PTR(HSD_ObjFreeBlock) object;

    if (GC_FALLS_THROUGH(OBJ_ALLOC_LIMITED_BY_COUNT(data)) && GC_FALLS_THROUGH(data->used_count >= data->count_limit))
        return NULL;

    if (GC_FALLS_THROUGH(OBJ_ALLOC_LIMITED_BY_HEAP(data))) {
        if (GC_FALLS_THROUGH(data->heap_count_limit == OBJ_ALLOC_NO_LIMIT)) {
            if (GC_FALLS_THROUGH(HSD_ObjGetHeapRemain() <= data->heap_reserve))
                data->heap_count_limit = data->used_count + data->free_count;
        } else {
            if (GC_FALLS_THROUGH(HSD_ObjGetHeapRemain() > data->heap_reserve))
                data->heap_count_limit = OBJ_ALLOC_NO_LIMIT;
        }
        if (GC_FALLS_THROUGH(data->used_count >= data->heap_count_limit))
            return NULL;
    }

    if (GC_FALLS_THROUGH(data->free_count == 0)) {
        GC_CALL(HSD_ObjAllocAddFree)(data, 1);
        if (GC_FALLS_THROUGH(data->free_count == 0))
            return NULL;
    }

    object = data->free_head;
    data->free_head = object->next;
    data->used_count += 1;
    data->free_count -= 1;
    if (GC_FALLS_THROUGH(data->used_count > data->used_peak))
        data->used_peak = data->used_count;
    return object;
}

/* Gives an object back to its pool: it becomes the first free one. */
void HSD_ObjFree(PTR(HSD_ObjAllocData) data, PTR(void) object)
{
    PTR(HSD_ObjFreeBlock) block = GC_PTR_CAST(HSD_ObjFreeBlock, object);

    block->next = data->free_head;
    data->free_head = block;
    data->free_count += 1;
    data->used_count -= 1;
}

/* Sets up an empty pool, without limits, for objects of `size` bytes aligned on `alignment` (a power of two, at most
 * 32), and puts it first in the list of the pools (taken out of it before, if it was there). */
void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment)
{
    PTR(PTR(HSD_ObjAllocData)) link;
    PTR(HSD_ObjAllocData) entry;

    OBJALLOC_ASSERT(386, data != NULL, GC_TEXT(objalloc_data, "data"));

    if (GC_FALLS_THROUGH(data != NULL)) {
        link = GC_ADDRESS_OF(alloc_data_list);
        while (GC_TAKEN((entry = *link) != NULL)) { /* tested at the bottom only */
            if (GC_FALLS_THROUGH(entry == data))
                *link = entry->next;
            else
                link = GC_ADDRESS_OF(entry->next);
        }
    } else {
        alloc_data_list = NULL;
    }

    memset(data, 0, sizeof(HSD_ObjAllocData));
    data->count_limit = OBJ_ALLOC_NO_LIMIT;
    data->heap_reserve = 0;
    data->heap_count_limit = OBJ_ALLOC_NO_LIMIT;
    OBJALLOC_ASSERT(397, alignment <= 32, GC_TEXT(objalloc_align_32, "align <= 32"));
    OBJALLOC_ASSERT(398, HSD_GetNbBits(alignment) == 1,
                    GC_TEXT(objalloc_hsd_getnbbits_align_1, "HSD_GetNbBits(align) == 1"));
    data->alignment = alignment;
    data->block_size = (size + (data->alignment - 1)) & ~(data->alignment - 1);
    data->next = alloc_data_list;
    alloc_data_list = data;
}
