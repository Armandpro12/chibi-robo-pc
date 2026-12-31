// Clang companion of screentex16.cpp (the start of the screen's blur): binds the functions and the data the unit uses
// to guest code and memory, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as ccamera_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_screentex16 {

// The vtables that the inline constructors of game.h store.
#define SCREENTEX16_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
SCREENTEX16_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
SCREENTEX16_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
SCREENTEX16_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
SCREENTEX16_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef SCREENTEX16_VTABLE

#include "screentex.h"

static_assert(offsetof(ScreenBlur, pixels) == 4 && offsetof(ScreenBlur, texture) == 8 &&
                  offsetof(ScreenBlur, strength) == 0x28 && offsetof(ScreenBlur, target_strength) == 0x2C &&
                  offsetof(ScreenBlur, speed) == 0x30 && offsetof(ScreenBlur, float_38) == 0x38 &&
                  offsetof(ScreenBlur, is_active) == 0x3C,
              "guest layout of ScreenBlur");

// The text given with the memory (GC_TEXT name).
constexpr gc::global<gc::array<BE(u8), 0x7>, global_id::screentex16_blur> screentex16_blur{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SCREENTEX16_GUEST(result, name, id)                                                                            \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
SCREENTEX16_GUEST(void, GXInitTexObj, global_id::gx_init_tex_obj)
SCREENTEX16_GUEST(void, GXInitTexObjLOD, global_id::gx_init_tex_obj_lod)
SCREENTEX16_GUEST(PTR(void), HeapAllocNamed, global_id::heap_alloc_named)
#undef SCREENTEX16_GUEST

#include "screentex16.cpp"

} // namespace game_screentex16

GC_DECOMP_EXPORT(screen_blur_init, game_screentex16::ScreenBlur_Init, gc::abi::flag_none);
