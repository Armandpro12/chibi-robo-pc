/* HSD identifier table (sysdolphin/baselib/id.c): data registered under a 32-bit identifier, in a hash table of lists.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * id_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's
 * strings and constants are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the project's supplement table and
 * cbr_decomp's id.c (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib, names only,
 * project rules) [hypothesis]. The code was written from the disassembly of both versions (identical in US and PAL, the
 * addresses aside). The assertion line is the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "id.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pool of the entries, and the table used when none is given. */
extern HSD_ObjAllocData id_alloc_data;
extern HSD_IDTable id_default_table;

/* Functions of other units and libraries this unit calls. */
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 align);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void* memset(void* destination, int value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* Sets up the pool of the entries. */
void HSD_IDInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(id_alloc_data), sizeof(IDEntry), 4);
}

/* Empties the default table. */
void HSD_IDSetup(void)
{
    memset(GC_ADDRESS_OF(id_default_table), 0, sizeof(HSD_IDTable));
}

/* Registers `data` under `id` in `table` (the default table when `table` is null): replaces the data already
 * registered under this identifier, else adds an entry at the head of its list. */
void HSD_IDInsertToTable(PTR(HSD_IDTable) table, u32 id, PTR(void) data)
{
    PTR(IDEntry) entry;
    u32 list;

    if (GC_FALLS_THROUGH(table == NULL))
        table = GC_ADDRESS_OF(id_default_table);
    list = id % ID_TABLE_LISTS;
    entry = table->table[list];
    while (GC_TAKEN(entry != NULL)) {
        if (GC_TAKEN(entry->id == id))
            break;
        entry = entry->next;
    }
    if (GC_FALLS_THROUGH(entry != NULL)) {
        entry->id = id;
        entry->data = data;
    } else {
        PTR(IDEntry) added = GC_PTR_CAST(IDEntry, HSD_ObjAlloc(GC_ADDRESS_OF(id_alloc_data)));

        if (GC_FALLS_THROUGH(added == NULL))
            __assert(GC_TEXT(id_file_id_c, "id.c"), 67, GC_TEXT(id_entry, "entry"));
        memset(added, 0, sizeof(IDEntry));
        added->id = id;
        added->data = data;
        added->next = table->table[list];
        table->table[list] = added;
    }
}

/* Removes the entry of `id` from `table` (the default table when `table` is null), if there is one. */
void HSD_IDRemoveByIDFromTable(PTR(HSD_IDTable) table, u32 id)
{
    PTR(IDEntry) entry;
    PTR(IDEntry) previous;
    u32 list;

    if (GC_FALLS_THROUGH(table == NULL))
        table = GC_ADDRESS_OF(id_default_table);
    list = id % ID_TABLE_LISTS;
    previous = NULL;
    entry = table->table[list];
    while (GC_TAKEN(entry != NULL)) {
        if (GC_FALLS_THROUGH(entry->id == id)) {
            if (GC_FALLS_THROUGH(previous != NULL))
                previous->next = entry->next;
            else
                table->table[list] = entry->next;
            HSD_ObjFree(GC_ADDRESS_OF(id_alloc_data), entry);
            return;
        }
        previous = entry;
        entry = entry->next;
    }
}

/* The data registered under `id` in `table` (the default table when `table` is null), null if none. When `success` is
 * not null, `*success` is set to 1 if the identifier was found, 0 otherwise. */
PTR(void) HSD_IDGetDataFromTable(PTR(HSD_IDTable) table, u32 id, PTR(BE(s32)) success)
{
    PTR(IDEntry) entry;

    if (GC_FALLS_THROUGH(table == NULL))
        table = GC_ADDRESS_OF(id_default_table);
    for (entry = table->table[id % ID_TABLE_LISTS]; GC_TAKEN(entry != NULL); entry = entry->next) {
        if (GC_TAKEN(entry->id != id))
            continue;
        if (GC_FALLS_THROUGH(success != NULL))
            *success = 1;
        return entry->data;
    }
    if (GC_FALLS_THROUGH(success != NULL))
        *success = 0;
    return NULL;
}
