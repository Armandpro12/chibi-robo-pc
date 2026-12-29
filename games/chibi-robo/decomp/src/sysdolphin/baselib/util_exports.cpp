// Clang companion of util.c (HSD utilities): compiles the unit inside a namespace, then exports its functions to the
// gateway (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original
// compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_util {

#include "util.h"

static_assert(sizeof(GXColor) == 4 && offsetof(GXColor, g) == 1 && offsetof(GXColor, b) == 2 &&
                  offsetof(GXColor, a) == 3,
              "guest layout of GXColor read in the original code");

// The loop of HSD_GetNbBits, unrolled by 8 in the original: one branch back after each group of 8 bits.
#define COUNT_BITS_LOOP_PATH(bit)                                                                                     \
    if ((bit) % 8 == 7)                                                                                               \
    GC_TAKEN((bit) + 1 < 32)

#include "util.c"

#undef COUNT_BITS_LOOP_PATH

} // namespace hsd_util

GC_DECOMP_EXPORT(hsd_mul_color, hsd_util::HSD_MulColor, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_get_nb_bits, hsd_util::HSD_GetNbBits, gc::abi::flag_path_marked);
