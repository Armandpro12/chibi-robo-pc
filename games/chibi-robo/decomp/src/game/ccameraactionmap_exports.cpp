// Clang companion of ccameraactionmap.cpp (one method of the camera of a room): compiles the unit inside a namespace,
// then exports its function to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionmap {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "ccameraactionmap.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the field the unit reaches.
static_assert(offsetof(CCameraActionMap, word_44) == 0x44, "guest layout of CCameraActionMap");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ccameraactionmap.cpp"

} // namespace game_ccameraactionmap

GC_DECOMP_EXPORT(c_camera_action_map_get_word44, game_ccameraactionmap::CCameraActionMap_GetWord44,
                 gc::abi::flag_none);
