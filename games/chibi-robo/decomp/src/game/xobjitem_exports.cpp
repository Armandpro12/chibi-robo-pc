// Clang companion of xobjitem.cpp (what the robot can take): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjitem {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 3>, global_id::xobjitem_vt_9_c_evt_flags> CEvtFlags_vtable{};
#include "xobjitem.h"

// The record of a global object in the list of the objects to destroy when the program ends.
struct DestructorLink {
    BE(u32) next, destructor, object;
};

// The unit's global objects, each one after its record.
struct SharedFlags {
    BE(u8) fields_not_used_here[0x140];
    DestructorLink item_link;
    CEvtFlags item;
    DestructorLink coin_link;
    CEvtFlags coin;
    DestructorLink dust_link;
    CEvtFlags dust;
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObj, flag_number) == 0x260, "guest layout of XObj");
static_assert(offsetof(XObjFlags, shared_data) == 0x980, "guest layout of XObjFlags");
static_assert(offsetof(XObjHBox, word_980) == 0x980 && offsetof(XObjHBox, float_1308) == 0x1308 &&
                  offsetof(XObjHBox, float_1310) == 0x1310 &&
                  offsetof(XObjHBox, member) == 0x988 && offsetof(XObj, status) == 0x228,
              "guest layout of XObjHBox");
static_assert(offsetof(CEvtFlags, gc_vtable) == 0x200, "guest layout of CEvtFlags");
static_assert(offsetof(SharedFlags, item_link) == 0x140 && offsetof(SharedFlags, item) == 0x14C &&
                  offsetof(SharedFlags, coin_link) == 0x350 && offsetof(SharedFlags, coin) == 0x35C &&
                  offsetof(SharedFlags, dust_link) == 0x560 && offsetof(SharedFlags, dust) == 0x56C,
              "guest layout of SharedFlags");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<SharedFlags, global_id::xobjitem_shared_flag_objects> shared_flags_global{};
#define shared_flags (*shared_flags_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(s32, Globals_GetSlotShort, global_id::globals_get_slot_short)

XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)
XOBJ_GUEST(void, XObj_DrawShadow, global_id::x_obj_draw_shadow)

// The destructor the original compiler makes for the class (not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_9_c_evt_flags_fv_function> destroy_evt_flags{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

#include "xobjitem.cpp"

#undef shared_flags

} // namespace game_xobjitem

GC_DECOMP_EXPORT(x_obj_dust_get_flag_number, game_xobjitem::XObjDust_GetFlagNumber, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_coin_get_flag_number, game_xobjitem::XObjCoin_GetFlagNumber, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_item_get_flag_number, game_xobjitem::XObjItem_GetFlagNumber, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_flags_clear_shared_flags, game_xobjitem::XObjFlags_ClearSharedFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_h_box_draw_shadow, game_xobjitem::XObjHBox_DrawShadow, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_h_box_reset, game_xobjitem::XObjHBox_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_h_box_reset_state, game_xobjitem::XObjHBox_ResetState, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_xobjitem_cpp, game_xobjitem::construct_shared_flags, gc::abi::flag_none);
