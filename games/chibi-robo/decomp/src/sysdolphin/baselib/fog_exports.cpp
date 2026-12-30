// Clang companion of fog.c (HSD fog): binds the unit's data and the functions it calls to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md 2026-12-13;
// same pattern as wobj_exports.cpp). Never compiled by the original compiler.
//
// What the GX library writes or reads by address (viewport, projection, matrix, table) are locals of guest memory
// (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_fog {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "fog.h"

static_assert(offsetof(HSD_Fog, type) == 8 && offsetof(HSD_Fog, adj) == 0xC && offsetof(HSD_Fog, start) == 0x10 &&
                  offsetof(HSD_Fog, end) == 0x14 && offsetof(HSD_Fog, color) == 0x18,
              "field offsets of HSD_Fog read in the original code");
static_assert(offsetof(HSD_FogAdj, center) == 0xC && offsetof(HSD_FogAdj, width) == 0xE &&
                  offsetof(HSD_FogAdj, projection) == 0x10,
              "field offsets of HSD_FogAdj read in the original code");
static_assert(sizeof(HSD_FogProjection) == 0x1C && sizeof(HSD_FogViewport) == 0x18 && sizeof(GXFogAdjTable) == 0x14 &&
                  sizeof(HSD_FogProjectionMtx) == 0x40 && sizeof(GXColor) == 4,
              "sizes of the original's locals, read in its stack frame");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<GXColor, global_id::hsd_fog_fog_off_color> fog_off_color_global{};
#define fog_off_color (*fog_off_color_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x1e, global_id::hsd_fog_you_must_specify_cobj_first> fog_you_must_specify_cobj_first{};
constexpr text<0x6, global_id::hsd_fog_file_fog_c> fog_file_fog_c{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define FOG_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
FOG_GUEST(void, GXGetProjectionv, global_id::gx_get_projectionv)
FOG_GUEST(void, GXGetViewportv, global_id::gx_get_viewportv)
FOG_GUEST(PTR(HSD_CObj), HSD_CObjGetCurrent, global_id::hsd_cobj_get_current)
FOG_GUEST(u32, HSD_FogAdjGetFlags, global_id::hsd_fog_adj_get_flags)
#undef FOG_GUEST

// The parameters' own types: the original converts the arguments to them.
constexpr gc::guest_function<global_id::gx_init_fog_adj_table> gx_init_fog_adj_table{};
static void GXInitFogAdjTable(PTR(GXFogAdjTable) table, u16 width, PTR(HSD_FogProjectionMtx) projection) {
    gcsrc::call_guest<void>(gx_init_fog_adj_table.address(), table, width, projection);
}
constexpr gc::guest_function<global_id::gx_set_fog_range_adj> gx_set_fog_range_adj{};
static void GXSetFogRangeAdj(u8 enable, u16 center, PTR(GXFogAdjTable) table) {
    gcsrc::call_guest<void>(gx_set_fog_range_adj.address(), enable, center, table);
}

// The original evaluates the arguments of GXSetFog from the last one to the first: it asks for the far plane, then for
// the near one. The two functions give calls to make here, which GXSetFog makes in that order.
constexpr gc::guest_function<global_id::hsd_cobj_get_near> hsd_cobj_get_near{};
constexpr gc::guest_function<global_id::hsd_cobj_get_far> hsd_cobj_get_far{};
static auto HSD_CObjGetNear(PTR(HSD_CObj) cobj) {
    return [cobj] { return gcsrc::call_guest<f32>(hsd_cobj_get_near.address(), cobj); };
}
static auto HSD_CObjGetFar(PTR(HSD_CObj) cobj) {
    return [cobj] { return gcsrc::call_guest<f32>(hsd_cobj_get_far.address(), cobj); };
}
// It takes its color by value: the address of a copy in the call's guest frame.
constexpr gc::guest_function<global_id::gx_set_fog> gx_set_fog{};
static void GXSetFog(s32 type, f32 start, f32 end, f32 near_plane, f32 far_plane, GXColor color) {
    gcsrc::call_guest<void>(gx_set_fog.address(), type, start, end, near_plane, far_plane, color);
}
template <class N, class F>
static void GXSetFog(s32 type, f32 start, f32 end, N near_plane, F far_plane, GXColor color) {
    const f32 far_value = far_plane();
    const f32 near_value = near_plane();
    GXSetFog(type, start, end, near_value, far_value, color);
}

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Panics stop the game [hypothesis: HSD_Panic ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// The switch on the kind of projection: perspective, else past it.
static s32 projection_type_path(s32 type) {
    GC_TAKEN(type == GX_PERSPECTIVE);
    return type;
}

// The middle of a segment, as the original computes it (fmadds).
#define MIDDLE_OF(start, length) MTX_FMADDS(length, 0.5f, start)

#include "fog.c"

#undef MIDDLE_OF
#undef fog_off_color

} // namespace hsd_fog

GC_DECOMP_EXPORT(hsd_fog_apply, hsd_fog::HSD_FogApply, gc::abi::flag_path_marked);
