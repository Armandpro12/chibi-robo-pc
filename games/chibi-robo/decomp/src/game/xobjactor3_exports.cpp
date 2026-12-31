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
                  offsetof(XObjActor3, attr_info) == 0x240 && offsetof(XObjActor3, rank_in_kind) == 0x258 &&
                  offsetof(XObjActor3, floats_b70) == 0xB70 && offsetof(XObjActor3, word_b80) == 0xB80 &&
                  offsetof(XObjActor3, status_b8c) == 0xB8C && offsetof(XObjActor3, request) == 0xB94 &&
                  offsetof(XObjActor3, request_argument) == 0xB98 && offsetof(XObjActor3, words_b9c) == 0xB9C &&
                  offsetof(XObjActor3, floats_bc0) == 0xBC0 && offsetof(XObjActor3, vec_bcc) == 0xBCC &&
                  offsetof(XObjActor3, floats_bdc) == 0xBDC && offsetof(XObjActor3, word_bec) == 0xBEC &&
                  offsetof(XObjActor3, floats_bf0) == 0xBF0 && offsetof(XObjActor3, byte_bf8) == 0xBF8 &&
                  offsetof(XObjActor3, word_bfc) == 0xBFC && offsetof(XObjActor3, float_c00) == 0xC00 &&
                  offsetof(XObjActor3, word_c04) == 0xC04 && offsetof(XObjActor3, byte_c08) == 0xC08 &&
                  offsetof(XObjActor3, particle_set) == 0xC0C && offsetof(XObjActor3, particles) == 0xC20 &&
                  offsetof(XObjActor3, words_1dc0) == 0x1DC0 && offsetof(XObjActor3, word_1de8) == 0x1DE8 &&
                  offsetof(XObjActor3, anim_sfx_lines) == 0x1DEC && offsetof(XObjActor3, records) == 0x1DFC,
              "guest layout of XObjActor3");
static_assert(sizeof(Actor3Record) == 0x68 && offsetof(Actor3Record, second_word) == 4,
              "guest layout of the character's records");
static_assert(sizeof(StateMethod) == 0xC && offsetof(Actor3StateMethods, methods) == 0x220 &&
                  offsetof(Actor3StateMethods, anim_sfx_lines) == 0x68,
              "guest layout of the methods' tables");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Actor3StateMethods, global_id::xobjactor3_actor3_state_methods> actor3_state_methods_global{};
#define actor3_state_methods (*actor3_state_methods_global)
#define actor3_anim_sfx_lines (actor3_state_methods.anim_sfx_lines)
constexpr gc::global<Vec, global_id::xobjactor3_actor3_first_vector> actor3_first_vector_global{};
constexpr gc::global<BE(s32), global_id::xobjactor3_actor3_shared_word_a> actor3_shared_word_a_global{};
#define actor3_shared_word_a (*actor3_shared_word_a_global)
constexpr gc::global<BE(s32), global_id::xobjactor3_actor3_shared_word_b> actor3_shared_word_b_global{};
#define actor3_shared_word_b (*actor3_shared_word_b_global)
#define ZERO_VECTOR(name) Vec name = *actor3_first_vector_global

constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, HudState_TurnPartAOff, global_id::hud_state_turn_part_a_off)
XOBJ_GUEST(void, HudState_TurnPartAOn, global_id::hud_state_turn_part_a_on)
XOBJ_GUEST(void, HudState_TurnPartBOff, global_id::hud_state_turn_part_b_off)
XOBJ_GUEST(void, HudState_TurnPartBOn, global_id::hud_state_turn_part_b_on)
XOBJ_GUEST(void, HudState_TurnPartCOff, global_id::hud_state_turn_part_c_off)
XOBJ_GUEST(void, HudState_TurnPartCOn, global_id::hud_state_turn_part_c_on)
XOBJ_GUEST(void, HudState_SetObjectShown, global_id::hud_state_set_object_shown)
XOBJ_GUEST(u16, Globals_GetItemFlags, global_id::globals_get_item_flags)
XOBJ_GUEST(f64, sin, global_id::msl_sin)
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)
XOBJ_GUEST(void, ParticleSet_Init, global_id::particle_set_init)

// The original compiler turns the division into a multiplication by the inverse.
#define QUARTER(x) GC_FMULS(x, 0.25f)

// The original's branches of the switches on a request, in its order (signed compares).
static s32 request_path(s32 request) {
    if (!GC_TAKEN(request == 1) && GC_TAKEN(request >= 1))
        (void)GC_TAKEN(request >= 3);
    return request;
}
static s32 count_request_path(s32 request) {
    if (!GC_TAKEN(request == 1))
        (void)GC_TAKEN(request >= 1);
    return request;
}

// Defined after its first call.
void XObjActor3_ResetFields(PTR(XObjActor3) actor);

#include "xobjactor3.cpp"

#undef actor3_state_methods
#undef actor3_anim_sfx_lines
#undef actor3_shared_word_a
#undef actor3_shared_word_b
#undef ZERO_VECTOR
#undef MainGame
#undef QUARTER

} // namespace game_xobjactor3

GC_DECOMP_EXPORT(x_obj_actor3_reset_state, game_xobjactor3::XObjActor3_ResetState, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor3_reset, game_xobjactor3::XObjActor3_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_actor3_reset_fields, game_xobjactor3::XObjActor3_ResetFields, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor3_update_display_request, game_xobjactor3::XObjActor3_UpdateDisplayRequest,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor3_update_item_count, game_xobjactor3::XObjActor3_UpdateItemCount,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor3_update_rank_request, game_xobjactor3::XObjActor3_UpdateRankRequest,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor3_swing, game_xobjactor3::XObjActor3_Swing, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjactor3_cpp, game_xobjactor3::__sinit_xobjactor3_cpp, gc::abi::flag_none);
