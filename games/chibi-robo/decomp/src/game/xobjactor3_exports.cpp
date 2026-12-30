// Clang companion of xobjactor3.cpp (a character that swings): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobjactor3 {

#include "xobj_guest.h"
#include "xobjactor3.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjActor3, swing_frames) == 0xB88 && offsetof(XObjActor3, group2_object_vec) == 0xF8 &&
                  offsetof(XObjActor3, attr_info) == 0x240,
              "guest layout of XObjActor3");
static_assert(sizeof(StateMethod) == 0xC && offsetof(Actor3StateMethods, methods) == 0x220,
              "guest layout of the methods' tables");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Actor3StateMethods, global_id::xobjactor3_actor3_state_methods> actor3_state_methods_global{};
#define actor3_state_methods (*actor3_state_methods_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(f64, sin, global_id::msl_sin)

// The original compiler turns the division into a multiplication by the inverse.
#define QUARTER(x) GC_FMULS(x, 0.25f)

#include "xobjactor3.cpp"

#undef actor3_state_methods
#undef QUARTER

} // namespace game_xobjactor3

GC_DECOMP_EXPORT(x_obj_actor3_swing, game_xobjactor3::XObjActor3_Swing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjactor3_cpp, game_xobjactor3::__sinit_xobjactor3_cpp, gc::abi::flag_none);
