// Clang companion of mobj.c (HSD material objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles mobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as lobj_exports.cpp). Never compiled by the original compiler.
//
// A local of the decompiled code whose address a guest function gets (a TEV expression pointer on the host stack), and
// a GXColor passed by value, go into the call's guest frame (gcsrc::call_guest, gc::abi::guest_frame), as the
// original's own frame.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstdio>
#include <cstdlib>

namespace hsd_mobj {

#include "mobj.h"

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): single-precision results of the source's
// GC_FMULS/GC_FSUBS are computed as the console does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

// The description of the shared toon texture: only its address is used here (tobj.c reads it).
struct HSD_TObjDesc {
    gc::array<BE(u8), 0x5C> fields_not_used_here;
};

static_assert(sizeof(GXColor) == 4 && sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_MObjInfo) == 0x54,
              "guest layout of the class records (sizes given to hsdInitClassInfo)");
static_assert(sizeof(HSD_MObj) == 0x20 && sizeof(HSD_Material) == 0x14 && sizeof(HSD_PEDesc) == 0xC,
              "guest layout of HSD_MObj and of the blocks MObjLoad copies");
static_assert(offsetof(HSD_MObj, rendermode) == 4 && offsetof(HSD_MObj, tobj) == 8 && offsetof(HSD_MObj, mat) == 0xC &&
                  offsetof(HSD_MObj, pe) == 0x10 && offsetof(HSD_MObj, aobj) == 0x14 &&
                  offsetof(HSD_MObj, tevdesc) == 0x18 && offsetof(HSD_MObj, texp) == 0x1C,
              "field offsets of HSD_MObj read in the original code");
static_assert(offsetof(HSD_Material, diffuse) == 4 && offsetof(HSD_Material, specular) == 8 &&
                  offsetof(HSD_Material, alpha) == 0xC && offsetof(HSD_Material, shininess) == 0x10,
              "field offsets of HSD_Material read in the original code");
static_assert(offsetof(HSD_PEDesc, ref0) == 1 && offsetof(HSD_PEDesc, dst_alpha) == 3, "offsets of HSD_PEDesc");
static_assert(offsetof(HSD_TObj, next) == 8 && offsetof(HSD_TObj, id) == 0xC && offsetof(HSD_TObj, flags) == 0x4C &&
                  offsetof(HSD_TObj, imagedesc) == 0x58,
              "field offsets of HSD_TObj read in the original code");
static_assert(offsetof(HSD_TObjInfo, make_texp) == 0x44, "offset of the texture class's make_texp");
static_assert(offsetof(HSD_MObjInfo, setup) == 0x3C && offsetof(HSD_MObjInfo, load) == 0x40 &&
                  offsetof(HSD_MObjInfo, make_texp) == 0x44 && offsetof(HSD_MObjInfo, setup_tev) == 0x48 &&
                  offsetof(HSD_MObjInfo, update) == 0x4C && offsetof(HSD_MObjInfo, unset) == 0x50,
              "offsets of the material class's functions written by MObjInfoInit");
static_assert(offsetof(HSD_MObjDesc, texdesc) == 8 && offsetof(HSD_MObjDesc, mat) == 0xC &&
                  offsetof(HSD_MObjDesc, pedesc) == 0x14 && offsetof(HSD_MatAnim, texanim) == 8,
              "field offsets of the material descriptions read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_MObjInfo, global_id::hsd_mobj_info> hsd_mobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_class_info> hsd_class_info_global{};
constexpr gc::global<HSD_TObjDesc, global_id::hsd_mobj_toon_desc> tobj_toon_desc_global{};
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_mobj_default_class> default_class_global{};
constexpr gc::global<PTR(HSD_MObj), global_id::hsd_mobj_current> current_mobj_global{};
constexpr gc::global<PTR(HSD_TObj), global_id::hsd_mobj_tobj_toon> tobj_toon_global{};
constexpr gc::global<PTR(HSD_TObj), global_id::hsd_mobj_tobj_shadows> tobj_shadows_global{};
constexpr gc::global<BE(u8), global_id::hsd_mobj_alpha_one> alpha_one_global{};
#define hsdMObj (*hsd_mobj_info_global)
#define hsdClass (*hsd_class_info_global)
#define tobj_toon_desc (*tobj_toon_desc_global)
#define default_class (*default_class_global)
#define current_mobj (*current_mobj_global)
#define tobj_toon (*tobj_toon_global)
#define tobj_shadows (*tobj_shadows_global)
#define alpha_one (*alpha_one_global)

// Texts the unit passes to the assertion, report and class functions (GC_TEXT names of mobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_mobj_assert_file> mobj_file{};
constexpr text<5, global_id::hsd_mobj_assert_mobj> mobj_assert_mobj{};
constexpr text<5, global_id::hsd_mobj_assert_list> mobj_assert_list{};
constexpr text<4, global_id::hsd_mobj_assert_mat> mobj_assert_mat{};
constexpr text<5, global_id::hsd_mobj_assert_tobj> mobj_assert_tobj{};
constexpr text<0x22, global_id::hsd_mobj_assert_descendant> mobj_assert_descendant{};
constexpr text<0xE, global_id::hsd_mobj_assert_tevdesc> mobj_assert_tevdesc{};
constexpr text<0x1F, global_id::hsd_mobj_toon_report> mobj_toon_report{};
constexpr text<0xA, global_id::hsd_mobj_assert_toon> mobj_assert_toon{};
constexpr text<0x18, global_id::hsd_mobj_library_name> mobj_library_name{};
constexpr text<9, global_id::hsd_mobj_class_name> mobj_class_name{};

// The material class's functions, stored in hsdMObj by MObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::hsd_mobj_release_function> mobj_release_function{};
constexpr gc::guest_function<global_id::hsd_mobj_amnesia_function> mobj_amnesia_function{};
constexpr gc::guest_function<global_id::hsd_mobj_setup_function> mobj_setup_function{};
constexpr gc::guest_function<global_id::hsd_mobj_unset_function> mobj_unset_function{};
constexpr gc::guest_function<global_id::hsd_mobj_load_function> mobj_load_function{};
constexpr gc::guest_function<global_id::hsd_mobj_make_texp_function> mobj_make_texp_function{};
constexpr gc::guest_function<global_id::hsd_mobj_setup_tev_function> mobj_setup_tev_function{};
constexpr gc::guest_function<global_id::hsd_mobj_update_function> mobj_update_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define MOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
MOBJ_GUEST(void, HSD_AObjInterpretAnim, global_id::hsd_aobj_interpret_anim)
MOBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
MOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
MOBJ_GUEST(PTR(HSD_AObj), HSD_AObjLoadDesc, global_id::hsd_aobj_load_desc)
MOBJ_GUEST(void, HSD_TObjRemoveAnimAll, global_id::hsd_tobj_remove_anim_all)
MOBJ_GUEST(void, HSD_TObjAddAnimAll, global_id::hsd_tobj_add_anim_all)
MOBJ_GUEST(void, HSD_TObjReqAnimAllByFlags, global_id::hsd_tobj_req_anim_all_by_flags)
MOBJ_GUEST(void, HSD_TObjAnimAll, global_id::hsd_tobj_anim_all)
MOBJ_GUEST(PTR(HSD_TObj), HSD_TObjLoadDesc, global_id::hsd_tobj_load_desc)
MOBJ_GUEST(void, HSD_TObjRemoveAll, global_id::hsd_tobj_remove_all)
MOBJ_GUEST(void, HSD_TObjAssignResources, global_id::hsd_tobj_assign_resources)
MOBJ_GUEST(void, HSD_TObjSetup, global_id::hsd_tobj_setup)
MOBJ_GUEST(void, HSD_TObjSetupTextureCoordGen, global_id::hsd_tobj_setup_texture_coord_gen)
MOBJ_GUEST(void, HSD_TObjSetupVolatileTev, global_id::hsd_tobj_setup_volatile_tev)
MOBJ_GUEST(s32, HSD_TExpGetType, global_id::hsd_texp_get_type_call)
MOBJ_GUEST(PTR(HSD_TExp), HSD_TExpTev, global_id::hsd_texp_tev)
MOBJ_GUEST(PTR(HSD_TExp), HSD_TExpCnst, global_id::hsd_texp_cnst)
MOBJ_GUEST(void, HSD_TExpOrder, global_id::hsd_texp_order)
MOBJ_GUEST(void, HSD_TExpColorOp, global_id::hsd_texp_color_op)
MOBJ_GUEST(void, HSD_TExpAlphaOp, global_id::hsd_texp_alpha_op)
MOBJ_GUEST(PTR(HSD_TExp), HSD_TExpFreeList, global_id::hsd_texp_free_list)
MOBJ_GUEST(void, HSD_TExpFreeTevDesc, global_id::hsd_texp_free_tev_desc)
MOBJ_GUEST(s32, HSD_TExpCompile, global_id::hsd_texp_compile)
MOBJ_GUEST(void, HSD_TExpSetupTev, global_id::hsd_texp_setup_tev)
MOBJ_GUEST(void, HSD_StateInitTev, global_id::hsd_state_init_tev_call)
MOBJ_GUEST(void, HSD_SetMaterialColor, global_id::hsd_set_material_color)
MOBJ_GUEST(void, HSD_SetMaterialShininess, global_id::hsd_set_material_shininess)
MOBJ_GUEST(void, HSD_SetupRenderModeWithCustomPE, global_id::hsd_setup_render_mode_with_custom_pe)
MOBJ_GUEST(PTR(HSD_ClassInfo), hsdSearchClassInfo, global_id::hsd_search_class_info)
MOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
MOBJ_GUEST(s32, hsdIsDescendantOf, global_id::hsd_is_descendant_of)
MOBJ_GUEST(void, OSReport, global_id::os_report)
#undef MOBJ_GUEST

// The functions given a size: the source passes sizeof (a 64-bit size_t here, which the gateway would pass as a
// register pair); the original passes a word.
constexpr gc::guest_function<global_id::hsd_alloc_mem_piece> hsd_alloc_mem_piece{};
constexpr gc::guest_function<global_id::hsd_free_mem_piece> hsd_free_mem_piece{};
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
static PTR(void) hsdAllocMemPiece(s32 size) {
    return gcsrc::call_guest<PTR(void)>(hsd_alloc_mem_piece.address(), size);
}
template <class P> static void hsdFreeMemPiece(P piece, s32 size) {
    gcsrc::call_guest<void>(hsd_free_mem_piece.address(), piece, size);
}
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}
template <class D, class S> static void memcpy(D destination, S source, u32 size) {
    gcsrc::call_guest<void>(msl_memcpy.address(), destination, source, size);
}
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// HSD_TExpColorIn and HSD_TExpAlphaIn take nine words: the ninth goes on the caller's stack, which the gateway does not
// pass (gc_abi.h: "stack arguments not supported").
// shortcut: never reached; their only caller, MObjMakeTExp, stays disabled (functions.tsv) until gc::abi::call_guest
// passes stack arguments.
[[noreturn]] static void ninth_argument_not_supported(const char* name) {
    std::fprintf(stderr, "mobj.c: %s has a stack argument, not supported by the gateway\n", name);
    std::abort();
}
template <class... A> static void HSD_TExpColorIn(A...) { ninth_argument_not_supported("HSD_TExpColorIn"); }
template <class... A> static void HSD_TExpAlphaIn(A...) { ninth_argument_not_supported("HSD_TExpAlphaIn"); }

// A texture's make_texp (its class's function), with the colour and alpha expressions of the caller's frame (locals
// of the decompiled code) in the call's guest frame.
static void tobj_make_texp(PTR(HSD_TObj) tobj, u32 lightmap, u32 done, PTR(HSD_TExp)* colour, PTR(HSD_TExp)* alpha,
                           PTR(PTR(HSD_TExp)) list) {
    const u32 function = GC_PTR_CAST(HSD_TObjInfo, tobj->parent.parent.class_info)->make_texp.address();
    gcsrc::call_guest<void>(function, tobj, lightmap, done, colour, alpha, list);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "mobj.c"

#undef hsdMObj
#undef hsdClass
#undef tobj_toon_desc
#undef default_class
#undef current_mobj
#undef tobj_toon
#undef tobj_shadows
#undef alpha_one

} // namespace hsd_mobj

GC_DECOMP_EXPORT(hsd_mobj_set_current, hsd_mobj::HSD_MObjSetCurrent, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_get_flags, hsd_mobj::HSD_MObjGetFlags, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_mobj_set_flags, hsd_mobj::HSD_MObjSetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_clear_flags, hsd_mobj::HSD_MObjClearFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_remove_anim_by_flags, hsd_mobj::HSD_MObjRemoveAnimByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_add_anim, hsd_mobj::HSD_MObjAddAnim, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_req_anim_by_flags, hsd_mobj::HSD_MObjReqAnimByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(mobj_update_func, hsd_mobj::MObjUpdateFunc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_anim, hsd_mobj::HSD_MObjAnim, gc::abi::flag_none);
GC_DECOMP_EXPORT(mobj_load, hsd_mobj::MObjLoad, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_set_default_class, hsd_mobj::HSD_MObjSetDefaultClass, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_get_default_class, hsd_mobj::HSD_MObjGetDefaultClass,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_load_desc, hsd_mobj::HSD_MObjLoadDesc, gc::abi::flag_none);
GC_DECOMP_EXPORT(mobj_make_texp, hsd_mobj::MObjMakeTExp, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_compile_tev, hsd_mobj::HSD_MObjCompileTev, gc::abi::flag_none);
GC_DECOMP_EXPORT(mobj_setup_tev, hsd_mobj::MObjSetupTev, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_setup, hsd_mobj::HSD_MObjSetup, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_unset, hsd_mobj::HSD_MObjUnset, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_set_toon_texture_image, hsd_mobj::HSD_MObjSetToonTextureImage, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mobj_set_ambient_color, hsd_mobj::HSD_MObjSetAmbientColor, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_set_diffuse_color, hsd_mobj::HSD_MObjSetDiffuseColor, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_set_alpha, hsd_mobj::HSD_MObjSetAlpha, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_get_tobj, hsd_mobj::HSD_MObjGetTObj, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_mobj_remove, hsd_mobj::HSD_MObjRemove, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_alloc, hsd_mobj::HSD_MObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_material_alloc, hsd_mobj::HSD_MaterialAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_add_shadow_texture, hsd_mobj::HSD_MObjAddShadowTexture, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mobj_delete_shadow_texture, hsd_mobj::HSD_MObjDeleteShadowTexture, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(mobj_release, hsd_mobj::MObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(mobj_amnesia, hsd_mobj::MObjAmnesia, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(mobj_info_init, hsd_mobj::MObjInfoInit, gc::abi::flag_none);
