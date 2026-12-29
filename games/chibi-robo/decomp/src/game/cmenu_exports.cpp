// Clang companion of cmenu.cpp (the base class of the menus): binds the unit's data to guest memory, compiles the unit
// inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled by
// the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cmenu {

// The vtables (the game's, in its memory) that the inline constructors store.
#define CMENU_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CMENU_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CMENU_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CMENU_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CMENU_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
CMENU_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
#undef CMENU_VTABLE

#include "cmenu.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CMenu, word_138) == 0x138 && offsetof(CMenu, float_144) == 0x144, "guest layout of CMenu");
static_assert(offsetof(StatusEntry, status) == 4 && offsetof(CStatus, gc_vtable) == 4 && sizeof(StatusEntry) == 0xC,
              "guest layout of StatusEntry");
static_assert(offsetof(XObj, coord_info) == 0x238 && offsetof(CoordInfo, coord) == 0 &&
                  offsetof(StartCoord, x) == 0x1C && offsetof(StartCoord, z) == 0x24 &&
                  offsetof(CVec, gc_vtable) == 0xC,
              "guest layout of an object's first place");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Vec, global_id::cmenu_vec_zero_start_position> vec_zero_start_position_global{};
#define vec_zero_start_position (*vec_zero_start_position_global)

#include "cmenu.cpp"

#undef vec_zero_start_position

} // namespace game_cmenu

GC_DECOMP_EXPORT(c_menu_reset, game_cmenu::CMenu_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_start_position, game_cmenu::XObj_GetStartPosition, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_11_status_entry_fv,
                 gcsrc::constructor_entry<&game_cmenu::StatusEntry::gc_construct_StatusEntry>::call,
                 gc::abi::flag_none);
