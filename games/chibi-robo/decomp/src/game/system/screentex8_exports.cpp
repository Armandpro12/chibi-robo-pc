// Clang companion of screentex8.cpp (the outline and the blur of the screen): binds the functions and the data the unit
// uses to guest code and memory, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as ccamera_exports.cpp). Never compiled by the original compiler.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

namespace game_screentex8 {

// The vtables that the inline constructors of game.h store.
#define SCREENTEX8_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
SCREENTEX8_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
SCREENTEX8_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
SCREENTEX8_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
SCREENTEX8_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef SCREENTEX8_VTABLE

#include "screentex.h"

static_assert(offsetof(ScreenOutline, pixels) == 4 && offsetof(ScreenOutline, texture) == 8 &&
                  offsetof(ScreenOutline, first_color) == 0x28 && offsetof(ScreenOutline, fourth_color) == 0x34 &&
                  offsetof(ScreenOutline, float_3c) == 0x3C && offsetof(ScreenOutline, word_44) == 0x44 &&
                  offsetof(ScreenOutline, float_54) == 0x54 && offsetof(ScreenOutline, float_5c) == 0x5C,
              "guest layout of ScreenOutline");
static_assert(offsetof(ScreenBlur, pixels) == 4 && offsetof(ScreenBlur, texture) == 8 &&
                  offsetof(ScreenBlur, strength) == 0x28 && offsetof(ScreenBlur, target_strength) == 0x2C &&
                  offsetof(ScreenBlur, speed) == 0x30 && offsetof(ScreenBlur, float_38) == 0x38 &&
                  offsetof(ScreenBlur, is_active) == 0x3C,
              "guest layout of ScreenBlur");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<GXColor, global_id::screentex8_outline_first_color> outline_first_color_global{};
#define outline_first_color (*outline_first_color_global)
constexpr gc::global<GXColor, global_id::screentex8_outline_second_color> outline_second_color_global{};
#define outline_second_color (*outline_second_color_global)
constexpr gc::global<GXColor, global_id::screentex8_outline_third_color> outline_third_color_global{};
#define outline_third_color (*outline_third_color_global)
constexpr gc::global<GXColor, global_id::screentex8_outline_fourth_color> outline_fourth_color_global{};
#define outline_fourth_color (*outline_fourth_color_global)

// The text given with the memory (GC_TEXT name).
constexpr gc::global<gc::array<BE(u8), 0xA>, global_id::screentex8_outline> screentex8_outline{};

#define INLINED_VALUE(type) const type&
// a * c + b and b - a * c, rounded once.
#include "../float_guest.h"
#define FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SCREENTEX8_GUEST(result, name, id)                                                                             \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
SCREENTEX8_GUEST(void, GXInitTexObj, global_id::gx_init_tex_obj)
SCREENTEX8_GUEST(void, GXInitTexObjLOD, global_id::gx_init_tex_obj_lod)
SCREENTEX8_GUEST(PTR(void), HeapAllocNamed, global_id::heap_alloc_named)
#undef SCREENTEX8_GUEST

#include "screentex8.cpp"

#undef outline_first_color
#undef outline_second_color
#undef outline_third_color
#undef outline_fourth_color
#undef INLINED_VALUE
#undef FMADDS
#undef FNMSUBS

} // namespace game_screentex8

GC_DECOMP_EXPORT(screen_outline_init, game_screentex8::ScreenOutline_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(screen_blur_update, game_screentex8::ScreenBlur_Update, gc::abi::flag_path_marked);
