// Clang companion of ccameraactionevt.cpp (the camera moved by an event): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionevt {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactionevt.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionEvt, gc_vtable) == 0x3C && offsetof(CCameraActionEvt, word_40) == 0x40 &&
                  offsetof(CCameraActionEvt, vec_a_move) == 0x44 && offsetof(CCameraActionEvt, vec_b_move) == 0x48 &&
                  offsetof(CCameraActionEvt, flags) == 0x58 && offsetof(CCameraActionEvt, vec_a_moves) == 0x64 &&
                  offsetof(CCameraActionEvt, vec_b_moves) == 0x19C &&
                  offsetof(CCameraActionEvt, number_moves_a) == 0x2D4 &&
                  offsetof(CCameraActionEvt, number_moves_b) == 0x340 &&
                  offsetof(CCameraActionEvt, vec_c_moves) == 0x3AC,
              "guest layout of CCameraActionEvt");
static_assert(offsetof(VectorInterpolations, ease_out) == 0x34 && offsetof(VectorInterpolations, ease_in_out) == 0x90 &&
                  offsetof(VectorInterpolations, by_kind) == 0x128 && sizeof(VectorInterpolations) == 0x138 &&
                  offsetof(NumberInterpolations, ease_out) == 0x10 &&
                  offsetof(NumberInterpolations, ease_in_out) == 0x2C &&
                  offsetof(NumberInterpolations, by_kind) == 0x5C && sizeof(NumberInterpolations) == 0x6C,
              "guest layout of the interpolations");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "ccameraactionevt.cpp"

} // namespace game_ccameraactionevt

GC_DECOMP_EXPORT(c_camera_action_evt_start, game_ccameraactionevt::CCameraActionEvt_Start, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_evt_list_interpolations,
                 game_ccameraactionevt::CCameraActionEvt_ListInterpolations, gc::abi::flag_none);
