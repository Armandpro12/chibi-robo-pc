/* HSD class system (sysdolphin/baselib/class.c): class descriptions and their objects (creation, destruction,
 * ancestry), the base class hsdClass, and the small-block allocator objects come from.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * class_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's class.c and class.h
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names
 * only, project rules); the code was written from the disassembly of both versions (identical in US and PAL, the
 * addresses aside), cbr_decomp's class.c (CC0) read as a cross-check. This game's class.c has none of the class
 * library functions (hsdChangeClass, hsdForgetClassLibrary, the statistics dumps) that melee's and cbr_decomp's have.
 * Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* Registers are saved one by one in this unit (never more than four); the pragma is kept in every HSD source of the
 * zone (decisions.md 2026-12-15): the probe of lot 6 shows no effect on this unit. clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "class.h"

#if GC_ORIGINAL_COMPILER
/* The base class: its info_init, every other field zero until _hsdClassInfoInit fills them. */
void _hsdClassInfoInit(void);
HSD_ClassInfo hsdClass = { { _hsdClassInfoInit } };

/* Zero-initialised data of the unit. */
extern HSD_MemoryEntry** memory_list; /* one entry per size class, null until a piece of that size is asked */
extern s32 nb_memory_list;            /* number of entries of memory_list (0: not allocated yet) */
extern HSD_Hash* class_info_hash;     /* classes by name for hsdSearchClassInfo; never built in this game */

/* Functions of other units and libraries this unit calls. */
void* HSD_MemAlloc(u32 size, s32 alignment, s32 heap);
void* memset(void* destination, s32 value, u32 size);
void* memcpy(void* destination, const void* source, u32 size);
void* HSD_HashSearch(HSD_Hash* hash, void* key, s32* found);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* An assertion of this unit at `line` (the original's line), with the text of its condition. */
#define CLASS_ASSERT(line, condition, text)                                                                            \
    if (GC_FALLS_THROUGH(!(condition)))                                                                                \
    __assert(GC_TEXT(class_file, "class.c"), line, text)

/* Arguments of HSD_MemAlloc for the allocator's own blocks [hypothesis on the meaning: always these two values]. */
#define CLASS_MEMORY_ALIGNMENT 4
#define CLASS_MEMORY_HEAP 1

/* Size class of a piece of `size` bytes: pieces are whole 32-byte blocks. */
#define PIECE_SIZE_CLASS(size) (((size) + 31) / 32 - 1)

void hsdFreeMemPiece(PTR(void) piece, s32 size);

/* Fills a class description once, before its first use. */
static inline void ClassInfoInit(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(!(info->head.flags & CLASS_INFO_INITIALIZED))) {
        info->head.info_init();
    }
}

/* Fills the header of class description `info`: its names and sizes, derived from `parent` (null for the base class).
 * A derived class starts with its parent's functions (copied after the header); it is linked first among the
 * parent's children. */
void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, PTR(char) library_name,
                      PTR(char) class_name, s32 info_size, s32 obj_size)
{
    info->head.flags = CLASS_INFO_INITIALIZED;
    info->head.library_name = library_name;
    info->head.class_name = class_name;
    info->head.obj_size = obj_size;
    info->head.info_size = info_size;
    info->head.parent = parent;
    info->head.child = NULL;
    info->head.next = NULL;
    info->head.nb_exist = 0;
    info->head.nb_peak = 0;

    if (GC_FALLS_THROUGH(parent != NULL)) {
        ClassInfoInit(parent);
        CLASS_ASSERT(95, info->head.obj_size >= parent->head.obj_size,
                     GC_TEXT(assert_obj_size, "class_info->head.obj_size >= parent_info->head.obj_size"));
        CLASS_ASSERT(96, info->head.info_size >= parent->head.info_size,
                     GC_TEXT(assert_info_size, "class_info->head.info_size >= parent_info->head.info_size"));
        memcpy(GC_ADDRESS_OF(info->alloc), GC_ADDRESS_OF(parent->alloc),
               parent->head.info_size - sizeof(HSD_ClassInfoHead));
        info->head.next = parent->head.child;
        parent->head.child = info;
    }
}

#if GC_ORIGINAL_COMPILER
void OSReport(const char* format, ...);

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to what
 * its four formats impose: the size and counts of an entry, a null entry, a run of null entries [hypothesis] (same
 * strings in GGTE01 and GGTP01). Descriptive name, none known. */
void hsdDumpMemoryList(void)
{
    s32 i;
    s32 first;

    for (i = 0; i < nb_memory_list; i++) {
        if (memory_list[i] == NULL) {
            for (first = i; i + 1 < nb_memory_list && memory_list[i + 1] == NULL; i++) {
            }
            if (first == i)
                OSReport("entry %d <null>\n", i);
            else
                OSReport("entry %d - %d <null>\n", first, i);
        } else {
            OSReport("entry %d(%d)", i, memory_list[i]->size);
            OSReport("  nb_alloc %d nb_free %d\n", memory_list[i]->nb_alloc, memory_list[i]->nb_free);
        }
    }
}
#endif

/* The size class `idx` of the allocator, made if needed (null when memory runs out). memory_list grows to the next
 * power of two that holds `idx` (32 entries at first); a new class is linked after the next smaller class that
 * exists, or before the next larger one.
 * Branch markers: the two searches at the end test their bound once, then count their turns down in CTR (bdnz):
 * one marker before each loop for the bound, one at the end of a turn for the count. */
PTR(HSD_MemoryEntry) GetMemoryEntry(s32 idx)
{
    s32 new_nb;
    s32 i;
    s32 found;
    PTR(HSD_MemoryEntry) entry;

    CLASS_ASSERT(174, idx >= 0, GC_TEXT(assert_idx, "idx >= 0"));

    if (GC_FALLS_THROUGH(idx >= nb_memory_list)) {
        if (GC_FALLS_THROUGH(nb_memory_list == 0)) {
            for (new_nb = 32; GC_TAKEN(idx >= new_nb); new_nb *= 2) { /* tested at the bottom only */
            }
            memory_list = GC_PTR_CAST(PTR(HSD_MemoryEntry),
                                      HSD_MemAlloc(new_nb * sizeof(PTR(HSD_MemoryEntry)), CLASS_MEMORY_ALIGNMENT,
                                                   CLASS_MEMORY_HEAP));
            if (GC_FALLS_THROUGH(memory_list == NULL)) {
                return NULL;
            }
            memset(memory_list, 0, new_nb * sizeof(PTR(HSD_MemoryEntry)));
            nb_memory_list = new_nb;
        } else {
            PTR(PTR(HSD_MemoryEntry)) new_list;
            PTR(PTR(HSD_MemoryEntry)) old_list;
            u32 old_size;
            s32 old_bytes; /* a variable of its own: the original's registers */

            new_nb = nb_memory_list * 2;
            while (GC_TAKEN(idx >= new_nb)) { /* tested at the bottom only */
                new_nb *= 2;
            }
            new_list = GC_PTR_CAST(PTR(HSD_MemoryEntry),
                                   HSD_MemAlloc(new_nb * sizeof(PTR(HSD_MemoryEntry)), CLASS_MEMORY_ALIGNMENT,
                                                CLASS_MEMORY_HEAP));
            if (GC_FALLS_THROUGH(new_list == NULL)) {
                return NULL;
            }
            memcpy(new_list, memory_list, nb_memory_list * sizeof(PTR(HSD_MemoryEntry)));
            memset(new_list + nb_memory_list, 0, (new_nb - nb_memory_list) * sizeof(PTR(HSD_MemoryEntry)));

            /* The old list becomes free pieces of the allocator itself: its size rounded down to whole 32-byte
             * blocks, counted as one piece carved in that size class. */
            old_list = memory_list;
            old_bytes = nb_memory_list * sizeof(PTR(HSD_MemoryEntry));
            old_size = old_bytes & ~31;
            nb_memory_list = new_nb;
            memory_list = new_list;
            GC_CALL(hsdFreeMemPiece)(old_list, old_size);
            memory_list[PIECE_SIZE_CLASS(old_size)]->nb_alloc += 1;
        }
    }

    if (GC_FALLS_THROUGH(memory_list[idx] == NULL)) {
        entry = GC_PTR_CAST(HSD_MemoryEntry,
                            HSD_MemAlloc(sizeof(HSD_MemoryEntry), CLASS_MEMORY_ALIGNMENT, CLASS_MEMORY_HEAP));
        if (GC_FALLS_THROUGH(entry == NULL)) {
            return NULL;
        }
        memset(entry, 0, sizeof(HSD_MemoryEntry));
        entry->size = (idx + 1) * 32;
        memory_list[idx] = entry;

        /* Linked after the next smaller class that exists, else before the next larger one. */
        found = 0;
        GC_FALLS_THROUGH(idx - 1 >= 0); /* the bound, tested once */
        for (i = idx - 1; i >= 0; i--) {
            if (GC_FALLS_THROUGH(memory_list[i] != NULL)) {
                found = 1;
                entry->next = memory_list[i]->next;
                memory_list[i]->next = entry;
                break;
            }
            GC_TAKEN(i > 0); /* the original counts the turns down in CTR (bdnz) */
        }
        if (GC_FALLS_THROUGH(!found)) {
            GC_FALLS_THROUGH(idx + 1 < nb_memory_list); /* the bound, tested once */
            for (i = idx + 1; i < nb_memory_list; i++) {
                if (GC_FALLS_THROUGH(memory_list[i] != NULL)) {
                    entry->next = memory_list[i];
                    break;
                }
                GC_TAKEN(i + 1 < nb_memory_list); /* the original counts the turns down in CTR (bdnz) */
            }
        }
    }
    return memory_list[idx];
}

/* A piece of `size` bytes (null when memory runs out): a free piece of its size class, else the head of a free piece
 * of a larger class (its tail becomes a free piece of the class that fits), else a new block of the largest class's
 * size, split the same way. */
PTR(void) hsdAllocMemPiece(s32 size)
{
    s32 idx = PIECE_SIZE_CLASS(size);
    PTR(HSD_MemoryEntry) entry;
    PTR(HSD_MemoryEntry) larger;
    PTR(HSD_MemoryEntry) tail_entry;
    PTR(HSD_FreeList) piece;
    PTR(HSD_FreeList) tail;
    s32 tail_idx;

    entry = GC_CALL(GetMemoryEntry)(idx);
    if (GC_FALLS_THROUGH(entry == NULL)) {
        return NULL;
    }

    if (GC_FALLS_THROUGH(entry->free_list != NULL)) {
        piece = entry->free_list;
        entry->free_list = piece->next;
        entry->nb_free -= 1;
        return piece;
    }

    /* Split a free piece of a larger class. */
    for (larger = entry->next; GC_TAKEN(larger != NULL); larger = larger->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(larger->free_list != NULL)) {
            tail_entry = GC_CALL(GetMemoryEntry)(PIECE_SIZE_CLASS((s32)(larger->size - entry->size)));
            if (GC_FALLS_THROUGH(tail_entry == NULL)) {
                return NULL;
            }
            piece = larger->free_list;
            larger->free_list = piece->next;
            larger->nb_free -= 1;
            larger->nb_alloc -= 1;

            tail = GC_PTR_CAST(HSD_FreeList, GC_PTR_CAST(BE(u8), piece) + entry->size);
            tail->next = tail_entry->free_list;
            tail_entry->free_list = tail;
            tail_entry->nb_alloc += 1;
            tail_entry->nb_free += 1;

            entry->nb_alloc += 1;
            return piece;
        }
    }

    /* Split a new block of nb_memory_list * 32 bytes; a negative tail class means that nothing is left over. */
    tail_idx = nb_memory_list - idx - 2;
    if (GC_FALLS_THROUGH(tail_idx >= 0)) {
        tail_entry = GC_CALL(GetMemoryEntry)(tail_idx);
        if (GC_FALLS_THROUGH(tail_entry == NULL)) {
            return NULL;
        }
    }
    piece = GC_PTR_CAST(HSD_FreeList,
                        HSD_MemAlloc(nb_memory_list * 32, CLASS_MEMORY_ALIGNMENT, CLASS_MEMORY_HEAP));
    if (GC_FALLS_THROUGH(piece == NULL)) {
        return NULL;
    }
    if (GC_FALLS_THROUGH(tail_idx >= 0)) {
        tail = GC_PTR_CAST(HSD_FreeList, GC_PTR_CAST(BE(u8), piece) + entry->size);
        tail->next = tail_entry->free_list;
        tail_entry->free_list = tail;
        tail_entry->nb_alloc += 1;
        tail_entry->nb_free += 1;
    }
    entry->nb_alloc += 1;
    return piece;
}

/* Gives back a piece of `size` bytes (null: nothing) to the free list of its size class. */
void hsdFreeMemPiece(PTR(void) piece, s32 size)
{
    PTR(HSD_FreeList) freed = GC_PTR_CAST(HSD_FreeList, piece);
    PTR(HSD_MemoryEntry) entry;

    if (GC_FALLS_THROUGH(freed != NULL)) {
        entry = GC_CALL(GetMemoryEntry)(PIECE_SIZE_CLASS(size));
        freed->next = entry->free_list;
        entry->free_list = freed;
        entry->nb_free += 1;
    }
}

/* hsdClass's alloc: a piece of the class's object size, counted among the class's objects. */
PTR(HSD_Class) _hsdClassAlloc(PTR(HSD_ClassInfo) info)
{
    PTR(HSD_Class) object = GC_PTR_CAST(HSD_Class, GC_CALL(hsdAllocMemPiece)(info->head.obj_size));

    if (GC_FALLS_THROUGH(object != NULL)) {
        info->head.nb_exist += 1;
        if (GC_FALLS_THROUGH(info->head.nb_exist > info->head.nb_peak)) {
            info->head.nb_peak = info->head.nb_exist;
        }
    }
    return object;
}

/* hsdClass's init: nothing to do, success (0). */
s32 _hsdClassInit(PTR(HSD_Class) object)
{
    return 0;
}

/* hsdClass's release: nothing to release. */
void _hsdClassRelease(PTR(HSD_Class) object) {}

/* hsdClass's destroy: the object's memory goes back to the allocator. */
void _hsdClassDestroy(PTR(HSD_Class) object)
{
    PTR(HSD_ClassInfo) info = object->class_info;

    info->head.nb_exist -= 1;
    hsdFreeMemPiece(object, info->head.obj_size);
}

/* hsdClass's amnesia: forgets the class's counts; for the base class, the whole allocator and the class table too
 * (their memory is not given back: the heap they came from is expected to be reset with them [hypothesis]). */
void _hsdClassAmnesia(PTR(HSD_ClassInfo) info)
{
    info->head.nb_exist = 0;
    info->head.nb_peak = 0;
    if (GC_FALLS_THROUGH(info == GC_ADDRESS_OF(hsdClass))) {
        nb_memory_list = 0;
        memory_list = NULL;
        class_info_hash = NULL;
    }
}

/* hsdClass's info_init: the base class of every HSD class, with the functions above. */
void _hsdClassInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdClass), NULL,
                     GC_PTR_CAST(char, GC_ADDRESS_OF(*GC_TEXT(library_name_text, "sysdolphin_base_library"))),
                     GC_PTR_CAST(char, GC_ADDRESS_OF(*GC_TEXT(class_name_text, "hsd_class"))), sizeof(HSD_ClassInfo), sizeof(HSD_Class));
    hsdClass.alloc = GC_GUEST_FUNCTION(class_alloc_function, _hsdClassAlloc);
    hsdClass.init = GC_GUEST_FUNCTION(class_init_function, _hsdClassInit);
    hsdClass.release = GC_GUEST_FUNCTION(class_release_function, _hsdClassRelease);
    hsdClass.destroy = GC_GUEST_FUNCTION(class_destroy_function, _hsdClassDestroy);
    hsdClass.amnesia = GC_GUEST_FUNCTION(class_amnesia_function, _hsdClassAmnesia);
}

/* A new object of class `info`, cleared, then initialised by the class's init (null when memory runs out or init
 * fails, the object then destroyed). */
PTR(HSD_Class) hsdNew(PTR(HSD_ClassInfo) info)
{
    PTR(HSD_Class) object;

    ClassInfoInit(info);
    object = info->alloc(info);
    if (GC_FALLS_THROUGH(object == NULL)) {
        return NULL;
    }

    ClassInfoInit(info); /* tested again after the allocation, as in the original */
    memset(object, 0, info->head.obj_size);
    object->class_info = info;
    if (GC_FALLS_THROUGH(info->init(object) < 0)) {
        info->destroy(object);
        return NULL;
    }
    return object;
}

/* Whether class `info` is `ancestor` or derives from it (0 when either is null). */
s32 hsdIsDescendantOf(PTR(void) info, PTR(void) ancestor_info)
{
    PTR(HSD_ClassInfo) cursor;
    PTR(HSD_ClassInfo) ancestor = GC_PTR_CAST(HSD_ClassInfo, ancestor_info);

    if (GC_TAKEN(info == NULL) || GC_FALLS_THROUGH(ancestor_info == NULL)) {
        return 0;
    }
    cursor = GC_PTR_CAST(HSD_ClassInfo, info);
    if (GC_FALLS_THROUGH(!(GC_PTR_CAST(HSD_ClassInfo, info)->head.flags & CLASS_INFO_INITIALIZED))) {
        cursor->head.info_init();
    }
    ClassInfoInit(ancestor);
    for (; GC_TAKEN(cursor != NULL); cursor = cursor->head.parent) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(cursor == ancestor)) {
            return 1;
        }
    }
    return 0;
}

/* The class named `class_name` (null: none). class_info_hash is never built in this game (only 0 is ever stored
 * there, in the DOL and the 16 RELs of both versions), so this always returns null. */
PTR(HSD_ClassInfo) hsdSearchClassInfo(PTR(char) class_name)
{
    if (GC_FALLS_THROUGH(class_info_hash != NULL)) {
        return GC_PTR_CAST(HSD_ClassInfo, HSD_HashSearch(class_info_hash, class_name, NULL));
    }
    return NULL;
}
