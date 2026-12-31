// Clang companion of csprite.cpp (a sprite): binds the functions and the data the unit uses to guest code and
// memory, compiles the unit inside a namespace, then exports its function to the gateway (same pattern as
// ccircle_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_csprite {

// The vtables that the inline constructors of game.h store.
#define CSPRITE_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CSPRITE_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CSPRITE_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CSPRITE_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CSPRITE_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CSPRITE_VTABLE

#include "cgxstate.h"

static_assert(offsetof(TexturedSprite, transform) == 0 && offsetof(TexturedSprite, texture) == 0x168 &&
                  offsetof(TexturedSprite, centre) == 0x17C,
              "guest layout of TexturedSprite");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<const Vec, global_id::csprite_sprite_default_centre> sprite_default_centre_global{};
#define sprite_default_centre (*sprite_default_centre_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CSPRITE_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CSPRITE_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
CSPRITE_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
#undef CSPRITE_GUEST
constexpr gc::guest_function<global_id::ps_mtx_rot_rad> PSMTXRotRad_function{};
static void PSMTXRotRad(PTR(Mtx34) matrix, char axis, f32 angle) {
    gcsrc::call_guest<void>(PSMTXRotRad_function.address(), matrix, s32{axis}, angle);
}

#include "csprite.cpp"

#undef sprite_default_centre

} // namespace game_csprite

GC_DECOMP_EXPORT(c_sprite_init, game_csprite::CSprite_Init, gc::abi::flag_none);
