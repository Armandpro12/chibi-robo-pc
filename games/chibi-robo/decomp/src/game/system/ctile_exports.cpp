// Clang companion of ctile.cpp (a tile): binds the functions and the data the unit uses to guest code and
// memory, compiles the unit inside a namespace, then exports its function to the gateway (same pattern as
// ccircle_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ctile {

// The vtables that the inline constructors of game.h store.
#define CTILE_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CTILE_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CTILE_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CTILE_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CTILE_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CTILE_VTABLE

#include "ctile.h"

static_assert(offsetof(PlacedTile, transform) == 0 && offsetof(PlacedTile, vtable) == 0x164 &&
                  offsetof(PlacedTile, centre) == 0x178,
              "guest layout of PlacedTile");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<const Vec, global_id::ctile_tile_default_centre> tile_default_centre_global{};
#define tile_default_centre (*tile_default_centre_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CTILE_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CTILE_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
CTILE_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
#undef CTILE_GUEST
constexpr gc::guest_function<global_id::ps_mtx_rot_rad> PSMTXRotRad_function{};
static void PSMTXRotRad(PTR(Mtx34) matrix, char axis, f32 angle) {
    gcsrc::call_guest<void>(PSMTXRotRad_function.address(), matrix, s32{axis}, angle);
}

#include "ctile.cpp"

#undef tile_default_centre

} // namespace game_ctile

GC_DECOMP_EXPORT(c_tile_init, game_ctile::CTile_Init, gc::abi::flag_none);
