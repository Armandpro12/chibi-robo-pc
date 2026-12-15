// Clang companion of hash.c (HSD hash tables): binds the unit's texts and the assertion function to guest memory and
// guest code, compiles hash.c inside a namespace, then exports its function to the gateway (option A,
// decisions.md 2026-12-13; same pattern as dobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_hash {

#include "class.h"

static_assert(sizeof(HSD_Hash) == 0xC && offsetof(HSD_Hash, table) == 4 && offsetof(HSD_Hash, table_size) == 8,
              "guest layout of a hash table read by HSD_HashSearch");
static_assert(sizeof(HSD_HashEntry) == 0xC && offsetof(HSD_HashEntry, key) == 4 && offsetof(HSD_HashEntry, value) == 8,
              "guest layout of a hash table entry read by HSD_HashSearch");
static_assert(offsetof(HSD_HashInfo, hash) == 0x3C && offsetof(HSD_HashInfo, compare) == 0x40,
              "offsets of the hash and comparison functions called by HSD_HashSearch");

// Texts the unit passes to the assertion function (GC_TEXT names of hash.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_hash_assert_file> hash_file{};
constexpr text<0x17, global_id::hsd_hash_assert_idx> assert_idx{};

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "hash.c"

} // namespace hsd_hash

GC_DECOMP_EXPORT(hsd_hash_search, hsd_hash::HSD_HashSearch, gc::abi::flag_path_marked);
