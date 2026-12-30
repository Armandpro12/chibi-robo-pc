// Clang companion of controller.c (HSD controllers): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_controller {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "controller.h"

static_assert(sizeof(HSD_PadLibraryData) == 0x34 && offsetof(HSD_PadLibraryData, queue_type) == 4 &&
                  offsetof(HSD_PadLibraryData, reset_requested) == 0x2B,
              "size of the state of the library, offsets read in the original code");

static_assert(offsetof(HSD_PadLibraryData, queue) == 8 && offsetof(HSD_PadLibraryData, repeat_start) == 0xC &&
                  offsetof(HSD_PadLibraryData, stick_to_buttons_off) == 0x14 &&
                  offsetof(HSD_PadLibraryData, stick_button_threshold) == 0x15 &&
                  offsetof(HSD_PadLibraryData, stick_button_overlap) == 0x18 &&
                  offsetof(HSD_PadLibraryData, clamp_off) == 0x1C && offsetof(HSD_PadLibraryData, stick_max) == 0x1E &&
                  offsetof(HSD_PadLibraryData, analog_lr_shift) == 0x20 &&
                  offsetof(HSD_PadLibraryData, analog_ab_shift) == 0x23 &&
                  offsetof(HSD_PadLibraryData, stick_scale) == 0x26 &&
                  offsetof(HSD_PadLibraryData, cross_mode) == 0x29 &&
                  offsetof(HSD_PadLibraryData, rumble_list_count) == 0x2C,
              "offsets of the settings read in the original code");
static_assert(offsetof(HSD_PadLibraryData, queue_size) == 0 && offsetof(HSD_PadLibraryData, queue_read_index) == 1 &&
                  offsetof(HSD_PadLibraryData, queue_write_index) == 2 &&
                  offsetof(HSD_PadLibraryData, queue_count) == 3 &&
                  offsetof(HSD_PadLibraryData, reset_switch_held) == 0x2A,
              "offsets of the queue and of the reset switch read in the original code");
static_assert(sizeof(HSD_PadStatus) == 0x44 && offsetof(HSD_PadStatus, trigger) == 8 &&
                  offsetof(HSD_PadStatus, repeat) == 0xC && offsetof(HSD_PadStatus, release) == 0x10 &&
                  offsetof(HSD_PadStatus, repeat_count) == 0x14 && offsetof(HSD_PadStatus, stick_x) == 0x18 &&
                  offsetof(HSD_PadStatus, analog_l) == 0x1C && offsetof(HSD_PadStatus, normal_stick_x) == 0x20 &&
                  offsetof(HSD_PadStatus, normal_analog_b) == 0x3C &&
                  offsetof(HSD_PadStatus, cross_direction) == 0x40 && offsetof(HSD_PadStatus, can_rumble) == 0x41 &&
                  offsetof(HSD_PadStatus, error) == 0x42,
              "size and field offsets of the state of a controller read in the original code");
static_assert(sizeof(HSD_PadRawStatus) == 0xC && offsetof(HSD_PadRawStatus, error) == 0xA &&
                  sizeof(HSD_PadQueueEntry) == 0x34 && offsetof(HSD_PadQueueEntry, rumble_channels) == 0x30,
              "layout of a read of the controllers in the queue");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_PadLibraryData, global_id::hsd_video_state> pad_library_data_global{};
#define pad_library_data (*pad_library_data_global)
constexpr gc::global<gc::array<HSD_PadStatus, PAD_CHANNELS>, global_id::hsd_controller_hsd_pad_master_status>
    pad_master_status_global{};
#define HSD_PadMasterStatus (*pad_master_status_global)
constexpr gc::global<gc::array<HSD_PadStatus, PAD_CHANNELS>, global_id::hsd_controller_hsd_pad_game_status>
    pad_game_status_global{};
#define hsd_pad_game_status (*pad_game_status_global)
constexpr gc::global<gc::array<BE(u32), PAD_CHANNELS>, global_id::hsd_controller_pad_channel_masks>
    pad_channel_masks_global{};
#define pad_channel_masks (*pad_channel_masks_global)
constexpr gc::global<HSD_PadStatus, global_id::hsd_controller_pad_status_init> pad_status_init_global{};
#define pad_status_init (*pad_status_init_global)
constexpr gc::global<HSD_PadLibraryData, global_id::hsd_controller_pad_lib_data_init> pad_lib_data_init_global{};
#define pad_lib_data_init (*pad_lib_data_init_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CONTROLLER_GUEST(result, name, id)                                                                            \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
CONTROLLER_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
CONTROLLER_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
CONTROLLER_GUEST(s32, PADInit, global_id::pad_init)
CONTROLLER_GUEST(f64, atan2, global_id::msl_atan2)
CONTROLLER_GUEST(void, HSD_PadRumbleInit, global_id::hsd_pad_rumble_init)
CONTROLLER_GUEST(void, HSD_PadRumbleInterpret, global_id::hsd_pad_rumble_interpret)
CONTROLLER_GUEST(u32, PADRead, global_id::pad_read)
CONTROLLER_GUEST(s32, PADReset, global_id::pad_reset)
CONTROLLER_GUEST(s32, OSGetResetSwitchState, global_id::os_get_reset_switch_state)
#undef CONTROLLER_GUEST

// --- the original's branches the source does not show ---------------------------------------------------------------
// A loop of a known number of turns: no test before the first one, taken at the end of each one but the last.
#define KNOWN_TURNS(first_turn, condition) ((first_turn) || GC_TAKEN(condition))
// The copy of a state of a controller (0x44 bytes): a loop of 8 turns of two words, then the last word.
static void status_copy_path() {
    for (s32 turn = 0; turn < 8; turn++)
        GC_TAKEN(turn + 1 < 8);
}
#define STATUS_COPY_PATH() status_copy_path()
// The switches on clamp_off and stick_to_buttons_off: zero (the sticks are read), else past them.
static s32 zero_path(s32 value) {
    GC_TAKEN(value == 0);
    return value;
}
// The switch on queue_type: PAD_QUEUE_DROP_OLDEST, then above it past the last type, then below it
// PAD_QUEUE_MERGE_OLDEST.
static s32 queue_type_path(s32 type) {
    if (GC_TAKEN(type == PAD_QUEUE_DROP_OLDEST))
        return type;
    if (GC_TAKEN(type >= PAD_QUEUE_DROP_OLDEST)) {
        GC_TAKEN(type >= PAD_QUEUE_DROP_NEW + 1);
        return type;
    }
    GC_TAKEN(type >= PAD_QUEUE_MERGE_OLDEST);
    return type;
}
// The switch on cross_mode: PAD_CROSS_HORIZONTAL_FIRST, then above it past the last mode, then below it PAD_CROSS_ALL,
// then PAD_CROSS_VERTICAL_FIRST.
static s32 cross_mode_path(s32 mode) {
    if (GC_TAKEN(mode == PAD_CROSS_HORIZONTAL_FIRST))
        return mode;
    if (GC_TAKEN(mode >= PAD_CROSS_HORIZONTAL_FIRST)) {
        GC_TAKEN(mode >= PAD_CROSS_KEEP_LAST + 1);
        return mode;
    }
    if (GC_TAKEN(mode == PAD_CROSS_ALL))
        return mode;
    GC_TAKEN(mode >= PAD_CROSS_ALL);
    return mode;
}

#include "controller.c"

#undef KNOWN_TURNS
#undef STATUS_COPY_PATH
#undef pad_library_data
#undef HSD_PadMasterStatus
#undef hsd_pad_game_status
#undef pad_channel_masks
#undef pad_status_init
#undef pad_lib_data_init

} // namespace hsd_controller

GC_DECOMP_EXPORT(hsd_pad_set_queue_type, hsd_controller::HSD_PadSetQueueType, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_is_reset_requested, hsd_controller::HSD_VIIsResetRequested, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_pad_renew_raw_status, hsd_controller::HSD_PadRenewRawStatus, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_clamp_sticks, hsd_controller::HSD_PadClampSticks, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_stick_to_buttons, hsd_controller::HSD_PadStickToButtons, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_renew_master_status, hsd_controller::HSD_PadRenewMasterStatus, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_renew_game_status, hsd_controller::HSD_PadRenewGameStatus, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pad_init, hsd_controller::HSD_PadInit, gc::abi::flag_path_marked);
