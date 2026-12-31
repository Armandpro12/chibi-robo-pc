// Clang companion of screentex.cpp (a noise texture over the screen): binds the functions and the data the unit uses to
// guest code and memory, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as ccamera_exports.cpp). Never compiled by the original compiler.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_screentex {

// The vtables that the inline constructors of game.h store.
#define SCREENTEX_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
SCREENTEX_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
SCREENTEX_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
SCREENTEX_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
SCREENTEX_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef SCREENTEX_VTABLE

#include "screentex.h"

static_assert(offsetof(ScreenNoise, height) == 2 && offsetof(ScreenNoise, texture) == 0x44 &&
                  offsetof(ScreenNoise, x) == 0x48 && offsetof(ScreenNoise, scale_x) == 0x50 &&
                  offsetof(ScreenNoise, frame) == 0x58,
              "guest layout of ScreenNoise");

// A division in single precision.
#define FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SCREENTEX_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
SCREENTEX_GUEST(s32, rand, global_id::rand)
SCREENTEX_GUEST(u16, GXGetTexObjWidth, global_id::gx_get_tex_obj_width)
SCREENTEX_GUEST(u16, GXGetTexObjHeight, global_id::gx_get_tex_obj_height)
#undef SCREENTEX_GUEST

#include "screentex.cpp"

#undef FDIVS

} // namespace game_screentex

GC_DECOMP_EXPORT(screen_noise_update, game_screentex::ScreenNoise_Update, gc::abi::flag_path_marked);
