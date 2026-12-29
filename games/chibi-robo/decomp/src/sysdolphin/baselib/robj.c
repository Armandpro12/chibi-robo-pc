/* HSD reference objects (sysdolphin/baselib/robj.c), in part: the constraints and references attached to joints and
 * world positions. The pools of the unit, a new object, the lookup by type, and the animation of a list of reference
 * objects.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * robj_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols (CC0
 * 1.0) and, for HSD_RObjGetByType, cbr_decomp's robj.c (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules); all of them are
 * [hypothesis] (order and size of the functions, and what they do). The code was written from the disassembly of both
 * versions (identical in US and PAL, the addresses aside). The assertion line is the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "robj.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pools of reference objects and of their values. */
extern HSD_ObjAllocData robj_alloc_data;
extern HSD_ObjAllocData rvalue_alloc_data;

/* Applies an animated value to a reference object (this unit, not decompiled yet). */
void RObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);

/* Functions of other units and libraries this unit calls. */
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
#endif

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

/* A new reference object from the pool, its fields zero. */
PTR(HSD_RObj) HSD_RObjAlloc(void)
{
    PTR(HSD_RObj) robj = GC_PTR_CAST(HSD_RObj, HSD_ObjAlloc(GC_ADDRESS_OF(robj_alloc_data)));

    if (GC_FALLS_THROUGH(robj == NULL))
        __assert(GC_TEXT(robj_file_robj_c, "robj.c"), 965, GC_TEXT(robj_new, "new"));
    memset(robj, 0, sizeof(HSD_RObj));
    return robj;
}
