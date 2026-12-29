/* HSD random numbers (sysdolphin/baselib/random.c): a linear congruential generator, as a float or as an integer.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * random_exports.cpp, which binds the data to guest memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols
 * (CC0 1.0), by the size and order of the functions [hypothesis]; the names of the data are this project's. The code
 * was written from the disassembly of both versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "random.h"

#if GC_ORIGINAL_COMPILER
/* The generator's state, reached through a pointer (another state can be installed there [hypothesis]). */
u32 random_seed = 1;
u32* random_seed_pointer = &random_seed;
#endif

/* Steps the generator. Only inlined in the original [hypothesis on the function]. */
static inline void step_random_seed(void)
{
    *random_seed_pointer = *random_seed_pointer * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
}

/* A random number from 0 included to 1 excluded, in steps of 1/65536. */
f32 HSD_Randf(void)
{
    step_random_seed();
    return (f32)(*random_seed_pointer >> RANDOM_OUTPUT_SHIFT) / 65536.0f;
}

/* A random integer from 0 included to `max` excluded. The product is made on 32 bits, unsigned, then divided as a
 * signed number, as the original does. */
s32 HSD_Randi(s32 max)
{
    step_random_seed();
    return (s32)((u32)max * (*random_seed_pointer >> RANDOM_OUTPUT_SHIFT)) / 65536;
}
