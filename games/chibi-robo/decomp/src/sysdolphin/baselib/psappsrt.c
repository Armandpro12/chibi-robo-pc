/* HSD particle transforms (sysdolphin/baselib/psappsrt.c): the pool of the transforms that particles and generators
 * follow, and attaching to them.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * psappsrt_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's
 * strings and constants are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Function names from the project's supplement
 * table and doldecomp/melee (names only, project rules) [hypothesis]. The code was written from the disassembly of both
 * versions (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "psappsrt.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the highest number of transforms in use, their number, the free ones. */
extern u16 ps_appsrt_peak;
extern u16 ps_appsrt_count;
extern HSD_psAppSRT* ps_appsrt_free;

/* Functions of other units and libraries this unit calls. */
void* HSD_Alloc(u32 size);
void* memset(void* destination, int value, u32 size);
#endif

/* Allocates `count` free transforms of `size` bytes. Returns how many it could allocate. */
s32 psInitAppSRT(s32 count, s32 size)
{
    PTR(HSD_psAppSRT) appsrt;
    s32 i;

    ps_appsrt_count = 0;
    ps_appsrt_peak = 0;
    ps_appsrt_free = NULL;
    for (i = 0; GC_TAKEN(i < count); i++) {
        appsrt = GC_PTR_CAST(HSD_psAppSRT, HSD_Alloc(size));
        if (GC_FALLS_THROUGH(appsrt == NULL))
            return i;
        memset(appsrt, 0, size);
        appsrt->next = ps_appsrt_free;
        ps_appsrt_free = appsrt;
    }
    return i;
}

/* Takes a free transform and sets it up (no translation, no rotation, scale 1), used once. Null when none is free. */
static inline PTR(HSD_psAppSRT) take_appsrt(u8 flag, u16 id)
{
    PTR(HSD_psAppSRT) appsrt = ps_appsrt_free;

    if (GC_FALLS_THROUGH(appsrt != NULL)) {
        ps_appsrt_free = appsrt->next;
        appsrt->next = NULL;
        appsrt->used_count = 1;
        appsrt->cleared_byte = 0;
        appsrt->flag = flag;
        appsrt->translation.x = appsrt->translation.y = appsrt->translation.z = 0.0f;
        appsrt->rotation.x = appsrt->rotation.y = appsrt->rotation.z = 0.0f;
        appsrt->scale.x = appsrt->scale.y = appsrt->scale.z = 1.0f;
        appsrt->second_cleared_word = 0;
        appsrt->second_cleared_byte = 0;
        appsrt->cleared_word = 0;
        appsrt->generator_id = id;
        ps_appsrt_count++;
        if (GC_FALLS_THROUGH(ps_appsrt_count > ps_appsrt_peak))
            ps_appsrt_peak = ps_appsrt_count;
    }
    return appsrt;
}

/* Gives `generator` a new transform, used by it alone, and returns it. When none is free, the generator gets none and
 * the result is null. */
PTR(HSD_psAppSRT) psAddGeneratorAppSRT_begin(PTR(HSD_Generator) generator, u8 flag)
{
    PTR(HSD_psAppSRT) appsrt = take_appsrt(flag, generator->id);

    generator->appsrt = appsrt;
    return appsrt;
}

/* Attaches `particle` to `appsrt` and returns the new use count of the transform; -1 (nothing done) if either is null
 * or if the particle already follows a transform. */
s32 psAttachParticleAppSRT(PTR(HSD_Particle) particle, PTR(HSD_psAppSRT) appsrt)
{
    if (GC_TAKEN(appsrt == NULL) || GC_TAKEN(particle == NULL) || GC_FALLS_THROUGH(particle->appsrt != NULL))
        return -1;
    particle->appsrt = appsrt;
    return ++appsrt->used_count;
}
