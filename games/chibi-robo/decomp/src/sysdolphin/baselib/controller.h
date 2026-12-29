/* HSD controllers (sysdolphin, controller.c): types of the unit, shared by controller.c and its clang companion
 * controller_exports.cpp.
 *
 * The names are this project's, from what the code does with each field [hypothesis]. Layout read in this game's code
 * (both versions): offsets checked by static asserts in controller_exports.cpp. */
#ifndef HSD_CONTROLLER_H
#define HSD_CONTROLLER_H

#include "decomp/gcsrc.h"

/* The state of the controller library (0x34 bytes). The not_described fields are not read by the functions written so
 * far [hypothesis: their content and their split]. The function after the read of the controllers sets
 * reset_switch_held while the console's reset switch is pressed and, once it is released, sets reset_requested and
 * clears reset_switch_held [verified by reading the US disassembly only]. */
typedef struct HSD_PadLibraryData {
    BE(u8) not_described_at_start[4];
    BE(u8) queue_type; /* [hypothesis: what the queue of controller states does when it is full] */
    BE(u8) not_described_after_queue_type[0x25];
    BE(u8) reset_switch_held;
    BE(u8) reset_requested;
    BE(u8) not_described_at_end[8];
} HSD_PadLibraryData;

#endif /* HSD_CONTROLLER_H */
