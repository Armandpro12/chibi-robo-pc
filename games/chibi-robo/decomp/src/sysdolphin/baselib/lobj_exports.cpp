// Clang companion of lobj.c (HSD light objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles lobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as tev_exports.cpp). Never compiled by the original compiler.
//
// A local of the decompiled code whose address a guest function gets (a Vec3 on the host stack), and a GXColor passed
// by value, go into the call's guest frame (gcsrc::call_guest, gc::abi::guest_frame), as the original's own frame.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_lobj {

#include "lobj.h"

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): single-precision results of the source's
// GC_FMULS/GC_FSUBS are computed as the console does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

static_assert(sizeof(Vec3) == 0xC && sizeof(GXColor) == 4 && sizeof(GXLightObj) == 0x40, "guest layout of GX types");
static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_LObjInfo) == 0x44, "guest layout of the class records");
static_assert(sizeof(HSD_LObj) == 0xD4, "guest layout of HSD_LObj (size given to hsdInitClassInfo)");
static_assert(offsetof(HSD_LObj, flags) == 0x8 && offsetof(HSD_LObj, color) == 0x10 && offsetof(HSD_LObj, u) == 0x20 &&
                  offsetof(HSD_LObj, shininess) == 0x38 && offsetof(HSD_LObj, lvec) == 0x3C &&
                  offsetof(HSD_LObj, aobj) == 0x48 && offsetof(HSD_LObj, lightobj) == 0x50 &&
                  offsetof(HSD_LObj, spec_id) == 0x90 && offsetof(HSD_LObj, spec_lightobj) == 0x94,
              "field offsets of HSD_LObj read in the original code");
static_assert(offsetof(HSD_LightDesc, flags) == 0x8 && offsetof(HSD_LightDesc, u) == 0x18,
              "field offsets of HSD_LightDesc read in the original code");
static_assert(offsetof(HSD_CObj, view_mtx) == 0x54, "offset of the view matrix read by HSD_LObjSetupInit");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_LObjInfo, global_id::hsd_lobj_info> hsd_lobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsd_obj_info_global{};
constexpr gc::global<PTR(HSD_LObjInfo), global_id::hsd_lobj_default_class> default_class_global{};
constexpr gc::global<PTR(HSD_SList), global_id::hsd_lobj_current_lights> current_lights_global{};
constexpr gc::global<gc::array<PTR(HSD_LObj), GX_MAX_LIGHT>, global_id::hsd_lobj_active_lights> active_lights_global{};
constexpr gc::global<BE(s32), global_id::hsd_lobj_nb_active_lights> nb_active_lights_global{};
constexpr gc::global<BE(s32), global_id::hsd_lobj_lightmask_diffuse> lightmask_diffuse_global{};
constexpr gc::global<BE(s32), global_id::hsd_lobj_lightmask_specular> lightmask_specular_global{};
constexpr gc::global<BE(s32), global_id::hsd_lobj_lightmask_attnfunc> lightmask_attnfunc_global{};
constexpr gc::global<BE(s32), global_id::hsd_lobj_lightmask_alpha> lightmask_alpha_global{};
#define hsdLObj (*hsd_lobj_info_global)
#define hsdObj (*hsd_obj_info_global)
#define default_class (*default_class_global)
#define current_lights (*current_lights_global)
#define active_lights (*active_lights_global)
#define nb_active_lights (*nb_active_lights_global)
#define lightmask_diffuse (*lightmask_diffuse_global)
#define lightmask_specular (*lightmask_specular_global)
#define lightmask_attnfunc (*lightmask_attnfunc_global)
#define lightmask_alpha (*lightmask_alpha_global)

// Texts the unit passes to the assertion, report and class functions (GC_TEXT names of lobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_lobj_assert_file> lobj_file{};
constexpr text<2, global_id::hsd_lobj_assert_zero> lobj_assert_zero{};
constexpr text<7, global_id::hsd_lobj_header_file> lobj_header_file{};
constexpr text<5, global_id::hsd_lobj_assert_lobj> lobj_assert_lobj{};
constexpr text<4, global_id::hsd_lobj_assert_new> lobj_assert_new{};
constexpr text<1, global_id::hsd_lobj_panic_message> lobj_empty_message{};
constexpr text<3, global_id::hsd_lobj_assert_link> lobj_assert_link{};
constexpr text<9, global_id::hsd_object_header_file> object_header_file{};
constexpr text<0x27, global_id::hsd_object_assert_noref> object_assert_noref{};
constexpr text<0xF, global_id::hsd_lobj_assert_position> lobj_assert_position{};
constexpr text<0xF, global_id::hsd_lobj_assert_interest> lobj_assert_interest{};
constexpr text<0x21, global_id::hsd_lobj_unexpected_flags> lobj_unexpected_flags{};
constexpr text<0x18, global_id::hsd_lobj_library_name> lobj_library_name{};
constexpr text<9, global_id::hsd_lobj_class_name> lobj_class_name{};

// The light class's functions, stored in hsdLObj by LObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::hsd_lobj_release_function> lobj_release_function{};
constexpr gc::guest_function<global_id::hsd_lobj_amnesia_function> lobj_amnesia_function{};
constexpr gc::guest_function<global_id::hsd_lobj_load_function> lobj_load_function{};
constexpr gc::guest_function<global_id::hsd_lobj_update_function> lobj_update_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define LOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                    \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
LOBJ_GUEST(void, HSD_AObjInterpretAnim, global_id::hsd_aobj_interpret_anim)
LOBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
LOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
LOBJ_GUEST(PTR(HSD_AObj), HSD_AObjLoadDesc, global_id::hsd_aobj_load_desc)
LOBJ_GUEST(void, HSD_WObjInterpretAnim, global_id::hsd_wobj_interpret_anim)
LOBJ_GUEST(void, HSD_WObjReqAnim, global_id::hsd_wobj_req_anim)
LOBJ_GUEST(void, HSD_WObjAddAnim, global_id::hsd_wobj_add_anim)
LOBJ_GUEST(PTR(HSD_WObj), HSD_WObjAlloc, global_id::hsd_wobj_alloc)
LOBJ_GUEST(PTR(HSD_WObj), HSD_WObjLoadDesc, global_id::hsd_wobj_load_desc)
LOBJ_GUEST(void, HSD_WObjSetPosition, global_id::hsd_wobj_set_position)
LOBJ_GUEST(void, HSD_WObjGetPosition, global_id::hsd_wobj_get_position)
LOBJ_GUEST(PTR(HSD_SList), HSD_SListRemove, global_id::hsd_slist_remove)
LOBJ_GUEST(PTR(HSD_SList), HSD_SListAllocAndPrepend, global_id::hsd_slist_alloc_and_prepend)
LOBJ_GUEST(PTR(HSD_ClassInfo), hsdSearchClassInfo, global_id::hsd_search_class_info)
LOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
LOBJ_GUEST(void, PSVECAdd, global_id::ps_vec_add)
LOBJ_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
LOBJ_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
LOBJ_GUEST(void, GXInitLightPos, global_id::gx_init_light_pos)
LOBJ_GUEST(void, GXInitLightDir, global_id::gx_init_light_dir)
LOBJ_GUEST(void, GXInitLightAttn, global_id::gx_init_light_attn)
LOBJ_GUEST(void, GXInitLightDistAttn, global_id::gx_init_light_dist_attn)
LOBJ_GUEST(void, GXInitLightSpot, global_id::gx_init_light_spot)
LOBJ_GUEST(void, GXLoadLightObjImm, global_id::gx_load_light_obj_imm)
LOBJ_GUEST(void, OSReport, global_id::os_report)
#undef LOBJ_GUEST

// hsdInitClassInfo with its own parameter types: the two sizes are words (the source passes sizeof, a 64-bit size_t
// here, which the gateway would pass as a register pair).
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info_function{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info_function.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}

// The matrix functions take the matrix as the address of its first element.
constexpr gc::guest_function<global_id::ps_mtx_mult_vec> ps_mtx_mult_vec{};
constexpr gc::guest_function<global_id::ps_mtx_mult_vec_sr> ps_mtx_mult_vec_sr{};
static void PSMTXMultVec(MtxPtr matrix, Vec3* source, Vec3* result) {
    gcsrc::call_guest<void>(ps_mtx_mult_vec.address(), gc::address_of(matrix[0][0]), source, result);
}
static void PSMTXMultVecSR(MtxPtr matrix, Vec3* source, Vec3* result) {
    gcsrc::call_guest<void>(ps_mtx_mult_vec_sr.address(), gc::address_of(matrix[0][0]), source, result);
}

// Assertions and panics stop the game [hypothesis for HSD_Panic: it ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// GXInitLightColor takes its colour by value: the address of a copy in the call's guest frame.
constexpr gc::guest_function<global_id::gx_init_light_color> gx_init_light_color{};
static void GXInitLightColor(GXLightObj* light, GXColor color) {
    gcsrc::call_guest<void>(gx_init_light_color.address(), light, color);
}

// The original's branches of three switches (GC_PATH_SWITCH): each replay marks them in the original's order.
// LObjUpdateFunc: the type minus the first track (unsigned) above the last leaves; the others jump through a table.
static s32 update_func_path(s32 type) {
    gcsrc::bounded_jump_table(static_cast<u32>(type - HSD_A_L_LITC_R), HSD_A_L_LITC_A - HSD_A_L_LITC_R + 1);
    return type;
}
// HSD_LObjSetupInit, the kind of light: point, then above it past the spot, then below it ambient, then infinite.
static u32 setup_type_path(u32 type) {
    if (GC_TAKEN(type == LOBJ_POINT))
        return type;
    if (GC_TAKEN(static_cast<s32>(type) >= LOBJ_POINT)) {
        GC_TAKEN(static_cast<s32>(type) >= LOBJ_SPOT + 1);
        return type;
    }
    if (GC_TAKEN(type == LOBJ_AMBIENT))
        return type;
    GC_TAKEN(static_cast<s32>(type) >= LOBJ_AMBIENT);
    return type;
}
// HSD_LObjSetupSpecularInit and the two parts of HSD_LObjSetupInit: infinite, then below it (the assertion), then past
// the spot (the assertion).
static u32 specular_type_path(u32 type) {
    if (GC_TAKEN(type == LOBJ_INFINITE))
        return type;
    if (GC_TAKEN(static_cast<s32>(type) < LOBJ_INFINITE))
        return type;
    GC_TAKEN(static_cast<s32>(type) >= LOBJ_SPOT + 1);
    return type;
}
// HSD_LightID2Index: a binary search on the identifiers (signed compares), GX_LIGHT4 first.
static s32 light_id_to_index_path(s32 id) {
    if (GC_TAKEN(id == GX_LIGHT4))
        return id;
    if (GC_TAKEN(id > GX_LIGHT4)) {
        if (GC_TAKEN(id == GX_LIGHT7))
            return id;
        if (GC_TAKEN(id > GX_LIGHT7)) {
            GC_TAKEN(id == GX_LIGHT_AMBIENT);
            return id;
        }
        if (GC_TAKEN(id == GX_LIGHT6))
            return id;
        if (GC_TAKEN(id > GX_LIGHT6))
            return id;
        GC_TAKEN(id == GX_LIGHT5);
        return id;
    }
    if (GC_TAKEN(id == GX_LIGHT2))
        return id;
    if (GC_TAKEN(id > GX_LIGHT2)) {
        GC_TAKEN(id == GX_LIGHT3);
        return id;
    }
    if (GC_TAKEN(id == GX_LIGHT1))
        return id;
    if (GC_TAKEN(id > GX_LIGHT1))
        return id;
    GC_TAKEN(id >= GX_LIGHT0);
    return id;
}

// HSD_VecNormalize's null test of a vector: the original has no branch for it where it inlines the function on a local
// (lobj.c); a local is on the host stack here, any other vector in guest memory.
static bool in_guest_memory(const Vec3* vector) {
    u32 address = 0;
    return vector == nullptr || gc::detail::guest_of(vector, sizeof(Vec3), &address);
}
#define LOBJ_NULL_VECTOR(marker, vector) (in_guest_memory(vector) ? marker(!(vector)) : !(vector))

// HSD_LObjSetup inlined in HSD_LObjSetupInit: the original's branch on an ambient light is the opposite one there.
static thread_local bool setup_inlined = false;
#define LOBJ_SETUP_AMBIENT(condition) (setup_inlined ? GC_TAKEN(condition) : GC_FALLS_THROUGH(condition))
static void setup_light_inlined(PTR(HSD_LObj) lobj, GXColor color, f32 shininess);
#define LOBJ_SETUP_INLINED setup_light_inlined

#include "lobj.c"

static void setup_light_inlined(PTR(HSD_LObj) lobj, GXColor color, f32 shininess) {
    struct scope { // put back even if a call that does not return unwinds HSD_LObjSetup (gc_abi.h no_return_reached)
        scope() { setup_inlined = true; }
        ~scope() { setup_inlined = false; }
    } inlined;
    HSD_LObjSetup(lobj, color, shininess);
}

#undef hsdLObj
#undef hsdObj
#undef default_class
#undef current_lights
#undef active_lights
#undef nb_active_lights
#undef lightmask_diffuse
#undef lightmask_specular
#undef lightmask_attnfunc
#undef lightmask_alpha

// --- entries with the original's register arguments -------------------------------------------------------------
// A structure passed by value arrives as the address of the caller's copy; a matrix or vector as its address.
static void set_color_entry(PTR(HSD_LObj) lobj, gc::ptr<const GXColor> color) {
    HSD_LObjSetColor(lobj, *color);
}
static void setup_entry(PTR(HSD_LObj) lobj, gc::ptr<const GXColor> color, f32 shininess) {
    HSD_LObjSetup(lobj, *color, shininess);
}
static void setup_specular_init_entry(gc::ptr<BE(f32)> matrix) {
    HSD_LObjSetupSpecularInit(reinterpret_cast<MtxPtr>(gc::to_host(matrix)));
}
static void get_light_vector_entry(PTR(HSD_LObj) lobj, gc::ptr<Vec3> direction) {
    HSD_LObjGetLightVector(lobj, gc::to_host(direction));
}
static void set_position_entry(PTR(HSD_LObj) lobj, gc::ptr<Vec3> position) {
    HSD_LObjSetPosition(lobj, gc::to_host(position));
}
static void set_interest_entry(PTR(HSD_LObj) lobj, gc::ptr<Vec3> interest) {
    HSD_LObjSetInterest(lobj, gc::to_host(interest));
}

} // namespace hsd_lobj

GC_DECOMP_EXPORT(hsd_lobj_set_flags, hsd_lobj::HSD_LObjSetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_light_mask_diffuse, hsd_lobj::HSD_LObjGetLightMaskDiffuse, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_lobj_get_light_mask_attn_func, hsd_lobj::HSD_LObjGetLightMaskAttnFunc, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_lobj_get_light_mask_alpha, hsd_lobj::HSD_LObjGetLightMaskAlpha, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_lobj_get_light_mask_specular, hsd_lobj::HSD_LObjGetLightMaskSpecular, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_lobj_get_nb_active, hsd_lobj::HSD_LObjGetNbActive, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_lobj_get_active_by_id, hsd_lobj::HSD_LObjGetActiveByID, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_active_by_index, hsd_lobj::HSD_LObjGetActiveByIndex,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(lobj_update_func, hsd_lobj::LObjUpdateFunc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_anim, hsd_lobj::HSD_LObjAnim, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_lobj_req_anim, hsd_lobj::HSD_LObjReqAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_light_vector, hsd_lobj::get_light_vector_entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_setup, hsd_lobj::setup_entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_setup_specular_init, hsd_lobj::setup_specular_init_entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_setup_init, hsd_lobj::HSD_LObjSetupInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_set_current_all, hsd_lobj::HSD_LObjSetCurrentAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_current_by_type, hsd_lobj::HSD_LObjGetCurrentByType,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_light_id_to_index, hsd_lobj::HSD_LightID2Index, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_index_to_light_id, hsd_lobj::HSD_Index2LightID,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_set_color, hsd_lobj::set_color_entry, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_lobj_get_color, hsd_lobj::HSD_LObjGetColor, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_lobj_set_spot, hsd_lobj::HSD_LObjSetSpot, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_set_dist_attn, hsd_lobj::HSD_LObjSetDistAttn, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_set_position, hsd_lobj::set_position_entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_position, hsd_lobj::HSD_LObjGetPosition, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_set_interest, hsd_lobj::set_interest_entry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_interest, hsd_lobj::HSD_LObjGetInterest, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_position_wobj, hsd_lobj::HSD_LObjGetPositionWObj,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_lobj_get_interest_wobj, hsd_lobj::HSD_LObjGetInterestWObj,
                 gc::abi::flag_reads_only | gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(lobj_load, hsd_lobj::LObjLoad, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_lobj_load_desc, hsd_lobj::HSD_LObjLoadDesc, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_lobj_add_anim, hsd_lobj::HSD_LObjAddAnim, gc::abi::flag_none);
GC_DECOMP_EXPORT(lobj_release, hsd_lobj::LObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(lobj_amnesia, hsd_lobj::LObjAmnesia, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(lobj_info_init, hsd_lobj::LObjInfoInit, gc::abi::flag_none);
