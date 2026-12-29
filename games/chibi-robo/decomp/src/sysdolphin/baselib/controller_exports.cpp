// Clang companion of controller.c (HSD controllers): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_controller {

#include "controller.h"

static_assert(sizeof(HSD_PadLibraryData) == 0x34 && offsetof(HSD_PadLibraryData, queue_type) == 4 &&
                  offsetof(HSD_PadLibraryData, reset_requested) == 0x2B,
              "size of the state of the library, offsets read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_PadLibraryData, global_id::hsd_video_state> pad_library_data_global{};
#define pad_library_data (*pad_library_data_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CONTROLLER_GUEST(result, name, id)                                                                            \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
CONTROLLER_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
CONTROLLER_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
#undef CONTROLLER_GUEST

#include "controller.c"

#undef pad_library_data

} // namespace hsd_controller

GC_DECOMP_EXPORT(hsd_pad_set_queue_type, hsd_controller::HSD_PadSetQueueType, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_is_reset_requested, hsd_controller::HSD_VIIsResetRequested, gc::abi::flag_none);
