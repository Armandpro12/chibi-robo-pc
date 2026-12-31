// Clang companion of cinterpolation.cpp (the interpolation that speeds up, then slows down): binds the unit's
// classes to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the
// gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cinterpolation {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "cinterpolation.h"
#include "float_guest.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(EaseInOutState, gc_vtable) == 0 && offsetof(EaseInOutState, value) == 4 &&
                  offsetof(EaseInOutState, target) == 8 &&
                  offsetof(EaseInOutState, remaining_time) == 0xC && offsetof(EaseInOutState, duration) == 0x10 &&
                  offsetof(EaseInOutState, speed) == 0x14 && offsetof(EaseInOutState, acceleration) == 0x18,
              "guest layout of CInterpolationEaseInOut");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "cinterpolation.cpp"

} // namespace game_cinterpolation

GC_DECOMP_EXPORT(c_interpolation_ease_in_out_get_value,
                 game_cinterpolation::CInterpolationEaseInOut_GetValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_interpolation_ease_in_out_update,
                 game_cinterpolation::CInterpolationEaseInOut_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_interpolation_ease_in_out_update_times,
                 game_cinterpolation::CInterpolationEaseInOut_UpdateTimes, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_interpolation_ease_in_out_start,
                 game_cinterpolation::CInterpolationEaseInOut_Start, gc::abi::flag_path_marked);
