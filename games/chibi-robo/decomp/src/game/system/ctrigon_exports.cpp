// Clang companion of ctrigon.cpp (the triangles of a display list): binds the functions the unit calls to guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// ccamera_exports.cpp). Never compiled by the original compiler.
#define GC_FP_MODE ::gc::fp::mode::non_ieee
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <bit>
#include <cstddef>

namespace game_ctrigon {

// The vtables that the inline constructors of game.h store.
#define CTRIGON_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CTRIGON_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CTRIGON_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CTRIGON_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CTRIGON_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CTRIGON_VTABLE

#include "ctrigon.h"

static_assert(sizeof(HSD_VtxDescList) == 0x18 && offsetof(HSD_VtxDescList, attr_type) == 4 &&
                  offsetof(HSD_VtxDescList, comp_type) == 0xC,
              "guest layout of HSD_VtxDescList");
static_assert(offsetof(TriangleFilter, get_vertices) == 0xC && offsetof(TriangleFilter, accepted_count) == 0x24 &&
                  offsetof(TriangleFilter, rejected_count) == 0x28 && sizeof(TriangleCorners) == 0x24 &&
                  sizeof(CVec) == 0x10,
              "guest layout of TriangleFilter");

// The branches of the original's comparisons on the format of a colour given directly.
static s32 color_format_path(s32 format) {
    if (GC_TAKEN(format == GX_RGBA4))
        return format;
    if (GC_TAKEN(format >= GX_RGBA4)) {
        if (!GC_TAKEN(format == GX_RGBA8))
            GC_TAKEN(format >= GX_RGBA8);
        return format;
    }
    if (GC_TAKEN(format == GX_RGB8))
        return format;
    if (GC_TAKEN(format >= GX_RGB8))
        return format;
    GC_TAKEN(format >= GX_RGB565);
    return format;
}

// The square root's instructions (single rounding), the bits of a float and the C library's constants.
#define FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define FRSQRTE(x) ::gc::fp::frsqrte(x)
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)
constexpr gc::global<BE(f32), global_id::msg_float_nan> float_nan_global{};
#define C_LIBRARY_NAN (*float_nan_global)
constexpr gc::global<BE(f32), global_id::c_library_float_epsilon> float_epsilon_global{};
#define C_LIBRARY_EPSILON (*float_epsilon_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CTRIGON_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CTRIGON_GUEST(f64, atan2, global_id::msl_atan2)
CTRIGON_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
CTRIGON_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product_2)
CTRIGON_GUEST(f32, PSVECMag, global_id::ps_vec_mag)
CTRIGON_GUEST(void, Triangle_GetNormal, global_id::triangle_get_normal)
#undef CTRIGON_GUEST

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

#include "ctrigon.cpp"

#undef FNMSUB
#undef FRSQRTE
#undef FLOAT_WORD
#undef C_LIBRARY_NAN
#undef C_LIBRARY_EPSILON

} // namespace game_ctrigon

GC_DECOMP_EXPORT(vtx_desc_get_vertex_size, game_ctrigon::VtxDesc_GetVertexSize, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(triangle_filter_accepts, game_ctrigon::TriangleFilter_Accepts, gc::abi::flag_path_marked);
