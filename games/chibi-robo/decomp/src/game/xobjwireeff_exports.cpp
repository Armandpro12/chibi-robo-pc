// Clang companion of xobjwireeff.cpp (the wire's effect and the robot's plug): binds what the unit uses to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjwireeff {

// XObjPlug_DrawWire is not built here yet: the European address of Wire_Draw is not proven. To build once it
// is (tools/decomp_callees.py).
#define PLUG_DRAWS_WIRE 0

#include "xobj_guest.h"
#include "main_game.h"
#include "xobjwireeff.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjWireEff, word_980) == 0x980 && offsetof(XObjWireEff, word_988) == 0x988 &&
                  offsetof(XObjWireEff, word_98c) == 0x98C,
              "guest layout of XObjWireEff");
static_assert(offsetof(XObj, status) == 0x228, "guest layout of XObj");
static_assert(offsetof(XObjPlug, wire) == 0x980 && sizeof(Wire) == 0x394 && offsetof(XObjPlug, wire_start) == 0xD14 &&
                  offsetof(XObjPlug, word_d38) == 0xD38 && offsetof(XObjPlug, word_d3c) == 0xD3C &&
                  offsetof(XObjPlug, second_object) == 0xD48 && offsetof(XObjPlug, word_16d8) == 0x16D8,
              "guest layout of XObjPlug");
static_assert(sizeof(CJObj) == 0x38 && offsetof(CJObj, translate) == 4 && offsetof(CJObj, rotate) == 0x14 &&
                  offsetof(CJObj, scale) == 0x24 && offsetof(CJObj, gc_vtable) == 0x34 &&
                  offsetof(CXObj, group1_object_vec) == 0xC8,
              "guest layout of CJObj and CXObj");
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, rotate) == 0x1C && offsetof(HSD_JObj, scale) == 0x2C &&
                  offsetof(HSD_JObj, translate) == 0x38,
              "guest layout of HSD_JObj");
static_assert(offsetof(CGame, current_camera) == (VERSION == 1 ? 0x48 : 0x44) && offsetof(CGame, object_bc) == 0x96BC &&
                  offsetof(CCamera, view_matrix) == 0xE8,
              "guest layout of the game's state and of CCamera");
static_assert(offsetof(Wire, points) == 0x4 && offsetof(Wire, ends) == 0xC && offsetof(Wire, end_sources) == 0x30 &&
                  offsetof(Wire, dst_alpha) == 0x64 && offsetof(Wire, flags) == 0x68 &&
                  offsetof(Wire, word_88) == 0x88 && offsetof(Wire, records) == 0x8C &&
                  offsetof(Wire, word_384) == 0x384 && offsetof(Wire, word_390) == 0x390,
              "guest layout of Wire");
static_assert(sizeof(WirePoint) == 0x30 && sizeof(WireRecord) == 0x4C, "guest layout of the parts of a wire");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)
XOBJ_GUEST(void, Wire_SetEnd, global_id::wire_set_end)
XOBJ_GUEST(void, Wire_PlaceInCircle, global_id::wire_place_in_circle)
XOBJ_GUEST(void, HSD_JObjSetMtxDirtySub, global_id::hsd_jobj_set_mtx_dirty_sub)
XOBJ_GUEST(s32, EulerToQuat, global_id::euler_to_quat)

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The unit's data (the game's, in its memory).
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<BE(s32), global_id::xobjwireeff_plug_joint_path> plug_joint_path_global{};
#define MainGame (*MainGame_global)
#define PLUG_JOINT_PATH(name) const BE(s32) name[1] = {*plug_joint_path_global}
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x25, global_id::xobjwireeff_jobj_flags_jobj_use_quaternion> jobj_h_no_quaternion{};
constexpr text<0xA, global_id::xobjwireeff_translate> jobj_h_translate{};
constexpr text<7, global_id::xobjwireeff_file_jobj_h> jobj_h_file{};
constexpr text<5, global_id::xobjwireeff_jobj> jobj_h_jobj{};
constexpr text<6, global_id::xobjwireeff_scale> jobj_h_scale{};
constexpr text<7, global_id::xobjwireeff_rotate> jobj_h_rotate{};

// A local CJObj, in guest memory: EulerToQuat gets the address of its angles.
#define LOCAL_JOBJ(name, joint)                                                                                        \
    GC_GUEST_LOCAL(CJObj, name);                                                                                       \
    name.gc_construct_CJObj_from_joint(joint)
// The end of a local CJObj: the destructors of the class and of its members store their vtable pointers. Only the test
// of the address of its angles is left in the original.
#define DESTROY_LOCAL_JOBJ(object) destroy_local_jobj(&(object), &(object).rotate)
static void destroy_local_jobj(CJObj* object, CVec* rotate) {
    object->gc_vtable = gc::ptr_cast<BE(u32)>(CJObj_vtable.address());
    object->scale.gc_construct_CVec(); // the same store as its constructor's
    if (GC_FALLS_THROUGH(rotate != NULL))
        rotate->gc_construct_CVec();
    object->translate.gc_construct_CVec();
}

// A vector returned by value: its components, then its vtable pointer.
#define CVEC_COPY(vec) copy_of_vector(vec)
static CVec copy_of_vector(const CVec& vec) {
    CVec copy;
    copy.CopyFrom(vec);
    copy.gc_construct_CVec();
    return copy;
}

#include "xobjwireeff.cpp"

#undef CVEC_COPY
#undef MainGame
#undef PLUG_JOINT_PATH
#undef LOCAL_JOBJ
#undef DESTROY_LOCAL_JOBJ

} // namespace game_xobjwireeff

GC_DECOMP_EXPORT(x_obj_wire_eff_reset, game_xobjwireeff::XObjWireEff_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(wire_get_point, game_xobjwireeff::Wire_GetPoint, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_plug_reset, game_xobjwireeff::XObjPlug_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_plug_reset_state, game_xobjwireeff::XObjPlug_ResetState, gc::abi::flag_none);
