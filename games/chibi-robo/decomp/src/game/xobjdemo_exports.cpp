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
static_assert(offsetof(CardScreen, message_offset) == 0x37CC && offsetof(CardScreen, card_result) == 0x37D8 &&
                  offsetof(CardScreen, byte_37e1) == 0x37E1 && offsetof(CardScreen, float_37e8) == 0x37E8 &&
                  offsetof(CardScreen, selected_slot) == 0x37F8 && sizeof(CardScreen) == 0x3800,
              "guest layout of the card's screen");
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
#undef XOBJDEMO_GUEST

// The original's branches of XObjDemo_CheckCardRead's two switches (GC_PATH_SWITCH), in its order (signed compares).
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

} // namespace game_xobjdemo

GC_DECOMP_EXPORT(x_obj_demo_reset, game_xobjdemo::XObjDemo_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_demo_check_card_read, game_xobjdemo::XObjDemo_CheckCardRead, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjdemo_cpp, game_xobjdemo::__sinit_xobjdemo_cpp, gc::abi::flag_none);
