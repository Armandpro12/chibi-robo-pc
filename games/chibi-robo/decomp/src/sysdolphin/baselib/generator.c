/* HSD particle generators (sysdolphin/baselib/generator.c): the pool of the generators.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * generator_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's
 * strings and constants are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function name from TeamOrre/xd-decomp's
 * symbols (CC0 1.0) [hypothesis]; the names of the data are this project's [hypothesis]. The code was written from the
 * disassembly of both versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "generator.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the highest number of generators in use and their number, the generators in use,
 * the free ones, and five words the functions written so far only clear [hypothesis: their roles are not known]. */
extern u16 ps_generator_peak;
extern u16 ps_generator_count;
extern u32 ps_generator_cleared_word0;
extern u32 ps_generator_cleared_word1;
extern HSD_Generator* ps_generator_used;
extern HSD_Generator* ps_generator_free;
extern u32 ps_generator_cleared_word2;
extern u32 ps_generator_cleared_word3;
extern u32 ps_generator_cleared_word4;

/* Functions of other units and libraries this unit calls. */
void* HSD_Alloc(u32 size);
void* memset(void* destination, int value, u32 size);
#endif

/* Allocates `count` free generators and clears the state of the unit. When memory runs out, stops there: the counts
 * and the other words are not cleared (and the original clears the memory before it tests the pointer). */
void psInitGenerator(s32 count)
{
    s32 i;

    ps_generator_used = NULL;
    ps_generator_free = NULL;
    for (i = count - 1; GC_TAKEN(i >= 0); i--) {
        PTR(HSD_Generator) generator = GC_PTR_CAST(HSD_Generator, HSD_Alloc(sizeof(HSD_Generator)));

        memset(generator, 0, sizeof(HSD_Generator));
        if (GC_TAKEN(generator == NULL))
            return;
        generator->next = ps_generator_free;
        ps_generator_free = generator;
    }
    ps_generator_count = 0;
    ps_generator_peak = 0;
    ps_generator_cleared_word0 = 0;
    ps_generator_cleared_word2 = 0;
    ps_generator_cleared_word4 = 0;
    ps_generator_cleared_word3 = 0;
    ps_generator_cleared_word1 = 0;
}
