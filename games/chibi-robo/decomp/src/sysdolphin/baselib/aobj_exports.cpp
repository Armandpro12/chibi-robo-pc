// Clang companion of aobj.c (HSD animation objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles aobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as mobj_exports.cpp). Never compiled by the original compiler.
//
// HSD_ForeachAnim is compiled but not exported: the gateway does not pass variable arguments (gc_abi.h), and its extra
// argument, a local whose address the helpers get, would need a guest frame open for the whole call.
// shortcut: hsd_foreach_anim stays disabled (functions.tsv) and its clang body never runs (GC_ADDRESS_OF of a host
// local faults); export it once the gateway reads variable arguments (r8 / f1 after the named ones).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstdarg>
#include <cstddef>

namespace hsd_aobj {

#include "aobj.h"

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): single-precision results of the source's
// GC_FADDS/GC_FSUBS, and its double add and rounding (GC_FADD, GC_FRSP), are computed as the console does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

static_assert(sizeof(HSD_AObj) == 0x1C && offsetof(HSD_AObj, curr_frame) == 4 && offsetof(HSD_AObj, rewind_frame) == 8 &&
                  offsetof(HSD_AObj, end_frame) == 0xC && offsetof(HSD_AObj, framerate) == 0x10 &&
                  offsetof(HSD_AObj, fobj) == 0x14 && offsetof(HSD_AObj, hsd_obj) == 0x18,
              "guest layout of HSD_AObj (0x1C bytes given to HSD_ObjAllocInit and memset)");
static_assert(offsetof(HSD_AObjDesc, end_frame) == 4 && offsetof(HSD_AObjDesc, fobjdesc) == 8 &&
                  offsetof(HSD_AObjDesc, obj) == 0xC,
              "field offsets of HSD_AObjDesc read by HSD_AObjLoadDesc");
static_assert(offsetof(HSD_Obj, ref_count) == 4 && offsetof(HSD_SList, data) == 4 && sizeof(HSD_ObjAllocData) == 0x1C,
              "object header, list cell, allocation record");
static_assert(offsetof(HSD_RObj, aobj) == 0x18 && offsetof(HSD_WObj, aobj) == 0x18 && offsetof(HSD_WObj, robj) == 0x1C,
              "constraint and world position fields read by the helpers");
static_assert(offsetof(HSD_CObj, eyepos) == 0x24 && offsetof(HSD_CObj, interest) == 0x28 &&
                  offsetof(HSD_CObj, aobj) == 0x84,
              "camera fields read by CObjForeachAnim");
static_assert(offsetof(HSD_LObj, next) == 0xC && offsetof(HSD_LObj, position) == 0x18 &&
                  offsetof(HSD_LObj, interest) == 0x1C && offsetof(HSD_LObj, aobj) == 0x48,
              "light fields read by LObjForeachAnim");
static_assert(offsetof(HSD_TObj, next) == 8 && offsetof(HSD_TObj, aobj) == 0x64 && offsetof(HSD_MObj, tobj) == 8 &&
                  offsetof(HSD_MObj, aobj) == 0x14 && offsetof(HSD_PObj, next) == 4 && offsetof(HSD_PObj, aobj) == 0x18,
              "texture, material and polygon fields read by the helpers");
static_assert(offsetof(HSD_DObj, next) == 4 && offsetof(HSD_DObj, mobj) == 8 && offsetof(HSD_DObj, pobj) == 0xC &&
                  offsetof(HSD_DObj, aobj) == 0x10,
              "display object fields read by DObjForeachAnim");
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, u) == 0x18 && offsetof(HSD_JObj, aobj) == 0x7C && offsetof(HSD_JObj, robj) == 0x80,
              "joint fields read by JObjForeachAnim");
static_assert(offsetof(HSD_Fog, aobj) == 0x1C, "fog field read by HSD_ForeachAnim");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_aobj_alloc_data> aobj_alloc_data_global{};
constexpr gc::global<PTR(HSD_SList), global_id::hsd_aobj_endcallback_list> endcallback_list_global{};
constexpr gc::global<BE(s32), global_id::hsd_aobj_ended_count> aobj_ended_count_global{};
constexpr gc::global<BE(s32), global_id::hsd_aobj_running_count> aobj_running_count_global{};
#define aobj_alloc_data (*aobj_alloc_data_global)
#define endcallback_list (*endcallback_list_global)
#define aobj_ended_count (*aobj_ended_count_global)
#define aobj_running_count (*aobj_running_count_global)

// Texts the unit passes to the assertion and panic functions (GC_TEXT names of aobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<7, global_id::hsd_aobj_assert_file> aobj_file{};
constexpr text<4, global_id::hsd_aobj_assert_new> aobj_assert_new{};
constexpr text<4, global_id::hsd_aobj_assert_obj> aobj_assert_obj{};
constexpr text<9, global_id::hsd_aobj_object_header_file> object_header_file{};
constexpr text<0x27, global_id::hsd_aobj_object_assert_noref> object_assert_noref{};
constexpr text<0x1D, global_id::hsd_aobj_panic_argument> aobj_panic_argument{};
constexpr text<0x1C, global_id::hsd_aobj_panic_type> aobj_panic_type{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define AOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
AOBJ_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
AOBJ_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
AOBJ_GUEST(void, HSD_FObjReqAnimAll, global_id::hsd_fobj_req_anim_all)
AOBJ_GUEST(void, HSD_FObjStopAnimAll, global_id::hsd_fobj_stop_anim_all)
AOBJ_GUEST(void, HSD_FObjInterpretAnimAll, global_id::hsd_fobj_interpret_anim_all)
AOBJ_GUEST(PTR(HSD_FObj), HSD_FObjLoadDesc, global_id::hsd_fobj_load_desc)
AOBJ_GUEST(void, HSD_FObjRemoveAll, global_id::hsd_fobj_remove_all)
AOBJ_GUEST(PTR(void), HSD_IDGetDataFromTable, global_id::hsd_id_get_data_from_table)
AOBJ_GUEST(PTR(HSD_JObj), HSD_JObjLoadJoint, global_id::hsd_jobj_load_joint)
AOBJ_GUEST(void, HSD_JObjUnref, global_id::hsd_jobj_unref)
AOBJ_GUEST(f64, fmod, global_id::msl_fmod)
#undef AOBJ_GUEST

// The functions given a size: the source passes sizeof (a 64-bit size_t here, which the gateway would pass as a
// register pair); the original passes a word.
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void HSD_ObjAllocInit(D data, u32 size, u32 align) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, align);
}
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Assertions and panics stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// A pointer of the variable arguments is a guest word (HSD_ForeachAnim, compiled but never run here: see above).
#define AOBJ_VA_POINTER(list) ::gc::ptr_from_guest_address<void>(va_arg(list, u32))

#include "aobj.c"
#undef AOBJ_VA_POINTER

#undef aobj_alloc_data
#undef endcallback_list
#undef aobj_ended_count
#undef aobj_running_count

} // namespace hsd_aobj

GC_DECOMP_EXPORT(hsd_aobj_init_alloc_data, hsd_aobj::HSD_AObjInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_aobj_get_flags, hsd_aobj::HSD_AObjGetFlags, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_aobj_set_flags, hsd_aobj::HSD_AObjSetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_init_end_callback, hsd_aobj::HSD_AObjInitEndCallBack, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_aobj_invoke_callbacks, hsd_aobj::HSD_AObjInvokeCallBacks, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_req_anim, hsd_aobj::HSD_AObjReqAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_interpret_anim, hsd_aobj::HSD_AObjInterpretAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_load_desc, hsd_aobj::HSD_AObjLoadDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_remove, hsd_aobj::HSD_AObjRemove, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_alloc, hsd_aobj::HSD_AObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_free, hsd_aobj::HSD_AObjFree, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cobj_foreach_anim, hsd_aobj::CObjForeachAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(lobj_foreach_anim, hsd_aobj::LObjForeachAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(dobj_foreach_anim, hsd_aobj::DObjForeachAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_foreach_anim, hsd_aobj::JObjForeachAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_set_rate, hsd_aobj::HSD_AObjSetRate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_set_rewind_frame, hsd_aobj::HSD_AObjSetRewindFrame, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_aobj_set_end_frame, hsd_aobj::HSD_AObjSetEndFrame, gc::abi::flag_path_marked);
