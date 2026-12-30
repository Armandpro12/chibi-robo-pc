// Clang companion of xobjactorpapa.cpp (the character Papa): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjactorpapa {

#include "xobj_guest.h"
#include "main_game.h"
#include "xobjchr.h"
#include "xobjactorpapa.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjActorPapa, state_method) == 0xC78 && offsetof(XObjActorPapa, copied_number) == 0xC84 &&
                  offsetof(XObjActorPapa, word_c88) == 0xC88 && offsetof(XObjActorPapa, actor_status) == 0xC8C &&
                  offsetof(XObjActorPapa, byte_c94) == 0xC94,
              "guest layout of XObjActorPapa");
static_assert(offsetof(XObjChr, chr_flags) == 0x980 && offsetof(XObjChr, flags_reset) == 0x12DF4,
              "guest layout of XObjChr");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<StateMethod, global_id::xobjactortoy_ptmf_null> null_state_method_global{};
#define __ptmf_null (*null_state_method_global)
constexpr gc::global<StateMethod, global_id::xobjactorpapa_papa_first_state_method> papa_first_state_method_global{};
#define papa_first_state_method (*papa_first_state_method_global)
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObjActor_ClearMotion, global_id::x_obj_actor_clear_motion)

#include "xobjactorpapa.cpp"

#undef __ptmf_null
#undef papa_first_state_method
#undef MainGame

} // namespace game_xobjactorpapa

GC_DECOMP_EXPORT(x_obj_actor_papa_clear_state_method,
                 game_xobjactorpapa::XObjActorPapa_ClearStateMethod, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_papa_state_no_op, game_xobjactorpapa::XObjActorPapa_StateNoOp, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor_papa_reset_action,
                 game_xobjactorpapa::XObjActorPapa_ResetAction, gc::abi::flag_path_marked);
