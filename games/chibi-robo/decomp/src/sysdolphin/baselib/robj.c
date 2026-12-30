/* HSD reference objects (sysdolphin/baselib/robj.c), in part: the constraints and references attached to joints and
 * world positions. The pools of the unit, a new object, the lookup by type, the animation of a list of reference
 * objects, its loading from the game's files and its removal.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * robj_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols (CC0
 * 1.0) and, for HSD_RObjGetByType, cbr_decomp's robj.c (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules), also the source of the
 * names HSD_RObjFree, expLoadDesc and bcexpLoadDesc; the others are named by effect; all of them are [hypothesis]
 * (order and size of the functions, and what they do). The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). The assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "lobj.h"
#include "robj.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pools of reference objects and of their values. */
extern HSD_ObjAllocData robj_alloc_data;
extern HSD_ObjAllocData rvalue_alloc_data;

/* Applies an animated value to a reference object (this unit, not decompiled yet). */
void RObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);

/* The rest of the unit, not decompiled yet: the pool, the values and the expressions of reference objects. */
void HSD_RObjFree(HSD_RObj* robj);
void HSD_RvalueRemoveAll(HSD_Rvalue* values);
void HSD_RvalueResolveRefsAll(HSD_Rvalue* values, HSD_RvalueDesc* descs);
void expLoadDesc(HSD_RObjExpression* expression, HSD_RObjExpressionDesc* desc);
void bcexpLoadDesc(HSD_RObjExpression* expression, HSD_RObjExpressionDesc* desc);

/* Functions of other units and libraries this unit calls. */
void HSD_JObjUnrefThis(HSD_JObj* jobj);
void* HSD_IDGetDataFromTable(void* table, u32 id, s32* success);
void HSD_Panic(const char* file, s32 line, const char* message);
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);

/* HSD_RObjLoadDesc on the next description. The original inlines three levels of the recursion: the copy at depth 3
 * makes the call. A plain call here; the clang companion follows the depth. */
#define ROBJ_LOAD_NEXT(desc) HSD_RObjLoadDesc(desc)
#endif

#define ROBJ_DEGREE 0.017453292f /* in radians */

/* Sets up the pools of reference objects and of their values. */
void HSD_RObjInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(robj_alloc_data), sizeof(HSD_RObj), 4);
    HSD_ObjAllocInit(GC_ADDRESS_OF(rvalue_alloc_data), sizeof(HSD_Rvalue), 4);
}

/* The first reference object of the list that starts at `robj` whose type is `type` (in its place in the flags) and,
 * unless `subtype` is 0, whose subtype is `subtype`; objects without a type are skipped. Null if none. */
PTR(HSD_RObj) HSD_RObjGetByType(PTR(HSD_RObj) robj, u32 type, u32 subtype)
{
    if (GC_FALLS_THROUGH(robj == NULL))
        return NULL;
    for (; GC_TAKEN(robj != NULL); robj = robj->next) { /* tested at the bottom only */
        u32 flags = robj->flags;

        if (GC_TAKEN(!ROBJ_HAS_TYPE(flags)) || GC_TAKEN((flags & ROBJ_TYPE_MASK) != type))
            continue;
        if (GC_TAKEN(subtype == 0) || GC_FALLS_THROUGH(subtype == (flags & ROBJ_SUBTYPE_MASK)))
            return robj;
    }
    return NULL;
}

/* Plays one frame of the animation of a reference object. Only inlined in the original. */
static inline void HSD_RObjAnim(PTR(HSD_RObj) robj)
{
    if (GC_TAKEN(robj == NULL))
        return;
    HSD_AObjInterpretAnim(robj->aobj, robj, GC_GUEST_FUNCTION(robj_update_func_function, RObjUpdateFunc));
}

/* HSD_RObjAnim on each reference object of the list. */
void HSD_RObjAnimAll(PTR(HSD_RObj) robj)
{
    PTR(HSD_RObj) rp;

    if (GC_TAKEN(robj == NULL))
        return;
    for (rp = robj; GC_TAKEN(rp != NULL); rp = rp->next) /* tested at the bottom only */
        HSD_RObjAnim(rp);
}

/* Removes the animation of a reference object if the flags name it. Only inlined in the original. */
static inline void HSD_RObjRemoveAnimByFlags(PTR(HSD_RObj) robj, u32 flags)
{
    if (GC_TAKEN(robj == NULL))
        return;
    if (GC_FALLS_THROUGH(robj->aobj != NULL) && GC_FALLS_THROUGH((flags & ROBJ_ANIM) != 0)) {
        HSD_AObjRemove(robj->aobj);
        robj->aobj = NULL;
    }
}

/* HSD_RObjRemoveAnimByFlags on each reference object of the list. */
void HSD_RObjRemoveAnimAllByFlags(PTR(HSD_RObj) robj, u32 flags)
{
    if (GC_FALLS_THROUGH(robj == NULL))
        return;
    for (; GC_TAKEN(robj != NULL); robj = robj->next) /* tested at the bottom only */
        HSD_RObjRemoveAnimByFlags(robj, flags);
}

/* Starts the animation of a reference object at `frame` if the flags name it. Only inlined in the original. */
static inline void HSD_RObjReqAnimByFlags(PTR(HSD_RObj) robj, f32 frame, u32 flags)
{
    if (GC_TAKEN(robj == NULL))
        return;
    if (GC_FALLS_THROUGH(robj->aobj != NULL) && GC_FALLS_THROUGH((flags & ROBJ_ANIM) != 0))
        HSD_AObjReqAnim(robj->aobj, frame);
}

/* HSD_RObjReqAnimByFlags on each reference object of the list. */
void HSD_RObjReqAnimAllByFlags(PTR(HSD_RObj) robj, f32 frame, u32 flags)
{
    if (GC_FALLS_THROUGH(robj == NULL))
        return;
    for (; GC_TAKEN(robj != NULL); robj = robj->next) /* tested at the bottom only */
        HSD_RObjReqAnimByFlags(robj, frame, flags);
}

/* One more individual reference to an object: it keeps the object itself, not what depends on it (object.h's inline
 * function; see jobj.c). */
static inline void HSD_ObjRefIndividualInc(PTR(HSD_Obj) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->ref_count_individual++;
        if (GC_FALLS_THROUGH(object->ref_count_individual == 0))
            __assert(GC_TEXT(robj_file_object_h, "object.h"), 158,
                     GC_TEXT(robj_hsd_obj_o_ref_count_individual_0, "HSD_OBJ(o)->ref_count_individual != 0"));
    }
}

/* Makes a loaded reference object refer to the joints its description names by their identifiers: its own, or those its
 * expression reads. Only inlined in the original. */
static inline void HSD_RObjResolveRefs(PTR(HSD_RObj) robj, PTR(HSD_RObjDesc) desc)
{
    if (GC_TAKEN(robj == NULL) || GC_TAKEN(desc == NULL))
        return;
    switch (GC_PATH_SWITCH(robj->flags & ROBJ_TYPE_MASK, reference_type_path)) {
    case ROBJ_TYPE_JOBJ:
        HSD_JObjUnrefThis(robj->u.jobj);
        robj->u.jobj = GC_PTR_CAST(HSD_JObj, HSD_IDGetDataFromTable(NULL, desc->u.jobj_id, NULL));
        if (GC_FALLS_THROUGH(robj->u.jobj == NULL))
            __assert(GC_TEXT(robj_file_robj_c, "robj.c"), 816, GC_TEXT(robj_robj_u_jobj, "robj->u.jobj"));
        HSD_ObjRefIndividualInc(GC_PTR_CAST(HSD_Obj, robj->u.jobj));
        break;
    case ROBJ_TYPE_EXPRESSION:
        HSD_RvalueResolveRefsAll(robj->u.expression.values, desc->u.expression->values);
        break;
    }
}

/* HSD_RObjResolveRefs on each reference object of the list, with its description. NonMatching (CodeWarrior): only the
 * distances of the texts differ, the original's texts of functions not written yet come before them. */
void HSD_RObjResolveRefsAll(PTR(HSD_RObj) robj, PTR(HSD_RObjDesc) desc)
{
    for (; GC_FALLS_THROUGH(robj != NULL) && GC_TAKEN(desc != NULL); robj = robj->next, desc = desc->next)
        HSD_RObjResolveRefs(robj, desc);
}

/* A new list of reference objects from the list of their descriptions, null without one. The limits of angles are in
 * degrees in the descriptions. */
PTR(HSD_RObj) HSD_RObjLoadDesc(PTR(HSD_RObjDesc) desc)
{
    if (GC_FALLS_THROUGH(desc != NULL)) {
        PTR(HSD_RObj) robj = GC_CALL(HSD_RObjAlloc)();

        robj->next = ROBJ_LOAD_NEXT(desc->next);
        robj->flags = desc->flags;
        switch (GC_PATH_SWITCH(robj->flags & ROBJ_TYPE_MASK, load_type_path)) {
        case ROBJ_TYPE_LIMIT:
            switch (GC_PATH_SWITCH(robj->flags & ROBJ_SUBTYPE_MASK, limit_subtype_path)) {
            case ROBJ_LIMIT_FIRST_ANGLE:
            case 2:
            case 3:
            case 4:
            case 5:
            case ROBJ_LIMIT_LAST_ANGLE:
                robj->u.limit = GC_FMULS(ROBJ_DEGREE, desc->u.limit);
                break;
            default:
                robj->u.limit = desc->u.limit;
                break;
            }
            break;
        case ROBJ_TYPE_EXPRESSION:
            expLoadDesc(GC_ADDRESS_OF(robj->u.expression), desc->u.expression);
            break;
        case ROBJ_TYPE_JOBJ: /* found later: HSD_RObjResolveRefsAll */
            break;
        case ROBJ_TYPE_CONVERTED_EXPRESSION:
            bcexpLoadDesc(GC_ADDRESS_OF(robj->u.expression), desc->u.expression);
            robj->flags &= ~ROBJ_TYPE_MASK;
            break;
        case ROBJ_TYPE_IKHINT:
            robj->u.ik_hint.bone_length = desc->u.ik_hint->bone_length;
            robj->u.ik_hint.second_number = desc->u.ik_hint->second_number;
            break;
        default:
            HSD_Panic(GC_TEXT(robj_file_robj_c, "robj.c"), 893,
                      GC_TEXT(robj_unexpected_type_of_robj, "unexpected type of robj.\n"));
            break;
        }
        return robj;
    }
    return NULL;
}

/* Gives up what a reference object refers to, and its animation, then the object itself. Only inlined in the
 * original. */
static inline void HSD_RObjRemove(PTR(HSD_RObj) robj)
{
    if (GC_TAKEN(robj == NULL))
        return;
    switch (GC_PATH_SWITCH(robj->flags & ROBJ_TYPE_MASK, reference_type_path)) {
    case ROBJ_TYPE_JOBJ:
        HSD_JObjUnrefThis(robj->u.jobj);
        break;
    case ROBJ_TYPE_EXPRESSION:
        HSD_RvalueRemoveAll(robj->u.expression.values);
        break;
    }
    HSD_AObjRemove(robj->aobj);
    HSD_RObjFree(robj);
}

/* HSD_RObjRemove on each reference object of the list. */
void HSD_RObjRemoveAll(PTR(HSD_RObj) robj)
{
    while (GC_TAKEN(robj != NULL)) { /* tested at the bottom only */
        PTR(HSD_RObj) next = robj->next;

        HSD_RObjRemove(robj);
        robj = next;
    }
}

/* A new reference object from the pool, its fields zero. */
PTR(HSD_RObj) HSD_RObjAlloc(void)
{
    PTR(HSD_RObj) robj = GC_PTR_CAST(HSD_RObj, HSD_ObjAlloc(GC_ADDRESS_OF(robj_alloc_data)));

    if (GC_FALLS_THROUGH(robj == NULL))
        __assert(GC_TEXT(robj_file_robj_c, "robj.c"), 965, GC_TEXT(robj_new, "new"));
    memset(robj, 0, sizeof(HSD_RObj));
    return robj;
}
