// Clang companion of xobjleticker.cpp (the leticker): binds what the unit uses to guest memory and guest code, compiles
// the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never
// compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjleticker {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "xobjleticker.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjLeticker, state_method) == 0x980 && offsetof(XObjLeticker, word_998) == 0x998 &&
                  offsetof(XObjLeticker, word_9b4) == 0x9B4 && offsetof(XObjLeticker, short_9b8) == 0x9B8 &&
                  offsetof(XObjLeticker, short_9d8) == 0x9D8 && offsetof(XObjLeticker, number_9f8) == 0x9F8 &&
                  offsetof(XObjLeticker, number_a00) == 0xA00 && offsetof(XObjLeticker, number_a28) == 0xA28 &&
                  offsetof(XObjLeticker, byte_a2c) == 0xA2C && offsetof(XObjLeticker, word_a30) == 0xA30 &&
                  offsetof(XObjLeticker, word_a38) == 0xA38 && offsetof(XObjLeticker, anim_sfx_lines) == 0xA3C,
              "guest layout of XObjLeticker");
static_assert(offsetof(CCameraActionLeticker, vec_c) == 0x20 && offsetof(CCameraActionLeticker, gc_vtable) == 0x3C &&
                  offsetof(CCameraActionLeticker, word_44) == 0x44,
              "guest layout of CCameraActionLeticker");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<StateMethod, global_id::xobjactortoy_ptmf_null> null_state_method_global{};
#define __ptmf_null (*null_state_method_global)
constexpr gc::global<gc::array<AnimSfxLine, 2>, global_id::xobjleticker_leticker_table> leticker_table_global{};
#define leticker_table (*leticker_table_global)
constexpr gc::global<CCameraActionLeticker, global_id::xobjleticker_leticker_camera_action>
    leticker_camera_action_global{};
#define leticker_camera_action (*leticker_camera_action_global)
// The record of a global object in the list of the objects to destroy when the program ends.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
constexpr gc::global<DestructorLink, global_id::xobjleticker_leticker_camera_action_link>
    leticker_camera_action_link_global{};
#define leticker_camera_action_link (*leticker_camera_action_link_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

// The destructor the original compiler makes for the class (not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_21_c_camera_action_leticker_fv_function> destroy_camera_action{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

#include "xobjleticker.cpp"

#undef __ptmf_null
#undef leticker_table
#undef leticker_camera_action
#undef leticker_camera_action_link

} // namespace game_xobjleticker

GC_DECOMP_EXPORT(x_obj_leticker_reset, game_xobjleticker::XObjLeticker_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_xobjleticker_cpp, game_xobjleticker::construct_camera_action, gc::abi::flag_none);
