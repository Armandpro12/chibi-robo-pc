/* HSD object allocator (sysdolphin, objalloc.c): types of the unit, shared by objalloc.c, its clang companion
 * objalloc_exports.cpp and the units that own a pool.
 *
 * HSD_ObjAllocData is the name cbr_decomp's objalloc.h gives this record (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0; doldecomp/melee's sysdolphin has it too, names only, project rules).
 * The other names are this project's, from what the code does with each field [hypothesis]. Layouts read in this game's
 * code (both versions): offsets checked by static asserts in objalloc_exports.cpp. aobj.h describes the same record by
 * its size only: a unit includes one or the other. */
#ifndef HSD_OBJALLOC_H
#define HSD_OBJALLOC_H

#include "decomp/gcsrc.h"

/* An object of a pool while it is free: its first word links it to the next free object. */
typedef struct HSD_ObjFreeBlock {
    PTR(struct HSD_ObjFreeBlock) next;
} HSD_ObjFreeBlock;

/* A pool of objects of one size (0x2C bytes). Its two flags are the first two bit-fields of the record; read them with
 * OBJ_ALLOC_LIMITED_BY_COUNT and OBJ_ALLOC_LIMITED_BY_HEAP. */
typedef struct HSD_ObjAllocData {
#if GC_ORIGINAL_COMPILER
    u32 limited_by_count : 1; /* never more than count_limit objects handed out */
    u32 limited_by_heap : 1;  /* the pool stops growing when the heap is nearly full (heap_reserve) */
#else
    gc::bitword<u8> limits; /* the byte the original reads */
    BE(u8) padding[3];
#endif
    PTR(HSD_ObjFreeBlock) free_head; /* first free object: the last one given back */
    BE(u32) used_count;              /* objects handed out */
    BE(u32) free_count;              /* objects in the free list */
    BE(u32) used_peak;               /* most objects handed out at once */
    BE(u32) count_limit;             /* with limited_by_count: most objects handed out */
    BE(u32) heap_reserve;            /* with limited_by_heap: bytes left in the heap under which it is nearly full */
    BE(u32) heap_count_limit;        /* most objects handed out while it is nearly full, else OBJ_ALLOC_NO_LIMIT */
    BE(u32) block_size;              /* size of one object, rounded up to the alignment */
    BE(u32) alignment;
    PTR(struct HSD_ObjAllocData) next; /* next pool of the list of all the pools */
} HSD_ObjAllocData;

#define OBJ_ALLOC_NO_LIMIT 0xFFFFFFFF

#if GC_ORIGINAL_COMPILER
#define OBJ_ALLOC_LIMITED_BY_COUNT(data) ((data)->limited_by_count)
#define OBJ_ALLOC_LIMITED_BY_HEAP(data) ((data)->limited_by_heap)
#else
#define OBJ_ALLOC_LIMITED_BY_COUNT(data) ((data)->limits.get(gc::bits<u8, 0, 1>{}))
#define OBJ_ALLOC_LIMITED_BY_HEAP(data) ((data)->limits.get(gc::bits<u8, 1, 1>{}))
#endif

/* The heap the pools take their memory from, when the game sets one: used from its start to its end, never given
 * back. */
typedef struct HSD_ObjHeap {
    PTR(BE(u8)) start;   /* null: no such heap, the pools use the memory callbacks (memory.c) */
    PTR(BE(u8)) current; /* first byte not used yet */
    BE(u32) size;
    BE(u32) remain; /* bytes left after `current` */
} HSD_ObjHeap;

/* Function of the unit called with GC_CALL. */
u32 HSD_ObjAllocAddFree(PTR(HSD_ObjAllocData) data, u32 num);

#endif /* HSD_OBJALLOC_H */
