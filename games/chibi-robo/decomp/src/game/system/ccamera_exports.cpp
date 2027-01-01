// Clang companion of ccamera.cpp (the game's camera): binds the functions and the data the unit uses to guest code and
// memory, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cstddef>

namespace game_ccamera {

// The vtables that the inline constructors of game.h store.
#define CCAMERA_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CCAMERA_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CCAMERA_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CCAMERA_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CCAMERA_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CCAMERA_VTABLE

#include "ccamera.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_Obj, ref_count) == 4 && sizeof(HSD_Obj) == 8,
              "guest layout of the header of an HSD object");
static_assert(sizeof(HSD_CObj) == 0x8C && offsetof(HSD_CObj, viewport) == 0xC && offsetof(HSD_CObj, scissor) == 0x1C &&
                  offsetof(HSD_CObj, eyepos) == 0x24 && offsetof(HSD_CObj, up) == 0x2C &&
                  offsetof(HSD_CObj, near_plane) == 0x38 && offsetof(HSD_CObj, projection) == 0x40 &&
                  offsetof(HSD_CObj, projection_type) == 0x50 && offsetof(HSD_CObj, view_mtx) == 0x54 &&
                  offsetof(HSD_CObj, aobj) == 0x84 && offsetof(HSD_CObj, inverse_view_mtx) == 0x88,
              "guest layout of HSD_CObj");
static_assert(offsetof(DisplayMode, fbWidth) == 4 && offsetof(DisplayMode, efbHeight) == 6 &&
                  offsetof(DisplayMode, viHeight) == 0x10,
              "guest layout of a display mode");
static_assert(offsetof(CCamera, source) == 0x90 && offsetof(CCamera, vec_a) == 0x94 &&
                  offsetof(CCamera, vec_b) == 0xA4 && offsetof(CCamera, vec_c) == 0xB4 &&
                  offsetof(CCamera, vec_d) == 0xC4 && offsetof(CCamera, float_e4) == 0xE4 &&
                  offsetof(CCamera, gc_vtable) == 0x190 && sizeof(CCamera) == 0x194,
              "guest layout of CCamera");
static_assert(offsetof(CStack, storage) == 0 && offsetof(CStack, top) == 4 && offsetof(CStack, size) == 8,
              "guest layout of CStack");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Data of the original's program the unit reads.
constexpr gc::global<HSD_CObjViewport, global_id::ccamera_viewport_template> viewport_template_global{};
constexpr gc::global<HSD_CObjScissor, global_id::ccamera_scissor_template> scissor_template_global{};
constexpr gc::global<BE(s32), global_id::file_heap> gFileHeap_global{};
#define gFileHeap (*gFileHeap_global)

// A local of guest memory filled from its template, as the original's initializer does.
#define EMPTY_SCISSOR(name)                                                                                            \
    GC_GUEST_LOCAL(HSD_CObjScissor, name);                                                                             \
    name = *scissor_template_global
#define EMPTY_VIEWPORT(name)                                                                                           \
    GC_GUEST_LOCAL(HSD_CObjViewport, name);                                                                            \
    name = *viewport_template_global

// Floating-point instructions gcsrc.h has no name for (single rounding), the bits of a float and the C library's NaN.
// FMADDS computes its second factor first, as the original does: both factors may call the C library.
#define FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define FMADDS(a, c, b)                                                                                                \
    ([&] {                                                                                                             \
        const f32 second_factor = (c);                                                                                 \
        return ::gc::fp::fmadds(GC_FP_MODE, (a), second_factor, (b));                                                  \
    }())
#define FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define FRSQRTE(x) ::gc::fp::frsqrte(x)
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
#define CAMERA_NAN ::std::bit_cast<f32>(u32{0x7FFFFFFF})

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CCAMERA_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CCAMERA_GUEST(f64, cos, global_id::msl_cos)
CCAMERA_GUEST(f64, sin, global_id::msl_sin)
CCAMERA_GUEST(f64, atan2, global_id::msl_atan2)
CCAMERA_GUEST(PTR(void), OSAllocFromHeap, global_id::os_alloc_from_heap)
CCAMERA_GUEST(void, OSFreeToHeap, global_id::os_free_to_heap)
CCAMERA_GUEST(f32, PSVECDistance, global_id::ps_vec_distance)
CCAMERA_GUEST(void, HSD_CObjSetScissor, global_id::hsd_cobj_set_scissor)
CCAMERA_GUEST(void, HSD_CObjSetViewportf, global_id::hsd_cobj_set_viewportf)
#undef CCAMERA_GUEST

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

#include "ccamera.cpp"

#undef EMPTY_SCISSOR
#undef EMPTY_VIEWPORT
#undef gFileHeap
#undef FDIVS
#undef FMADDS
#undef FNMSUB
#undef FRSQRTE
#undef FLOAT_WORD
#undef CAMERA_NAN

} // namespace game_ccamera

GC_DECOMP_EXPORT(c_stack_allocate, game_ccamera::CStack_Allocate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_set_vec_c4_from, game_ccamera::CCamera_SetVecC4From, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_vec_c4, game_ccamera::CCamera_SetVecC4, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_update_distance, game_ccamera::CCamera_UpdateDistance, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_update_angles, game_ccamera::CCamera_UpdateAngles, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_update_eye_from_angles, game_ccamera::CCamera_UpdateEyeFromAngles, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_scissor_from_mode, game_ccamera::CCamera_SetScissorFromMode, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_set_viewport_from_mode, game_ccamera::CCamera_SetViewportFromMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_detach, game_ccamera::CCamera_Detach, gc::abi::flag_path_marked);
