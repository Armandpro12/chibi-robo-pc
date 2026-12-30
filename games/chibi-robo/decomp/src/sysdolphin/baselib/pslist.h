/* HSD particle lists (sysdolphin, pslist.c): types of the unit, shared by pslist.c and its clang companion
 * pslist_exports.cpp.
 *
 * The names are this project's [hypothesis], except PS_NUM_LINK, which an assertion of the unit gives. Layout read in
 * this game's code (both versions), checked by static asserts in pslist_exports.cpp. */
#ifndef HSD_PSLIST_H
#define HSD_PSLIST_H

#include "decomp/gcsrc.h"
#include "psdisp.h"

/* Number of lists of particles. */
#define PS_NUM_LINK 16

/* HSD_Particle.kind: the particle goes in the first group of its sorted list; the bits whose change starts another run
 * of particles (the group and a number from 0 to 7) [hypothesis on the names, from the effect here]. */
enum { PARTICLE_FIRST_GROUP = 0x8, PARTICLE_SORT_KEY = 0xE000008 };

/* A sorted list is made of buckets: one for each number of the first group, then one for each of the second. */
#define PARTICLE_BUCKETS_PER_GROUP 8
#define PARTICLE_BUCKET_COUNT 16

/* The particles of a bucket, chained. */
typedef struct ParticleBucket {
    PTR(HSD_Particle) first;
    PTR(HSD_Particle) last;
} ParticleBucket;

#if GC_ORIGINAL_COMPILER
typedef ParticleBucket ParticleBuckets[PARTICLE_BUCKET_COUNT];
#else
using ParticleBuckets = ::gc::array<ParticleBucket, PARTICLE_BUCKET_COUNT>;
#endif

#endif /* HSD_PSLIST_H */
