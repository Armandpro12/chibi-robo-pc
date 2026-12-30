// Clang companion of xobjactor.cpp (the characters' base class): binds what the unit uses to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjactor {

#include "xobj_guest.h"
#include "xobjactor.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjActor, number_a) == 0x980 && offsetof(XObjActor, motion_speed) == 0x984 &&
                  offsetof(XObjActor, number_b) == 0x988 && offsetof(XObjActor, half_turn) == 0x98C &&
                  offsetof(XObjActor, motion_word_a) == 0x990 && offsetof(XObjActor, status) == 0x998 &&
                  offsetof(XObjActor, words_a) == 0x9A0 && offsetof(XObjActor, factor_a) == 0x9A8 &&
                  offsetof(XObjActor, vec_c) == 0x9B0 && offsetof(XObjActor, vec_f) == 0x9D4 &&
                  offsetof(XObjActor, words_b) == 0x9E0 && offsetof(XObjActor, words_c) == 0x9E8 &&
                  offsetof(XObjActor, word_after_c) == 0xA28 && offsetof(XObjActor, number_c) == 0xA38 &&
                  offsetof(XObjActor, vec_g) == 0xA40 && offsetof(XObjActor, short_a4c) == 0xA4C &&
                  offsetof(XObjActor, word_a50) == 0xA50 && offsetof(XObjActor, words_d) == 0xA84 &&
                  offsetof(XObjActor, anim_sfx_lines) == 0xA8C && offsetof(XObjActor, request) == 0xA9C &&
                  offsetof(XObjActor, requested_value) == 0xAA8 && offsetof(XObjActor, request_argument) == 0xAAC &&
                  offsetof(XObjActor, sequences) == 0xAB0,
              "guest layout of XObjActor");
static_assert(sizeof(XObjActor) == 0xC78 && sizeof(ActorSequence) == 0x38 && offsetof(ActorSequence, first_word) == 4,
              "guest layout of a character");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

#include "xobjactor.cpp"

} // namespace game_xobjactor

GC_DECOMP_EXPORT(x_obj_actor_clear_motion, game_xobjactor::XObjActor_ClearMotion, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_get_angle_limit, game_xobjactor::XObjActor_GetAngleLimit, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_request_value, game_xobjactor::XObjActor_RequestValue, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_reset_state, game_xobjactor::XObjActor_ResetState, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_reset, game_xobjactor::XObjActor_Reset, gc::abi::flag_none);
