// Clang companion of robj.c (HSD reference objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_robj {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "lobj.h"
#include "robj.h"

static_assert(sizeof(HSD_RObj) == 0x1C && sizeof(HSD_Rvalue) == 0xC,
              "guest layout of the pooled records (sizes given to HSD_ObjAllocInit)");
static_assert(offsetof(HSD_RObj, next) == 0 && offsetof(HSD_RObj, flags) == 4 && offsetof(HSD_RObj, aobj) == 0x18,
              "field offsets of HSD_RObj read in the original code");
static_assert(offsetof(HSD_RObj, u) == 8 && offsetof(HSD_RObjExpression, values) == 4 &&
                  offsetof(HSD_RObjIKHint, second_number) == 4 && offsetof(HSD_RObjDesc, flags) == 4 &&
                  offsetof(HSD_RObjDesc, u) == 8 && offsetof(HSD_RObjExpressionDesc, values) == 4 &&
                  offsetof(HSD_Obj, ref_count_individual) == 6,
              "field offsets of the reference objects' contents and descriptions read in the original code");
static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of a pool");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_robj_robj_alloc_data> robj_alloc_data_global{};
#define robj_alloc_data (*robj_alloc_data_global)
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_robj_rvalue_alloc_data> rvalue_alloc_data_global{};
#define rvalue_alloc_data (*rvalue_alloc_data_global)

// Texts the unit passes to the assertion function (GC_TEXT names of robj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x7, global_id::hsd_robj_file_robj_c> robj_file_robj_c{};
constexpr text<0x4, global_id::hsd_robj_new> robj_new{};
constexpr text<0xd, global_id::hsd_robj_robj_u_jobj> robj_robj_u_jobj{};
constexpr text<0x9, global_id::hsd_robj_file_object_h> robj_file_object_h{};
constexpr text<0x26, global_id::hsd_robj_hsd_obj_o_ref_count_individual_0> robj_hsd_obj_o_ref_count_individual_0{};
constexpr text<0x1a, global_id::hsd_robj_unexpected_type_of_robj> robj_unexpected_type_of_robj{};

// The animation update function of the unit, given by its guest address.
constexpr gc::guest_function<global_id::robj_update_func_function> robj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define ROBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
ROBJ_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
ROBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
ROBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
ROBJ_GUEST(void, HSD_JObjUnrefThis, global_id::hsd_jobj_unref_this)
ROBJ_GUEST(void, HSD_RObjFree, global_id::hsd_robj_free)
ROBJ_GUEST(void, HSD_RvalueRemoveAll, global_id::hsd_rvalue_remove_all)
ROBJ_GUEST(void, HSD_RvalueResolveRefsAll, global_id::hsd_rvalue_resolve_refs_all)
ROBJ_GUEST(void, expLoadDesc, global_id::exp_load_desc)
ROBJ_GUEST(void, bcexpLoadDesc, global_id::bcexp_load_desc)
#undef ROBJ_GUEST

// The update function is passed as its guest address.
constexpr gc::guest_function<global_id::hsd_aobj_interpret_anim> hsd_aobj_interpret_anim{};
template <class F> static void HSD_AObjInterpretAnim(PTR(HSD_AObj) aobj, PTR(HSD_RObj) object, const F& update) {
    gcsrc::call_guest<void>(hsd_aobj_interpret_anim.address(), aobj, object, update.address());
}

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// The table and the place of the result may be null: their types are given here.
constexpr gc::guest_function<global_id::hsd_id_get_data_from_table> hsd_id_get_data_from_table{};
static PTR(void) HSD_IDGetDataFromTable(PTR(void) table, u32 id, PTR(BE(s32)) success) {
    return gcsrc::call_guest<PTR(void)>(hsd_id_get_data_from_table.address(), table, id, success);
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

// The switches on the type of a reference object, whose compares are signed. HSD_RObjResolveRefs and HSD_RObjRemove:
// ROBJ_TYPE_JOBJ, then above it (nothing to do), then below it ROBJ_TYPE_EXPRESSION.
static s32 reference_type_path(s32 type) {
    if (GC_TAKEN(type == ROBJ_TYPE_JOBJ))
        return type;
    if (GC_TAKEN(type >= ROBJ_TYPE_JOBJ))
        return type;
    GC_TAKEN(type == ROBJ_TYPE_EXPRESSION);
    return type;
}
// HSD_RObjLoadDesc: a binary search, ROBJ_TYPE_LIMIT first.
static s32 load_type_path(s32 type) {
    if (GC_TAKEN(type == ROBJ_TYPE_LIMIT))
        return type;
    if (GC_TAKEN(type >= ROBJ_TYPE_LIMIT)) {
        if (GC_TAKEN(type == ROBJ_TYPE_IKHINT))
            return type;
        if (GC_TAKEN(type >= ROBJ_TYPE_IKHINT))
            return type;
        GC_TAKEN(type == ROBJ_TYPE_CONVERTED_EXPRESSION);
        return type;
    }
    if (GC_TAKEN(type == ROBJ_TYPE_JOBJ))
        return type;
    if (GC_TAKEN(type >= ROBJ_TYPE_JOBJ))
        return type;
    GC_TAKEN(type == ROBJ_TYPE_EXPRESSION);
    return type;
}
// HSD_RObjLoadDesc, the subtype of a limit: past the last angle, then from the first one.
static s32 limit_subtype_path(s32 subtype) {
    if (GC_TAKEN(subtype >= ROBJ_LIMIT_LAST_ANGLE + 1))
        return subtype;
    GC_TAKEN(subtype >= ROBJ_LIMIT_FIRST_ANGLE);
    return subtype;
}

// HSD_RObjLoadDesc (robj.c, ROBJ_LOAD_NEXT): the original inlines three levels of its own recursion. load_depth is the
// depth of the copy that runs in the current call from the gateway: the copies at depth 0 to 2 hold the next level
// inline (a plain C++ call, its branches on this call's walk); the copy at depth 3 makes the call as the original does
// (through the gateway, which starts a new walk at depth 0).
static thread_local s32 load_depth = 0;
constexpr s32 load_inlined_depth = 3;
PTR(HSD_RObj) HSD_RObjLoadDesc(PTR(HSD_RObjDesc) desc);
static PTR(HSD_RObj) load_next(PTR(HSD_RObjDesc) desc) {
    const s32 depth = load_depth;
    PTR(HSD_RObj) robj;
    if (depth == load_inlined_depth) {
        load_depth = 0;
        robj = GC_CALL(HSD_RObjLoadDesc)(desc);
    } else {
        load_depth = depth + 1;
        robj = HSD_RObjLoadDesc(desc);
    }
    load_depth = depth;
    return robj;
}
#define ROBJ_LOAD_NEXT(desc) load_next(desc)

#include "robj.c"

#undef ROBJ_LOAD_NEXT
#undef robj_alloc_data
#undef rvalue_alloc_data

} // namespace hsd_robj

GC_DECOMP_EXPORT(hsd_robj_init_alloc_data, hsd_robj::HSD_RObjInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_robj_get_by_type, hsd_robj::HSD_RObjGetByType, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_anim_all, hsd_robj::HSD_RObjAnimAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_remove_anim_all_by_flags, hsd_robj::HSD_RObjRemoveAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_req_anim_all_by_flags, hsd_robj::HSD_RObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_resolve_refs_all, hsd_robj::HSD_RObjResolveRefsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_load_desc, hsd_robj::HSD_RObjLoadDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_remove_all, hsd_robj::HSD_RObjRemoveAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_alloc, hsd_robj::HSD_RObjAlloc, gc::abi::flag_path_marked);
