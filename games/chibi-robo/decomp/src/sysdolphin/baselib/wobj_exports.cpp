// Clang companion of wobj.c (HSD world positions): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles wobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as dobj_exports.cpp). Never compiled by the original compiler.
//
// The point WObjUpdateFunc reads on a path is a local whose address a guest function gets: it is an object of guest
// memory (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_wobj {

#include "wobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_WObjInfo) == 0x44 && sizeof(HSD_WObj) == 0x20,
              "guest layout of the class record and of HSD_WObj (sizes given to hsdInitClassInfo)");
static_assert(offsetof(HSD_WObj, flags) == 8 && offsetof(HSD_WObj, pos) == 0xC && offsetof(HSD_WObj, aobj) == 0x18 &&
                  offsetof(HSD_WObj, robj) == 0x1C && sizeof(Vec3) == 0xC,
              "field offsets of HSD_WObj read in the original code");
static_assert(offsetof(HSD_WObjInfo, load) == 0x3C && offsetof(HSD_WObjInfo, update) == 0x40,
              "offsets of the world position class's functions (WObjInfoInit, HSD_WObjLoadDesc, HSD_WObjInterpretAnim)");
static_assert(offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, amnesia) == 0x38 &&
                  offsetof(HSD_ClassInfoHead, parent) == 0x14,
              "offsets of the class functions and of the parent class read in the original code");
static_assert(offsetof(HSD_WObjDesc, pos) == 4 && offsetof(HSD_WObjDesc, robjdesc) == 0x10 &&
                  offsetof(HSD_WObjAnim, robjanim) == 4,
              "field offsets of the world position descriptions read in the original code");
static_assert(offsetof(HSD_AObj, hsd_obj) == 0x18 && offsetof(HSD_JObj, flags) == 0x14 && offsetof(HSD_JObj, u) == 0x18 &&
                  offsetof(HSD_JObj, mtx) == 0x44,
              "offsets of the animation and joint fields read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_WObjInfo, global_id::hsd_wobj_info> hsd_wobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsd_obj_info_global{};
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_wobj_default_class> default_class_global{};
#define hsdWObj (*hsd_wobj_info_global)
#define hsdObj (*hsd_obj_info_global)
#define default_class (*default_class_global)

// Texts the unit passes to the assertion and class functions (GC_TEXT names of wobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_wobj_assert_file> wobj_file{};
constexpr text<0xB, global_id::hsd_wobj_assert_aobj> wobj_assert_aobj{};
constexpr text<3, global_id::hsd_wobj_assert_jp> wobj_assert_jp{};
constexpr text<0xD, global_id::hsd_wobj_assert_spline> wobj_assert_spline{};
constexpr text<5, global_id::hsd_wobj_assert_wobj> wobj_assert_wobj{};
constexpr text<7, global_id::hsd_wobj_jobj_header_file> jobj_header_file{};
constexpr text<5, global_id::hsd_wobj_assert_jobj> jobj_header_assert_jobj{};
constexpr text<0x18, global_id::hsd_wobj_library_name> wobj_library_name{};
constexpr text<9, global_id::hsd_wobj_class_name> wobj_class_name{};

// The world position class's functions, stored in hsdWObj by WObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::hsd_wobj_release_function> wobj_release_function{};
constexpr gc::guest_function<global_id::hsd_wobj_amnesia_function> wobj_amnesia_function{};
constexpr gc::guest_function<global_id::hsd_wobj_load_function> wobj_load_function{};
constexpr gc::guest_function<global_id::hsd_wobj_update_function> wobj_update_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define WOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
WOBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
WOBJ_GUEST(void, HSD_AObjInterpretAnim, global_id::hsd_aobj_interpret_anim)
WOBJ_GUEST(PTR(HSD_AObj), HSD_AObjLoadDesc, global_id::hsd_aobj_load_desc)
WOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
WOBJ_GUEST(void, HSD_RObjReqAnimAll, global_id::hsd_robj_req_anim_all)
WOBJ_GUEST(void, HSD_RObjAddAnimAll, global_id::hsd_robj_add_anim_all)
WOBJ_GUEST(void, HSD_RObjAnimAll, global_id::hsd_robj_anim_all)
WOBJ_GUEST(void, HSD_RObjRemoveAll, global_id::hsd_robj_remove_all)
WOBJ_GUEST(PTR(HSD_RObj), HSD_RObjLoadDesc, global_id::hsd_robj_load_desc)
WOBJ_GUEST(void, HSD_RObjResolveRefsAll, global_id::hsd_robj_resolve_refs_all)
WOBJ_GUEST(void, HSD_JObjSetupMatrixSub, global_id::hsd_jobj_setup_matrix_sub)
WOBJ_GUEST(void, splArcLengthPoint, global_id::spl_arc_length_point)
WOBJ_GUEST(PTR(HSD_ClassInfo), hsdSearchClassInfo, global_id::hsd_search_class_info)
WOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
#undef WOBJ_GUEST

// The matrix function takes the matrix as the address of its first element.
constexpr gc::guest_function<global_id::ps_mtx_mult_vec> ps_mtx_mult_vec{};
static void PSMTXMultVec(MtxPtr matrix, PTR(Vec3) source, PTR(Vec3) result) {
    gcsrc::call_guest<void>(ps_mtx_mult_vec.address(), gc::address_of(matrix[0][0]), source, result);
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

// Copies a position in the original's order: x and y are both read, then written, then z; so the result is the
// original's even when the two overlap (anomaly A19).
static void COPY_POSITION(PTR(Vec3) result, PTR(Vec3) source) {
    const BE(f32) x = source->x;
    const BE(f32) y = source->y;
    result->x = x;
    result->y = y;
    result->z = source->z;
}

// The original's branches of WObjUpdateFunc's switch on the animated property (GC_PATH_SWITCH), in its order.
static s32 animated_property_path(s32 type) {
    if (GC_TAKEN(type == HSD_A_W_TRAY))
        return type;
    if (GC_TAKEN(type >= HSD_A_W_TRAY)) {
        GC_TAKEN(type >= HSD_A_W_TRAZ + 1);
        return type;
    }
    if (GC_TAKEN(type == HSD_A_W_PATH))
        return type;
    GC_TAKEN(type >= HSD_A_W_PATH);
    return type;
}

#include "wobj.c"

#undef hsdWObj
#undef hsdObj
#undef default_class

} // namespace hsd_wobj

GC_DECOMP_EXPORT(hsd_wobj_req_anim, hsd_wobj::HSD_WObjReqAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_add_anim, hsd_wobj::HSD_WObjAddAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wobj_update_func, hsd_wobj::WObjUpdateFunc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_interpret_anim, hsd_wobj::HSD_WObjInterpretAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wobj_load, hsd_wobj::WObjLoad, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_init, hsd_wobj::HSD_WObjInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_load_desc, hsd_wobj::HSD_WObjLoadDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_set_position, hsd_wobj::HSD_WObjSetPosition, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_set_position_x, hsd_wobj::HSD_WObjSetPositionX, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_set_position_y, hsd_wobj::HSD_WObjSetPositionY, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_set_position_z, hsd_wobj::HSD_WObjSetPositionZ, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_get_position, hsd_wobj::HSD_WObjGetPosition, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_wobj_alloc, hsd_wobj::HSD_WObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wobj_release, hsd_wobj::WObjRelease, gc::abi::flag_none);
GC_DECOMP_EXPORT(wobj_amnesia, hsd_wobj::WObjAmnesia, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wobj_info_init, hsd_wobj::WObjInfoInit, gc::abi::flag_none);
