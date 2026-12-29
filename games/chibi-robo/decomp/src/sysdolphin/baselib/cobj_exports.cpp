// Clang companion of cobj.c (HSD cameras): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles cobj.c inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_cobj {

#include "cobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_CObjInfo) == 0x44 && sizeof(HSD_CObj) == 0x8C,
              "guest layout of the class record and of HSD_CObj (sizes given to hsdInitClassInfo)");
static_assert(offsetof(HSD_CObj, flags) == 8 && offsetof(HSD_CObj, viewport) == 0xC &&
                  offsetof(HSD_CObj, scissor) == 0x1C && offsetof(HSD_CObj, eyepos) == 0x24 &&
                  offsetof(HSD_CObj, interest) == 0x28 && offsetof(HSD_CObj, near_plane) == 0x38 &&
                  offsetof(HSD_CObj, far_plane) == 0x3C && offsetof(HSD_CObj, projection_param) == 0x40 &&
                  offsetof(HSD_CObj, projection_type) == 0x50,
              "field offsets of HSD_CObj read in the original code");
static_assert(offsetof(HSD_CObj, view_mtx) == 0x54 && offsetof(HSD_CObj, aobj) == 0x84,
              "field offsets of HSD_CObj other units read (HSD_LObjSetupInit, CObjForeachAnim)");
static_assert(sizeof(HSD_CObjViewport) == 0x10 && offsetof(HSD_CObjViewport, right) == 4 &&
                  offsetof(HSD_CObjViewport, top) == 8 && offsetof(HSD_CObjViewport, bottom) == 0xC &&
                  sizeof(HSD_CObjViewportS16) == 8 && offsetof(HSD_CObjViewportS16, right) == 2 &&
                  offsetof(HSD_CObjViewportS16, top) == 4 && offsetof(HSD_CObjViewportS16, bottom) == 6 &&
                  sizeof(HSD_CObjScissor) == 8 && offsetof(HSD_CObjScissor, right) == 2 &&
                  offsetof(HSD_CObjScissor, top) == 4 && offsetof(HSD_CObjScissor, bottom) == 6 &&
                  sizeof(HSD_CObjBox) == 0x10,
              "layout of the viewport, of the scissor box and of the viewing volume read in the original code");
static_assert(offsetof(HSD_ClassInfoHead, parent) == 0x14 && offsetof(HSD_ClassInfo, init) == 0x2C &&
                  offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, amnesia) == 0x38 &&
                  offsetof(HSD_CObjInfo, load) == 0x3C && offsetof(HSD_CObjInfo, update) == 0x40,
              "offsets of the parent class and of the camera class's functions (CObjInit, CObjInfoInit)");
static_assert(offsetof(HSD_CObj, inverse_view_mtx) == 0x88 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_Obj, ref_count) == 4,
              "offsets read by HSD_CObjGetInvViewingMtxPtrDirect and CObjRelease");
static_assert(offsetof(HSD_WObj, flags) == 8, "offset of the world position's flags (HSD_CObjMtxIsDirty)");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_CObjInfo, global_id::hsd_cobj_info> hsd_cobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsd_obj_info_global{};
constexpr gc::global<BE(s32), global_id::hsd_cobj_reference_width> reference_width_global{};
constexpr gc::global<BE(s32), global_id::hsd_cobj_reference_height> reference_height_global{};
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_cobj_default_cobj_class> default_cobj_class_global{};
constexpr gc::global<PTR(HSD_CObj), global_id::hsd_cobj_current> current_cobj_global{};
#define hsdCObj (*hsd_cobj_info_global)
#define hsdObj (*hsd_obj_info_global)
#define reference_width (*reference_width_global)
#define reference_height (*reference_height_global)
#define default_cobj_class (*default_cobj_class_global)
#define current_cobj (*current_cobj_global)

// Texts the unit passes to the assertion and class functions (GC_TEXT names of cobj.c). The file name and the "cobj"
// expression keep the identifiers they got as texts of the oracle's test function, which shares them.
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::oracle_test_assert_file> cobj_file{};
constexpr text<5, global_id::oracle_test_assert_expression> cobj_assert_cobj{};
constexpr text<0xE, global_id::hsd_cobj_assert_ref_width> cobj_assert_ref_width{};
constexpr text<0xF, global_id::hsd_cobj_assert_ref_height> cobj_assert_ref_height{};
constexpr text<0x18, global_id::hsd_cobj_library_name> cobj_library_name{};
constexpr text<9, global_id::hsd_cobj_class_name> cobj_class_name{};

// The camera class's functions, stored in hsdCObj by CObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::cobj_init_function> cobj_init_function{};
constexpr gc::guest_function<global_id::cobj_release_function> cobj_release_function{};
constexpr gc::guest_function<global_id::cobj_amnesia_function> cobj_amnesia_function{};
constexpr gc::guest_function<global_id::cobj_load_function> cobj_load_function{};
constexpr gc::guest_function<global_id::cobj_update_func_function> cobj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one). wobj.h declares the
// two world position functions for the original compiler: the macros below give them the names of their guest bindings.
#define COBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
COBJ_GUEST(void, wobj_set_position, global_id::hsd_wobj_set_position)
COBJ_GUEST(PTR(HSD_WObj), wobj_alloc, global_id::hsd_wobj_alloc)
COBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
COBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
COBJ_GUEST(PTR(HSD_CObjMtx), HSD_MtxAlloc, global_id::hsd_mtx_alloc)
COBJ_GUEST(void, HSD_MtxFree, global_id::hsd_mtx_free)
#undef COBJ_GUEST
#define HSD_WObjSetPosition wobj_set_position
#define HSD_WObjAlloc wobj_alloc

// The matrix functions take the address of a matrix's first row.
constexpr gc::guest_function<global_id::ps_mtx_inverse> mtx_inverse_function{};
static u32 PSMTXInverse(MtxPtr source, PTR(HSD_CObjMtx) inverse) {
    return gcsrc::call_guest<u32>(mtx_inverse_function.address(), gc::address_of(source[0][0]), inverse);
}

// hsdInitClassInfo is given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// Copies in the original's order, so that the result is the original's even when the two overlap (anomaly A19): the
// whole scissor box is read, then written; the viewport's left and right are both read, then written, then its top and
// bottom.
static void COPY_SCISSOR(PTR(HSD_CObjScissor) result, PTR(HSD_CObjScissor) source) {
    const HSD_CObjScissor box = *source;
    *result = box;
}
static void COPY_VIEWPORT(PTR(HSD_CObjViewport) result, PTR(HSD_CObjViewport) source) {
    const BE(f32) left = source->left;
    const BE(f32) right = source->right;
    result->left = left;
    result->right = right;
    const BE(f32) top = source->top;
    const BE(f32) bottom = source->bottom;
    result->top = top;
    result->bottom = bottom;
}

#include "cobj.c"

#undef hsdCObj
#undef hsdObj
#undef reference_width
#undef reference_height
#undef default_cobj_class
#undef current_cobj
#undef HSD_WObjSetPosition
#undef HSD_WObjAlloc

} // namespace hsd_cobj

GC_DECOMP_EXPORT(hsd_cobj_set_reference_size, hsd_cobj::HSD_CObjSetReferenceSize, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_interest, hsd_cobj::HSD_CObjSetInterest, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_eye_position, hsd_cobj::HSD_CObjSetEyePosition, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_mtx_is_dirty, hsd_cobj::HSD_CObjMtxIsDirty, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_get_inv_viewing_mtx_ptr_direct, hsd_cobj::HSD_CObjGetInvViewingMtxPtrDirect,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_get_fov, hsd_cobj::HSD_CObjGetFov, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_fov, hsd_cobj::HSD_CObjSetFov, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_near, hsd_cobj::HSD_CObjSetNear, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_far, hsd_cobj::HSD_CObjSetFar, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_scissor, hsd_cobj::HSD_CObjSetScissor, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_scissorx4, hsd_cobj::HSD_CObjSetScissorx4, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_viewport, hsd_cobj::HSD_CObjSetViewport, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_viewportf, hsd_cobj::HSD_CObjSetViewportf, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_viewportfx4, hsd_cobj::HSD_CObjSetViewportfx4, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_get_projection_type, hsd_cobj::HSD_CObjGetProjectionType, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_projection_type, hsd_cobj::HSD_CObjSetProjectionType, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_set_ortho, hsd_cobj::HSD_CObjSetOrtho, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_get_flags, hsd_cobj::HSD_CObjGetFlags, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_cobj_set_flags, hsd_cobj::HSD_CObjSetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_clear_flags, hsd_cobj::HSD_CObjClearFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_cobj_get_current, hsd_cobj::HSD_CObjGetCurrent, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_cobj_alloc, hsd_cobj::HSD_CObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cobj_init, hsd_cobj::CObjInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cobj_release, hsd_cobj::CObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cobj_info_init, hsd_cobj::CObjInfoInit, gc::abi::flag_none);
