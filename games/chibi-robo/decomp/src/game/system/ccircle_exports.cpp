// Clang companion of ccircle.cpp (where a primitive is drawn): binds the functions the unit calls to guest code,
// compiles the unit inside a namespace, then exports its function to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccircle {

// The vtables that the inline constructors of game.h store.
#define CCIRCLE_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CCIRCLE_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CCIRCLE_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CCIRCLE_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CCIRCLE_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CCIRCLE_VTABLE

#include "ccircle.h"

static_assert(offsetof(PrimitiveTransform, billboard) == 4 && offsetof(PrimitiveTransform, billboard_angle) == 8 &&
                  offsetof(PrimitiveTransform, translation) == 0xC && offsetof(PrimitiveTransform, scale) == 0x3C &&
                  offsetof(PrimitiveTransform, rotation_x) == 0x6C &&
                  offsetof(PrimitiveTransform, rotation_y) == 0x9C &&
                  offsetof(PrimitiveTransform, rotation_z) == 0xCC && offsetof(PrimitiveTransform, model) == 0xFC &&
                  offsetof(PrimitiveTransform, model_view) == 0x12C &&
                  offsetof(PrimitiveTransform, rotation_order) == 0x15C &&
                  offsetof(PrimitiveTransform, replacement) == 0x160 && sizeof(PrimitiveTransform) == 0x164,
              "guest layout of PrimitiveTransform");

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CCIRCLE_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CCIRCLE_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
CCIRCLE_GUEST(void, GXLoadPosMtxImm, global_id::gx_load_pos_mtx_imm)
CCIRCLE_GUEST(void, GXSetCurrentMtx, global_id::gx_set_current_mtx)
CCIRCLE_GUEST(void, Mtx_MakeTurnedBillboard, global_id::mtx_make_turned_billboard)
CCIRCLE_GUEST(void, Mtx_MakeBillboard, global_id::mtx_make_billboard)
#undef CCIRCLE_GUEST

// The original's branches of ConcatTransform's switch (GC_PATH_SWITCH), in its order (signed compares).
static s32 rotation_order_path(s32 order) {
    if (GC_TAKEN(order == 3))
        return order;
    if (GC_TAKEN(order >= 3)) {
        if (!GC_TAKEN(order == 5))
            GC_TAKEN(order >= 5);
        return order;
    }
    if (!GC_TAKEN(order == 1) && !GC_TAKEN(order >= 1))
        GC_TAKEN(order >= 0);
    return order;
}

#include "ccircle.cpp"

} // namespace game_ccircle

GC_DECOMP_EXPORT(primitive_transform_load, game_ccircle::PrimitiveTransform_Load, gc::abi::flag_path_marked);
