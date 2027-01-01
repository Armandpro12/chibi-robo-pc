// Clang companion of xobjdemo.cpp (the demo scenes' object): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjdemo {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "xobjdemo.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjDemo, word_980) == 0x980 && offsetof(XObjDemo, word_b1c) == 0xB1C &&
                  offsetof(XObjDemo, words_25e4) == 0x25E4,
              "guest layout of XObjDemo");
static_assert(offsetof(CardScreen, selects_latest) == 0x37A8 &&
                  offsetof(CardScreen, message_offset) == 0x37CC && offsetof(CardScreen, card_result) == 0x37D8 &&
                  offsetof(CardScreen, byte_37e1) == 0x37E1 && offsetof(CardScreen, float_37e8) == 0x37E8 &&
                  offsetof(CardScreen, selected_slot) == 0x37F8 && sizeof(CardScreen) == 0x3800,
              "guest layout of the card's screen");
static_assert(sizeof(OSCalendarTime) == 0x28 && offsetof(SaveSlot, time) == 0x2C, "guest layout of a date");
static_assert(sizeof(SaveSlot) == 0xCC && offsetof(SaveSlot, word_90) == 0x90 && offsetof(SaveSlot, word_a8) == 0xA8 &&
                  sizeof(SaveSlotSummary) == 0x48 && offsetof(SaveSlotSummary, hours) == 0x20 &&
                  offsetof(SaveSlotSummary, word_40) == 0x40,
              "guest layout of the save file's slots");
static_assert(offsetof(DemoStateMethods, methods) == 0x1B4 && sizeof(DemoStateMethods) == 0x2EC,
              "guest layout of the states' methods");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<gc::array<SaveSlotSummary, 3>, global_id::xobjdemo_save_slot_summaries>
    save_slot_summaries_global{};
constexpr gc::global<DemoStateMethods, global_id::xobjdemo_demo_state_methods> demo_state_methods_global{};
#define MainGame (*MainGame_global)
#define save_slot_summaries (*save_slot_summaries_global)
#define demo_state_methods (*demo_state_methods_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define XOBJDEMO_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
XOBJDEMO_GUEST(void, XObj_Reset, global_id::x_obj_reset)
XOBJDEMO_GUEST(s32, SaveSlot_IsValid, global_id::save_slot_is_valid)
XOBJDEMO_GUEST(s64, OSCalendarTimeToTicks, global_id::os_calendar_time_to_ticks)
#undef XOBJDEMO_GUEST

// A number of 64 bits is passed in two registers.
constexpr gc::guest_function<global_id::os_ticks_to_calendar_time> OSTicksToCalendarTime_function{};
static void OSTicksToCalendarTime(s64 ticks, PTR(OSCalendarTime) calendar) {
    gcsrc::call_guest<void>(OSTicksToCalendarTime_function.address(),
                            gcsrc::register_pair{static_cast<gc::u64>(ticks)}, calendar);
}
constexpr gc::guest_function<global_id::menu_index_of_latest> Menu_IndexOfLatest_function{};
static s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third) {
    return gcsrc::call_guest<s32>(Menu_IndexOfLatest_function.address(),
                                  gcsrc::register_pair{static_cast<gc::u64>(first)},
                                  gcsrc::register_pair{static_cast<gc::u64>(second)},
                                  gcsrc::register_pair{static_cast<gc::u64>(third)});
}

// A quarter of the console's bus frequency (162 MHz): the runtime writes the same one when the game starts.
#define TICKS_PER_SECOND (162000000u / 4)

// The original gives Menu_IndexOfLatest what the stack holds for a slot not in use: the array lies where its own does,
// 8 bytes above r1 in a frame of 0x60 bytes.
#define UNSET_TIMES(name)                                                                                              \
    using SlotTimes = gc::array<BE(s64), SCREEN_SLOT_COUNT>;                                                           \
    GC_GUEST_LOCAL_AT(SlotTimes, name, 0x58)

// The original's branches of CardScreen_CheckRead's two switches (GC_PATH_SWITCH), in its order (signed compares).
static s32 card_state_path(s32 state) {
    if (GC_TAKEN(state == 4))
        return state;
    if (GC_TAKEN(state >= 4)) {
        GC_TAKEN(state >= 16);
        return state;
    }
    if (GC_TAKEN(state == 0))
        return state;
    GC_TAKEN(state >= 0);
    return state;
}

static s32 card_result_path(s32 result) {
    if (GC_TAKEN(result >= -14)) {
        GC_TAKEN(result >= 1);
        return result;
    }
    GC_TAKEN(result == -128);
    return result;
}

#include "xobjdemo.cpp"

#undef MainGame
#undef save_slot_summaries
#undef demo_state_methods
#undef TICKS_PER_SECOND
#undef UNSET_TIMES

} // namespace game_xobjdemo

GC_DECOMP_EXPORT(x_obj_demo_reset, game_xobjdemo::XObjDemo_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(card_screen_check_read_all, game_xobjdemo::CardScreen_CheckReadAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(card_screen_check_read, game_xobjdemo::CardScreen_CheckRead, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjdemo_cpp, game_xobjdemo::__sinit_xobjdemo_cpp, gc::abi::flag_none);
