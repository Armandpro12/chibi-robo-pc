// Clang companion of msgdraw.cpp (the texts of a message window): binds the unit's data to guest memory and the
// functions it calls to guest code, compiles the unit inside a namespace, then exports its function to the gateway
// (same pattern as cmenu_exports.cpp). Never compiled by the original compiler.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_msgdraw {

// The vtables that the inline constructors of game.h store.
#define MSGDRAW_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MSGDRAW_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MSGDRAW_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MSGDRAW_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MSGDRAW_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef MSGDRAW_VTABLE

#include "msgdraw.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(MessageStyle, line_widths) == 0x830 && offsetof(MessageStyle, text_height) == 0x858 &&
                  offsetof(MessageStyle, width) == 0x880 && offsetof(MessageStyle, height) == 0x888,
              "guest layout of MessageStyle");
static_assert(offsetof(CharacterSprite, gc_vtable) == 0x164 && offsetof(CharacterSprite, texture) == 0x168 &&
                  offsetof(CharacterSprite, centre) == 0x17C && sizeof(CharacterSprite) == 0x188,
              "guest layout of the sprite of a character");
static_assert(offsetof(TextCharacter, sprite) == 0x100 && offsetof(TextCharacter, color) == 0x288 &&
                  offsetof(TextCharacter, word_28c) == 0x28C && offsetof(TextCharacter, angle_a) == 0x2A2 &&
                  sizeof(TextCharacter) == 0x2AC,
              "guest layout of TextCharacter");
static_assert(offsetof(MessageText, options) == 4 && offsetof(MessageText, background) == 8 &&
                  offsetof(MessageText, background_x) == 0x108 && offsetof(MessageText, background_scale_x) == 0x110 &&
                  offsetof(MessageText, word_aa8) == 0xAA8 && offsetof(MessageText, characters) == 0xAAC &&
                  offsetof(MessageText, textures) == 0x4376C && offsetof(MessageText, word_43c6c) == 0x43C6C &&
                  offsetof(MessageText, line) == 0x43C7C && offsetof(MessageText, vec_43c84) == 0x43C84 &&
                  offsetof(MessageText, x) == 0x43C90 && offsetof(MessageText, height) == 0x43CA4 &&
                  offsetof(MessageText, line_y) == 0x43CA8 && offsetof(MessageText, line_height) == 0x43CD0 &&
                  offsetof(MessageText, word_43cec) == 0x43CEC && offsetof(MessageText, word_43d0c) == 0x43D0C &&
                  offsetof(MessageText, float_43d18) == 0x43D18,
              "guest layout of MessageText");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Vec, global_id::msg_message_window_first_offset> message_window_first_offset_global{};
#define message_window_first_offset (*message_window_first_offset_global)
constexpr gc::global<gc::array<BE(u32), 10>, global_id::msg_message_window_color> message_window_color_global{};
#define message_window_color (*message_window_color_global)
constexpr gc::global<BE(f32), global_id::msg_float_nan> float_nan_global{};
#define C_LIBRARY_NAN (*float_nan_global)
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// Floating-point instructions gcsrc.h has no name for (single rounding).
#define FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define HALF(a) GC_FMULS((a), 0.5f)
#define HALF_PLUS(a, b) ::gc::fp::fmadds(GC_FP_MODE, (a), 0.5f, (b))
#define NEGATIVE(x) static_cast<f32>(::gc::fp::fneg(x))

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define MSGDRAW_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
MSGDRAW_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
MSGDRAW_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
MSGDRAW_GUEST(u16, GXGetTexObjWidth, global_id::gx_get_tex_obj_width)
MSGDRAW_GUEST(u16, GXGetTexObjHeight, global_id::gx_get_tex_obj_height)
MSGDRAW_GUEST(gc::ptr<CTexObj>, CTexObj_InitFromEntry, global_id::c_tex_obj_init_from_entry)
#undef MSGDRAW_GUEST

#include "msgdraw.cpp"

#undef message_window_first_offset
#undef message_window_color
#undef C_LIBRARY_NAN
#undef MainGame
#undef FDIVS
#undef HALF
#undef HALF_PLUS
#undef NEGATIVE
#undef UNROLLED_LOOP_PATH

} // namespace game_msgdraw

GC_DECOMP_EXPORT(message_text_init, game_msgdraw::MessageText_Init, gc::abi::flag_path_marked);
