// Clang companion of shadow.c (HSD shadows): binds the unit's texts and the functions it calls to guest memory and
// guest code, compiles shadow.c inside a namespace, then exports its function to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_shadow {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "shadow.h"

static_assert(sizeof(HSD_Shadow) == 0x28 && offsetof(HSD_Shadow, camera) == 4 && offsetof(HSD_Shadow, scale_s) == 0xC &&
                  offsetof(HSD_Shadow, translate_t) == 0x18 && offsetof(HSD_Shadow, active) == 0x1C &&
                  offsetof(HSD_Shadow, flag_cleared_at_creation) == 0x20 && sizeof(HSD_ObjAllocData) == 0x2C,
              "size given to HSD_ObjAllocInit, field offsets read in the original code");
static_assert(sizeof(Vec3) == 0xC && offsetof(HSD_ViewingRect, up) == 0xC &&
                  offsetof(HSD_ViewingRect, right_axis) == 0x18 && offsetof(HSD_ViewingRect, plane_origin) == 0x24 &&
                  offsetof(HSD_ViewingRect, view_direction) == 0x30 && offsetof(HSD_ViewingRect, distance) == 0x3C &&
                  offsetof(HSD_ViewingRect, top) == 0x40 && offsetof(HSD_ViewingRect, bottom) == 0x44 &&
                  offsetof(HSD_ViewingRect, left) == 0x48 && offsetof(HSD_ViewingRect, right) == 0x4C &&
                  offsetof(HSD_ViewingRect, flags) == 0x50,
              "field offsets of HSD_ViewingRect read in the original code");
static_assert(offsetof(HSD_TObj, src) == 0x10 && offsetof(HSD_TObj, wrap_s) == 0x40 &&
                  offsetof(HSD_TObj, wrap_t) == 0x44 && offsetof(HSD_TObj, flags) == 0x4C &&
                  offsetof(HSD_ImageDesc, format) == 8,
              "fields of a texture written by HSD_ShadowAlloc");
static_assert(offsetof(HSD_Shadow, texture) == 8 && offsetof(HSD_TObj, imagedesc) == 0x58 &&
                  offsetof(HSD_ImageDesc, width) == 4 && offsetof(HSD_ImageDesc, height) == 6,
              "field offsets read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_shadow_shadow_alloc_data> shadow_alloc_data_global{};
#define shadow_alloc_data (*shadow_alloc_data_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::hsd_shadow_file_shadow_c> shadow_file_shadow_c{};
constexpr text<0x7, global_id::hsd_shadow_shadow> shadow_shadow{};
constexpr text<0x5, global_id::hsd_shadow_rect> shadow_rect{};
constexpr text<0x9, global_id::hsd_shadow_position> shadow_position{};
constexpr text<0xa, global_id::hsd_shadow_width_0> shadow_width_0{};
constexpr text<0xb, global_id::hsd_shadow_height_0> shadow_height_0{};
constexpr text<0x9, global_id::hsd_shadow_size_0> shadow_size_0{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SHADOW_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
SHADOW_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
SHADOW_GUEST(void, PSVECScale, global_id::ps_vec_scale)
SHADOW_GUEST(f32, PSVECDotProduct, global_id::ps_vec_dot_product)
SHADOW_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
SHADOW_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product)
SHADOW_GUEST(f32, PSVECMag, global_id::ps_vec_mag)
SHADOW_GUEST(void, HSD_VecGetOrthogonal, global_id::hsd_vec_get_orthogonal)
SHADOW_GUEST(PTR(HSD_ImageDesc), HSD_ImageDescAlloc, global_id::hsd_image_desc_alloc)
SHADOW_GUEST(PTR(HSD_TObj), HSD_TObjAlloc, global_id::hsd_tobj_alloc)
SHADOW_GUEST(void, HSD_MObjAddShadowTexture, global_id::hsd_mobj_add_shadow_texture)
SHADOW_GUEST(void, HSD_MObjDeleteShadowTexture, global_id::hsd_mobj_delete_shadow_texture)
SHADOW_GUEST(PTR(HSD_CObj), HSD_CObjAlloc, global_id::hsd_cobj_alloc)
SHADOW_GUEST(void, HSD_JObjUnref, global_id::hsd_jobj_unref)
SHADOW_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
SHADOW_GUEST(PTR(HSD_SList), HSD_SListRemove, global_id::hsd_slist_remove)
SHADOW_GUEST(void, HSD_Free, global_id::hsd_free)
SHADOW_GUEST(PTR(void), HSD_Alloc, global_id::hsd_alloc)
#undef SHADOW_GUEST

// The functions given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original
// passes a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
static void memset(PTR(void) destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}

// The camera's size, given as integers: converted to the parameters' types.
constexpr gc::guest_function<global_id::hsd_cobj_set_viewportfx4> hsd_cobj_set_viewportfx4{};
static void HSD_CObjSetViewportfx4(PTR(HSD_CObj) cobj, f32 left, f32 right, f32 top, f32 bottom) {
    gcsrc::call_guest<void>(hsd_cobj_set_viewportfx4.address(), cobj, left, right, top, bottom);
}
constexpr gc::guest_function<global_id::hsd_cobj_set_scissorx4> hsd_cobj_set_scissorx4{};
static void HSD_CObjSetScissorx4(PTR(HSD_CObj) cobj, u16 left, u16 right, u16 top, u16 bottom) {
    gcsrc::call_guest<void>(hsd_cobj_set_scissorx4.address(), cobj, left, right, top, bottom);
}

// The GX functions, with the console's argument types.
constexpr gc::guest_function<global_id::gx_get_tex_buffer_size> gx_get_tex_buffer_size{};
static u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, u8 mipmap, u8 max_lod) {
    return gcsrc::call_guest<u32>(gx_get_tex_buffer_size.address(), width, height, format, mipmap, max_lod);
}
constexpr gc::guest_function<global_id::gx_set_tex_copy_src> gx_set_tex_copy_src{};
static void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) {
    gcsrc::call_guest<void>(gx_set_tex_copy_src.address(), left, top, width, height);
}
constexpr gc::guest_function<global_id::gx_set_tex_copy_dst> gx_set_tex_copy_dst{};
static void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap) {
    gcsrc::call_guest<void>(gx_set_tex_copy_dst.address(), width, height, format, mipmap);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The single quotient of the CPU (gc_fp.h, in the mode above).
#define SHADOW_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

// Constant of the C library.
#define SHADOW_FLT_MIN 1.1754943508222875e-38f

#include "shadow.c"

#undef SHADOW_FDIVS
#undef SHADOW_FLT_MIN
#undef shadow_alloc_data

} // namespace hsd_shadow

GC_DECOMP_EXPORT(hsd_viewing_rect_add_rect, hsd_shadow::HSD_ViewingRectAddRect, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_viewing_rect_check, hsd_shadow::HSD_ViewingRectCheck, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_viewing_rect_init, hsd_shadow::HSD_ViewingRectInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_shadow_delete_object, hsd_shadow::HSD_ShadowDeleteObject, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_shadow_set_active, hsd_shadow::HSD_ShadowSetActive, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_shadow_set_size, hsd_shadow::HSD_ShadowSetSize, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_shadow_init, hsd_shadow::HSD_ShadowInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_shadow_alloc, hsd_shadow::HSD_ShadowAlloc, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_shadow_init_alloc_data, hsd_shadow::HSD_ShadowInitAllocData, gc::abi::flag_none);
