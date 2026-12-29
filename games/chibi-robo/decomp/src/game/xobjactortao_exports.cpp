// Clang companion of xobjactortao.cpp (the character Tao): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjactortao {

#include "xobj_guest.h"
#include "xobjactortao.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjActorTao, state_method) == 0xC78 && offsetof(XObjActorTao, copied_number) == 0xC84 &&
                  offsetof(XObjActorTao, word_c88) == 0xC88 && offsetof(XObjActorTao, actor_status) == 0xC8C &&
                  offsetof(XObjActorTao, voice) == 0xCF4 && offsetof(XObjActorTao, voice_state) == 0xCF8 &&
                  offsetof(XObjActorTao, voice_word) == 0xCFC,
              "guest layout of XObjActorTao");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<StateMethod, global_id::xobjactortoy_ptmf_null> null_state_method_global{};
#define __ptmf_null (*null_state_method_global)
constexpr gc::global<StateMethod, global_id::xobjactortao_tao_first_state_method> tao_first_state_method_global{};
#define tao_first_state_method (*tao_first_state_method_global)
constexpr gc::global<JointPath4, global_id::xobjactortao_tao_joint_path> tao_joint_path_global{};
#define tao_joint_path (*tao_joint_path_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObjActor_ClearMotion, global_id::x_obj_actor_clear_motion)

#include "xobjactortao.cpp"

#undef __ptmf_null
#undef tao_first_state_method
#undef tao_joint_path

} // namespace game_xobjactortao

GC_DECOMP_EXPORT(x_obj_actor_tao_clear_state_method,
                 game_xobjactortao::XObjActorTao_ClearStateMethod, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_tao_find_joint, game_xobjactortao::XObjActorTao_FindJoint, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor_tao_state_no_op, game_xobjactortao::XObjActorTao_StateNoOp, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_tao_reset_action, game_xobjactortao::XObjActorTao_ResetAction, gc::abi::flag_none);
