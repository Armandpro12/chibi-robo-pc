// Clang companion of xobjactortoy.cpp (a character that holds two other objects): binds what the unit uses to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern
// as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjactortoy {

#include "xobj_guest.h"
#include "xobjactortoy.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjActorToy, state_method) == 0xC78 && offsetof(XObjActorToy, status_b) == 0x2098,
              "guest layout of XObjActorToy");
static_assert(offsetof(XObjActorToy, word_c8c) == 0xC8C && offsetof(XObjActorToy, object_a) == 0xC90 &&
                  offsetof(XObjActorToy, object_b) == 0x1610 && offsetof(XObjActorToy, word_1f90) == 0x1F90 &&
                  offsetof(XObjActorToy, vec) == 0x1F94 && offsetof(XObjActorToy, word_1fa4) == 0x1FA4 &&
                  offsetof(XObjActorToy, records) == 0x1FA8 && offsetof(XObj, group1_object_vec) == 0xC8 &&
                  offsetof(XObjActor, anim_sfx_lines) == 0xA8C && offsetof(ObjectCoord, angle_z) == 0x18,
              "guest layout of what the first state reaches");
static_assert(offsetof(ToySounds, model_6f) == 0x374 && offsetof(ToySounds, model_1fc) == 0x3EC &&
                  offsetof(ToySounds, model_117) == 0x50C && offsetof(ToySounds, model_317) == 0x68C &&
                  offsetof(ToySounds, model_25e) == 0x74C && sizeof(ToySounds) == 0x7C4,
              "guest layout of ToySounds");
static_assert(offsetof(CJObj, translate) == 0x4 && offsetof(CJObj, rotate) == 0x14 &&
                  offsetof(CJObj, scale) == 0x24 && offsetof(CJObj, gc_vtable) == 0x34,
              "guest layout of CJObj");
static_assert(offsetof(HSD_JObj, next) == 0x8 && offsetof(HSD_JObj, child) == 0x10 &&
                  offsetof(HSD_JObj, rotate) == 0x1C && offsetof(HSD_JObj, scale) == 0x2C &&
                  offsetof(HSD_JObj, translate) == 0x38,
              "guest layout of HSD_JObj");
static_assert(offsetof(ActorToyConstants, part_with_flag) == 0x1F0 && sizeof(ActorToyConstants) == 0x380,
              "guest layout of the unit's constants");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<StateMethod, global_id::xobjactortoy_ptmf_null> null_state_method_global{};
#define __ptmf_null (*null_state_method_global)
constexpr gc::global<ActorToyConstants, global_id::xobjactortoy_actor_toy_constants> actor_toy_constants_global{};
#define actor_toy_constants (*actor_toy_constants_global)

constexpr gc::global<StateMethod, global_id::xobjactortoy_toy_first_state_method> toy_first_state_method_global{};
#define toy_first_state_method (*toy_first_state_method_global)
constexpr gc::global<ToySounds, global_id::xobjactortoy_toy_sounds> toy_sounds_global{};
#define toy_sounds (*toy_sounds_global)
constexpr gc::global<Vec, global_id::xobjactortoy_toy_zero_position> toy_zero_position_global{};
#define toy_zero_position (*toy_zero_position_global)
constexpr gc::global<Vec, global_id::xobjactortoy_toy_zero_angles> toy_zero_angles_global{};
#define toy_zero_angles (*toy_zero_angles_global)

// The game's floating-point mode, and its single quotient.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#define TOY_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

// The original's branches of the two switches on the model (GC_PATH_SWITCH), in its order (signed compares).
static s32 toy_action_path(s32 id) {
    if (GC_TAKEN(id == 0x159))
        return id;
    if (GC_TAKEN(id >= 0x159)) {
        if (GC_TAKEN(id == 0x25E))
            return id;
        if (GC_TAKEN(id >= 0x25E)) {
            if (!GC_TAKEN(id == 0x485) && !GC_TAKEN(id >= 0x485))
                GC_TAKEN(id >= 0x26E);
            return id;
        }
        if (GC_TAKEN(id == 0x1D3))
            return id;
        if (GC_TAKEN(id >= 0x1D3))
            GC_TAKEN(id >= 0x1FD);
        else
            GC_TAKEN(id == 0x16C);
        return id;
    }
    if (GC_TAKEN(id == 0x110))
        return id;
    if (GC_TAKEN(id >= 0x110)) {
        if (GC_TAKEN(id == 0x156))
            return id;
        if (GC_TAKEN(id >= 0x156))
            GC_TAKEN(id >= 0x158);
        else
            GC_TAKEN(id == 0x117);
        return id;
    }
    if (!GC_TAKEN(id == 0x6F) && !GC_TAKEN(id >= 0x6F))
        GC_TAKEN(id == 0xF);
    return id;
}
static s32 toy_sounds_path(s32 id) {
    if (GC_TAKEN(id == 0x1FC))
        return id;
    if (GC_TAKEN(id >= 0x1FC)) {
        if (GC_TAKEN(id == 0x317))
            return id;
        if (GC_TAKEN(id >= 0x317)) {
            GC_TAKEN(id == 0x485);
            return id;
        }
        if (!GC_TAKEN(id == 0x26C) && !GC_TAKEN(id >= 0x26C))
            GC_TAKEN(id == 0x25E);
        return id;
    }
    if (GC_TAKEN(id == 0x117))
        return id;
    if (GC_TAKEN(id >= 0x117)) {
        if (!GC_TAKEN(id == 0x159) && !GC_TAKEN(id < 0x159))
            GC_TAKEN(id >= 0x1FB);
        return id;
    }
    if (!GC_TAKEN(id == 0x110) && !GC_TAKEN(id >= 0x110))
        GC_TAKEN(id == 0x6F);
    return id;
}

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xA, global_id::xobjactortoy_translate> jobj_h_translate{};
constexpr text<7, global_id::xobjactortoy_file_jobj_h> jobj_h_file{};
constexpr text<5, global_id::xobjactortoy_jobj> jobj_h_jobj{};
constexpr text<6, global_id::xobjactortoy_scale> jobj_h_scale{};
constexpr text<7, global_id::xobjactortoy_rotate> jobj_h_rotate{};

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObjActor_ClearMotion, global_id::x_obj_actor_clear_motion)
XOBJ_GUEST(void, XObjActor_Reset, global_id::x_obj_actor_reset)
XOBJ_GUEST(void, XObjActor_ResetState, global_id::x_obj_actor_reset_state)
XOBJ_GUEST(void, HSD_JObjSetFlags, global_id::hsd_jobj_set_flags)
XOBJ_GUEST(void, HSD_JObjClearFlags, global_id::hsd_jobj_clear_flags)

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The end of a local CJObj: the destructors of the class and of its members store their vtable pointers, after a test
// of the address of each member.
#define DESTROY_LOCAL_JOBJ(object) destroy_local_jobj(&(object))
static void destroy_member(CVec* member) {
    if (GC_FALLS_THROUGH(member != NULL))
        member->gc_construct_CVec(); // the same store as its constructor's
}
static void destroy_local_jobj(CJObj* object) {
    object->gc_vtable = gc::ptr_cast<BE(u32)>(CJObj_vtable.address());
    destroy_member(&object->scale);
    destroy_member(&object->rotate);
    destroy_member(&object->translate);
}

#include "xobjactortoy.cpp"

#undef __ptmf_null
#undef actor_toy_constants
#undef toy_first_state_method
#undef toy_sounds
#undef toy_zero_position
#undef toy_zero_angles
#undef GC_FP_MODE
#undef TOY_FDIVS

} // namespace game_xobjactortoy

GC_DECOMP_EXPORT(x_obj_actor_toy_reset_action,
                 game_xobjactortoy::XObjActorToy_ResetAction, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor_toy_clear_state_method,
                 game_xobjactortoy::XObjActorToy_ClearStateMethod, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_jobj_set_jobj, game_xobjactortoy::CJObj_SetJObj, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor_toy_update_part_visibility,
                 game_xobjactortoy::XObjActorToy_UpdatePartVisibility, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor_toy_reset, game_xobjactortoy::XObjActorToy_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_actor_toy_reset_state, game_xobjactortoy::XObjActorToy_ResetState, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_5_c_jobj_fv,
                 gcsrc::constructor_entry<&game_xobjactortoy::CJObj::gc_construct_CJObj>::call, gc::abi::flag_none);
