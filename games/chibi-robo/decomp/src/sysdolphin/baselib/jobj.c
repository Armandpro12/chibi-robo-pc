/* HSD joint objects (sysdolphin/baselib/jobj.c), in part: the nodes of a model's joint tree. Animations, references,
 * tree building, flags, the current joint, the marking of the matrices to compute again, the second joint of an inverse
 * kinematics chain, and the joint class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * jobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, constants, strings) are program data, defined for the original compiler only; clang reads the game's,
 * in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: TeamOrre/xd-decomp's
 * symbols (CC0 1.0, same size and order; HSD_JObjSetFlagsAll among them), cbr_decomp's jobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), doldecomp/melee's sysdolphin (names
 * only, project rules; HSD_JObjResolveRefs and HSD_JObjClearFlagsAll among them), and this project, by effect, for
 * HSD_JObjModifyFlags, HSD_JObjSetJSoundCallback and HSD_JObjResolveRefsAll. The code was written from the disassembly
 * of both versions (identical in US and PAL, the addresses aside). Assertion lines are the original's, read in its
 * code.
 *
 * NonMatching (CodeWarrior) for one reason in HSD_JObjResolveRefs, HSD_JObjResolveRefsAll, HSD_JObjAddChild,
 * HSD_JObjSetCurrent, JObjReleaseChild and JObjInfoInit: the original places the texts and the
 * jump table of functions not written yet between hsdJObj and the texts these functions use. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "jobj.h"

#if GC_ORIGINAL_COMPILER
/* The scale of a joint whose parents have none. */
const Vec3 ik_default_scale = { 1.0f, 1.0f, 1.0f };

/* The joint class: its info_init, every other field zero until JObjInfoInit fills them. */
void JObjInfoInit(void);
HSD_JObjInfo hsdJObj = { { { JObjInfoInit } } };

/* Zero-initialised data of the unit, and the parent class (object.c). */
extern HSD_ClassInfo hsdObj;
extern HSD_ClassInfo* default_jobj_class;
extern void* dptcl_callback;
extern void* jsound_callback;
extern void* ptcl_target_callback;
extern HSD_JObj* current_jobj;

/* Functions of the joint class not decompiled yet (this unit). */
void JObjAmnesia(HSD_ClassInfo* info);
s32 JObjLoad(HSD_JObj* jobj, HSD_Joint* joint, HSD_JObj* parent);
void HSD_JObjMakePositionMtx(HSD_JObj* jobj, Mtx34* vmtx, Mtx34* pmtx);
void HSD_JObjDispSub(HSD_JObj* jobj, Mtx34* vmtx, Mtx34* pmtx, u32 trsp_mask, u32 rendermode);
void HSD_JObjMakeMatrix(HSD_JObj* jobj);
void JObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);

/* Functions of other units and libraries this unit calls. */
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_DObjRemoveAnimAllByFlags(HSD_DObj* dobj, u32 flags);
void HSD_DObjReqAnimAllByFlags(HSD_DObj* dobj, f32 frame, u32 flags);
void HSD_DObjResolveRefsAll(HSD_DObj* dobj, HSD_DObjDesc* desc);
void HSD_DObjRemoveAll(HSD_DObj* dobj);
void HSD_RObjResolveRefsAll(HSD_RObj* robj, HSD_RObjDesc* desc);
void HSD_RObjRemoveAll(HSD_RObj* robj);
void HSD_RObjRemoveAnimAllByFlags(HSD_RObj* robj, u32 flags);
void HSD_RObjReqAnimAllByFlags(HSD_RObj* robj, f32 frame, u32 flags);
void* HSD_IDGetDataFromTable(HSD_IDTable* table, u32 id, s32* success);
void HSD_IDRemoveByIDFromTable(HSD_IDTable* table, u32 id);
void HSD_VecFree(Vec3* vec);
void HSD_MtxFree(Mtx34* mtx);
HSD_RObj* HSD_RObjGetByType(HSD_RObj* robj, u32 type, u32 subtype);
f64 acos(f64 x);
void PSMTXRotAxisRad(Mtx34* m, Vec3* axis, f32 angle);
void PSMTXMultVec(Mtx34* m, Vec3* source, Vec3* result);
void PSVECAdd(Vec3* a, Vec3* b, Vec3* result);
void PSVECSubtract(Vec3* a, Vec3* b, Vec3* result);
void PSVECScale(Vec3* source, Vec3* result, f32 scale);
void PSVECNormalize(Vec3* source, Vec3* unit);
f32 PSVECDotProduct(Vec3* a, Vec3* b);
void PSVECCrossProduct(Vec3* a, Vec3* b, Vec3* result);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void OSReport(const char* format, ...);
void __assert(char* file, s32 line, char* expression);
void HSD_Panic(const char* file, s32 line, const char* message);

/* HSD_JObjSetMtxDirtySub on a child: the test of its matrix and the recursive call. The original inlines six levels of
 * the recursion, test included: the copy at depth 6 makes both calls. Plain calls here; the clang companion
 * (jobj_exports.cpp) follows the depth to mark the original's branches and make its calls. */
#define JOBJ_CHILD_MTX_IS_DIRTY(child) HSD_JObjMtxIsDirty(child)
#define JOBJ_SET_CHILD_MTX_DIRTY(child) HSD_JObjSetMtxDirtySub(child)

/* HSD_JObjRemoveAnimAllByFlags and HSD_JObjReqAnimAllByFlags: the function on the joint itself, and the recursive call
 * on a child. The original inlines five levels of the recursion: the first five copies hold the function on the joint
 * itself, the last one calls it, then the function itself on the children. Plain calls here too. */
#define JOBJ_REMOVE_ANIM(jobj, flags) HSD_JObjRemoveAnimByFlags(jobj, flags)
#define JOBJ_REMOVE_CHILD_ANIM(child, flags) HSD_JObjRemoveAnimAllByFlags(child, flags)
#define JOBJ_REQ_ANIM(jobj, frame, flags) HSD_JObjReqAnimByFlags(jobj, frame, flags)
#define JOBJ_REQ_CHILD_ANIM(child, frame, flags) HSD_JObjReqAnimAllByFlags(child, frame, flags)

/* The same for HSD_JObjSetFlagsAll and HSD_JObjClearFlagsAll; the copies at depth 3 and 4 also call some of the inline
 * functions that mark the matrices. */
#define JOBJ_SET_FLAGS(jobj, flags) HSD_JObjSetFlags(jobj, flags)
#define JOBJ_SET_CHILD_FLAGS(child, flags) HSD_JObjSetFlagsAll(child, flags)
#define JOBJ_CLEAR_FLAGS(jobj, flags) HSD_JObjClearFlags(jobj, flags)
#define JOBJ_CLEAR_CHILD_FLAGS(child, flags) HSD_JObjClearFlagsAll(child, flags)

/* HSD_JObjResolveRefsAll: the function on a joint, and the recursive call on its children. The original inlines three
 * levels of the recursion: the first three copies hold the function on the joint, more and more of the inline functions
 * it uses being called, and the last one calls it. Plain calls here too. JOBJ_NO_JOINT: whether the description is null
 * (the original's branch is not the same in the function itself and where it is inlined). */
#define JOBJ_NO_JOINT(joint) ((joint) == NULL)
#define JOBJ_FIND_BY_ID(id) HSD_IDGetData(id, NULL)
#define JOBJ_ADD_REFERENCE(jobj) HSD_JObjRef(jobj)
#define JOBJ_RESOLVE_REFS(jobj, joint) HSD_JObjResolveRefs(jobj, joint)
#define JOBJ_RESOLVE_CHILD_REFS(child, joint) HSD_JObjResolveRefsAll(child, joint)
#endif

#define JOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(jobj_file_jobj_c, "jobj.c"), line, expression)
#define OBJECT_ASSERT_FAILED(line, expression) __assert(GC_TEXT(jobj_file_object_h, "object.h"), line, expression)

/* Keeps a division by a squared length away from zero. */
#define JOBJ_FLT_EPSILON 1e-10f
#define JOBJ_PI 3.1415927f

/* The joint's class. */
static inline PTR(HSD_JObjInfo) HSD_JObjGetInfo(PTR(HSD_JObj) jobj)
{
    return GC_PTR_CAST(HSD_JObjInfo, jobj->object.parent.class_info);
}

/* --- object.h's inline functions ------------------------------------------------------------------------------- */

/* One more reference to an object; the count must not reach the "not counted" value. */
static inline void HSD_ObjRefInc(PTR(HSD_Obj) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->ref_count++;
        if (GC_FALLS_THROUGH(object->ref_count == HSD_OBJ_NOREF))
            OBJECT_ASSERT_FAILED(93, GC_TEXT(jobj_hsd_obj_o_ref_count_hsd_obj_noref,
                                             "HSD_OBJ(o)->ref_count != HSD_OBJ_NOREF"));
    }
}

/* One reference less: says whether the object has none left (or a count that is not counted). */
static inline s32 HSD_ObjRefDec(PTR(HSD_Obj) object)
{
    s32 not_counted = object->ref_count == HSD_OBJ_NOREF;

    if (GC_FALLS_THROUGH(not_counted))
        return not_counted;
    return object->ref_count-- == 0;
}

/* The references to an object beyond the first, -1 when it has none (HSD_OBJ_NOREF). */
static inline s32 HSD_ObjRefCount(PTR(HSD_Obj) object)
{
    return GC_TAKEN(object->ref_count == HSD_OBJ_NOREF) ? -1 : (s32)object->ref_count;
}

/* One more individual reference: it keeps the object itself, not what depends on it [hypothesis on the meaning]. */
static inline void HSD_ObjRefIndividualInc(PTR(HSD_Obj) object)
{
    object->ref_count_individual++;
    if (GC_FALLS_THROUGH(object->ref_count_individual == 0))
        OBJECT_ASSERT_FAILED(158, GC_TEXT(jobj_hsd_obj_o_ref_count_individual_0,
                                          "HSD_OBJ(o)->ref_count_individual != 0"));
}

/* One individual reference less: says whether none is left (or there was none). */
static inline s32 HSD_ObjRefIndividualDec(PTR(HSD_Obj) object)
{
    s32 none = object->ref_count_individual == 0;

    if (GC_FALLS_THROUGH(none))
        return none;
    object->ref_count_individual--;
    return object->ref_count_individual == 0;
}

/* The individual references beyond the first, -1 when there is none. */
static inline s32 HSD_ObjRefIndividualCount(PTR(HSD_Obj) object)
{
    return object->ref_count_individual - 1;
}

/* Releases an object and gives its memory back, through its class. */
static inline void HSD_ObjDelete(PTR(HSD_Class) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->class_info->release(object);
        object->class_info->destroy(object);
    }
}

/* --- jobj.h's inline functions --------------------------------------------------------------------------------- */

/* Whether the joint's matrix has to be computed again. The original also holds the function itself, which
 * HSD_JObjSetMtxDirtySub calls. */
static inline s32 HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(jobj_file_jobj_h, "jobj.h"), 605, GC_TEXT(jobj_jobj, "jobj"));
    return GC_FALLS_THROUGH(!(jobj->flags & JOBJ_USER_DEF_MTX)) && GC_FALLS_THROUGH(jobj->flags & JOBJ_MTX_DIRTY);
}

/* Marks the matrices of the joint and of those under it, unless the joint's own is marked already. */
static inline void HSD_JObjSetMtxDirty(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(!HSD_JObjMtxIsDirty(jobj)))
        GC_CALL(HSD_JObjSetMtxDirtySub)(jobj);
}

/* Marks the joint's matrix if what it is computed from has changed or may have: the parent's matrix, the place of the
 * joint in an inverse kinematics chain, a constraint. A matrix set by the game follows its parent's only. */
void HSD_JObjCheckDepend(PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(jobj == NULL) || GC_FALLS_THROUGH(HSD_JObjMtxIsDirty(jobj)))
        return;
    if (GC_FALLS_THROUGH(jobj->flags & JOBJ_USER_DEF_MTX)) {
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_INDEP_PARENT)) && GC_FALLS_THROUGH(jobj->parent != NULL) &&
            GC_FALLS_THROUGH(HSD_JObjMtxIsDirty(jobj->parent)))
            jobj->flags |= JOBJ_MTX_DIRTY;
    } else if ((GC_FALLS_THROUGH(jobj->parent != NULL) && GC_TAKEN(jobj->parent->flags & JOBJ_MTX_DIRTY)) ||
               GC_TAKEN((jobj->flags & JOBJ_JOINT_TYPE_MASK) == JOBJ_JOINT1) ||
               GC_TAKEN((jobj->flags & JOBJ_JOINT_TYPE_MASK) == JOBJ_JOINT2) ||
               GC_TAKEN((jobj->flags & JOBJ_JOINT_TYPE_MASK) == JOBJ_EFFECTOR) ||
               GC_FALLS_THROUGH(jobj->robj != NULL)) {
        jobj->flags |= JOBJ_MTX_DIRTY;
    }
}

/* Whether the joint's union holds display objects. A macro: the original has it in line at every depth of the two
 * recursions below, past the depth where it calls the inline functions. */
#define JOBJ_HOLDS_DOBJ(jobj) (((jobj)->flags & (JOBJ_PTCL | JOBJ_SPLINE)) ? 0 : 1)

/* Removes the animations of a joint that `flags` names: its own, its display objects', its reference objects'. */
void HSD_JObjRemoveAnimByFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        if (GC_FALLS_THROUGH(flags & JOBJ_ANIM)) {
            HSD_AObjRemove(jobj->aobj);
            jobj->aobj = NULL;
        }
        if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)))
            HSD_DObjRemoveAnimAllByFlags(jobj->u.dobj, flags);
        HSD_RObjRemoveAnimAllByFlags(jobj->robj, flags);
    }
}

/* HSD_JObjRemoveAnimByFlags on a joint and on those under it (not those of an instance: they belong to the joint it
 * repeats). */
void HSD_JObjRemoveAnimAllByFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        JOBJ_REMOVE_ANIM(jobj, flags);
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE))) {
            PTR(HSD_JObj) child;

            for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) /* tested at the bottom only */
                JOBJ_REMOVE_CHILD_ANIM(child, flags);
        }
    }
}

/* Removes every animation of a joint and of those under it. */
void HSD_JObjRemoveAnimAll(PTR(HSD_JObj) jobj)
{
    GC_CALL(HSD_JObjRemoveAnimAllByFlags)(jobj, JOBJ_EVERY_ANIM);
}

/* Starts the animations of a joint that `flags` names at `frame`: its own, its display objects', its reference
 * objects'. */
void HSD_JObjReqAnimByFlags(PTR(HSD_JObj) jobj, f32 frame, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        if (GC_FALLS_THROUGH(flags & JOBJ_ANIM))
            HSD_AObjReqAnim(jobj->aobj, frame);
        if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)))
            HSD_DObjReqAnimAllByFlags(jobj->u.dobj, frame, flags);
        HSD_RObjReqAnimAllByFlags(jobj->robj, frame, flags);
    }
}

/* HSD_JObjReqAnimByFlags on a joint and on those under it (not those of an instance: they belong to the joint it
 * repeats). */
void HSD_JObjReqAnimAllByFlags(PTR(HSD_JObj) jobj, f32 frame, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        JOBJ_REQ_ANIM(jobj, frame, flags);
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE))) {
            PTR(HSD_JObj) child;

            for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) /* tested at the bottom only */
                JOBJ_REQ_CHILD_ANIM(child, frame, flags);
        }
    }
}

/* Starts every animation of a joint (not of those under it) at `frame`. */
void HSD_JObjReqAnim(PTR(HSD_JObj) jobj, f32 frame)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        HSD_AObjReqAnim(jobj->aobj, frame);
        if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)))
            HSD_DObjReqAnimAllByFlags(jobj->u.dobj, frame, JOBJ_EVERY_ANIM);
        HSD_RObjReqAnimAllByFlags(jobj->robj, frame, JOBJ_EVERY_ANIM);
    }
}

/* Moves the first TYPE_JOBJ curve to the front of the animation's curve list; nothing without an animation, a curve, or
 * a curve of that kind. The list is walked through the address of each link. */
void JObjSortAnim(PTR(HSD_AObj) aobj)
{
    PTR(HSD_FObj) fobj;
    PTR(PTR(HSD_FObj)) link;

    if (GC_TAKEN(aobj == NULL) || GC_FALLS_THROUGH(aobj->fobj == NULL))
        return;
    link = GC_ADDRESS_OF(aobj->fobj);
    while (GC_TAKEN((fobj = *link) != NULL)) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(fobj->obj_type == TYPE_JOBJ)) {
            *link = fobj->next;
            fobj->next = aobj->fobj;
            aobj->fobj = fobj;
            return;
        }
        link = GC_ADDRESS_OF(fobj->next);
    }
}

/* The object registered under an identifier in the default table (id.h's inline function). The original also holds the
 * function itself, which HSD_JObjResolveRefsAll calls; the same goes for the next two. */
static inline PTR(void) HSD_IDGetData(u32 id, PTR(BE(s32)) success)
{
    return HSD_IDGetDataFromTable(NULL, id, success);
}

/* One more reference to an object, which is not null; see HSD_ObjRefInc. */
static inline void HSD_ObjRef(PTR(HSD_Obj) object)
{
    object->ref_count++;
    if (GC_FALLS_THROUGH(object->ref_count == HSD_OBJ_NOREF))
        OBJECT_ASSERT_FAILED(93, GC_TEXT(jobj_hsd_obj_o_ref_count_hsd_obj_noref,
                                         "HSD_OBJ(o)->ref_count != HSD_OBJ_NOREF"));
}

/* One more reference to a joint, if there is one. */
static inline void HSD_JObjRef(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL))
        HSD_ObjRef(GC_ADDRESS_OF(jobj->object));
}

/* Defined below; not in jobj.h, which units that call it as guest code include. */
void HSD_JObjUnref(PTR(HSD_JObj) jobj);

/* Makes a loaded joint refer to what its description names by an identifier: the joint an instance repeats, and what
 * its reference objects and its display objects refer to. */
void HSD_JObjResolveRefs(PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint)
{
    if (GC_TAKEN(jobj == NULL) || JOBJ_NO_JOINT(joint))
        return;
    HSD_RObjResolveRefsAll(jobj->robj, joint->robjdesc);
    if (GC_FALLS_THROUGH(jobj->flags & JOBJ_INSTANCE)) {
        GC_CALL(HSD_JObjUnref)(jobj->child);
        jobj->child = GC_PTR_CAST(HSD_JObj, JOBJ_FIND_BY_ID(joint->child.id));
        if (GC_FALLS_THROUGH(jobj->child == NULL))
            JOBJ_ASSERT_FAILED(1119, GC_TEXT(jobj_jobj_child, "jobj->child"));
        JOBJ_ADD_REFERENCE(jobj->child);
    }
    if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)))
        HSD_DObjResolveRefsAll(jobj->u.dobj, joint->u.dobjdesc);
}

/* HSD_JObjResolveRefs on a joint, on its siblings and on those under them (not those of an instance), each with its
 * description. */
void HSD_JObjResolveRefsAll(PTR(HSD_JObj) jobj, PTR(HSD_Joint) joint)
{
    for (; GC_FALLS_THROUGH(jobj != NULL) && GC_TAKEN(joint != NULL); jobj = jobj->next, joint = joint->next) {
        JOBJ_RESOLVE_REFS(jobj, joint);
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE)))
            JOBJ_RESOLVE_CHILD_REFS(jobj->child, joint->child.joint);
    }
}

/* Drops one reference to a joint. With none left: deleted at once if nothing refers to the joint itself, else its
 * children are released first, under an individual reference that keeps the joint until they are. */
void HSD_JObjUnref(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(HSD_ObjRefDec(GC_ADDRESS_OF(jobj->object)))) {
        if (GC_FALLS_THROUGH(HSD_ObjRefIndividualCount(GC_ADDRESS_OF(jobj->object)) < 0)) {
            HSD_ObjDelete(GC_PTR_CAST(HSD_Class, jobj));
        } else {
            HSD_ObjRefIndividualInc(GC_ADDRESS_OF(jobj->object));
            HSD_JObjGetInfo(jobj)->release_child(jobj);
            if (GC_FALLS_THROUGH(HSD_ObjRefIndividualDec(GC_ADDRESS_OF(jobj->object))))
                HSD_ObjDelete(GC_PTR_CAST(HSD_Class, jobj));
        }
    }
}

/* Drops one individual reference to a joint, deleting it when no reference of either kind is left. */
void HSD_JObjUnrefThis(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(HSD_ObjRefIndividualDec(GC_ADDRESS_OF(jobj->object))) &&
        GC_FALLS_THROUGH(HSD_ObjRefCount(GC_ADDRESS_OF(jobj->object)) < 0))
        HSD_ObjDelete(GC_PTR_CAST(HSD_Class, jobj));
}

/* Says to `jobj` and to its parents what kinds of display objects a joint now under them holds, from its `flags`; stops
 * at the first that knows it already. Only inlined in the original [hypothesis on the name]. */
static inline void HSD_JObjRaiseRootFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    u32 root_flags = (flags | (flags << JOBJ_ROOT_SHIFT)) & JOBJ_ROOT_MASK;

    for (; GC_TAKEN(jobj != NULL); jobj = jobj->parent) { /* tested at the bottom only */
        if (GC_TAKEN((root_flags & ~jobj->flags) == 0))
            break;
        jobj->flags |= root_flags;
    }
}

/* Puts `child` after the children of `jobj` (nothing if either is null). The child must have neither parent nor
 * siblings. */
void HSD_JObjAddChild(PTR(HSD_JObj) jobj, PTR(HSD_JObj) child)
{
    PTR(HSD_JObj) last;

    if (GC_TAKEN(jobj == NULL) || GC_FALLS_THROUGH(child == NULL))
        return;
    if (GC_FALLS_THROUGH(child->parent != NULL)) {
        OSReport(GC_TEXT(jobj_child_should_be_a_orphan, "child should be a orphan.\n"));
        JOBJ_ASSERT_FAILED(1353, GC_TEXT(jobj_child_parent_null, "child->parent == NULL"));
    }
    if (GC_FALLS_THROUGH(child->next != NULL)) {
        OSReport(GC_TEXT(jobj_child_should_not_have_siblings, "child should not have siblings"));
        JOBJ_ASSERT_FAILED(1354, GC_TEXT(jobj_child_next_null, "child->next == NULL"));
    }
    if (GC_FALLS_THROUGH(jobj->child == NULL)) {
        jobj->child = child;
    } else {
        if (GC_FALLS_THROUGH(jobj->flags & JOBJ_INSTANCE))
            JOBJ_ASSERT_FAILED(1360, GC_TEXT(jobj_jobj_flags_jobj_instance, "!(jobj->flags & JOBJ_INSTANCE)"));
        last = jobj->child;
        while (GC_TAKEN(last->next != NULL)) { /* tested at the bottom only */
            if (GC_FALLS_THROUGH(last == child))
                JOBJ_ASSERT_FAILED(1363, GC_TEXT(jobj_last_child, "last != child"));
            last = last->next;
        }
        last->next = child;
    }
    child->parent = jobj;
    HSD_JObjRaiseRootFlags(jobj, child->flags);
}

/* The joint's display objects, null if there is no joint or if it holds particles or a spline. */
PTR(HSD_DObj) HSD_JObjGetDObj(PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(jobj == NULL) || GC_FALLS_THROUGH(!JOBJ_HOLDS_DOBJ(jobj)))
        return NULL;
    return jobj->u.dobj;
}

/* The joint's flags, 0 if there is no joint. */
u32 HSD_JObjGetFlags(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL))
        return jobj->flags;
    return 0;
}

/* Sets `flags` in the joint's flags. The matrices are marked when JOBJ_CLASSICAL_SCALING differs between the two words,
 * whether `flags` holds it or not (as in the original). */
void HSD_JObjSetFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        if (GC_FALLS_THROUGH((jobj->flags ^ flags) & JOBJ_CLASSICAL_SCALING))
            HSD_JObjSetMtxDirty(jobj);
        jobj->flags |= flags;
    }
}

/* HSD_JObjSetFlags on a joint and on those under it (not those of an instance: they belong to the joint it repeats). */
void HSD_JObjSetFlagsAll(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        JOBJ_SET_FLAGS(jobj, flags);
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE))) {
            PTR(HSD_JObj) child;

            for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) /* tested at the bottom only */
                JOBJ_SET_CHILD_FLAGS(child, flags);
        }
    }
}

/* Clears `flags` in the joint's flags. The matrices are marked by the same comparison as in HSD_JObjSetFlags. */
void HSD_JObjClearFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        if (GC_FALLS_THROUGH((jobj->flags ^ flags) & JOBJ_CLASSICAL_SCALING))
            HSD_JObjSetMtxDirty(jobj);
        jobj->flags &= ~flags;
    }
}

/* HSD_JObjClearFlags on a joint and on those under it (not those of an instance). */
void HSD_JObjClearFlagsAll(PTR(HSD_JObj) jobj, u32 flags)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        JOBJ_CLEAR_FLAGS(jobj, flags);
        if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE))) {
            PTR(HSD_JObj) child;

            for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) /* tested at the bottom only */
                JOBJ_CLEAR_CHILD_FLAGS(child, flags);
        }
    }
}

/* Replaces the flags of `mask` in the joint's flags by those of `flags`. The matrices are marked by the same comparison
 * as in HSD_JObjSetFlags. */
void HSD_JObjModifyFlags(PTR(HSD_JObj) jobj, u32 flags, u32 mask)
{
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        flags &= mask;
        if (GC_FALLS_THROUGH((jobj->flags ^ flags) & JOBJ_CLASSICAL_SCALING))
            HSD_JObjSetMtxDirty(jobj);
        jobj->flags = flags | (jobj->flags & ~mask);
    }
}

/* A new joint of the default class (the joint class if none is set). */
PTR(HSD_JObj) HSD_JObjAlloc(void)
{
    PTR(HSD_JObj) jobj = GC_PTR_CAST(
        HSD_JObj,
        hsdNew(GC_FALLS_THROUGH(default_jobj_class != NULL) ? default_jobj_class : GC_ADDRESS_OF(hsdJObj.parent)));

    if (GC_FALLS_THROUGH(jobj == NULL))
        JOBJ_ASSERT_FAILED(2006, GC_TEXT(jobj_jobj, "jobj"));
    return jobj;
}

/* Makes `jobj` the current joint (null: none), taking a reference to it and dropping the previous one's. */
void HSD_JObjSetCurrent(PTR(HSD_JObj) jobj)
{
    HSD_ObjRefInc(GC_PTR_CAST(HSD_Obj, jobj));
    HSD_JObjUnref(current_jobj);
    current_jobj = jobj;
}

/* The current joint: the one being drawn [hypothesis on the meaning]. */
PTR(HSD_JObj) HSD_JObjGetCurrent(void)
{
    return current_jobj;
}

/* sqrt of a float, computed in line as the C library's header does (see mtx.c): three Newton steps from the CPU's
 * estimate of 1 / sqrt(x), in double precision, then x times the result rounded to single precision (through memory).
 * x itself when it is not above zero. */
static inline f32 SquareRoot(f32 x)
{
    volatile f32 root;
    f64 estimate;

    if (GC_FALLS_THROUGH(x > 0.0f)) {
        estimate = MTX_FRSQRTE(x);
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        root = GC_FRSP(GC_FMUL(x, estimate));
        return root;
    }
    return x;
}

/* Makes a vector unit, unless it is nearly null. Only inlined in the original. */
static inline void make_unit(PTR(Vec3) v)
{
    PSVECScale(v, v, SquareRoot(MTX_FDIVS(1.0f, GC_FADDS(JOBJ_FLT_EPSILON, PSVECDotProduct(v, v)))));
}

/* The column `column` of a matrix: the image of an axis, or the translation. Only inlined in the original. */
static inline void get_column(PTR(Mtx34) m, s32 column, PTR(Vec3) result)
{
    result->x = m->rows[0][column];
    result->y = m->rows[1][column];
    result->z = m->rows[2][column];
}

/* The angle whose cosine is `cosine`, 0 or pi past the ends of [-1, 1]. Only inlined in the original. */
static inline f32 angle_of_cosine(f32 cosine)
{
    if (GC_FALLS_THROUGH(cosine >= 1.0f))
        return 0.0f;
    if (GC_FALLS_THROUGH(cosine <= -1.0f))
        return JOBJ_PI;
    return GC_FRSP(acos(cosine));
}

/* The first effector among `child` and its siblings, null if none. Only inlined in the original. */
static inline PTR(HSD_JObj) find_effector(PTR(HSD_JObj) child)
{
    for (; GC_TAKEN(child != NULL); child = child->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH((child->flags & JOBJ_JOINT_TYPE_MASK) == JOBJ_EFFECTOR))
            return child;
    }
    return NULL;
}

/* The effector among `child` and its siblings (there must be one), null if it follows no other joint. Only inlined in
 * the original. */
static inline PTR(HSD_JObj) find_active_effector(PTR(HSD_JObj) child)
{
    PTR(HSD_JObj) eff = find_effector(child);

    if (GC_FALLS_THROUGH(eff == NULL))
        JOBJ_ASSERT_FAILED(2084, GC_TEXT(jobj_eff, "eff"));
    return GC_FALLS_THROUGH(HSD_RObjGetByType(eff->robj, REFTYPE_JOBJ, ROBJ_FOLLOWED_JOINT) != NULL) ? eff : NULL;
}

/* The number a reference object holds. */
#define ROBJ_NUMBER(robj) (GC_PTR_CAST(HSD_RObjNumber, robj)->number)

/* Computes the matrix of the second joint of an inverse kinematics chain, once the first joint (its parent) is placed:
 * the joint stands at the end of the parent's bone and its X axis points at the effector. Its angle from the parent's
 * direction is kept within the limits its reference objects give; its Z axis starts from the parent's. Nothing without
 * a parent, or if the effector follows no joint. */
void resolveIKJoint2(PTR(HSD_JObj) jobj)
{
    GC_GUEST_LOCAL(Mtx34, rotation);
    Vec3 scale = ik_default_scale;
    GC_GUEST_LOCAL(Vec3, position);
    GC_GUEST_LOCAL(Vec3, parent_position);
    GC_GUEST_LOCAL(Vec3, x_axis);
    GC_GUEST_LOCAL(Vec3, y_axis);
    GC_GUEST_LOCAL(Vec3, z_axis);
    f32 parent_scale_x = 1.0f;
    PTR(HSD_JObj) eff;
    PTR(HSD_RObj) hint;
    PTR(HSD_RObj) min_angle;
    PTR(HSD_RObj) max_angle;

    eff = find_active_effector(jobj->child);
    if (GC_TAKEN(eff == NULL) || GC_FALLS_THROUGH(jobj->parent == NULL))
        return;
    if (GC_FALLS_THROUGH(jobj->scl != NULL))
        scale = *jobj->scl;

    /* The joint's position: the end of the parent's bone, along the parent's X axis. */
    get_column(GC_ADDRESS_OF(jobj->parent->mtx), 3, GC_ADDRESS_OF(parent_position));
    get_column(GC_ADDRESS_OF(jobj->parent->mtx), 0, GC_ADDRESS_OF(x_axis));
    make_unit(GC_ADDRESS_OF(x_axis));
    if (GC_FALLS_THROUGH(jobj->parent->scl != NULL))
        parent_scale_x = jobj->parent->scl->x;
    hint = HSD_RObjGetByType(jobj->parent->robj, REFTYPE_IKHINT, 0);
    if (GC_FALLS_THROUGH(hint == NULL))
        JOBJ_ASSERT_FAILED(2300, GC_TEXT(jobj_robj, "robj"));
    PSVECScale(GC_ADDRESS_OF(x_axis), GC_ADDRESS_OF(x_axis), GC_FMULS(ROBJ_NUMBER(hint), parent_scale_x));
    PSVECAdd(GC_ADDRESS_OF(parent_position), GC_ADDRESS_OF(x_axis), GC_ADDRESS_OF(position));

    /* Its X axis: toward the effector. */
    PSVECSubtract(GC_ADDRESS_OF(eff->translate), GC_ADDRESS_OF(position), GC_ADDRESS_OF(x_axis));
    make_unit(GC_ADDRESS_OF(x_axis));

    min_angle = HSD_RObjGetByType(jobj->robj, REFTYPE_LIMIT, ROBJ_LIMIT_MIN_ANGLE);
    max_angle = HSD_RObjGetByType(jobj->robj, REFTYPE_LIMIT, ROBJ_LIMIT_MAX_ANGLE);
    if (GC_TAKEN(min_angle != NULL) || GC_FALLS_THROUGH(max_angle != NULL)) {
        GC_GUEST_LOCAL(Vec3, parent_x_axis);
        GC_GUEST_LOCAL(Vec3, parent_z_axis);
        s32 past_limit = 0;
        s32 positive_bend;
        f32 bend;
        f32 angle;

        hint = HSD_RObjGetByType(jobj->robj, REFTYPE_IKHINT, 0);
        if (GC_FALLS_THROUGH(hint == NULL))
            JOBJ_ASSERT_FAILED(2334, GC_TEXT(jobj_robj, "robj"));
        positive_bend = (hint->flags & ROBJ_IKHINT_POSITIVE_BEND) != 0;
        get_column(GC_ADDRESS_OF(jobj->parent->mtx), 0, GC_ADDRESS_OF(parent_x_axis));
        PSVECNormalize(GC_ADDRESS_OF(parent_x_axis), GC_ADDRESS_OF(parent_x_axis));
        bend = angle_of_cosine(PSVECDotProduct(GC_ADDRESS_OF(parent_x_axis), GC_ADDRESS_OF(x_axis)));
        angle = bend;
        if (GC_FALLS_THROUGH(!positive_bend))
            angle = -bend;
        if (GC_FALLS_THROUGH(min_angle != NULL) && GC_FALLS_THROUGH(angle < ROBJ_NUMBER(min_angle))) {
            angle = ROBJ_NUMBER(min_angle);
            past_limit = 1;
        } else if (GC_FALLS_THROUGH(max_angle != NULL) && GC_FALLS_THROUGH(ROBJ_NUMBER(max_angle) < angle)) {
            angle = ROBJ_NUMBER(max_angle);
            past_limit = 1;
        }
        if (GC_FALLS_THROUGH(past_limit)) {
            get_column(GC_ADDRESS_OF(jobj->parent->mtx), 2, GC_ADDRESS_OF(parent_z_axis));
            PSMTXRotAxisRad(GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(parent_z_axis), angle);
            PSMTXMultVec(GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(parent_x_axis), GC_ADDRESS_OF(x_axis));
        }
    }

    /* The other two axes, perpendicular to it. */
    get_column(GC_ADDRESS_OF(jobj->parent->mtx), 2, GC_ADDRESS_OF(z_axis));
    PSVECCrossProduct(GC_ADDRESS_OF(z_axis), GC_ADDRESS_OF(x_axis), GC_ADDRESS_OF(y_axis));
    make_unit(GC_ADDRESS_OF(y_axis));
    PSVECCrossProduct(GC_ADDRESS_OF(x_axis), GC_ADDRESS_OF(y_axis), GC_ADDRESS_OF(z_axis));

    jobj->mtx.rows[0][0] = GC_FMULS(x_axis.x, scale.x);
    jobj->mtx.rows[1][0] = GC_FMULS(x_axis.y, scale.x);
    jobj->mtx.rows[2][0] = GC_FMULS(x_axis.z, scale.x);
    jobj->mtx.rows[0][1] = GC_FMULS(y_axis.x, scale.y);
    jobj->mtx.rows[1][1] = GC_FMULS(y_axis.y, scale.y);
    jobj->mtx.rows[2][1] = GC_FMULS(y_axis.z, scale.y);
    jobj->mtx.rows[0][2] = GC_FMULS(z_axis.x, scale.z);
    jobj->mtx.rows[1][2] = GC_FMULS(z_axis.y, scale.z);
    jobj->mtx.rows[2][2] = GC_FMULS(z_axis.z, scale.z);
    jobj->mtx.rows[0][3] = position.x;
    jobj->mtx.rows[1][3] = position.y;
    jobj->mtx.rows[2][3] = position.z;
}

/* Marks the joint's matrix, then those of the joints under it (not those of an instance: they belong to the joint it
 * repeats). A child whose matrix does not depend on its parent's, or is marked already, stops the descent. */
void HSD_JObjSetMtxDirtySub(PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) child;

    jobj->flags |= JOBJ_MTX_DIRTY;
    if (GC_TAKEN(jobj->flags & JOBJ_INSTANCE))
        return;
    for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(!(child->flags & JOBJ_MTX_INDEP_PARENT)) &&
            GC_FALLS_THROUGH(!JOBJ_CHILD_MTX_IS_DIRTY(child)))
            JOBJ_SET_CHILD_MTX_DIRTY(child);
    }
}

/* Sets the function called to delete the particles of a joint [hypothesis on the role, from the name]. */
void HSD_JObjSetDPtclCallback(PTR(void) callback)
{
    dptcl_callback = callback;
}

/* Sets the function a joint's animation calls to play a sound [hypothesis on the role]. */
void HSD_JObjSetJSoundCallback(PTR(void) callback)
{
    jsound_callback = callback;
}

/* Sets the function that gives the particles of a joint their target [hypothesis on the role, from the name]. */
void HSD_JObjSetPtclTargetCallback(PTR(void) callback)
{
    ptcl_target_callback = callback;
}

/* Sets up a new joint (the joint class's `init`): the parent class's part, then its matrix marked and a scale of 1.
 * Negative when the parent class fails. */
s32 JObjInit(PTR(HSD_Class) object)
{
    PTR(HSD_JObj) jobj = GC_PTR_CAST(HSD_JObj, object);
    s32 result = hsdJObj.parent.head.parent->init(object);

    if (GC_FALLS_THROUGH(result >= 0)) {
        jobj->flags = JOBJ_MTX_DIRTY;
        jobj->scale.x = 1.0f;
        jobj->scale.y = 1.0f;
        jobj->scale.z = 1.0f;
        result = 0;
    }
    return result;
}

/* The sibling just before `jobj` under the same parent; null for the first child, or without a joint or a parent. Only
 * inlined in the original [hypothesis on the names of the four functions that follow]. */
static inline PTR(HSD_JObj) find_previous(PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) prev;

    if (GC_TAKEN(jobj == NULL) || GC_FALLS_THROUGH(jobj->parent == NULL))
        return NULL;
    if (GC_FALLS_THROUGH(jobj == jobj->parent->child))
        return NULL;
    for (prev = jobj->parent->child; GC_TAKEN(prev != NULL); prev = prev->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(prev->next == jobj))
            return prev;
    }
    HSD_Panic(GC_TEXT(jobj_file_jobj_c, "jobj.c"), 1519,
              GC_TEXT(jobj_can_not_find_specified_jobj_maybe,
                      "can not find specified jobj. maybe jobj tree is broken.\n"));
    return NULL;
}

/* Drops the reference that the tree holds to `jobj` and to each of the siblings after it, taken out of the tree. */
static inline void unref_siblings(PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) prev;
    PTR(HSD_JObj) next;

    if (GC_TAKEN(jobj == NULL))
        return;
    if (GC_FALLS_THROUGH(jobj->parent != NULL)) {
        prev = find_previous(jobj);
        if (GC_FALLS_THROUGH(prev != NULL))
            prev->next = NULL;
        else
            jobj->parent->child = NULL;
    }
    for (; GC_TAKEN(jobj != NULL); jobj = next) { /* tested at the bottom only */
        next = jobj->next;
        jobj->parent = NULL;
        jobj->next = NULL;
        HSD_JObjUnref(jobj);
    }
}

/* Takes from `jobj` the kinds of display objects (JOBJ_ROOT_MASK) that none of its children holds any more, then does
 * the same on its next sibling, and so on, until one loses nothing. HSD_JObjRaiseRootFlags goes up to the parents; this
 * one goes along the siblings, as in the original. */
static inline void lower_root_flags(PTR(HSD_JObj) jobj)
{
    for (; GC_TAKEN(jobj != NULL); jobj = jobj->next) { /* tested at the bottom only */
        u32 kept = ~JOBJ_ROOT_MASK;
        PTR(HSD_JObj) child;

        for (child = jobj->child; GC_TAKEN(child != NULL); child = child->next) /* tested at the bottom only */
            kept |= (child->flags | (child->flags << JOBJ_ROOT_SHIFT)) & JOBJ_ROOT_MASK;
        if (GC_TAKEN((jobj->flags & ~kept) == 0))
            break;
        jobj->flags &= kept;
    }
}

/* Takes a joint out of its parent's children: it is left without parent or siblings. */
static inline void leave_parent(PTR(HSD_JObj) jobj)
{
    PTR(HSD_JObj) next;
    PTR(HSD_JObj) prev;

    if (GC_TAKEN(jobj == NULL))
        return;
    next = jobj->next;
    if (GC_FALLS_THROUGH(jobj->parent != NULL)) {
        if (GC_FALLS_THROUGH(jobj->parent->child == jobj)) {
            jobj->parent->child = next;
        } else {
            prev = find_previous(jobj);
            if (GC_FALLS_THROUGH(prev == NULL))
                JOBJ_ASSERT_FAILED(1394, GC_TEXT(jobj_prev, "prev"));
            prev->next = next;
        }
        lower_root_flags(jobj->parent);
        jobj->parent = NULL;
    }
    jobj->next = NULL;
}

/* Releases what is under a joint and what it holds (the joint class's `release_child`): its children (an instance only
 * drops its reference to the joint it repeats), its place in the tree, its display objects, its reference objects and
 * its animation. */
void JObjReleaseChild(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj->child != NULL)) {
        if (GC_FALLS_THROUGH(jobj->flags & JOBJ_INSTANCE)) {
            HSD_JObjUnref(jobj->child);
        } else {
            jobj->child->parent = NULL;
            unref_siblings(jobj->child);
        }
        jobj->child = NULL;
    }
    if (GC_FALLS_THROUGH(jobj->parent != NULL))
        leave_parent(jobj);
    if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)) && GC_FALLS_THROUGH(jobj->u.dobj != NULL)) {
        HSD_DObjRemoveAll(jobj->u.dobj);
        jobj->u.dobj = NULL;
    }
    if (GC_FALLS_THROUGH(jobj->robj != NULL)) {
        HSD_RObjRemoveAll(jobj->robj);
        jobj->robj = NULL;
    }
    if (GC_FALLS_THROUGH(jobj->aobj != NULL)) {
        HSD_AObjRemove(jobj->aobj);
        jobj->aobj = NULL;
    }
}

/* Releases what a joint holds (the joint class's `release`): what is under it, its place in the table of identifiers if
 * it is the object registered there, its accumulated scale and its envelope matrix, then the parent class's part. */
void JObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_JObj) jobj = GC_PTR_CAST(HSD_JObj, object);

    HSD_JObjGetInfo(jobj)->release_child(jobj);
    if (GC_FALLS_THROUGH(GC_PTR_CAST(HSD_JObj, HSD_IDGetDataFromTable(NULL, jobj->id, NULL)) == jobj))
        HSD_IDRemoveByIDFromTable(NULL, jobj->id);
    if (GC_FALLS_THROUGH(jobj->scl != NULL))
        HSD_VecFree(jobj->scl);
    if (GC_FALLS_THROUGH(jobj->envelopemtx != NULL))
        HSD_MtxFree(jobj->envelopemtx);
    hsdJObj.parent.head.parent->release(object);
}

/* Sets up the joint class: a child of the class of reference-counted objects, and its functions. */
void JObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdJObj.parent), GC_ADDRESS_OF(hsdObj),
                     GC_TEXT(jobj_library_name, "sysdolphin_base_library"), GC_TEXT(jobj_class_name, "hsd_jobj"),
                     sizeof(HSD_JObjInfo), sizeof(HSD_JObj));
    hsdJObj.parent.init = GC_GUEST_FUNCTION(jobj_init_function, JObjInit);
    hsdJObj.parent.release = GC_GUEST_FUNCTION(jobj_release_function, JObjRelease);
    hsdJObj.parent.amnesia = GC_GUEST_FUNCTION(jobj_amnesia_function, JObjAmnesia);
    hsdJObj.load = GC_GUEST_FUNCTION(jobj_load_function, JObjLoad);
    hsdJObj.make_pmtx = GC_GUEST_FUNCTION(hsd_jobj_make_position_mtx_function, HSD_JObjMakePositionMtx);
    hsdJObj.disp = GC_GUEST_FUNCTION(hsd_jobj_disp_sub_function, HSD_JObjDispSub);
    hsdJObj.make_mtx = GC_GUEST_FUNCTION(hsd_jobj_make_matrix_function, HSD_JObjMakeMatrix);
    hsdJObj.release_child = GC_GUEST_FUNCTION(jobj_release_child_function, JObjReleaseChild);
    hsdJObj.update = GC_GUEST_FUNCTION(jobj_update_func_function, JObjUpdateFunc);
}
