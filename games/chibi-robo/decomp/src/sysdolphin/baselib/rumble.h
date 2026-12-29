/* HSD rumble (sysdolphin, rumble.c): types of the unit, shared by rumble.c and its clang companion rumble_exports.cpp.
 *
 * The names are this project's [hypothesis]. Layout read in this game's code (both versions), checked by static asserts
 * in rumble_exports.cpp. */
#ifndef HSD_RUMBLE_H
#define HSD_RUMBLE_H

#include "decomp/gcsrc.h"
#include "controller.h"

/* The rumble of a controller port (0xC bytes) [hypothesis: only cleared here, the roles are not known]. */
typedef struct HSD_RumbleChannel {
    BE(u32) first_word;
    BE(u32) second_word;
    BE(u32) third_word;
} HSD_RumbleChannel;

#endif /* HSD_RUMBLE_H */
