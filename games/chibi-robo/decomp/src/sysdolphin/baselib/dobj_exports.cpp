// Clang companion of dobj.c (HSD display objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles dobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as mobj_exports.cpp). Never compiled by the original compiler.
//
// The two counts HSD_DObjCountVertices gets from each polygon list are locals of the decompiled code whose addresses
// a guest function gets: they go into the call's guest frame (gcsrc::call_guest, gc::abi::guest_frame), as the
// original's own frame.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_dobj {

#include "dobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_DObjInfo) == 0x48 && sizeof(HSD_DObj) == 0x18,
              "guest layout of the class record and of HSD_DObj (sizes given to hsdInitClassInfo)");
static_assert(offsetof(HSD_DObj, next) == 4 && offsetof(HSD_DObj, mobj) == 8 && offsetof(HSD_DObj, pobj) == 0xC &&
                  offsetof(HSD_DObj, aobj) == 0x10 && offsetof(HSD_DObj, flags) == 0x14,
              "field offsets of HSD_DObj read in the original code");
static_assert(offsetof(HSD_DObjInfo, disp) == 0x3C && offsetof(HSD_DObjInfo, load) == 0x40 &&
                  offsetof(HSD_DObjInfo, update) == 0x44,
              "offsets of the display object class's functions (DObjInfoInit, HSD_DObjLoadDesc, HSD_DObjAnimAll)");
static_assert(offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_ClassInfo, amnesia) == 0x38 && offsetof(HSD_ClassInfoHead, parent) == 0x14,
              "offsets of the class functions and of the parent class read in the original code");
static_assert(offsetof(HSD_DObjDesc, next) == 4 && offsetof(HSD_DObjDesc, mobjdesc) == 8 &&
                  offsetof(HSD_DObjDesc, pobjdesc) == 0xC && offsetof(HSD_ShapeAnimDObj, shapeanim) == 4,
              "field offsets of the display object descriptions read in the original code");
static_assert(offsetof(HSD_PObj, next) == 4 && offsetof(HSD_PObjInfo, disp) == 0x3C &&
                  offsetof(HSD_MObjInfo, setup) == 0x3C && offsetof(HSD_MObjInfo, unset) == 0x50 &&
                  offsetof(HSD_MObj, rendermode) == 4 && offsetof(HSD_MatAnim, next) == 0,
              "offsets of the polygon and material fields read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_DObjInfo, global_id::hsd_dobj_info> hsd_dobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_class_info> hsd_class_info_global{};
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_dobj_default_class> default_class_global{};
constexpr gc::global<PTR(HSD_DObj), global_id::hsd_dobj_current> current_dobj_global{};
#define hsdDObj (*hsd_dobj_info_global)
#define hsdClass (*hsd_class_info_global)
#define default_class (*default_class_global)
#define current_dobj (*current_dobj_global)

// Texts the unit passes to the report, assertion, panic and class functions (GC_TEXT names of dobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_dobj_assert_file> dobj_file{};
constexpr text<1, global_id::hsd_dobj_empty_message> dobj_empty_message{};
constexpr text<5, global_id::hsd_dobj_assert_dobj> dobj_assert_dobj{};
constexpr text<0x2B, global_id::hsd_dobj_blending_report> dobj_blending_report{};
constexpr text<0x18, global_id::hsd_dobj_library_name> dobj_library_name{};
constexpr text<9, global_id::hsd_dobj_class_name> dobj_class_name{};

// The display object class's functions, stored in hsdDObj by DObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::hsd_dobj_release_function> dobj_release_function{};
constexpr gc::guest_function<global_id::hsd_dobj_amnesia_function> dobj_amnesia_function{};
constexpr gc::guest_function<global_id::hsd_dobj_disp_function> dobj_disp_function{};
constexpr gc::guest_function<global_id::hsd_dobj_load_function> dobj_load_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define DOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
DOBJ_GUEST(void, HSD_AObjInterpretAnim, global_id::hsd_aobj_interpret_anim)
DOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
DOBJ_GUEST(void, HSD_MObjSetCurrent, global_id::hsd_mobj_set_current_call)
DOBJ_GUEST(void, HSD_MObjRemoveAnimByFlags, global_id::hsd_mobj_remove_anim_by_flags_call)
DOBJ_GUEST(void, HSD_MObjAddAnim, global_id::hsd_mobj_add_anim_call)
DOBJ_GUEST(void, HSD_MObjReqAnimByFlags, global_id::hsd_mobj_req_anim_by_flags_call)
DOBJ_GUEST(void, HSD_MObjAnim, global_id::hsd_mobj_anim_call)
DOBJ_GUEST(PTR(HSD_MObj), HSD_MObjLoadDesc, global_id::hsd_mobj_load_desc_call)
DOBJ_GUEST(void, HSD_MObjRemove, global_id::hsd_mobj_remove_call)
DOBJ_GUEST(void, HSD_PObjRemoveAnimAllByFlags, global_id::hsd_pobj_remove_anim_all_by_flags)
DOBJ_GUEST(void, HSD_PObjAddAnimAll, global_id::hsd_pobj_add_anim_all)
DOBJ_GUEST(void, HSD_PObjReqAnimAllByFlags, global_id::hsd_pobj_req_anim_all_by_flags)
DOBJ_GUEST(void, HSD_PObjAnimAll, global_id::hsd_pobj_anim_all)
DOBJ_GUEST(PTR(HSD_PObj), HSD_PObjLoadDesc, global_id::hsd_pobj_load_desc)
DOBJ_GUEST(void, HSD_PObjRemoveAll, global_id::hsd_pobj_remove_all)
DOBJ_GUEST(void, HSD_PObjResolveRefsAll, global_id::hsd_pobj_resolve_refs_all)
DOBJ_GUEST(void, HSD_PObjCountVertices, global_id::hsd_pobj_count_vertices)
DOBJ_GUEST(PTR(HSD_ClassInfo), hsdSearchClassInfo, global_id::hsd_search_class_info)
DOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
DOBJ_GUEST(void, OSReport, global_id::os_report)
#undef DOBJ_GUEST

// hsdInitClassInfo is given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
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

// The original's branches of DObjLoad's switch on the blending (GC_PATH_SWITCH), in its order (signed compares):
// translucent first, then above it the translucent without depth update, else no blending at all.
static u32 blending_path(u32 blending) {
    if (GC_TAKEN(blending == RENDER_XLU))
        return blending;
    if (GC_TAKEN(static_cast<s32>(blending) >= RENDER_XLU)) {
        GC_TAKEN(blending == (RENDER_XLU | RENDER_NO_ZUPDATE));
        return blending;
    }
    GC_TAKEN(blending == 0);
    return blending;
}

#include "dobj.c"

#undef hsdDObj
#undef hsdClass
#undef default_class
#undef current_dobj

} // namespace hsd_dobj

GC_DECOMP_EXPORT(hsd_dobj_set_current, hsd_dobj::HSD_DObjSetCurrent, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_dobj_modify_flags, hsd_dobj::HSD_DObjModifyFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_remove_anim_all_by_flags, hsd_dobj::HSD_DObjRemoveAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_add_anim_all, hsd_dobj::HSD_DObjAddAnimAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_req_anim_all_by_flags, hsd_dobj::HSD_DObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_anim_all, hsd_dobj::HSD_DObjAnimAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(dobj_load, hsd_dobj::DObjLoad, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_load_desc, hsd_dobj::HSD_DObjLoadDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_remove_all, hsd_dobj::HSD_DObjRemoveAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_alloc, hsd_dobj::HSD_DObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_resolve_refs_all, hsd_dobj::HSD_DObjResolveRefsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_count_vertices, hsd_dobj::HSD_DObjCountVertices, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_dobj_disp, hsd_dobj::HSD_DObjDisp, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(dobj_release, hsd_dobj::DObjRelease, gc::abi::flag_none);
GC_DECOMP_EXPORT(dobj_amnesia, hsd_dobj::DObjAmnesia, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(dobj_info_init, hsd_dobj::DObjInfoInit, gc::abi::flag_none);
