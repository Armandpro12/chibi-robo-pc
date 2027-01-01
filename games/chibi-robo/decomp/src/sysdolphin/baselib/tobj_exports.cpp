// Clang companion of tobj.c (HSD texture objects): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles tobj.c inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_tobj {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "tobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_TObjInfo) == 0x4C && sizeof(HSD_TObj) == 0xAC,
              "guest layout of the class record and of HSD_TObj (sizes given to hsdInitClassInfo)");
static_assert(sizeof(HSD_ImageDesc) == 0x18 && sizeof(HSD_Tlut) == 0x10 && sizeof(HSD_TObjTev) == 0x20 &&
                  sizeof(HSD_TevDesc) == 0x74,
              "sizes the original gives to the allocator, and of the unit's TEV descriptions");
static_assert(offsetof(HSD_TObj, next) == 8 && offsetof(HSD_TObj, id) == 0xC && offsetof(HSD_TObj, src) == 0x10 &&
                  offsetof(HSD_TObj, mtxid) == 0x14 && offsetof(HSD_TObj, anim_id) == 0x4A &&
                  offsetof(HSD_TObj, flags) == 0x4C && offsetof(HSD_TObj, tlut) == 0x5C &&
                  offsetof(HSD_TObj, aobj) == 0x64 && offsetof(HSD_TObj, tluttbl) == 0x6C &&
                  offsetof(HSD_TObj, coord) == 0xA4 && offsetof(HSD_TObj, tev) == 0xA8,
              "field offsets of HSD_TObj read in the original code");
static_assert(offsetof(HSD_TObj, rotate) == 0x18 && offsetof(HSD_TObj, scale) == 0x28 &&
                  offsetof(HSD_TObj, translate) == 0x34 && offsetof(HSD_TObj, wrap_t) == 0x44 &&
                  offsetof(HSD_TObj, repeat_s) == 0x48 && offsetof(HSD_TObj, repeat_t) == 0x49 &&
                  offsetof(HSD_TObj, mtx) == 0x74 && sizeof(Mtx34) == 0x30 && sizeof(HSD_TObjRotation) == 0x10,
              "field offsets of HSD_TObj read by MakeTextureMtx");
static_assert(offsetof(HSD_TObj, blending) == 0x50 && offsetof(HSD_TObj, imagedesc) == 0x58 &&
                  offsetof(HSD_TObj, lod) == 0x60 && offsetof(HSD_TObj, imagetbl) == 0x68 &&
                  offsetof(HSD_TObj, tlut_index) == 0x70 && offsetof(HSD_TObjLod, bias) == 4 &&
                  offsetof(HSD_TObjTev, konst) == 0x10 && offsetof(HSD_TObjTev, reg0) == 0x14 &&
                  offsetof(HSD_TObjTev, reg1) == 0x18 && offsetof(HSD_TObjTev, active) == 0x1C &&
                  offsetof(HSD_TObjTevColor, a) == 3,
              "field offsets of a texture and of its settings read by TObjUpdateFunc and TObjMakeTExp");
static_assert(offsetof(HSD_TObjInfo, make_mtx) == 0x3C && offsetof(HSD_TObjInfo, load) == 0x40 &&
                  offsetof(HSD_TObjInfo, make_texp) == 0x44 && offsetof(HSD_TObjInfo, update) == 0x48,
              "offsets of the texture class's functions (TObjInfoInit)");
static_assert(offsetof(HSD_ClassInfo, init) == 0x2C && offsetof(HSD_ClassInfo, release) == 0x30 &&
                  offsetof(HSD_ClassInfo, destroy) == 0x34 && offsetof(HSD_ClassInfo, amnesia) == 0x38 &&
                  offsetof(HSD_ClassInfoHead, parent) == 0x14,
              "offsets of the class functions and of the parent class read in the original code");
static_assert(offsetof(HSD_TevDesc, stage) == 8 && offsetof(HSD_TevDesc, coord) == 0xC &&
                  offsetof(HSD_TevDesc, map) == 0x10 && offsetof(HSD_TevDesc, tevconf) == 0x18 &&
                  offsetof(HSD_TevConf, clr_clamp) == 0x1C && offsetof(HSD_TevConf, alpha_op) == 0x24,
              "field offsets of the TEV descriptions written by HSD_TObjSetupVolatileTev");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_TObjInfo, global_id::hsd_tobj_info> hsdTObj_global{};
#define hsdTObj (*hsdTObj_global)
constexpr gc::global<gc::array<BE(u32), BUMP_LIGHT_COUNT>, global_id::hsd_tobj_bump_tex_gen_types>
    bump_tex_gen_types_global{};
#define bump_tex_gen_types (*bump_tex_gen_types_global)
constexpr gc::global<HSD_TevDesc, global_id::hsd_tobj_shadow_tev_desc> shadow_tev_desc_global{};
#define shadow_tev_desc (*shadow_tev_desc_global)
constexpr gc::global<HSD_TevDesc, global_id::hsd_tobj_bump_tev_desc> bump_tev_desc_global{};
#define bump_tev_desc (*bump_tev_desc_global)
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsdObj_global{};
#define hsdObj (*hsdObj_global)
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_tobj_default_tobj_class> default_tobj_class_global{};
#define default_tobj_class (*default_tobj_class_global)
constexpr gc::global<PTR(HSD_TObj), global_id::hsd_tobj_head> tobj_head_global{};
#define tobj_head (*tobj_head_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x18, global_id::hsd_tobj_library_name> tobj_library_name{};
constexpr text<0x9, global_id::hsd_tobj_class_name> tobj_class_name{};
constexpr text<0x7, global_id::hsd_tobj_file_tobj_c> tobj_file_tobj_c{};
constexpr text<0x6, global_id::hsd_tobj_idesc> tobj_idesc{};
constexpr text<0x4, global_id::hsd_tobj_new> tobj_new{};
constexpr text<0x2, global_id::hsd_tobj_0> tobj_0{};
constexpr text<0x17, global_id::hsd_tobj_unexpected_texmap_id> tobj_unexpected_texmap_id{};
constexpr text<0xf, global_id::hsd_tobj_tobj_imagetbl> tobj_tobj_imagetbl{};
constexpr text<0x21, global_id::hsd_tobj_tobj_repeat_s_tobj_repeat_t> tobj_assert_repeat{};

// The texture class's functions, stored in hsdTObj by TObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::tobj_amnesia_function> tobj_amnesia_function{};
constexpr gc::guest_function<global_id::tobj_release_function> tobj_release_function{};
constexpr gc::guest_function<global_id::tobj_init_function> tobj_init_function{};
constexpr gc::guest_function<global_id::make_texture_mtx_function> make_texture_mtx_function{};
constexpr gc::guest_function<global_id::tobj_make_texp_function> tobj_make_texp_function{};
constexpr gc::guest_function<global_id::tobj_load_function> tobj_load_function{};
constexpr gc::guest_function<global_id::tobj_update_func_function> tobj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define TOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
TOBJ_GUEST(void, TObjMakeTevInputs, global_id::tobj_make_tev_inputs)
TOBJ_GUEST(PTR(HSD_TExp), HSD_TExpTev, global_id::hsd_texp_tev)
TOBJ_GUEST(PTR(HSD_TExp), HSD_TExpCnst, global_id::hsd_texp_cnst)
TOBJ_GUEST(void, HSD_TExpOrder, global_id::hsd_texp_order)
TOBJ_GUEST(void, HSD_TExpColorOp, global_id::hsd_texp_color_op)
TOBJ_GUEST(void, HSD_TExpAlphaOp, global_id::hsd_texp_alpha_op)
TOBJ_GUEST(void, HSD_TExpColorIn, global_id::hsd_texp_color_in)
TOBJ_GUEST(void, HSD_TExpAlphaIn, global_id::hsd_texp_alpha_in)
TOBJ_GUEST(u32, HSD_StateAssignTev, global_id::hsd_state_assign_tev_call)
TOBJ_GUEST(void, HSD_SetupTevStage, global_id::hsd_setup_tev_stage_call)
TOBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
TOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
TOBJ_GUEST(s32, HSD_LObjGetLightMaskDiffuse, global_id::hsd_lobj_get_light_mask_diffuse)
TOBJ_GUEST(void, HSD_Free, global_id::hsd_free)
TOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
TOBJ_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
TOBJ_GUEST(void, HSD_MkRotationMtx, global_id::hsd_mk_rotation_mtx)
#undef TOBJ_GUEST

// The matrix functions, whose numbers are singles.
constexpr gc::guest_function<global_id::ps_mtx_trans> mtx_translation_function{};
static void PSMTXTrans(PTR(Mtx34) m, f32 x, f32 y, f32 z) {
    gcsrc::call_guest<void>(mtx_translation_function.address(), m, x, y, z);
}
constexpr gc::guest_function<global_id::ps_mtx_scale> ps_mtx_scale{};
static void PSMTXScale(PTR(Mtx34) m, f32 x, f32 y, f32 z) {
    gcsrc::call_guest<void>(ps_mtx_scale.address(), m, x, y, z);
}

// The GX function, with the console's argument types.
constexpr gc::guest_function<global_id::gx_set_tex_coord_gen2> gx_set_tex_coord_gen2{};
static void GXSetTexCoordGen2(u32 coord, u32 function, u32 source, u32 matrix, u8 normalize, u32 post_matrix) {
    gcsrc::call_guest<void>(gx_set_tex_coord_gen2.address(), coord, function, source, matrix, normalize, post_matrix);
}

// The functions below are given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}
constexpr gc::guest_function<global_id::hsd_alloc_mem_piece> hsd_alloc_mem_piece{};
static PTR(void) hsdAllocMemPiece(s32 size) {
    return gcsrc::call_guest<PTR(void)>(hsd_alloc_mem_piece.address(), size);
}
constexpr gc::guest_function<global_id::hsd_free_mem_piece> hsd_free_mem_piece{};
template <class P> static void hsdFreeMemPiece(P piece, s32 size) {
    gcsrc::call_guest<void>(hsd_free_mem_piece.address(), piece, size);
}
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Assertions and panics stop the game [hypothesis for HSD_Panic: it ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// The original's branches of HSD_TObjAssignResources's switches on the coordinate source, in its order: textures whose
// coordinates come from the geometry, then those that have their own.
static u32 generated_coord_path(u32 source) {
    if (GC_TAKEN(source >= TEX_COORD_TOON))
        return source;
    GC_TAKEN(source >= TEX_COORD_REFLECTION);
    return source;
}
static u32 own_coord_path(u32 source) {
    GC_TAKEN(source == TEX_COORD_UV);
    return source;
}

// The original's branches of TObjMakeTExp's two switches, in its order: the values are compared in halves.
static s32 color_op_path(s32 op) {
    if (GC_TAKEN(op == TEX_COLOR_MODULATE))
        return op;
    if (GC_TAKEN(op >= TEX_COLOR_MODULATE)) {
        if (GC_TAKEN(op == TEX_COLOR_ADD))
            return op;
        if (GC_TAKEN(op >= TEX_COLOR_ADD)) {
            GC_TAKEN(op == TEX_COLOR_SUB);
            return op;
        }
        if (GC_TAKEN(op == TEX_COLOR_PASS))
            return op;
        if (GC_TAKEN(op >= TEX_COLOR_PASS))
            return op;
        GC_TAKEN(op == TEX_COLOR_REPLACE);
        return op;
    }
    if (GC_TAKEN(op == TEX_COLOR_MIX_BY_COLOR))
        return op;
    if (GC_TAKEN(op >= TEX_COLOR_MIX_BY_COLOR)) {
        GC_TAKEN(op == TEX_COLOR_BLEND);
        return op;
    }
    if (GC_TAKEN(op == TEX_COLOR_MIX_BY_ALPHA))
        return op;
    if (GC_TAKEN(op >= TEX_COLOR_MIX_BY_ALPHA))
        return op;
    GC_TAKEN(op == TEX_COLOR_NONE);
    return op;
}
static s32 alpha_op_path(s32 op) {
    if (GC_TAKEN(op == TEX_ALPHA_REPLACE))
        return op;
    if (GC_TAKEN(op >= TEX_ALPHA_REPLACE)) {
        if (GC_TAKEN(op == TEX_ALPHA_ADD))
            return op;
        if (GC_TAKEN(op >= TEX_ALPHA_ADD)) {
            GC_TAKEN(op == TEX_ALPHA_SUB);
            return op;
        }
        GC_TAKEN(op == TEX_ALPHA_PASS);
        return op;
    }
    if (GC_TAKEN(op == TEX_ALPHA_BLEND))
        return op;
    if (GC_TAKEN(op >= TEX_ALPHA_BLEND)) {
        GC_TAKEN(op == TEX_ALPHA_MODULATE);
        return op;
    }
    if (GC_TAKEN(op == TEX_ALPHA_MIX_BY_ALPHA))
        return op;
    if (GC_TAKEN(op >= TEX_ALPHA_MIX_BY_ALPHA))
        return op;
    GC_TAKEN(op == TEX_ALPHA_NONE);
    return op;
}

// The original's branches of setup_coord_gen's switch on the coordinate source (GC_PATH_SWITCH), in its order.
static u32 coord_source_path(u32 source) {
    if (GC_TAKEN(source == TEX_COORD_SHADOW))
        return source;
    if (GC_TAKEN(source >= TEX_COORD_SHADOW))
        return source;
    GC_TAKEN(source >= TEX_COORD_REFLECTION);
    return source;
}

// The single quotient of the CPU (gc_float.h, in the mode above).
#define TOBJ_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

#include "tobj.c"

#undef TOBJ_FDIVS
#undef hsdTObj
#undef bump_tex_gen_types
#undef shadow_tev_desc
#undef bump_tev_desc
#undef hsdObj
#undef default_tobj_class
#undef tobj_head

} // namespace hsd_tobj

GC_DECOMP_EXPORT(tobj_info_init, hsd_tobj::TObjInfoInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(tobj_release, hsd_tobj::TObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(tobj_init, hsd_tobj::TObjInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_image_desc_alloc, hsd_tobj::HSD_ImageDescAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_alloc, hsd_tobj::HSD_TObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_remove_all, hsd_tobj::HSD_TObjRemoveAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_assign_resources, hsd_tobj::HSD_TObjAssignResources, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(tobj_make_texp, hsd_tobj::TObjMakeTExp, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_setup_volatile_tev, hsd_tobj::HSD_TObjSetupVolatileTev, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_setup_texture_coord_gen, hsd_tobj::HSD_TObjSetupTextureCoordGen, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(make_texture_mtx, hsd_tobj::MakeTextureMtx, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_get_current_by_type, hsd_tobj::_HSD_TObjGetCurrentByType, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(tobj_update_func, hsd_tobj::TObjUpdateFunc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_req_anim_all_by_flags, hsd_tobj::HSD_TObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tobj_remove_anim_all, hsd_tobj::HSD_TObjRemoveAnimAll, gc::abi::flag_path_marked);
