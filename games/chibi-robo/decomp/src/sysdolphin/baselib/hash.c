/* HSD hash tables (sysdolphin/baselib/hash.c): search of a key.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): tools/mwcc_match.py checks it with the
 * console's original compiler (local only), clang compiles it into the mixed executable through hash_exports.cpp.
 *
 * Unit bounds and name: games/chibi-robo/matching.toml. HSD_HashSearch is the name of the version maps (cbr_decomp's
 * hash.h, https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0, declares it with the same three
 * parameters); doldecomp/melee has a function of the same size named HashSearchEntry (names only, project rules)
 * [hypothesis on both names]. The code was written from the disassembly of both versions (identical in US and PAL,
 * the addresses aside). Its only caller, hsdSearchClassInfo (class.c), never reaches it in this game: no hash table
 * of classes is ever built. The assertion line and text are the original's, read in its code. */

#ifdef __MWERKS__
/* Kept in every HSD source of the zone (decisions.md 2026-12-15); the probe of lot 6 shows no effect on this unit.
 * clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "class.h"

#if GC_ORIGINAL_COMPILER
void __assert(const char* file, s32 line, const char* expression);
#endif

/* The table's class, which gives the hash and comparison functions. */
static inline PTR(HSD_HashInfo) HSD_HashGetInfo(PTR(HSD_Hash) hash)
{
    return GC_PTR_CAST(HSD_HashInfo, hash->parent.class_info);
}

/* The entry of `key` in `hash` (null: absent): the list of the key's bucket, compared by the table's class. */
static inline PTR(HSD_HashEntry) HashSearchEntry(PTR(HSD_Hash) hash, PTR(void) key)
{
    u32 idx = HSD_HashGetInfo(hash)->hash(hash, key);
    PTR(HSD_HashEntry) entry;

    if (GC_FALLS_THROUGH(!(idx < hash->table_size))) {
        __assert(GC_TEXT(hash_file, "hash.c"), 113, GC_TEXT(assert_idx, "idx < hash->table_size"));
    }
    entry = hash->table[idx];
    if (GC_FALLS_THROUGH(entry == NULL)) {
        return NULL;
    }
    for (; GC_TAKEN(entry != NULL); entry = entry->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(HSD_HashGetInfo(hash)->compare(hash, entry->key, key) == 0)) {
            return entry;
        }
    }
    return NULL;
}

/* The value of `key` in `hash` (null: absent); `found` (if not null) is set to whether the key is there. */
PTR(void) HSD_HashSearch(PTR(HSD_Hash) hash, PTR(void) key, PTR(BE(s32)) found)
{
    PTR(HSD_HashEntry) entry = HashSearchEntry(hash, key);

    if (GC_FALLS_THROUGH(found != NULL)) {
        *found = entry != NULL;
    }
    if (GC_FALLS_THROUGH(entry != NULL)) {
        return entry->value;
    }
    return NULL;
}
