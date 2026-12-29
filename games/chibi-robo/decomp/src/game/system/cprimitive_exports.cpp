// Clang companion of cprimitive.cpp (the constructors of the controllers' classes): binds the unit's data and the
// functions it calls to guest memory and guest code, compiles the unit inside a namespace, then exports its functions
// to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cprimitive {

// The vtables that the inline constructors of game.h store, then those of this unit's classes.
#define CPRIMITIVE_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CPRIMITIVE_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CPRIMITIVE_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CPRIMITIVE_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CPRIMITIVE_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
CPRIMITIVE_VTABLE(CPad_vtable, global_id::cprimitive_vt_4_c_pad, 0x3)
CPRIMITIVE_VTABLE(CPadOne_vtable, global_id::cprimitive_vt_7_c_pad_one, 0x6)
#undef CPRIMITIVE_VTABLE

#include "cprimitive.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CPadOne, gc_vtable) == 0x50 && sizeof(CPadOne) == 0x54 &&
                  offsetof(PadSet, controllers) == 0xB4 && offsetof(CPad, controller) == 0 &&
                  offsetof(CPad, gc_vtable) == 4,
              "guest layout of the controllers");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<PTR(PadSet), global_id::cprimitive_current_pad> CurrentPad_global{};
#define CurrentPad (*CurrentPad_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
constexpr gc::guest_function<global_id::hsd_pad_renew_raw_status> HSD_PadRenewRawStatus_function{};
static void HSD_PadRenewRawStatus() { gcsrc::call_guest<void>(HSD_PadRenewRawStatus_function.address()); }

#include "cprimitive.cpp"

#undef CurrentPad

// The gateway's view of the constructor from a number: it returns the object, as the original does.
static PTR(CPad) construct_pad(PTR(CPad) pad, u8 number) {
    pad->gc_construct_CPad(number);
    return pad;
}

} // namespace game_cprimitive

GC_DECOMP_EXPORT(ct_4_c_pad_f_uc, game_cprimitive::construct_pad, gc::abi::flag_none);
GC_DECOMP_EXPORT(pad_renew_callback, game_cprimitive::Pad_RenewCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_7_c_pad_one_fv,
                 gcsrc::constructor_entry<&game_cprimitive::CPadOne::gc_construct_CPadOne>::call, gc::abi::flag_none);
