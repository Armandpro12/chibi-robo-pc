/* HSD particle lists (sysdolphin/baselib/pslist.c): the pool of the particles, the lists they are in, and the sort of a
 * list by kind.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * pslist_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. _psLinkInit, _psListDelete and _psListGetFirst
 * are from TeamOrre/xd-decomp's symbols (CC0 1.0) [hypothesis]; _psListSortByKind, psAllocParticle and the names of the
 * data are this project's [hypothesis]. The code was written from the disassembly of both versions (identical in US and
 * PAL, the addresses aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "pslist.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit, defined here, as in the original, so that the compiler addresses them from one
 * base: the first particle of each list, whether a list changed since its last sort, and the first particle of the
 * second group of each sorted list. */
static HSD_Particle* ps_particle_lists[PS_NUM_LINK];
static s32 ps_list_dirty[PS_NUM_LINK];
static HSD_Particle* ps_list_second_group[PS_NUM_LINK];

/* The highest number of particles in use, their number, and the free ones. */
extern u16 ps_particle_peak;
extern u16 ps_particle_count;
extern HSD_Particle* ps_particle_free;

/* Functions of other units and libraries this unit calls. */
void* HSD_Alloc(u32 size);
void* memset(void* destination, int value, u32 size);
void __assert(const char* file, s32 line, const char* expression);

/* The turns of a loop of a constant count the original unrolled without another branch, and the end of the turn `i` of
 * a loop it unrolled by 4 (see the companion). */
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#define UNROLLED_TURN_PATH(i, count) ((void)0)
#endif

/* Empties the lists and allocates `count` free particles. Returns -1, whether or not memory runs out. */
s32 _psLinkInit(s32 count)
{
    s32 i;
    PTR(HSD_Particle) particle;

    for (i = 0; i < PS_NUM_LINK; i++) {
        ps_particle_lists[i] = NULL;
        ps_list_dirty[i] = 0;
        ps_list_second_group[i] = NULL;
    }
    UNROLLED_LOOP_PATH(2);
    ps_particle_free = NULL;
    for (i = count - 1; GC_TAKEN(i >= 0); i--) {
        particle = GC_PTR_CAST(HSD_Particle, HSD_Alloc(sizeof(HSD_Particle)));
        memset(particle, 0, sizeof(HSD_Particle));
        if (GC_FALLS_THROUGH(particle == NULL))
            return -1;
        particle->next = ps_particle_free;
        ps_particle_free = particle;
    }
    return i;
}

/* Takes a free particle and links it into the list `link_no`: after `after` when it is not null, otherwise at the head
 * of the list. Null when no particle is free. Counts the particle in use and keeps the peak count. */
PTR(HSD_Particle) psAllocParticle(PTR(HSD_Particle) after, u32 link_no)
{
    PTR(HSD_Particle) particle = ps_particle_free;

    if (GC_FALLS_THROUGH(particle == NULL))
        return NULL;
    ps_particle_count++;
    if (GC_FALLS_THROUGH(ps_particle_count > ps_particle_peak))
        ps_particle_peak = ps_particle_count;
    ps_particle_free = particle->next;
    if (GC_FALLS_THROUGH(after == NULL)) {
        particle->next = ps_particle_lists[link_no];
        ps_particle_lists[link_no] = particle;
    } else {
        particle->next = after->next;
        after->next = particle;
    }
    ps_list_dirty[link_no] = 1;
    return particle;
}

/* Takes `particle` off its list and frees it. `parent` is the particle before it, null for the first one. */
void _psListDelete(PTR(HSD_Particle) particle, PTR(HSD_Particle) parent)
{
    ps_list_dirty[particle->link_no] = 1;
    if (GC_FALLS_THROUGH(parent == NULL)) {
        if (GC_FALLS_THROUGH(ps_particle_lists[particle->link_no] != particle))
            __assert(GC_TEXT(pslist_file_pslist_c, "pslist.c"), 136,
                     GC_TEXT(pslist_activeparticle_pp_linkno_pp, "activeParticle[pp->linkNo] == pp"));
        ps_particle_lists[particle->link_no] = particle->next;
    } else {
        if (GC_FALLS_THROUGH(parent->next != particle))
            __assert(GC_TEXT(pslist_file_pslist_c, "pslist.c"), 139,
                     GC_TEXT(pslist_parent_next_pp, "parent->next == pp"));
        parent->next = particle->next;
    }
    particle->next = ps_particle_free;
    ps_particle_free = particle;
    ps_particle_count--;
}

/* The first particle of the list `link_no`, null if it is empty. */
PTR(HSD_Particle) _psListGetFirst(s32 link_no)
{
    s32 valid = GC_FALLS_THROUGH(link_no >= 0) && GC_FALLS_THROUGH(link_no < PS_NUM_LINK);

    if (GC_FALLS_THROUGH(!valid))
        __assert(GC_TEXT(pslist_file_pslist_c, "pslist.c"), 152,
                 GC_TEXT(pslist_linkno_0_linkno_ps_num_link, "linkNo >= 0 && linkNo < PS_NUM_LINK"));
    return ps_particle_lists[link_no];
}

/* The bucket of a particle of this kind: its number, from 8 on in the second group. */
#define PARTICLE_BUCKET(kind) (((kind) >> 25 & 7) + (((kind) >> 3 & 1) ^ 1) * PARTICLE_BUCKETS_PER_GROUP)

/* NonMatching (CodeWarrior): the original computes the address of the buckets just before the sort key, not after. */
/* Sorts the list `link_no` by group, then by number, if it changed since its last sort; the order of the particles of
 * the same bucket is kept. Stores the first particle of each group in `*first_group` and `*second_group` (null for an
 * empty one) and returns the first particle of the list. */
PTR(HSD_Particle) _psListSortByKind(s32 link_no, PTR(PTR(HSD_Particle)) first_group,
                                    PTR(PTR(HSD_Particle)) second_group)
{
    PTR(HSD_Particle) previous = ps_particle_lists[link_no];
    PTR(HSD_Particle) particle;
    PTR(HSD_Particle) sorted;
    PTR(HSD_Particle) first_head;
    PTR(HSD_Particle) second_head;
    PTR(HSD_Particle) first_tail;
    PTR(HSD_Particle) second_tail;
    u32 bucket;
    s32 i;
    GC_GUEST_LOCAL(ParticleBuckets, buckets);

    if (GC_FALLS_THROUGH(ps_list_dirty[link_no] == 0)) {
        if (GC_FALLS_THROUGH(previous == NULL)) {
            *first_group = NULL;
            *second_group = NULL;
            return NULL;
        }
        if (GC_FALLS_THROUGH((previous->kind & PARTICLE_FIRST_GROUP) != 0))
            *first_group = previous;
        else
            *first_group = NULL;
        *second_group = ps_list_second_group[link_no];
        return previous;
    }

    ps_list_dirty[link_no] = 0;
    if (GC_FALLS_THROUGH(previous == NULL)) {
        ps_list_second_group[link_no] = NULL;
        *first_group = NULL;
        *second_group = NULL;
        return NULL;
    }

    /* Each run of particles of the same key goes at the end of its bucket as a whole. */
    memset(GC_ADDRESS_OF(buckets), 0, sizeof(ParticleBuckets));
    bucket = PARTICLE_BUCKET(previous->kind);
    buckets[bucket].first = previous;
    particle = previous->next;
    while (GC_TAKEN(particle != NULL)) {
        if (GC_FALLS_THROUGH(((previous->kind ^ particle->kind) & PARTICLE_SORT_KEY) != 0)) {
            buckets[bucket].last = previous;
            bucket = PARTICLE_BUCKET(particle->kind);
            if (GC_FALLS_THROUGH(buckets[bucket].first == NULL))
                buckets[bucket].first = particle;
            else
                buckets[bucket].last->next = particle;
        }
        previous = particle;
        particle = particle->next;
    }
    buckets[bucket].last = previous;

    first_tail = NULL;
    first_head = NULL;
    second_tail = NULL;
    second_head = NULL;
    for (i = 0; i < PARTICLE_BUCKETS_PER_GROUP; i++) {
        if (GC_FALLS_THROUGH(buckets[i].first != NULL)) {
            if (GC_FALLS_THROUGH(first_head == NULL))
                first_head = buckets[i].first;
            else
                first_tail->next = buckets[i].first;
            first_tail = buckets[i].last;
        }
        UNROLLED_TURN_PATH(i, PARTICLE_BUCKETS_PER_GROUP);
    }
    for (i = PARTICLE_BUCKETS_PER_GROUP; i < PARTICLE_BUCKET_COUNT; i++) {
        if (GC_FALLS_THROUGH(buckets[i].first != NULL)) {
            if (GC_FALLS_THROUGH(second_head == NULL))
                second_head = buckets[i].first;
            else
                second_tail->next = buckets[i].first;
            second_tail = buckets[i].last;
        }
        UNROLLED_TURN_PATH(i, PARTICLE_BUCKET_COUNT);
    }

    sorted = NULL;
    if (GC_FALLS_THROUGH(first_tail != NULL)) {
        sorted = first_head;
        first_tail->next = second_head;
    }
    if (GC_FALLS_THROUGH(second_tail != NULL)) {
        if (GC_FALLS_THROUGH(sorted == NULL))
            sorted = second_head;
        second_tail->next = NULL;
    }
    ps_particle_lists[link_no] = sorted;
    ps_list_second_group[link_no] = second_head;
    *first_group = first_head;
    *second_group = second_head;
    return sorted;
}
