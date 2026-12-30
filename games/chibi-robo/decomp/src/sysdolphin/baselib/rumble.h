/* HSD rumble (sysdolphin, rumble.c): types of the unit, shared by rumble.c and its clang companion rumble_exports.cpp.
 *
 * The names are this project's [hypothesis]. Layout read in this game's code (both versions), checked by static asserts
 * in rumble_exports.cpp. */
#ifndef HSD_RUMBLE_H
#define HSD_RUMBLE_H

#include "decomp/gcsrc.h"
#include "controller.h"

/* The rumble of a controller port (0xC bytes). The commands are RUMBLE_... [hypothesis on the names]. */
typedef struct HSD_RumbleChannel {
    BE(u8) motor_command;   /* given to the motor last */
    BE(u8) next_command;    /* what the lists of the port ask for at this read */
    BE(u8) default_command; /* what the port does when no list asks for anything */
    BE(u8) padding_a;       /* the paddings are named: the original's copy of the structure writes them */
    BE(u16) list_count;     /* lists that play on the port */
    BE(u8) padding_b[2];
    PTR(HSD_PadRumbleNode) list;
} HSD_RumbleChannel;

/* Commands of a port: the motor stopped at once, stopped, on. */
enum { RUMBLE_STOP_HARD = 0, RUMBLE_STOP = 1, RUMBLE_ON = 2 };

/* Commands of the console's controller library (PADControlMotor). */
enum { PAD_MOTOR_STOP = 0, PAD_MOTOR_RUMBLE = 1, PAD_MOTOR_STOP_HARD = 2 };

#endif /* HSD_RUMBLE_H */
