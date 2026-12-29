// Clang companion of jobj.c (HSD joints): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
//
// The vectors and the matrix resolveIKJoint2 gives to the matrix library are locals of guest memory (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_jobj {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "jobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_JObjInfo) == 0x54 && sizeof(HSD_JObj) == 0x88,
              "guest layout of the class record and of HSD_JObj (sizes given to hsdInitClassInfo)");
static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, parent) == 0xC && offsetof(HSD_JObj, child) == 0x10 &&
                  offsetof(HSD_JObj, flags) == 0x14 && offsetof(HSD_JObj, u) == 0x18 &&
                  offsetof(HSD_JObj, scale) == 0x2C && offsetof(HSD_JObj, translate) == 0x38 &&
                  offsetof(HSD_JObj, mtx) == 0x44 && offsetof(HSD_JObj, scl) == 0x74 &&
                  offsetof(HSD_JObj, envelopemtx) == 0x78 && offsetof(HSD_JObj, aobj) == 0x7C &&
                  offsetof(HSD_JObj, robj) == 0x80 && offsetof(HSD_JObj, id) == 0x84,
              "field offsets of HSD_JObj read in the original code");
static_assert(offsetof(HSD_Obj, ref_count) == 4 && offsetof(HSD_Obj, ref_count_individual) == 6,
              "offsets of the reference counts read in the original code");
static_assert(offsetof(HSD_ClassInfoHead, parent) == 0x14 && offsetof(HSD_ClassInfo, init) == 0x2C &&
                  offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_ClassInfo, amnesia) == 0x38 && offsetof(HSD_JObjInfo, make_mtx) == 0x3C &&
                  offsetof(HSD_JObjInfo, load) == 0x40 && offsetof(HSD_JObjInfo, make_pmtx) == 0x44 &&
                  offsetof(HSD_JObjInfo, disp) == 0x48 && offsetof(HSD_JObjInfo, release_child) == 0x4C &&
                  offsetof(HSD_JObjInfo, update) == 0x50,
              "offsets of the parent class and of the class functions (JObjInit, JObjInfoInit, HSD_JObjUnref)");
static_assert(offsetof(HSD_AObj, fobj) == 0x14 && offsetof(HSD_FObj, next) == 0 && offsetof(HSD_FObj, obj_type) == 0x13,
              "offsets of the animation and curve fields read in the original code (JObjSortAnim)");
static_assert(offsetof(HSD_RObjNumber, flags) == offsetof(HSD_RObj, flags) && offsetof(HSD_RObj, flags) == 4 &&
                  offsetof(HSD_RObjNumber, number) == 8,
              "offsets of the reference object fields read in the original code (resolveIKJoint2)");
static_assert(offsetof(HSD_Joint, child) == 8 && offsetof(HSD_Joint, next) == 0xC && offsetof(HSD_Joint, u) == 0x10 &&
                  offsetof(HSD_Joint, robjdesc) == 0x3C,
              "offsets of the joint description fields read in the original code (HSD_JObjResolveRefs)");
static_assert(sizeof(Vec3) == 0xC && sizeof(Mtx34) == 0x30, "guest layout of the locals given to the matrix library");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<Vec3, global_id::hsd_jobj_ik_default_scale> ik_default_scale_global{};
constexpr gc::global<HSD_JObjInfo, global_id::hsd_jobj_info> hsd_jobj_info_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsd_obj_info_global{};
constexpr gc::global<PTR(HSD_ClassInfo), global_id::hsd_jobj_default_jobj_class> default_jobj_class_global{};
constexpr gc::global<PTR(void), global_id::hsd_jobj_dptcl_callback> dptcl_callback_global{};
constexpr gc::global<PTR(void), global_id::hsd_jobj_jsound_callback> jsound_callback_global{};
constexpr gc::global<PTR(void), global_id::hsd_jobj_ptcl_target_callback> ptcl_target_callback_global{};
constexpr gc::global<PTR(HSD_JObj), global_id::hsd_jobj_current> current_jobj_global{};
#define ik_default_scale (*ik_default_scale_global)
#define hsdJObj (*hsd_jobj_info_global)
#define hsdObj (*hsd_obj_info_global)
#define default_jobj_class (*default_jobj_class_global)
#define dptcl_callback (*dptcl_callback_global)
#define jsound_callback (*jsound_callback_global)
#define ptcl_target_callback (*ptcl_target_callback_global)
#define current_jobj (*current_jobj_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x9, global_id::hsd_jobj_file_object_h> jobj_file_object_h{};
constexpr text<0x27, global_id::hsd_jobj_hsd_obj_o_ref_count_hsd_obj_noref> jobj_hsd_obj_o_ref_count_hsd_obj_noref{};
constexpr text<0x26, global_id::hsd_jobj_hsd_obj_o_ref_count_individual_0> jobj_hsd_obj_o_ref_count_individual_0{};
constexpr text<0x14, global_id::hsd_jobj_child_next_null> jobj_child_next_null{};
constexpr text<0x1b, global_id::hsd_jobj_child_should_be_a_orphan> jobj_child_should_be_a_orphan{};
constexpr text<0x16, global_id::hsd_jobj_child_parent_null> jobj_child_parent_null{};
constexpr text<0x1f, global_id::hsd_jobj_child_should_not_have_siblings> jobj_child_should_not_have_siblings{};
constexpr text<0x1f, global_id::hsd_jobj_jobj_flags_jobj_instance> jobj_jobj_flags_jobj_instance{};
constexpr text<0xe, global_id::hsd_jobj_last_child> jobj_last_child{};
constexpr text<0x18, global_id::hsd_jobj_library_name> jobj_library_name{};
constexpr text<0x9, global_id::hsd_jobj_class_name> jobj_class_name{};
constexpr text<0x7, global_id::hsd_jobj_file_jobj_h> jobj_file_jobj_h{};
constexpr text<0x5, global_id::hsd_jobj_jobj> jobj_jobj{};
constexpr text<0x7, global_id::hsd_jobj_file_jobj_c> jobj_file_jobj_c{};
constexpr text<0x4, global_id::hsd_jobj_eff> jobj_eff{};
constexpr text<0x5, global_id::hsd_jobj_robj> jobj_robj{};
constexpr text<0xc, global_id::hsd_jobj_jobj_child> jobj_jobj_child{};
constexpr text<0x5, global_id::hsd_jobj_prev> jobj_prev{};
constexpr text<0x39, global_id::hsd_jobj_can_not_find_specified_jobj_maybe> jobj_can_not_find_specified_jobj_maybe{};

// The joint class's functions, stored in hsdJObj by JObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::jobj_init_function> jobj_init_function{};
constexpr gc::guest_function<global_id::jobj_release_function> jobj_release_function{};
constexpr gc::guest_function<global_id::jobj_amnesia_function> jobj_amnesia_function{};
constexpr gc::guest_function<global_id::jobj_load_function> jobj_load_function{};
constexpr gc::guest_function<global_id::hsd_jobj_make_position_mtx_function> hsd_jobj_make_position_mtx_function{};
constexpr gc::guest_function<global_id::hsd_jobj_disp_sub_function> hsd_jobj_disp_sub_function{};
constexpr gc::guest_function<global_id::hsd_jobj_make_matrix_function> hsd_jobj_make_matrix_function{};
constexpr gc::guest_function<global_id::jobj_release_child_function> jobj_release_child_function{};
constexpr gc::guest_function<global_id::jobj_update_func_function> jobj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define JOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
JOBJ_GUEST(void, OSReport, global_id::os_report)
JOBJ_GUEST(f64, acos, global_id::msl_acos)
JOBJ_GUEST(void, PSMTXRotAxisRad, global_id::ps_mtx_rot_axis_rad)
JOBJ_GUEST(void, PSMTXMultVec, global_id::ps_mtx_mult_vec)
JOBJ_GUEST(void, PSVECAdd, global_id::ps_vec_add)
JOBJ_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
JOBJ_GUEST(void, PSVECScale, global_id::ps_vec_scale)
JOBJ_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
JOBJ_GUEST(f32, PSVECDotProduct, global_id::ps_vec_dot_product)
JOBJ_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product)
JOBJ_GUEST(PTR(HSD_RObj), HSD_RObjGetByType, global_id::hsd_robj_get_by_type)
JOBJ_GUEST(PTR(HSD_Class), hsdNew, global_id::hsd_new)
JOBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
JOBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
JOBJ_GUEST(void, HSD_DObjRemoveAnimAllByFlags, global_id::hsd_dobj_remove_anim_all_by_flags)
JOBJ_GUEST(void, HSD_DObjReqAnimAllByFlags, global_id::hsd_dobj_req_anim_all_by_flags)
JOBJ_GUEST(void, HSD_RObjRemoveAnimAllByFlags, global_id::hsd_robj_remove_anim_all_by_flags)
JOBJ_GUEST(void, HSD_RObjReqAnimAllByFlags, global_id::hsd_robj_req_anim_all_by_flags)
JOBJ_GUEST(void, HSD_DObjResolveRefsAll, global_id::hsd_dobj_resolve_refs_all)
JOBJ_GUEST(void, HSD_DObjRemoveAll, global_id::hsd_dobj_remove_all)
JOBJ_GUEST(void, HSD_RObjResolveRefsAll, global_id::hsd_robj_resolve_refs_all)
JOBJ_GUEST(void, HSD_RObjRemoveAll, global_id::hsd_robj_remove_all)
JOBJ_GUEST(void, HSD_VecFree, global_id::hsd_vec_free)
JOBJ_GUEST(void, HSD_MtxFree, global_id::hsd_mtx_free)
#undef JOBJ_GUEST

// The table and the place of the result may be null: their types are given here.
constexpr gc::guest_function<global_id::hsd_id_get_data_from_table> hsd_id_get_data_from_table{};
static PTR(void) HSD_IDGetDataFromTable(PTR(HSD_IDTable) table, u32 id, PTR(BE(s32)) success) {
    return gcsrc::call_guest<PTR(void)>(hsd_id_get_data_from_table.address(), table, id, success);
}
constexpr gc::guest_function<global_id::hsd_id_remove_by_id_from_table> hsd_id_remove_by_id_from_table{};
static void HSD_IDRemoveByIDFromTable(PTR(HSD_IDTable) table, u32 id) {
    gcsrc::call_guest<void>(hsd_id_remove_by_id_from_table.address(), table, id);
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

// Panics stop the game [hypothesis: HSD_Panic ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// HSD_JObjSetMtxDirtySub (jobj.c, JOBJ_CHILD_MTX_IS_DIRTY and JOBJ_SET_CHILD_MTX_DIRTY): the original inlines six
// levels of its own recursion. descent_depth is the depth of the copy that runs in the current call from the gateway:
// the copies at depth 0 to 5 run the test and the next level inline (plain C++ calls, their branches on this call's
// walk); the copy at depth 6 calls both functions as the original does (through the gateway, which starts a new walk at
// depth 0).
static thread_local s32 descent_depth = 0;
constexpr s32 descent_inlined_depth = 6;
static inline s32 HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj);
static s32 child_mtx_is_dirty(PTR(HSD_JObj) child) {
    return descent_depth == descent_inlined_depth ? GC_CALL(HSD_JObjMtxIsDirty)(child) : HSD_JObjMtxIsDirty(child);
}
static void set_child_mtx_dirty(PTR(HSD_JObj) child) {
    const s32 depth = descent_depth;
    if (depth == descent_inlined_depth) {
        descent_depth = 0;
        GC_CALL(HSD_JObjSetMtxDirtySub)(child);
    } else {
        descent_depth = depth + 1;
        HSD_JObjSetMtxDirtySub(child);
    }
    descent_depth = depth;
}
#define JOBJ_CHILD_MTX_IS_DIRTY(child) child_mtx_is_dirty(child)
#define JOBJ_SET_CHILD_MTX_DIRTY(child) set_child_mtx_dirty(child)

// HSD_JObjRemoveAnimAllByFlags and HSD_JObjReqAnimAllByFlags (jobj.c): the original inlines five levels of its own
// recursion. anim_depth is the depth of the copy that runs in the current call from the gateway: the copies at depth 0
// to 4 hold the function on the joint itself and the next level inline (plain C++ calls, their branches on this call's
// walk); the copy at depth 5 makes both calls as the original does (through the gateway, which starts a new walk at
// depth 0).
static thread_local s32 anim_depth = 0;
constexpr s32 anim_inlined_depth = 5;
template <auto Function, class... A> static void on_joint(A... args) {
    if (anim_depth == anim_inlined_depth)
        GC_CALL(*Function)(args...);
    else
        Function(args...);
}
template <auto Function, class... A> static void on_child(A... args) {
    const s32 depth = anim_depth;
    if (depth == anim_inlined_depth) {
        anim_depth = 0;
        GC_CALL(*Function)(args...);
    } else {
        anim_depth = depth + 1;
        Function(args...);
    }
    anim_depth = depth;
}
#define JOBJ_REMOVE_ANIM(jobj, flags) on_joint<&HSD_JObjRemoveAnimByFlags>(jobj, flags)
#define JOBJ_REMOVE_CHILD_ANIM(child, flags) on_child<&HSD_JObjRemoveAnimAllByFlags>(child, flags)
#define JOBJ_REQ_ANIM(jobj, frame, flags) on_joint<&HSD_JObjReqAnimByFlags>(jobj, frame, flags)
#define JOBJ_REQ_CHILD_ANIM(child, frame, flags) on_child<&HSD_JObjReqAnimAllByFlags>(child, frame, flags)

// HSD_JObjSetFlagsAll and HSD_JObjClearFlagsAll (jobj.c): the same five inlined levels, with anim_depth. The copies at
// depth 0 to 2 hold the whole function on the joint itself. At depth 3 the test of the matrix and its marking are
// called; at depth 4 the inline function that does both is (its out-of-line copy, not decompiled apart); at depth 5 the
// function on the joint itself is called.
constexpr gc::guest_function<global_id::hsd_jobj_set_mtx_dirty> set_mtx_dirty_out_of_line{};
template <bool Set> static void change_flags(PTR(HSD_JObj) jobj, u32 flags) {
    if (!GC_FALLS_THROUGH(jobj != NULL))
        return;
    if (GC_FALLS_THROUGH((jobj->flags ^ flags) & JOBJ_CLASSICAL_SCALING)) {
        if (anim_depth == 4)
            gcsrc::call_guest<void>(set_mtx_dirty_out_of_line.address(), jobj);
        else if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(!GC_CALL(HSD_JObjMtxIsDirty)(jobj)))
            GC_CALL(HSD_JObjSetMtxDirtySub)(jobj);
    }
    jobj->flags = Set ? jobj->flags | flags : jobj->flags & ~flags;
}
void HSD_JObjSetFlags(PTR(HSD_JObj) jobj, u32 flags);
void HSD_JObjClearFlags(PTR(HSD_JObj) jobj, u32 flags);
void HSD_JObjSetFlagsAll(PTR(HSD_JObj) jobj, u32 flags);
void HSD_JObjClearFlagsAll(PTR(HSD_JObj) jobj, u32 flags);
static bool marks_by_call() { return anim_depth == 3 || anim_depth == 4; }
#define JOBJ_SET_FLAGS(jobj, flags) \
    (marks_by_call() ? change_flags<true>(jobj, flags) : on_joint<&HSD_JObjSetFlags>(jobj, flags))
#define JOBJ_SET_CHILD_FLAGS(child, flags) on_child<&HSD_JObjSetFlagsAll>(child, flags)
#define JOBJ_CLEAR_FLAGS(jobj, flags) \
    (marks_by_call() ? change_flags<false>(jobj, flags) : on_joint<&HSD_JObjClearFlags>(jobj, flags))
#define JOBJ_CLEAR_CHILD_FLAGS(child, flags) on_child<&HSD_JObjClearFlagsAll>(child, flags)

// HSD_JObjResolveRefsAll (jobj.c): the original inlines three levels of its own recursion. resolve_depth is the depth
// of the copy that runs in the current call from the gateway. The copy at depth 0 holds HSD_JObjResolveRefs whole; at
// depth 1 the count of the references of an object is called; at depth 2 the search by identifier and the reference to
// a joint are (the out-of-line copies of these three inline functions, not decompiled apart); the copy at depth 3 calls
// HSD_JObjResolveRefs, then HSD_JObjResolveRefsAll itself (through the gateway, which starts a new walk at depth 0).
static thread_local s32 resolve_depth = 0;
static thread_local bool resolve_inlined = false;
constexpr s32 resolve_inlined_depth = 3;
constexpr gc::guest_function<global_id::hsd_obj_ref> obj_ref_out_of_line{};
constexpr gc::guest_function<global_id::hsd_jobj_ref> jobj_ref_out_of_line{};
constexpr gc::guest_function<global_id::hsd_id_get_data> id_get_data_out_of_line{};
static inline PTR(void) HSD_IDGetData(u32 id, PTR(BE(s32)) success);
static inline void HSD_JObjRef(PTR(HSD_JObj) jobj);
void HSD_JObjResolveRefs(PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint);
void HSD_JObjResolveRefsAll(PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint);
static bool no_joint(PTR(HSD_Joint) joint) {
    return resolve_inlined ? GC_TAKEN(joint == NULL) : GC_FALLS_THROUGH(joint == NULL);
}
static PTR(void) find_by_id(u32 id) {
    const PTR(BE(s32)) success = NULL;
    if (resolve_inlined && resolve_depth == 2)
        return gcsrc::call_guest<PTR(void)>(id_get_data_out_of_line.address(), id, success);
    return HSD_IDGetData(id, success);
}
static void add_reference(PTR(HSD_JObj) jobj) {
    if (resolve_inlined && resolve_depth == 2) {
        gcsrc::call_guest<void>(jobj_ref_out_of_line.address(), jobj);
    } else if (resolve_inlined && resolve_depth == 1) {
        if (GC_FALLS_THROUGH(jobj != NULL))
            gcsrc::call_guest<void>(obj_ref_out_of_line.address(), GC_ADDRESS_OF(jobj->object));
    } else {
        HSD_JObjRef(jobj);
    }
}
static void resolve_refs(PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint) {
    if (resolve_depth == resolve_inlined_depth) {
        GC_CALL(HSD_JObjResolveRefs)(jobj, joint);
        return;
    }
    resolve_inlined = true;
    HSD_JObjResolveRefs(jobj, joint);
    resolve_inlined = false;
}
static void resolve_child_refs(PTR(HSD_JObj) child, PTR(HSD_Joint) joint) {
    const s32 depth = resolve_depth;
    if (depth == resolve_inlined_depth) {
        resolve_depth = 0;
        GC_CALL(HSD_JObjResolveRefsAll)(child, joint);
    } else {
        resolve_depth = depth + 1;
        HSD_JObjResolveRefsAll(child, joint);
    }
    resolve_depth = depth;
}
#define JOBJ_NO_JOINT(joint) no_joint(joint)
#define JOBJ_FIND_BY_ID(id) find_by_id(id)
#define JOBJ_ADD_REFERENCE(jobj) add_reference(jobj)
#define JOBJ_RESOLVE_REFS(jobj, joint) resolve_refs(jobj, joint)
#define JOBJ_RESOLVE_CHILD_REFS(child, joint) resolve_child_refs(child, joint)

#include "jobj.c"

#undef JOBJ_SET_FLAGS
#undef JOBJ_SET_CHILD_FLAGS
#undef JOBJ_CLEAR_FLAGS
#undef JOBJ_CLEAR_CHILD_FLAGS
#undef JOBJ_NO_JOINT
#undef JOBJ_FIND_BY_ID
#undef JOBJ_ADD_REFERENCE
#undef JOBJ_RESOLVE_REFS
#undef JOBJ_RESOLVE_CHILD_REFS

#undef JOBJ_REMOVE_ANIM
#undef JOBJ_REMOVE_CHILD_ANIM
#undef JOBJ_REQ_ANIM
#undef JOBJ_REQ_CHILD_ANIM

#undef JOBJ_CHILD_MTX_IS_DIRTY
#undef JOBJ_SET_CHILD_MTX_DIRTY
#undef ik_default_scale
#undef hsdJObj
#undef hsdObj
#undef default_jobj_class
#undef dptcl_callback
#undef jsound_callback
#undef ptcl_target_callback
#undef current_jobj

} // namespace hsd_jobj

GC_DECOMP_EXPORT(hsd_jobj_check_depend, hsd_jobj::HSD_JObjCheckDepend, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_mtx_is_dirty, hsd_jobj::HSD_JObjMtxIsDirty, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_remove_anim_by_flags, hsd_jobj::HSD_JObjRemoveAnimByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_remove_anim_all_by_flags, hsd_jobj::HSD_JObjRemoveAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_remove_anim_all, hsd_jobj::HSD_JObjRemoveAnimAll, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_jobj_req_anim_by_flags, hsd_jobj::HSD_JObjReqAnimByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_req_anim_all_by_flags, hsd_jobj::HSD_JObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_req_anim, hsd_jobj::HSD_JObjReqAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_sort_anim, hsd_jobj::JObjSortAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_resolve_refs, hsd_jobj::HSD_JObjResolveRefs, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_resolve_refs_all, hsd_jobj::HSD_JObjResolveRefsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_unref, hsd_jobj::HSD_JObjUnref, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_unref_this, hsd_jobj::HSD_JObjUnrefThis, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_add_child, hsd_jobj::HSD_JObjAddChild, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_get_dobj, hsd_jobj::HSD_JObjGetDObj, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_get_flags, hsd_jobj::HSD_JObjGetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_flags, hsd_jobj::HSD_JObjSetFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_flags_all, hsd_jobj::HSD_JObjSetFlagsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_clear_flags, hsd_jobj::HSD_JObjClearFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_clear_flags_all, hsd_jobj::HSD_JObjClearFlagsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_modify_flags, hsd_jobj::HSD_JObjModifyFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_alloc, hsd_jobj::HSD_JObjAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_current, hsd_jobj::HSD_JObjSetCurrent, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_get_current, hsd_jobj::HSD_JObjGetCurrent, gc::abi::flag_none);
GC_DECOMP_EXPORT(resolve_ik_joint2, hsd_jobj::resolveIKJoint2, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_mtx_dirty_sub, hsd_jobj::HSD_JObjSetMtxDirtySub, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_set_dptcl_callback, hsd_jobj::HSD_JObjSetDPtclCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_jobj_set_jsound_callback, hsd_jobj::HSD_JObjSetJSoundCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_jobj_set_ptcl_target_callback, hsd_jobj::HSD_JObjSetPtclTargetCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(jobj_init, hsd_jobj::JObjInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_release_child, hsd_jobj::JObjReleaseChild, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_release, hsd_jobj::JObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(jobj_info_init, hsd_jobj::JObjInfoInit, gc::abi::flag_none);
