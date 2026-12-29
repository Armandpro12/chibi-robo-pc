// Clang companion of displayfunc.c (HSD joint drawing): binds the unit's data to guest memory, compiles displayfunc.c
// inside a namespace, then exports its functions to the gateway (option A, decisions.md 2026-12-13; same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_displayfunc {

#include "displayfunc.h"

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<PTR(void), global_id::hsd_displayfunc_sptcl_callback> sptcl_callback_global{};
#define sptcl_callback (*sptcl_callback_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zsort_listing> zsort_listing_global{};
#define zsort_listing (*zsort_listing_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zsort_sorting> zsort_sorting_global{};
#define zsort_sorting (*zsort_sorting_global)

#include "displayfunc.c"

#undef sptcl_callback
#undef zsort_listing
#undef zsort_sorting

} // namespace hsd_displayfunc

GC_DECOMP_EXPORT(hsd_zlist_set_sort_modes, hsd_displayfunc::HSD_ZListSetSortModes, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_jobj_set_sptcl_callback, hsd_displayfunc::HSD_JObjSetSPtclCallback, gc::abi::flag_none);
