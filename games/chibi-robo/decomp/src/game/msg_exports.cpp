// Clang companion of msg.cpp (the window that shows the messages): binds the unit's data to guest memory, compiles the
// unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never
// compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_msg {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MSG_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MSG_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MSG_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MSG_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MSG_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef MSG_VTABLE

#include "msg.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(sizeof(MessageCharacter) == 0x2AC && sizeof(MessageColor) == 3, "guest layout of the window's parts");
static_assert(offsetof(MessageWindow, word_804) == 0x804 && offsetof(MessageWindow, word_898) == 0x898 &&
                  offsetof(MessageWindow, options) == 0x8A4 && offsetof(MessageWindow, characters) == 0x15EE &&
                  offsetof(MessageWindow, word_4450c) == 0x4450C && offsetof(MessageWindow, word_44518) == 0x44518 &&
                  offsetof(MessageWindow, vec_44524) == 0x44524 && offsetof(MessageWindow, line_height) == 0x44570 &&
                  offsetof(MessageWindow, color) == 0x44578 && offsetof(MessageWindow, float_44584) == 0x44584 &&
                  offsetof(MessageWindow, word_4458c) == 0x4458C && offsetof(MessageWindow, word_445ac) == 0x445AC &&
                  offsetof(MessageWindow, word_445c0) == 0x445C0 && offsetof(MessageWindow, float_445c8) == 0x445C8 &&
                  offsetof(MessageWindow, word_445d0) == 0x445D0 && offsetof(MessageWindow, colors) == 0x445DC &&
                  offsetof(MessageWindow, word_445e8) == 0x445E8 && offsetof(MessageWindow, word_445f8) == 0x445F8 &&
                  offsetof(MessageWindow, x) == 0x44600 && offsetof(MessageWindow, vec_4460c) == 0x4460C,
              "guest layout of MessageWindow");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Vec, global_id::msg_message_window_first_offset> message_window_first_offset_global{};
#define message_window_first_offset (*message_window_first_offset_global)
constexpr gc::global<Vec, global_id::msg_message_window_place_offset> message_window_place_offset_global{};
#define message_window_place_offset (*message_window_place_offset_global)
constexpr gc::global<gc::array<BE(u32), 10>, global_id::msg_message_window_color> message_window_color_global{};
#define message_window_color (*message_window_color_global)
constexpr gc::global<BE(f32), global_id::msg_float_nan> float_nan_global{};
#define C_LIBRARY_NAN (*float_nan_global)

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

#include "msg.cpp"

#undef message_window_first_offset
#undef message_window_place_offset
#undef message_window_color
#undef C_LIBRARY_NAN
#undef UNROLLED_LOOP_PATH

} // namespace game_msg

GC_DECOMP_EXPORT(message_window_reset_place, game_msg::MessageWindow_ResetPlace, gc::abi::flag_none);
GC_DECOMP_EXPORT(message_window_init, game_msg::MessageWindow_Init, gc::abi::flag_path_marked);
