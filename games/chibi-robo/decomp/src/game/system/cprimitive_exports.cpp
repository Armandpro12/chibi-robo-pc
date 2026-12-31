// Clang companion of cprimitive.cpp (the place of a primitive, the controllers): binds the unit's data and the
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
                  offsetof(PadSet, rumble_lists) == 0x34 &&
                  offsetof(PadSet, controllers) == 0xB4 && offsetof(CPad, controller) == 0 &&
                  offsetof(CPad, gc_vtable) == 4,
              "guest layout of the controllers");
static_assert(offsetof(PadLibrary, stick_to_buttons_off) == 0x14 &&
                  offsetof(PadLibrary, stick_button_threshold) == 0x15 &&
                  offsetof(PadLibrary, stick_button_overlap) == 0x18 && offsetof(PadLibrary, clamp_off) == 0x1C &&
                  offsetof(PadLibrary, stick_max) == 0x1E && offsetof(PadLibrary, analog_lr_shift) == 0x20 &&
                  offsetof(PadLibrary, analog_lr_min) == 0x22 && offsetof(PadLibrary, stick_scale) == 0x26 &&
                  offsetof(PadLibrary, analog_lr_scale) == 0x27 && sizeof(PadLibrary) == 0x34,
              "guest layout of HSD_PadLibraryData");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<PTR(PadSet), global_id::cprimitive_current_pad> CurrentPad_global{};
#define CurrentPad (*CurrentPad_global)
constexpr gc::global<PadLibrary, global_id::hsd_video_state> pad_library_data_global{};
#define pad_library_data (*pad_library_data_global)

// The address of Pad_RenewCallback (GC_GUEST_FUNCTION).
constexpr gc::guest_function<global_id::pad_renew_callback_function> pad_renew_callback_function{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CPRIMITIVE_GUEST(result, name, id)                                                                             \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CPRIMITIVE_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
CPRIMITIVE_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
CPRIMITIVE_GUEST(void, HSD_PadSetQueueType, global_id::hsd_pad_set_queue_type)
CPRIMITIVE_GUEST(void, HSD_PadRenewMasterStatus, global_id::hsd_pad_renew_master_status)
CPRIMITIVE_GUEST(void, HSD_PadRenewGameStatus, global_id::hsd_pad_renew_game_status)
#undef CPRIMITIVE_GUEST
constexpr gc::guest_function<global_id::ps_mtx_rot_rad> PSMTXRotRad_function{};
static void PSMTXRotRad(PTR(Mtx34) matrix, char axis, f32 angle) {
    gcsrc::call_guest<void>(PSMTXRotRad_function.address(), matrix, s32{axis}, angle);
}
constexpr gc::guest_function<global_id::hsd_vi_set_user_post_retrace_callback>
    HSD_VISetUserPostRetraceCallback_function{};
template <class F> static void HSD_VISetUserPostRetraceCallback(const F& callback) {
    gcsrc::call_guest<void>(HSD_VISetUserPostRetraceCallback_function.address(), callback.address());
}
constexpr gc::guest_function<global_id::hsd_pad_init> HSD_PadInit_function{};
static void HSD_PadInit(u8 queue_size, PadQueueEntry* queue, u16 rumble_list_count, PadRumbleNode* rumble_list) {
    gcsrc::call_guest<void>(HSD_PadInit_function.address(), queue_size, queue, u32{rumble_list_count}, rumble_list);
}
constexpr gc::guest_function<global_id::hsd_pad_renew_raw_status> HSD_PadRenewRawStatus_function{};
static void HSD_PadRenewRawStatus() { gcsrc::call_guest<void>(HSD_PadRenewRawStatus_function.address()); }

#include "cprimitive.cpp"

#undef CurrentPad
#undef pad_library_data

// The gateway's view of the constructor from a number: it returns the object, as the original does.
static PTR(CPad) construct_pad(PTR(CPad) pad, u8 number) {
    pad->gc_construct_CPad(number);
    return pad;
}

} // namespace game_cprimitive

GC_DECOMP_EXPORT(primitive_init, game_cprimitive::Primitive_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_4_c_pad_f_uc, game_cprimitive::construct_pad, gc::abi::flag_none);
GC_DECOMP_EXPORT(pad_renew_callback, game_cprimitive::Pad_RenewCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(pad_set_update, game_cprimitive::PadSet_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(pad_set_init, game_cprimitive::PadSet_Init, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_7_c_pad_one_fv,
                 gcsrc::constructor_entry<&game_cprimitive::CPadOne::gc_construct_CPadOne>::call, gc::abi::flag_none);
