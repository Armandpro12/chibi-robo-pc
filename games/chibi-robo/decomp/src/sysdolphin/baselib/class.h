/* HSD class system (sysdolphin, class.c and hash.c): types of the two units, shared by their sources and their clang
 * companions.
 *
 * Names from cbr_decomp's class.h and hash.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); no
 * code or comment copied. The hash table's field `table_size` and the names `hash`, `idx` are the game's own: they are
 * in the text of hash.c's assertion. Layouts read in this game's code (both versions): offsets checked by static
 * asserts in class_exports.cpp. mobj.h, lobj.h and dobj.h describe the same class record for their own units. */
#ifndef HSD_CLASS_H
#define HSD_CLASS_H

#include "decomp/gcsrc.h"

struct HSD_Class;
struct HSD_ClassInfo;

/* Run-time class description of the HSD objects: its header, then the class's functions, one pointer each. */
typedef struct HSD_ClassInfoHead {
    GC_FUNCTION_POINTER(void, info_init, (void)); /* fills this description: run once, before its first use */
    BE(u32) flags;                               /* CLASS_INFO_INITIALIZED */
    PTR(char) library_name;
    PTR(char) class_name;
    BE(s16) obj_size;  /* size of one object of the class */
    BE(s16) info_size; /* size of this description (a derived class adds its own functions after the base's) */
    PTR(struct HSD_ClassInfo) parent;
    PTR(struct HSD_ClassInfo) next;  /* next child of the parent class */
    PTR(struct HSD_ClassInfo) child; /* first class derived from this one */
    BE(u32) nb_exist;                /* objects of the class alive now */
    BE(u32) nb_peak;                 /* most objects of the class alive at once */
} HSD_ClassInfoHead;

/* The description has been filled (by its info_init, through hsdInitClassInfo). */
#define CLASS_INFO_INITIALIZED 1

typedef struct HSD_ClassInfo {
    HSD_ClassInfoHead head;
    GC_FUNCTION_POINTER(PTR(struct HSD_Class), alloc, (PTR(struct HSD_ClassInfo) info));
    GC_FUNCTION_POINTER(s32, init, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, release, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, destroy, (PTR(struct HSD_Class) object));
    GC_FUNCTION_POINTER(void, amnesia, (PTR(struct HSD_ClassInfo) info));
} HSD_ClassInfo;

/* Header of every HSD class object: its class. */
typedef struct HSD_Class {
    PTR(HSD_ClassInfo) class_info;
} HSD_Class;

/* The small-block allocator of class.c: memory pieces in size classes of 32 bytes (class n holds pieces of
 * (n + 1) * 32 bytes), each with the list of its free pieces. */
typedef struct HSD_FreeList {
    PTR(struct HSD_FreeList) next;
} HSD_FreeList;

typedef struct HSD_MemoryEntry {
    BE(u32) size;     /* size of the pieces of this class, in bytes */
    BE(u32) nb_alloc; /* pieces of this size carved so far, free or not */
    BE(u32) nb_free;  /* pieces in free_list */
    PTR(HSD_FreeList) free_list;
    PTR(struct HSD_MemoryEntry) next; /* the next larger class that exists */
} HSD_MemoryEntry;

/* hash.c: a hash table, itself an HSD class object whose class gives the hash and key comparison functions. */
typedef struct HSD_HashEntry {
    PTR(struct HSD_HashEntry) next; /* next entry of the same bucket */
    PTR(void) key;
    PTR(void) value;
} HSD_HashEntry;

typedef struct HSD_Hash {
    HSD_Class parent;
    PTR(PTR(HSD_HashEntry)) table; /* table_size buckets, each the first entry of a list */
    BE(u32) table_size;
} HSD_Hash;

/* Class of a hash table: the base class's functions, then the table's own [hypothesis on the names: from their use by
 * HSD_HashSearch; no description of this class is ever built in this game, see class.c's hsdSearchClassInfo]. */
typedef struct HSD_HashInfo {
    HSD_ClassInfo parent;
    GC_FUNCTION_POINTER(u32, hash, (PTR(HSD_Hash) hash, PTR(void) key));
    GC_FUNCTION_POINTER(s32, compare, (PTR(HSD_Hash) hash, PTR(void) entry_key, PTR(void) key)); /* 0: equal keys */
} HSD_HashInfo;

#endif
