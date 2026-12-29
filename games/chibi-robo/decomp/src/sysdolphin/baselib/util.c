/* HSD utilities (sysdolphin/baselib/util.c): product of two colours, number of bits set in a word.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * util_exports.cpp.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. HSD_MulColor and the unit's name are
 * doldecomp/melee's (names only, project rules); HSD_GetNbBits is TeamOrre/xd-decomp's symbol (CC0 1.0), which the
 * text of an assertion of objalloc.c names too; both are [hypothesis]. The code was written from the disassembly of
 * both versions (identical in US and PAL). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "util.h"

#if GC_ORIGINAL_COMPILER
/* Marks the original's loop branch (clang companion): it tests 8 bits per turn. */
#define COUNT_BITS_LOOP_PATH(bit) ((void)0)
#endif

/* One component of a product of colours: a * b as fractions of 255, rounded down. */
#define MULTIPLY_COMPONENT(a, b) ((u8)((u32)((a) * (b)) / 255))

/* `*result` = `*a` times `*b`, one component after the other, so `result` may be one of the operands. */
void HSD_MulColor(PTR(GXColor) a, PTR(GXColor) b, PTR(GXColor) result)
{
    result->r = MULTIPLY_COMPONENT(a->r, b->r);
    result->g = MULTIPLY_COMPONENT(a->g, b->g);
    result->b = MULTIPLY_COMPONENT(a->b, b->b);
    result->a = MULTIPLY_COMPONENT(a->a, b->a);
}

/* The number of bits set in `value`. */
s32 HSD_GetNbBits(u32 value)
{
    s32 count = 0;
    s32 bit;

    for (bit = 0; bit < 32; bit++) {
        if (GC_FALLS_THROUGH((value & (1 << bit)) != 0))
            count++;
        COUNT_BITS_LOOP_PATH(bit);
    }
    return count;
}
