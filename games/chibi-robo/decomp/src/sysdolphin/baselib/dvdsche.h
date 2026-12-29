/* HSD disc reading scheduler (sysdolphin, dvdsche.c): types of the unit, shared by dvdsche.c and its clang companion
 * dvdsche_exports.cpp.
 *
 * Names are this project's [hypothesis]; "streaming" is the original's word, read in its assertions. The layout is
 * read in this game's code (both versions) and checked by static asserts in dvdsche_exports.cpp. */
#ifndef HSD_DVDSCHE_H
#define HSD_DVDSCHE_H

#include "decomp/gcsrc.h"

/* Function called for a streaming slot [hypothesis: neither its arguments nor its result were read]. */
typedef void HSD_DVDScheSlotFunc(void);

/* A streaming slot (0xC bytes). */
typedef struct HSD_DVDScheSlot {
    BE(u32) first_word_not_used_here;
    PTR(HSD_DVDScheSlotFunc) callback;
    BE(u32) last_word_not_used_here;
} HSD_DVDScheSlot;

#define DVDSCHE_SLOT_MAX 4

#endif /* HSD_DVDSCHE_H */
