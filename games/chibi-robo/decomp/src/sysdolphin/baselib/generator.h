/* HSD particle generators (sysdolphin, generator.c): types of the unit, shared by generator.c, psappsrt.c and their
 * clang companions.
 *
 * The names of the fields are this project's, from what the code does with each one [hypothesis]. Layout read in this
 * game's code (both versions): offsets checked by static asserts in generator_exports.cpp. */
#ifndef HSD_GENERATOR_H
#define HSD_GENERATOR_H

#include "decomp/gcsrc.h"

struct HSD_psAppSRT; /* psappsrt.h */

/* A source of particles (0x94 bytes, the size psInitGenerator allocates). */
typedef struct HSD_Generator {
    PTR(struct HSD_Generator) next;
    BE(u8) fields_not_used_after_next[0x18];
    BE(u16) id;                      /* copied into the transform it creates [hypothesis: identifies the effect] */
    BE(u8) fields_not_used_after_id[0x36];
    PTR(struct HSD_psAppSRT) appsrt; /* the transform it follows, null if none */
    BE(u8) fields_not_used_at_end[0x3C];
} HSD_Generator;

#endif /* HSD_GENERATOR_H */
