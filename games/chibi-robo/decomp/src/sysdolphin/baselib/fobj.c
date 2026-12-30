/* HSD animation curves (sysdolphin/baselib/fobj.c): the pool of curves, the curves made from a model's
 * file, and the start of their reading.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * fobj_exports.cpp, which binds the data and the call below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the symbol supplement of this
 * project (cbr_decomp, https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main, CC0 1.0; TeamOrre/xd-decomp's
 * symbols, CC0 1.0; doldecomp/melee's sysdolphin, names only, project rules) [hypothesis]. The code was written from
 * the disassembly of both versions (identical in US and PAL, the addresses aside). The assertion line is the
 * original's, read in its code. */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "fobj.h"

#if GC_ORIGINAL_COMPILER
/* The pool of curves (zero-initialised data of the unit), and the functions of the pools (objalloc.c) and of the C
 * library. */
extern HSD_ObjAllocData fobj_alloc_data;
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);

/* HSD_FObjLoadDesc on the next curve. The original inlines four levels of the recursion; the clang companion
 * (fobj_exports.cpp) follows the depth to mark the original's branches and make its calls. */
#define FOBJ_LOAD_NEXT(desc) HSD_FObjLoadDesc(desc)
#endif

/* Sets up the pool of curves. */
void HSD_FObjInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(fobj_alloc_data), sizeof(HSD_FObj), 4);
}

/* Removes a curve (nothing if the pointer is null). */
void HSD_FObjRemove(PTR(HSD_FObj) fobj)
{
    if (GC_FALLS_THROUGH(fobj != NULL))
        GC_CALL(HSD_FObjFree)(fobj);
}

/* Gives a curve back to the pool of curves. */
void HSD_FObjFree(PTR(HSD_FObj) fobj)
{
    HSD_ObjFree(GC_ADDRESS_OF(fobj_alloc_data), fobj);
}

/* Sets the state of a curve's reading. Only inlined in the original [hypothesis on the name]. */
static inline void set_state(PTR(HSD_FObj) fobj, u32 state)
{
    if (GC_FALLS_THROUGH(fobj != NULL))
        fobj->flags = state | (fobj->flags & FOBJ_FLAGS_MASK);
}

/* Starts the reading of a curve again, from `frame`. Only inlined in the original. */
static inline void HSD_FObjReqAnim(PTR(HSD_FObj) fobj, f32 frame)
{
    if (GC_FALLS_THROUGH(fobj != NULL)) {
        fobj->ad = fobj->ad_head;
        fobj->time = GC_FADDS((f32)fobj->startframe, frame);
        fobj->op = 0;
        fobj->op_intrp = 0;
        fobj->flags &= ~FOBJ_LOADED;
        fobj->key_count = 0;
        fobj->key_length = 0;
        fobj->key_values[0] = 0.0f;
        fobj->key_values[1] = 0.0f;
        fobj->key_values[2] = 0.0f;
        fobj->key_values[3] = 0.0f;
        set_state(fobj, FOBJ_STATE_START);
    }
}

/* HSD_FObjReqAnim on each curve of the list. */
void HSD_FObjReqAnimAll(PTR(HSD_FObj) fobj, f32 frame)
{
    if (GC_FALLS_THROUGH(fobj != NULL)) {
        for (; GC_TAKEN(fobj != NULL); fobj = fobj->next) /* tested at the bottom only */
            HSD_FObjReqAnim(fobj, frame);
    }
}

/* The curves a model's file describes, from `desc` to the end of its list; null if there is none. */
PTR(HSD_FObj) HSD_FObjLoadDesc(PTR(HSD_FObjDesc) desc)
{
    if (GC_FALLS_THROUGH(desc != NULL)) {
        PTR(HSD_FObj) fobj = GC_CALL(HSD_FObjAlloc)();

        fobj->next = FOBJ_LOAD_NEXT(desc->next);
        fobj->startframe = (s16)GC_FCTIWZ(desc->startframe);
        fobj->obj_type = desc->type;
        fobj->frac_value = desc->frac_value;
        fobj->frac_slope = desc->frac_slope;
        fobj->ad_head = desc->ad;
        fobj->length = desc->length;
        fobj->flags = 0;
        return fobj;
    }
    return NULL;
}

/* A new curve from the pool, its fields zero. */
PTR(HSD_FObj) HSD_FObjAlloc(void)
{
    PTR(HSD_FObj) fobj = GC_PTR_CAST(HSD_FObj, HSD_ObjAlloc(GC_ADDRESS_OF(fobj_alloc_data)));

    if (GC_FALLS_THROUGH(fobj == NULL))
        __assert(GC_TEXT(fobj_file_fobj_c, "fobj.c"), 755, GC_TEXT(fobj_new, "new"));
    memset(fobj, 0, sizeof(HSD_FObj));
    return fobj;
}
