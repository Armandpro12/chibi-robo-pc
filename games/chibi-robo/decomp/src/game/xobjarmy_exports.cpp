// Clang companion of xobjarmy.cpp (the toys' army): binds what the unit uses to guest memory and guest code, compiles
// the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never
// compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjarmy {

#include "xobj_guest.h"
#include "xobjarmy.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjArmy, state_method) == 0x980 && offsetof(XObjArmy, records) == 0x990 &&
                  offsetof(XObjArmy, anim_sfx_lines) == 0xAAC,
              "guest layout of XObjArmy");
static_assert(offsetof(XObj, status) == 0x228 && offsetof(XObj, coord_info) == 0x238 &&
                  offsetof(XObj, attr_info) == 0x240 && offsetof(XObj, rank_in_kind) == 0x258,
              "guest layout of XObj");
static_assert(sizeof(ArmyRecord) == 0x30, "guest layout of the soldiers' records");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<StateMethod, global_id::xobjactortoy_ptmf_null> null_state_method_global{};
#define NO_STATE_METHOD (*null_state_method_global)
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
constexpr gc::global<BE(s32), global_id::xobjarmy_army_word_a> army_word_a_global{};
#define army_word_a (*army_word_a_global)
constexpr gc::global<BE(s32), global_id::xobjarmy_army_word_b> army_word_b_global{};
#define army_word_b (*army_word_b_global)
constexpr gc::global<PTR(XObj), global_id::xobjarmy_army_leader> army_leader_global{};
#define army_leader (*army_leader_global)
constexpr gc::global<CStatus, global_id::xobjarmy_army_status> army_status_global{};
#define army_status (*army_status_global)
constexpr gc::global<gc::array<AnimSfxLine, 8>, global_id::xobjarmy_army_table_f7> army_table_f7_global{};
#define army_table_f7 (*army_table_f7_global)
constexpr gc::global<gc::array<AnimSfxLine, 7>, global_id::xobjarmy_army_table_f8> army_table_f8_global{};
#define army_table_f8 (*army_table_f8_global)
// The record of a global object in the list of the objects to destroy when the program ends.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
constexpr gc::global<DestructorLink, global_id::xobjarmy_army_status_link> army_status_link_global{};
#define army_status_link (*army_status_link_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

// The destructor the original compiler makes for the class (not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_7_c_status_fv_function> destroy_status{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

// The branches of XObjArmy_Reset's switch, in the original's order.
static s32 army_model_path(s32 model) {
    if (!gc::path::taken(model == 0xF8) && !gc::path::taken(model >= 0xF8))
        gc::path::taken(model >= 0xF7);
    return model;
}

#include "xobjarmy.cpp"

#undef NO_STATE_METHOD
#undef MainGame
#undef army_word_a
#undef army_word_b
#undef army_leader
#undef army_status
#undef army_table_f7
#undef army_table_f8
#undef army_status_link

} // namespace game_xobjarmy

GC_DECOMP_EXPORT(x_obj_army_reset, game_xobjarmy::XObjArmy_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjarmy_cpp, game_xobjarmy::construct_army_status, gc::abi::flag_none);
