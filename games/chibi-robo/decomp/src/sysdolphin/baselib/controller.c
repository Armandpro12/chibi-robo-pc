/* HSD controllers (sysdolphin/baselib/controller.c): the queue of the reads of the controllers, turned into the states
 * the game reads: one copy that follows the queue (master), one renewed on the game's demand (game). The values of the
 * sticks and of the analog buttons are clamped and scaled, the sticks give direction buttons, held buttons repeat. Also
 * whether the console's reset switch asked for a reset.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * controller_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's data are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. HSD_PadRenewMasterStatus,
 * HSD_PadRenewGameStatus and HSD_PadInit: doldecomp/melee's sysdolphin (names only, project rules) [hypothesis]; the
 * other names are this project's, from the effect of the function [hypothesis]; HSD_VIIsResetRequested was first placed
 * in video.c, before the bounds of the units were known. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "controller.h"
#include "mtx.h"

#if GC_ORIGINAL_COMPILER
/* The bit of each controller port in a set of channels. */
const u32 pad_channel_masks[PAD_CHANNELS] = { 0x80000000, 0x40000000, 0x20000000, 0x10000000 };

/* The state of a controller, and that of the library, before the first read. */
HSD_PadStatus pad_status_init = {
    0, 0, 0, 0, 0, 0,                               /* buttons */
    0, 0, 0, 0, 0, 0, 0, 0,                         /* sticks and analog buttons */
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, /* scaled */
    PAD_CROSS_WAS_VERTICAL
};
HSD_PadLibraryData pad_lib_data_init = {
    0, 0, 0, 0, 0, { 0, 0, 0 }, NULL, /* queue */
    45, 8,                            /* repeat */
    0, 30, { 0, 0 }, 0.0f,            /* direction buttons of the sticks */
    0, 0, 127, 0,                     /* clamping of the sticks, */
    0, 255, 0, 0, 255, 0,             /* of the analog buttons */
    127, 255, 255,                    /* scales */
    PAD_CROSS_ALL
};

/* Zero-initialised data of the unit: the state of the library, and the two states of each controller. */
HSD_PadLibraryData pad_library_data;
HSD_PadStatus HSD_PadMasterStatus[PAD_CHANNELS];
HSD_PadStatus hsd_pad_game_status[PAD_CHANNELS];

/* Functions of other units and libraries this unit calls. */
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
s32 PADInit(void);
f64 atan2(f64 y, f64 x);
void HSD_PadRumbleInit(u16 list_count, HSD_PadRumbleNode* list);
void HSD_PadRumbleInterpret(void);
u32 PADRead(HSD_PadRawStatus* status);
s32 PADReset(u32 channels);
s32 OSGetResetSwitchState(void);

/* The condition of a loop whose number of turns is known: the original tests it at the end of each turn only. */
#define KNOWN_TURNS(first_turn, condition) (condition)
/* The branches of the loop that copies a state of a controller, two words at a time (see the companion). */
#define STATUS_COPY_PATH() ((void)0)
#endif

/* Radians. */
#define PAD_HALF_PI 1.5707963705062866f
#define PAD_QUARTER_PI 0.7853981633974483
#define PAD_THREE_QUARTERS_PI 2.356194490192345
/* Keeps a division by the length of a stick's move away from zero. */
#define PAD_FLT_EPSILON 1e-10f

/* Sets the type of the queue of controller states. */
void HSD_PadSetQueueType(s32 type)
{
    s32 enabled = OSDisableInterrupts();

    pad_library_data.queue_type = type;
    OSRestoreInterrupts(enabled);
}

/* 1 once the reset switch has been pressed and released, 0 before (computed without a branch). */
s32 HSD_VIIsResetRequested(void)
{
    return pad_library_data.reset_requested != 0;
}

/* Adds a read of the controllers to the queue. When the queue is full, its type says what is lost: the oldest read,
 * whose buttons go into the next one (or into the new one when the queue holds a single read); the oldest read; the new
 * one. Only inlined in the original. */
static inline void push_queue_entry(PTR(HSD_PadLibraryData) library, PTR(HSD_PadQueueEntry) read)
{
    PTR(HSD_PadQueueEntry) entry = GC_ADDRESS_OF(library->queue[library->queue_write_index]);
    PTR(HSD_PadQueueEntry) oldest;
    s32 i;

    if (GC_FALLS_THROUGH(library->queue_count == library->queue_size)) {
        switch (GC_PATH_SWITCH(library->queue_type, queue_type_path)) {
        case PAD_QUEUE_MERGE_OLDEST:
            library->queue_read_index = (library->queue_read_index + 1) % library->queue_size;
            oldest = GC_ADDRESS_OF(library->queue[library->queue_read_index]);
            if (GC_FALLS_THROUGH(library->queue_size != 1)) {
                for (i = 0; i < PAD_CHANNELS; i++) /* unrolled in the original: no branch */
                    oldest->status[i].button = entry->status[i].button | oldest->status[i].button;
            } else {
                for (i = 0; i < PAD_CHANNELS; i++) /* unrolled too */
                    read->status[i].button = read->status[i].button | oldest->status[i].button;
            }
            break;
        case PAD_QUEUE_DROP_OLDEST:
            library->queue_read_index = (library->queue_read_index + 1) % library->queue_size;
            break;
        case PAD_QUEUE_DROP_NEW:
            return;
        }
    } else {
        library->queue_count++;
    }
    *entry = *read;
    library->queue_write_index = (library->queue_write_index + 1) % library->queue_size;
}

/* Reads the controllers, once the rumble of each one is renewed: the read goes into the queue, the ports without a
 * controller are reset, and the reset switch is followed (a reset is asked for when it is released). */
void HSD_PadRenewRawStatus(void)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    /* the padding byte of each status is never set, and goes into the queue as the stack held it */
    GC_GUEST_LOCAL_AT(HSD_PadQueueEntry, read, 0x48);
    u32 missing_channels;
    s32 i;

    HSD_PadRumbleInterpret();
    read.rumble_channels = PADRead(GC_ADDRESS_OF(read.status[0]));
    push_queue_entry(library, GC_ADDRESS_OF(read));

    missing_channels = 0;
    for (i = 0; i < PAD_CHANNELS; i++) { /* unrolled in the original: no branch but the test */
        if (GC_FALLS_THROUGH(read.status[i].error == PAD_ERROR_NO_CONTROLLER))
            missing_channels |= pad_channel_masks[i];
    }
    if (GC_FALLS_THROUGH(missing_channels != 0))
        PADReset(missing_channels);

    if (GC_FALLS_THROUGH(OSGetResetSwitchState() != 0)) {
        library->reset_switch_held = 1;
    } else if (GC_FALLS_THROUGH(library->reset_switch_held != 0)) {
        library->reset_requested = 1;
        library->reset_switch_held = 0;
    }
}

/* sqrt of a float, computed in line as the C library's header does (see mtx.c): three Newton steps from the CPU's
 * estimate of 1 / sqrt(x), in double precision, then x times the result rounded to single precision (through memory).
 * x itself when it is not above zero. */
static inline f32 SquareRoot(f32 x)
{
    volatile f32 root;
    f64 estimate;

    if (GC_FALLS_THROUGH(x > 0.0f)) {
        estimate = MTX_FRSQRTE(x);
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        root = GC_FRSP(GC_FMUL(x, estimate));
        return root;
    }
    return x;
}

/* The length of a stick's move, the two squares rounded before the sum. */
static inline f32 stick_length(PTR(BE(s8)) x, PTR(BE(s8)) y)
{
    f32 square_x = GC_FMULS((f32)*x, (f32)*x);
    f32 square_y = GC_FMULS((f32)*y, (f32)*y);

    return SquareRoot(GC_FADDS(square_x, square_y));
}

/* Clamps the move of a stick, direction kept: nothing under `min`, `max` at most, then `min` taken off if `shift` is 1.
 * Only inlined in the original. */
static inline void clamp_stick(PTR(BE(s8)) x, PTR(BE(s8)) y, u8 shift, s8 min, s8 max)
{
    f32 length = stick_length(x, y);

    if (GC_FALLS_THROUGH(length < (f32)min)) {
        *y = 0;
        *x = 0;
    } else {
        if (GC_FALLS_THROUGH(length > (f32)max)) {
            *x = (s8)GC_FCTIWZ(MTX_FDIVS(GC_FMULS((f32)*x, (f32)max), length));
            *y = (s8)GC_FCTIWZ(MTX_FDIVS(GC_FMULS((f32)*y, (f32)max), length));
            length = stick_length(x, y);
        }
        if (GC_FALLS_THROUGH(shift == 1) && GC_FALLS_THROUGH(length > PAD_FLT_EPSILON)) {
            *x = (s8)GC_FCTIWZ(GC_FSUBS((f32)*x, MTX_FDIVS(GC_FMULS((f32)*x, (f32)min), length)));
            *y = (s8)GC_FCTIWZ(GC_FSUBS((f32)*y, MTX_FDIVS(GC_FMULS((f32)*y, (f32)min), length)));
        }
    }
}

/* The same for an analog button. Only inlined in the original. */
static inline void clamp_analog(PTR(BE(u8)) value, u8 shift, u8 min, u8 max)
{
    if (GC_FALLS_THROUGH(*value < min)) {
        *value = 0;
    } else {
        if (GC_FALLS_THROUGH(*value > max))
            *value = max;
        if (GC_FALLS_THROUGH(shift == 1))
            *value -= min;
    }
}

/* NonMatching (CodeWarrior): the original schedules a few conversions to float in another order. */
/* Clamps the values of a controller to the bounds of the library; clamp_off keeps those of the sticks as they are. */
void HSD_PadClampSticks(PTR(HSD_PadStatus) status)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);

    switch (GC_PATH_SWITCH((s32)library->clamp_off, zero_path)) {
    case 0:
        clamp_stick(GC_ADDRESS_OF(status->stick_x), GC_ADDRESS_OF(status->stick_y), library->stick_shift,
                    library->stick_min, library->stick_max);
        clamp_stick(GC_ADDRESS_OF(status->sub_stick_x), GC_ADDRESS_OF(status->sub_stick_y), library->stick_shift,
                    library->stick_min, library->stick_max);
        break;
    }
    clamp_analog(GC_ADDRESS_OF(status->analog_l), library->analog_lr_shift, library->analog_lr_min,
                 library->analog_lr_max);
    clamp_analog(GC_ADDRESS_OF(status->analog_r), library->analog_lr_shift, library->analog_lr_min,
                 library->analog_lr_max);
    clamp_analog(GC_ADDRESS_OF(status->analog_a), library->analog_ab_shift, library->analog_ab_min,
                 library->analog_ab_max);
    clamp_analog(GC_ADDRESS_OF(status->analog_b), library->analog_ab_shift, library->analog_ab_min,
                 library->analog_ab_max);
}

/* The angle of (x, y) in radians: straight up or down when x is zero. Only inlined in the original. */
static inline f32 angle_of(s8 x, s8 y)
{
    if (GC_FALLS_THROUGH(0.0f == (f32)x)) {
        if (GC_FALLS_THROUGH((f32)y >= 0.0f))
            return PAD_HALF_PI;
        else
            return -PAD_HALF_PI;
    }
    return GC_FRSP(atan2((f64)y, (f64)x));
}

/* Adds the direction buttons a stick gives to the buttons of its controller, once it is far enough from its center: one
 * for each quarter turn, two where the quarters overlap. Only inlined in the original. */
static inline void stick_to_buttons(PTR(HSD_PadStatus) status, s8 x, s8 y, u32 up, u32 down, u32 left, u32 right)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    f32 length = SquareRoot(MTX_FMADDS((f32)x, (f32)x, GC_FMULS((f32)y, (f32)y)));
    f32 angle = angle_of(x, y);
    f32 overlap = GC_FMULS(0.5f, library->stick_button_overlap);

    if (GC_TAKEN(length < (f32)library->stick_button_threshold))
        return;
    if (GC_FALLS_THROUGH(angle < GC_FADD(-PAD_THREE_QUARTERS_PI, overlap)))
        status->button |= left;
    if (GC_FALLS_THROUGH(angle >= MTX_FSUB(-PAD_THREE_QUARTERS_PI, overlap)) &&
        GC_FALLS_THROUGH(angle <= GC_FADD(-PAD_QUARTER_PI, overlap)))
        status->button |= down;
    if (GC_FALLS_THROUGH(angle > MTX_FSUB(-PAD_QUARTER_PI, overlap)) &&
        GC_FALLS_THROUGH(angle < GC_FADD(PAD_QUARTER_PI, overlap)))
        status->button |= right;
    if (GC_FALLS_THROUGH(angle >= MTX_FSUB(PAD_QUARTER_PI, overlap)) &&
        GC_FALLS_THROUGH(angle <= GC_FADD(PAD_THREE_QUARTERS_PI, overlap)))
        status->button |= up;
    if (GC_FALLS_THROUGH(angle > MTX_FSUB(PAD_THREE_QUARTERS_PI, overlap)))
        status->button |= left;
}

/* Adds the direction buttons the two sticks give, unless stick_to_buttons_off is set. */
void HSD_PadStickToButtons(PTR(HSD_PadStatus) status)
{
    switch (GC_PATH_SWITCH((s32)pad_library_data.stick_to_buttons_off, zero_path)) {
    case 0:
        break;
    default:
        return;
    }
    stick_to_buttons(status, status->stick_x, status->stick_y, PAD_STICK_UP, PAD_STICK_DOWN, PAD_STICK_LEFT,
                     PAD_STICK_RIGHT);
    stick_to_buttons(status, status->sub_stick_x, status->sub_stick_y, PAD_SUB_STICK_UP, PAD_SUB_STICK_DOWN,
                     PAD_SUB_STICK_LEFT, PAD_SUB_STICK_RIGHT);
}

/* The values of a controller, scaled: 1.0 for the library's scales. Only inlined in the original. */
static inline void scale_values(PTR(HSD_PadStatus) status)
{
    status->normal_stick_x = MTX_FDIVS((f32)status->stick_x, (f32)pad_library_data.stick_scale);
    status->normal_stick_y = MTX_FDIVS((f32)status->stick_y, (f32)pad_library_data.stick_scale);
    status->normal_sub_stick_x = MTX_FDIVS((f32)status->sub_stick_x, (f32)pad_library_data.stick_scale);
    status->normal_sub_stick_y = MTX_FDIVS((f32)status->sub_stick_y, (f32)pad_library_data.stick_scale);
    status->normal_analog_l = MTX_FDIVS((f32)status->analog_l, (f32)pad_library_data.analog_lr_scale);
    status->normal_analog_r = MTX_FDIVS((f32)status->analog_r, (f32)pad_library_data.analog_lr_scale);
    status->normal_analog_a = MTX_FDIVS((f32)status->analog_a, (f32)pad_library_data.analog_ab_scale);
    status->normal_analog_b = MTX_FDIVS((f32)status->analog_b, (f32)pad_library_data.analog_ab_scale);
}

/* Keeps one axis of the direction buttons, as the library's cross_mode says. Only inlined in the original. */
static inline void filter_cross(PTR(HSD_PadStatus) status)
{
    switch (GC_PATH_SWITCH((s32)pad_library_data.cross_mode, cross_mode_path)) {
    case PAD_CROSS_ALL:
        break;
    case PAD_CROSS_VERTICAL_FIRST:
        if (GC_FALLS_THROUGH(status->button & PAD_BUTTON_VERTICAL))
            status->button &= ~PAD_BUTTON_HORIZONTAL;
        break;
    case PAD_CROSS_HORIZONTAL_FIRST:
        if (GC_FALLS_THROUGH(status->button & PAD_BUTTON_HORIZONTAL))
            status->button &= ~PAD_BUTTON_VERTICAL;
        break;
    case PAD_CROSS_KEEP_LAST:
        if (GC_FALLS_THROUGH(status->button & PAD_BUTTON_VERTICAL)) {
            if (GC_FALLS_THROUGH(status->button & PAD_BUTTON_HORIZONTAL)) {
                if (GC_FALLS_THROUGH(status->cross_direction == PAD_CROSS_WAS_VERTICAL))
                    status->button &= ~PAD_BUTTON_HORIZONTAL;
                else
                    status->button &= ~PAD_BUTTON_VERTICAL;
            } else {
                status->cross_direction = PAD_CROSS_WAS_VERTICAL;
            }
        } else if (GC_FALLS_THROUGH(status->button & PAD_BUTTON_HORIZONTAL)) {
            status->cross_direction = PAD_CROSS_WAS_HORIZONTAL;
        }
        break;
    }
}

/* No button, sticks at their center: the values of a controller that cannot be read. Only inlined in the original. */
static inline void clear_values(PTR(HSD_PadStatus) status)
{
    status->button = 0;
    status->sub_stick_y = 0;
    status->sub_stick_x = 0;
    status->stick_y = 0;
    status->stick_x = 0;
    status->analog_b = 0;
    status->analog_a = 0;
    status->analog_r = 0;
    status->analog_l = 0;
    status->normal_sub_stick_y = 0.0f;
    status->normal_sub_stick_x = 0.0f;
    status->normal_stick_y = 0.0f;
    status->normal_stick_x = 0.0f;
    status->normal_analog_b = 0.0f;
    status->normal_analog_a = 0.0f;
    status->normal_analog_r = 0.0f;
    status->normal_analog_l = 0.0f;
}

/* The buttons pressed, released and repeated since the read before, from button and last_button. Any change starts the
 * wait before the repeat again. Only inlined in the original. */
static inline void renew_buttons(PTR(HSD_PadLibraryData) library, PTR(HSD_PadStatus) status)
{
    status->trigger = status->button & (status->last_button ^ status->button);
    status->release = status->last_button & (status->last_button ^ status->button);
    if (GC_FALLS_THROUGH((status->last_button ^ status->button) != 0)) {
        status->repeat = status->trigger;
        status->repeat_count = library->repeat_start;
    } else if (GC_FALLS_THROUGH(--status->repeat_count != 0)) {
        status->repeat = 0;
    } else {
        status->repeat = status->button;
        status->repeat_count = library->repeat_interval;
    }
}

/* NonMatching (CodeWarrior): the original computes the place in the queue in other registers. */
/* Takes the oldest read out of the queue and renews the master state of each controller from it; nothing when the queue
 * is empty. A controller that was not ready keeps its state; another error clears it. */
void HSD_PadRenewMasterStatus(void)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    PTR(HSD_PadStatus) status = GC_ADDRESS_OF(HSD_PadMasterStatus[0]);
    PTR(HSD_PadRawStatus) raw;
    u32 rumble_channels;
    s32 i;
    s32 enabled;

    enabled = OSDisableInterrupts();
    if (GC_FALLS_THROUGH(pad_library_data.queue_count != 0)) {
        /* The entry starts with the state of the first controller. */
        raw = GC_PTR_CAST(HSD_PadRawStatus, library->queue + library->queue_read_index);
        rumble_channels = GC_PTR_CAST(HSD_PadQueueEntry, raw)->rumble_channels;
        library->queue_count--;
        library->queue_read_index = (library->queue_read_index + 1) % library->queue_size;
        for (i = 0; KNOWN_TURNS(i == 0, i < PAD_CHANNELS); i++, status++, raw++) {
            status->last_button = status->button;
            status->error = raw->error;
            status->can_rumble = (rumble_channels & pad_channel_masks[i]) != 0;
            if (GC_FALLS_THROUGH(status->error == 0)) {
                status->button = raw->button;
                status->stick_x = raw->stick_x;
                status->stick_y = raw->stick_y;
                status->sub_stick_x = raw->sub_stick_x;
                status->sub_stick_y = raw->sub_stick_y;
                status->analog_l = raw->analog_l;
                status->analog_r = raw->analog_r;
                status->analog_a = raw->analog_a;
                status->analog_b = raw->analog_b;
                GC_CALL(HSD_PadClampSticks)(status);
                GC_CALL(HSD_PadStickToButtons)(status);
                scale_values(status);
                filter_cross(status);
            } else if (GC_FALLS_THROUGH(status->error == PAD_ERROR_NOT_READY)) {
                status->error = 0;
            } else {
                clear_values(status);
            }
            renew_buttons(library, status);
        }
    }
    OSRestoreInterrupts(enabled);
}

/* Renews the game's state of each controller from the master one. */
void HSD_PadRenewGameStatus(void)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    PTR(HSD_PadStatus) master = GC_ADDRESS_OF(HSD_PadMasterStatus[0]);
    PTR(HSD_PadStatus) status = GC_ADDRESS_OF(hsd_pad_game_status[0]);
    s32 i;

    for (i = 0; KNOWN_TURNS(i == 0, i < PAD_CHANNELS); i++, master++, status++) {
        status->last_button = status->button;
        status->error = master->error;
        status->can_rumble = master->can_rumble;
        if (GC_FALLS_THROUGH(status->error == 0)) {
            status->button = master->button;
            status->stick_x = master->stick_x;
            status->stick_y = master->stick_y;
            status->sub_stick_x = master->sub_stick_x;
            status->sub_stick_y = master->sub_stick_y;
            status->analog_l = master->analog_l;
            status->analog_r = master->analog_r;
            status->analog_a = master->analog_a;
            status->analog_b = master->analog_b;
            status->normal_stick_x = master->normal_stick_x;
            status->normal_stick_y = master->normal_stick_y;
            status->normal_sub_stick_x = master->normal_sub_stick_x;
            status->normal_sub_stick_y = master->normal_sub_stick_y;
            status->normal_analog_l = master->normal_analog_l;
            status->normal_analog_r = master->normal_analog_r;
            status->normal_analog_a = master->normal_analog_a;
            status->normal_analog_b = master->normal_analog_b;
        } else {
            clear_values(status);
        }
        renew_buttons(library, status);
    }
}

/* Sets up the library: its default settings, the queue of `queue_size` reads and the pool of `rumble_list_count` rumble
 * lists given by the game, the state of each controller, then the console's controllers. */
void HSD_PadInit(u8 queue_size, PTR(HSD_PadQueueEntry) queue, u16 rumble_list_count,
                 PTR(HSD_PadRumbleNode) rumble_list)
{
    PTR(HSD_PadLibraryData) library = GC_ADDRESS_OF(pad_library_data);
    HSD_PadStatus status;
    s32 i;

    *library = pad_lib_data_init;
    library->queue_size = queue_size;
    library->queue = queue;
    HSD_PadRumbleInit(rumble_list_count, rumble_list);
    status = pad_status_init;
    STATUS_COPY_PATH();
    for (i = 0; i < PAD_CHANNELS; i++) { /* unrolled in the original: no branch */
        HSD_PadMasterStatus[i] = status;
        STATUS_COPY_PATH();
        hsd_pad_game_status[i] = status;
        STATUS_COPY_PATH();
    }
    PADInit();
}
