// Clang companion of clight.cpp (the game's light): binds the functions the unit calls to guest code, compiles the unit
// inside a namespace, then exports its functions to the gateway (same pattern as wobj_exports.cpp). Never compiled by
// the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_clight {

// The vtables that the inline constructors of game.h store.
#define CLIGHT_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CLIGHT_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CLIGHT_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CLIGHT_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CLIGHT_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CLIGHT_VTABLE

#include "clight.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_Obj, ref_count) == 4 && sizeof(HSD_Obj) == 8,
              "guest layout of the header of an HSD object");
static_assert(sizeof(HSD_WObj) == 0x20 && offsetof(HSD_WObj, flags) == 8 && offsetof(HSD_WObj, pos) == 0xC &&
                  offsetof(HSD_WObj, aobj) == 0x18 && offsetof(HSD_WObj, robj) == 0x1C,
              "guest layout of HSD_WObj");
static_assert(sizeof(HSD_LObj) == 0xD4 && offsetof(HSD_LObj, flags) == 8 && offsetof(HSD_LObj, color) == 0x10 &&
                  offsetof(HSD_LObj, position) == 0x18 && offsetof(HSD_LObj, interest) == 0x1C &&
                  offsetof(HSD_LObj, shininess) == 0x38 && offsetof(HSD_LObj, id) == 0x4C &&
                  offsetof(HSD_LObj, spec_id) == 0x90,
              "guest layout of HSD_LObj");
static_assert(offsetof(ShadowObject, view) == 4 && offsetof(ShadowObject, light) == 0x24, "guest layout of a shadow");
static_assert(offsetof(CLight, source) == 0xD4 && offsetof(CLight, color_a) == 0x108 &&
                  offsetof(CLight, color_b) == 0x110 && offsetof(CLight, position_object) == 0x118 &&
                  offsetof(CLight, interest_object) == 0x138 && offsetof(CLight, word_158) == 0x158 &&
                  offsetof(CLight, shadow) == 0x15C && offsetof(CLight, gc_vtable) == 0x354 && sizeof(CLight) == 0x358,
              "guest layout of CLight");
static_assert(offsetof(CShadow, hsd_shadow) == 0 && offsetof(CShadow, in_use) == 4 &&
                  offsetof(CShadow, viewing_rect) == 8 && offsetof(CShadow, camera) == 0x5C &&
                  offsetof(CShadow, byte_1f0) == 0x1F0 && offsetof(CShadow, gc_vtable) == 0x1F4,
              "guest layout of CShadow");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::clight_file_shadow_h> clight_file_shadow_h{};
constexpr text<0x7, global_id::clight_shadow> clight_shadow{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CLIGHT_GUEST(result, name, id)                                                                                 \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CLIGHT_GUEST(void, CShadow_Release, global_id::c_shadow_release)
CLIGHT_GUEST(void, HSD_ViewingRectAddRect, global_id::hsd_viewing_rect_add_rect)
CLIGHT_GUEST(void, HSD_ShadowSetActive, global_id::hsd_shadow_set_active)
CLIGHT_GUEST(void, HSD_ShadowSetSize, global_id::hsd_shadow_set_size)
CLIGHT_GUEST(PTR(ShadowObject), HSD_ShadowAlloc, global_id::hsd_shadow_alloc)
CLIGHT_GUEST(void, HSD_LObjSetFlags, global_id::hsd_lobj_set_flags)
CLIGHT_GUEST(void, HSD_LObjSetColor, global_id::hsd_lobj_set_color)
CLIGHT_GUEST(void, HSD_LObjSetSpot, global_id::hsd_lobj_set_spot)
CLIGHT_GUEST(void, HSD_LObjSetDistAttn, global_id::hsd_lobj_set_dist_attn)
CLIGHT_GUEST(void, HSD_CObjSetNear, global_id::hsd_cobj_set_near)
CLIGHT_GUEST(void, HSD_CObjSetFar, global_id::hsd_cobj_set_far)
CLIGHT_GUEST(void, HSD_CObjSetProjectionType, global_id::hsd_cobj_set_projection_type)
#undef CLIGHT_GUEST

constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The original's branches of the two switches on the type of a light (signed compares), in its order.
// CLight_Init: point, then above it past the spot, then below it ambient, then infinite.
static u32 light_type_path(u32 type) {
    if (GC_TAKEN(type == LOBJ_POINT))
        return type;
    if (GC_TAKEN(type >= LOBJ_POINT)) {
        GC_TAKEN(type >= LOBJ_SPOT + 1);
        return type;
    }
    if (!GC_TAKEN(type == LOBJ_AMBIENT))
        GC_TAKEN(type >= LOBJ_AMBIENT);
    return type;
}
// CShadow_Init: infinite, then below it, then past the spot.
static u32 shadow_type_path(u32 type) {
    if (!GC_TAKEN(type == LOBJ_INFINITE) && !GC_TAKEN(type < LOBJ_INFINITE))
        GC_TAKEN(type >= LOBJ_SPOT + 1);
    return type;
}

#include "clight.cpp"

} // namespace game_clight

GC_DECOMP_EXPORT(c_light_detach, game_clight::CLight_Detach, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_light_init, game_clight::CLight_Init, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_shadow_add_rect, game_clight::CShadow_AddRect, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_shadow_init, game_clight::CShadow_Init, gc::abi::flag_path_marked);
