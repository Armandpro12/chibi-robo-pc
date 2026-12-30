/* HSD controllers (sysdolphin, controller.c): types of the unit, shared by controller.c, rumble.c and their clang
 * companions.
 *
 * The names are this project's, from what the code does with each field [hypothesis]. Layout read in this game's code
 * (both versions): offsets checked by static asserts in controller_exports.cpp. */
#ifndef HSD_CONTROLLER_H
#define HSD_CONTROLLER_H

#include "decomp/gcsrc.h"

/* Controller ports of the console. */
#define PAD_CHANNELS 4

/* What the console's controller library reads from a controller (its PADStatus, 0xC bytes). */
typedef struct HSD_PadRawStatus {
    BE(u16) button;
    BE(s8) stick_x;
    BE(s8) stick_y;
    BE(s8) sub_stick_x;
    BE(s8) sub_stick_y;
    BE(u8) analog_l;
    BE(u8) analog_r;
    BE(u8) analog_a;
    BE(u8) analog_b;
    BE(s8) error;
    BE(u8) padding;
} HSD_PadRawStatus;

/* One read of the four controllers, in the queue (0x34 bytes). */
typedef struct HSD_PadQueueEntry {
    HSD_PadRawStatus status[PAD_CHANNELS];
    BE(u32) rumble_channels; /* channel bits of the controllers that can rumble */
} HSD_PadQueueEntry;

/* An entry of the pool of rumble lists (0x20 bytes) [hypothesis: described only by the link rumble.c writes]. */
typedef struct HSD_PadRumbleNode {
    PTR(struct HSD_PadRumbleNode) next;
    BE(u8) fields_not_used_here[0x1C];
} HSD_PadRumbleNode;

/* The state of the controller library (0x34 bytes). HSD_PadRenewRawStatus sets
 * reset_switch_held while the console's reset switch is pressed and, once it is released, sets reset_requested and
 * clears reset_switch_held (disassembly of both versions). */
typedef struct HSD_PadLibraryData {
    BE(u8) queue_size;               /* entries of the queue */
    BE(u8) queue_read_index;
    BE(u8) queue_write_index;        /* where the next read goes */
    BE(u8) queue_count;              /* reads waiting in the queue */
    BE(u8) queue_type;               /* PAD_QUEUE_...: what is lost when the queue is full */
    BE(u8) fields_not_used_after_queue_type[3];
    PTR(HSD_PadQueueEntry) queue;
    BE(u32) repeat_start;            /* reads before a held button repeats */
    BE(u32) repeat_interval;         /* reads between two repeats */
    BE(u8) stick_to_buttons_off;     /* not zero: the sticks do not give direction buttons */
    BE(s8) stick_button_threshold;   /* distance of a stick from which it gives direction buttons */
    BE(u8) fields_not_used_after_threshold[2];
    BE(f32) stick_button_overlap;    /* the angle where two directions are given together, in radians */
    BE(u8) clamp_off;                /* not zero: the values of the sticks are not clamped */
    BE(u8) stick_shift;              /* 1: the lower bound is taken off the clamped values, as for the two others */
    BE(s8) stick_max;
    BE(s8) stick_min;
    BE(u8) analog_lr_shift;
    BE(u8) analog_lr_max;
    BE(u8) analog_lr_min;
    BE(u8) analog_ab_shift;
    BE(u8) analog_ab_max;
    BE(u8) analog_ab_min;
    BE(s8) stick_scale;              /* the values that give 1.0 */
    BE(u8) analog_lr_scale;
    BE(u8) analog_ab_scale;
    BE(u8) cross_mode;               /* PAD_CROSS_... */
    BE(u8) reset_switch_held;
    BE(u8) reset_requested;
    BE(u16) rumble_list_count;
    BE(u8) padding[2];               /* named: the original's copy of the structure writes it */
    PTR(HSD_PadRumbleNode) rumble_list;
} HSD_PadLibraryData;

/* HSD_PadLibraryData.cross_mode: what is kept of the direction buttons when both a vertical and a horizontal one are
 * held. */
enum {
    PAD_CROSS_ALL = 0,
    PAD_CROSS_VERTICAL_FIRST = 1,
    PAD_CROSS_HORIZONTAL_FIRST = 2,
    PAD_CROSS_KEEP_LAST = 3 /* the direction held alone last */
};

/* HSD_PadStatus.cross_direction. */
enum { PAD_CROSS_WAS_VERTICAL = 1, PAD_CROSS_WAS_HORIZONTAL = 2 };

/* The state of a controller (0x44 bytes). */
typedef struct HSD_PadStatus {
    BE(u32) button;                  /* PAD_BUTTON_..., held */
    BE(u32) last_button;             /* held at the read before */
    BE(u32) trigger;                 /* pressed since the read before */
    BE(u32) repeat;                  /* pressed, or repeated after a while */
    BE(u32) release;                 /* released since the read before */
    BE(s32) repeat_count;            /* reads before the next repeat */
    BE(s8) stick_x;
    BE(s8) stick_y;
    BE(s8) sub_stick_x;
    BE(s8) sub_stick_y;
    BE(u8) analog_l;
    BE(u8) analog_r;
    BE(u8) analog_a;
    BE(u8) analog_b;
    BE(f32) normal_stick_x;          /* the same values, scaled */
    BE(f32) normal_stick_y;
    BE(f32) normal_sub_stick_x;
    BE(f32) normal_sub_stick_y;
    BE(f32) normal_analog_l;
    BE(f32) normal_analog_r;
    BE(f32) normal_analog_a;
    BE(f32) normal_analog_b;
    BE(u8) cross_direction;          /* PAD_CROSS_WAS_... */
    BE(u8) can_rumble;
    BE(s8) error;                    /* 0: none; PAD_ERROR_... */
    BE(u8) padding;
} HSD_PadStatus;

/* Errors of the console's controller library: no controller in the port; the read did not end in time, the last state
 * stands. */
enum { PAD_ERROR_NO_CONTROLLER = -1, PAD_ERROR_NOT_READY = -3 };

/* HSD_PadLibraryData.queue_type: when the queue is full, the oldest read is dropped, its buttons kept in the next one;
 * it is dropped; the new read is. */
enum { PAD_QUEUE_MERGE_OLDEST = 0, PAD_QUEUE_DROP_OLDEST = 1, PAD_QUEUE_DROP_NEW = 2 };

/* Buttons: the direction buttons of the controller (console's values), then those the sticks give. */
enum {
    PAD_BUTTON_LEFT = 0x1,
    PAD_BUTTON_RIGHT = 0x2,
    PAD_BUTTON_DOWN = 0x4,
    PAD_BUTTON_UP = 0x8,
    PAD_BUTTON_HORIZONTAL = 0x3,
    PAD_BUTTON_VERTICAL = 0xC,
    PAD_STICK_UP = 0x10000,
    PAD_STICK_DOWN = 0x20000,
    PAD_STICK_LEFT = 0x40000,
    PAD_STICK_RIGHT = 0x80000,
    PAD_SUB_STICK_UP = 0x100000,
    PAD_SUB_STICK_DOWN = 0x200000,
    PAD_SUB_STICK_LEFT = 0x400000,
    PAD_SUB_STICK_RIGHT = 0x800000
};

#endif /* HSD_CONTROLLER_H */
