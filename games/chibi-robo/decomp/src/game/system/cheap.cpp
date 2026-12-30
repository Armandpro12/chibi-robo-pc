// The game's memory heap (game/system/cheap.cpp): blocks taken downwards from the end of the arena, in multiples of 32
// bytes, each with the name of its owner; a table of 1024 blocks says where they are.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through cheap_exports.cpp. Names say
// what the functions do [hypothesis]; the original's text calls the allocation "mm::Alloc". SDK functions: the SDK's
// names; HSD_ObjGetHeapRemain: see sysdolphin/baselib/objalloc.c. Function order: the original's. Written from the
// disassembly of both versions.
#include "decomp/gcsrc.h"
#include "cheap.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void HeapSetBlockName(void* block, const char* name);
char* HeapGetBlockName(void* block);
void HeapMergeFreeBlocks(s32 report);
void HeapFreeBlock(void* block, s32 mode);
void* HeapAllocNamed(u32 size, const char* name);
void HeapInit();

void HeapReport();
s32 HSD_ObjGetHeapRemain();
void OSReport(const char* format, ...);
void* OSGetArenaHi();
s32 OSDisableInterrupts();
s32 OSRestoreInterrupts(s32 level);
char* strcpy(char* destination, const char* source);

extern HeapBlock heap_blocks[HEAP_BLOCK_COUNT];
extern char* heap_top;         // where the heap ends: the end of the arena when it started
extern char* heap_bottom;      // the lowest address in the heap
extern s32 heap_block_count; // the table's entries from this one on are not in use
}

// The condition of a loop on `count` entries, which the original tests once before the loop, then counts down; and the
// branch of a loop on the whole table the original compiler unrolled by `turns` (both marked by the companion).
#define COUNTED_LOOP(i, count) ((i) < (count))
#define UNROLLED_TURN_PATH(i, turns) ((void)0)
#endif

// What both searches for a block of an owner look for.
#define BLOCK_IS_AT(i, wanted) \
    (GC_FALLS_THROUGH(heap_blocks[i].address != NULL) && GC_FALLS_THROUGH(heap_blocks[i].address == (wanted)))

// Gives another name to a block.
void HeapSetBlockName(PTR(void) block, PTR(const char) name)
{
    s32 level = OSDisableInterrupts();
    s32 i;

    for (i = 0; COUNTED_LOOP(i, heap_block_count); i++) {
        if (BLOCK_IS_AT(i, block)) {
            strcpy(heap_blocks[i].name, name);
            OSRestoreInterrupts(level);
            return;
        }
    }
    OSRestoreInterrupts(level);
}

// The name of a block, null if the heap does not have it.
PTR(BE(char)) HeapGetBlockName(PTR(void) block)
{
    s32 level = OSDisableInterrupts();
    s32 i;

    for (i = 0; COUNTED_LOOP(i, heap_block_count); i++) {
        if (BLOCK_IS_AT(i, block)) {
            OSRestoreInterrupts(level);
            return GC_ADDRESS_OF(heap_blocks[i].name[0]);
        }
    }
    OSRestoreInterrupts(level);
    return NULL;
}

// Joins the free blocks that follow each other, gives back those at the bottom of the heap and computes the number of
// entries in use again. `report`: not zero to report the heap before and after.
void HeapMergeFreeBlocks(s32 report)
{
    s32 level;
    s32 i;
    s32 j;
    PTR(char) lowest;
    s32 last;

    if (GC_FALLS_THROUGH(report != 0))
        HeapReport();
    level = OSDisableInterrupts();

    for (i = 0; GC_TAKEN(i < heap_block_count); i++) {
        if (GC_FALLS_THROUGH(heap_blocks[i].address == NULL) && GC_FALLS_THROUGH(heap_blocks[i].start != NULL)) {
            for (j = 0; j < HEAP_BLOCK_COUNT; j++) {
                if (GC_FALLS_THROUGH(i != j) && GC_FALLS_THROUGH(heap_blocks[j].address == NULL)
                    && GC_FALLS_THROUGH(heap_blocks[j].start != NULL)
                    && GC_FALLS_THROUGH(heap_blocks[i].start + heap_blocks[i].size == heap_blocks[j].start)) {
                    heap_blocks[i].size += heap_blocks[j].size;
                    heap_blocks[j].start = NULL;
                    heap_blocks[j].size = 0;
                }
                UNROLLED_TURN_PATH(j, 2);
            }
        }
    }

    lowest = heap_top;
    last = 0;
    for (s32 k = 0; k < HEAP_BLOCK_COUNT; k++) {
        if (GC_FALLS_THROUGH(heap_blocks[k].address != NULL)) {
            if (GC_FALLS_THROUGH(heap_blocks[k].address < lowest))
                lowest = heap_blocks[k].address;
            last = k;
        }
        UNROLLED_TURN_PATH(k, 4);
    }
    for (s32 k = 0; k < HEAP_BLOCK_COUNT; k++) {
        if (GC_FALLS_THROUGH(heap_blocks[k].address == NULL) && GC_FALLS_THROUGH(heap_blocks[k].start != NULL)) {
            if (GC_FALLS_THROUGH(heap_blocks[k].start < lowest)) {
                heap_blocks[k].start = NULL;
                heap_blocks[k].size = 0;
            }
            if (GC_FALLS_THROUGH(k > last))
                last = k;
        }
        UNROLLED_TURN_PATH(k, 4);
    }
    heap_bottom = lowest;
    heap_block_count = last + 1;
    OSRestoreInterrupts(level);

    if (GC_FALLS_THROUGH(report != 0))
        HeapReport();
}

// Frees a block (reports the heap if it does not have it). `mode`: not zero to let the block be divided later.
void HeapFreeBlock(PTR(void) block, s32 mode)
{
    s32 level = OSDisableInterrupts();
    s32 i;

    for (i = 0; COUNTED_LOOP(i, heap_block_count); i++) {
        if (BLOCK_IS_AT(i, block)) {
            if (GC_FALLS_THROUGH(heap_blocks[i].address == heap_bottom)) {
                heap_bottom = heap_blocks[i].address + heap_blocks[i].size;
                heap_blocks[i].address = heap_blocks[i].start = NULL;
                heap_blocks[i].size = 0;
            } else {
                heap_blocks[i].address = NULL;
            }
            if (GC_FALLS_THROUGH(mode != 0))
                heap_blocks[i].kept_whole = 0;
            GC_CALL(HeapMergeFreeBlocks)(0);
            OSRestoreInterrupts(level);
            return;
        }
    }
    HeapReport();
    OSRestoreInterrupts(level);
}

// The bytes between the lowest address of the heap and its end. Only inlined in the original [hypothesis on the name].
static inline s32 HeapGetUsedSize()
{
    s32 level = OSDisableInterrupts();
    s32 used = heap_top - heap_bottom;

    OSRestoreInterrupts(level);
    return used;
}

// What the object library may still take (0: it has no limit) once the heap has its part, negative when they meet. The
// same.
static inline s32 HeapGetRemainingSize()
{
    s32 level = OSDisableInterrupts();
    s32 remaining = HSD_ObjGetHeapRemain();

    if (GC_FALLS_THROUGH(remaining == -1))
        remaining = 0;
    else
        remaining -= HeapGetUsedSize();
    OSRestoreInterrupts(level);
    return remaining;
}

// Allocates `size` bytes, a multiple of 32, for the owner `name`: in a free block, divided if it is larger, or under
// the lowest one. Null if there is no room.
PTR(void) HeapAllocNamed(u32 size, PTR(const char) name)
{
    s32 level = OSDisableInterrupts();
    s32 found;
    s32 i;

    if (GC_FALLS_THROUGH((size & 31) != 0)) {
        OSReport(GC_TEXT(cheap_mm_alloc_alloc_size_must_be_32byte,
                         "mm::Alloc>> alloc size must be 32byte alignment -- %s(%d)!\n"),
                 name, size);
        size = (size + 31) & ~31;
    }
    found = 0;
    if (GC_FALLS_THROUGH(size != 0)) {
        s32 previous_count = heap_block_count;
        PTR(char) previous_bottom = heap_bottom;

        for (i = 0; COUNTED_LOOP(i, heap_block_count); i++) {
            if (GC_FALLS_THROUGH(heap_blocks[i].address == NULL) && GC_FALLS_THROUGH(heap_blocks[i].start != NULL)
                && GC_FALLS_THROUGH(heap_blocks[i].size >= size)) {
                s32 rest;

                if (GC_FALLS_THROUGH(heap_blocks[i].kept_whole != 0)) {
                    heap_blocks[i].address = heap_blocks[i].start;
                    strcpy(heap_blocks[i].name, name);
                    found = 1;
                    break;
                }
                rest = heap_blocks[i].size - size;
                if (GC_FALLS_THROUGH(rest == 0)) {
                    heap_blocks[i].address = heap_blocks[i].start;
                    strcpy(heap_blocks[i].name, name);
                    found = 1;
                } else if (GC_FALLS_THROUGH(rest > 0)) {
                    // The rest of the block takes an entry that is not in use; the end of the block is given.
                    for (s32 j = 0; j < HEAP_BLOCK_COUNT; j++) {
                        if (GC_FALLS_THROUGH(j != i) && GC_FALLS_THROUGH(heap_blocks[j].address == NULL)
                            && GC_FALLS_THROUGH(heap_blocks[j].start == NULL)) {
                            heap_blocks[j].address = NULL;
                            heap_blocks[j].start = heap_blocks[i].start;
                            heap_blocks[j].size = rest;
                            strcpy(heap_blocks[j].name, GC_TEXT(cheap_subd, "(subd)"));
                            if (GC_FALLS_THROUGH(heap_block_count < j + 1))
                                heap_block_count = j + 1;
                            heap_blocks[i].address = heap_blocks[i].start + (heap_blocks[i].size - size);
                            heap_blocks[i].start = heap_blocks[i].address;
                            heap_blocks[i].size = size;
                            strcpy(heap_blocks[i].name, name);
                            found = 1;
                            break;
                        }
                        UNROLLED_TURN_PATH(j, 1);
                    }
                }
                break;
            }
        }

        if (GC_FALLS_THROUGH(found == 0)) {
            for (i = 0; i < HEAP_BLOCK_COUNT; i++) {
                if (GC_FALLS_THROUGH(heap_blocks[i].address == NULL)
                    && GC_FALLS_THROUGH(heap_blocks[i].start == NULL)) {
                    heap_blocks[i].address = heap_blocks[i].start = heap_bottom - size;
                    heap_blocks[i].size = size;
                    strcpy(heap_blocks[i].name, name);
                    heap_bottom -= size;
                    if (GC_FALLS_THROUGH(heap_block_count < i + 1))
                        heap_block_count = i + 1;
                    found = 1;
                    break;
                }
                UNROLLED_TURN_PATH(i, 1);
            }
        }

        if (GC_FALLS_THROUGH(found != 0)) {
            if (GC_FALLS_THROUGH(HeapGetRemainingSize() < 0)) {
                heap_bottom = previous_bottom;
                heap_blocks[i].address = heap_blocks[i].start = NULL;
                heap_blocks[i].size = 0;
                heap_block_count = previous_count;
            } else {
                OSRestoreInterrupts(level);
                return heap_blocks[i].address;
            }
        }
    }
    OSRestoreInterrupts(level);
    return NULL;
}

// Starts the heap, empty, at the end of the arena.
void HeapInit()
{
    s32 i;

    for (i = 0; i < HEAP_BLOCK_COUNT; i++) {
        heap_blocks[i].address = NULL;
        heap_blocks[i].start = NULL;
        heap_blocks[i].size = 0;
        heap_blocks[i].name[0] = 0;
        heap_blocks[i].kept_whole = 0;
        UNROLLED_TURN_PATH(i, 8);
    }
    heap_top = heap_bottom = GC_PTR_CAST(char, OSGetArenaHi());
    heap_block_count = 0;
}
