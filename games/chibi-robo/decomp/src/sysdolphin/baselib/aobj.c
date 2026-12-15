/* HSD animation objects (sysdolphin/baselib/aobj.c): an animation's playing state (current, rewind and end frames,
 * rate, looping), its step, its loading from the game's files, the counts that decide when the end-of-animation
 * callbacks run, and HSD_ForeachAnim, which calls a function on every animation of an object tree (joints, display
 * objects, materials, textures, polygons, cameras, lights, world positions, constraints, fog).
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * aobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's data are never
 * defined here: declared extern, they are the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. The structure follows cbr_decomp's aobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0: the static helpers
 * that the original compiler inlines into the five ForeachAnim functions, and the assertion and panic lines, which are
 * the original's: read in its code); names also from doldecomp/melee's sysdolphin (names only, project rules). The code
 * was written from the disassembly of both versions (identical in US and PAL, the addresses aside). This game's
 * aobj.c differs from cbr_decomp's: fmod is the C library's (another unit), and a polygon set's animation is its own
 * field, in a list, not that of a shape animation. Functions of cbr_decomp's aobj.c that this game's linker dropped
 * (never called) are not written here; HSD_AObjSetFObj, HSD_AObjStopAnim and the helpers exist only inlined. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw: the
 * console compiler is told so here rather than in the zone's option set (CodeWarrior pragma, probe of lot 5 over
 * the HSD C units: no function lost, eight gained). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "aobj.h"

#if GC_ORIGINAL_COMPILER
/* The unit's data (the game's, in its memory). */
extern HSD_ObjAllocData aobj_alloc_data;
extern HSD_SList* endcallback_list;
/* Animations stepped since the last reset that have stopped, and those still running [hypothesis on the meaning and
 * the names: cbr_decomp has address-based names only; the uses below are the original's]. */
extern s32 aobj_ended_count;
extern s32 aobj_running_count;

/* Functions of other units and libraries this unit calls. */
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 align);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void HSD_FObjReqAnimAll(HSD_FObj* fobj, f32 frame);
void HSD_FObjStopAnimAll(HSD_FObj* fobj, void* object, HSD_ObjUpdateFunc update, f32 rate);
void HSD_FObjInterpretAnimAll(HSD_FObj* fobj, void* object, HSD_ObjUpdateFunc update, f32 rate);
HSD_FObj* HSD_FObjLoadDesc(HSD_FObjDesc* desc);
void HSD_FObjRemoveAll(HSD_FObj* fobj);
void* HSD_IDGetDataFromTable(HSD_IDTable* table, u32 id, u8* success);
HSD_JObj* HSD_JObjLoadJoint(HSD_Joint* joint);
void HSD_JObjUnref(HSD_JObj* jobj);
f64 fmod(f64 x, f64 y);
void* memset(void* destination, s32 value, u32 size);
void __assert(const char* file, s32 line, const char* expression);
void HSD_Panic(const char* file, s32 line, const char* message);

/* Variable arguments as the PowerPC EABI passes them: the counts of argument registers already used, the stack area
 * of the arguments that did not fit, and the area where the function saved its argument registers. The original
 * compiler fills the record (its built-in __builtin_va_info) and the runtime's __va_arg returns the address of the next argument of
 * a class (1: integer or pointer, 3: double). */
typedef struct {
    char gpr;
    char fpr;
    char reserved[2];
    char* input_arg_area;
    char* reg_save_area;
} va_list[1];
void* __va_arg(va_list list, u8 type);
#define va_start(list, last) ((void)last, __builtin_va_info(&list))
#define va_arg(list, type) (*((type*)__va_arg(list, _var_arg_typeof(type))))
#define va_end(list) ((void)0)
/* A pointer taken from the variable arguments (the clang companion reads the guest word instead). */
#define AOBJ_VA_POINTER(list) va_arg(list, void*)
#endif

#define AOBJ_FILE GC_TEXT(aobj_file, "aobj.c")

/* Functions of this unit called before their definition. */
PTR(HSD_AObj) HSD_AObjAlloc(void);
void HSD_AObjFree(PTR(HSD_AObj) aobj);
void HSD_AObjSetRewindFrame(PTR(HSD_AObj) aobj, f32 frame);
void HSD_AObjSetEndFrame(PTR(HSD_AObj) aobj, f32 frame);

void HSD_AObjInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(aobj_alloc_data), sizeof(HSD_AObj), 4);
}

/* The animation's flags, 0 if there is no animation. */
u32 HSD_AObjGetFlags(PTR(HSD_AObj) aobj)
{
    if (aobj != NULL)
        return aobj->flags;
    return 0;
}

/* Sets the looping and no-update flags of `flags` (the only ones a caller may set); nothing without an animation. */
void HSD_AObjSetFlags(PTR(HSD_AObj) aobj, u32 flags)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    flags &= AOBJ_LOOP | AOBJ_NO_UPDATE;
    aobj->flags |= flags;
}

/* Gives the animation its curves, removing those it had. */
static inline void HSD_AObjSetFObj(PTR(HSD_AObj) aobj, PTR(HSD_FObj) fobj)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    if (GC_FALLS_THROUGH(aobj->fobj != NULL))
        HSD_FObjRemoveAll(aobj->fobj);
    aobj->fobj = fobj;
}

/* Makes `object` the object the animation drives, dropping the reference to the one it had [hypothesis on the name:
 * no function of this role survives in cbr_decomp or melee; its code is the same in both places it is inlined]. */
static inline void HSD_AObjSetObject(PTR(HSD_AObj) aobj, PTR(HSD_Obj) object)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    if (GC_FALLS_THROUGH(aobj->hsd_obj != NULL))
        HSD_JObjUnref(GC_PTR_CAST(HSD_JObj, aobj->hsd_obj));
    aobj->hsd_obj = object;
}

/* Resets both counts, in the original's order. */
void HSD_AObjInitEndCallBack(void)
{
    aobj_ended_count = 0;
    aobj_running_count = 0;
}

/* Calls the end-of-animation callbacks when, since the last reset, at least one animation stopped and none is still
 * running. In this game no code ever adds a callback to the list (its head is only read, here), so none runs. */
void HSD_AObjInvokeCallBacks(void)
{
    PTR(HSD_SList) list;

    if (GC_FALLS_THROUGH(aobj_ended_count != 0) && GC_FALLS_THROUGH(aobj_running_count == 0)) {
        for (list = endcallback_list; GC_TAKEN(list != NULL); list = list->next) /* tested at the bottom only */
            ((AObjEndCallback)list->data)();
    }
}

/* Restarts the animation at `frame`: running again, and its next step plays `frame` itself. */
void HSD_AObjReqAnim(PTR(HSD_AObj) aobj, f32 frame)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    aobj->curr_frame = frame;
    aobj->flags = (aobj->flags & ~AOBJ_NO_ANIM) | AOBJ_FIRST_PLAY;
    HSD_FObjReqAnimAll(aobj->fobj, frame);
}

/* Stops the animation: its curves give their last values, and it is never stepped again until requested. */
static inline void HSD_AObjStopAnim(PTR(HSD_AObj) aobj, PTR(void) object, HSD_ObjUpdateFunc update)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    HSD_FObjStopAnimAll(aobj->fobj, object, update, aobj->framerate);
    aobj->flags |= AOBJ_NO_ANIM;
}

/* One step of the animation of `object`: advances the current frame by the rate (or plays it as it is after a
 * request), loops back or holds at the end, gives the curves' values to `update` (unless AOBJ_NO_UPDATE), stops a
 * non-looping animation that reached its end, and counts the animation as running or stopped. */
void HSD_AObjInterpretAnim(PTR(HSD_AObj) aobj, PTR(void) object, HSD_ObjUpdateFunc update)
{
    f32 rate;

    if (GC_TAKEN(aobj == NULL) || GC_FALLS_THROUGH(aobj->flags & AOBJ_NO_ANIM))
        return;

    if (GC_FALLS_THROUGH(aobj->flags & AOBJ_FIRST_PLAY)) {
        aobj->flags &= ~AOBJ_FIRST_PLAY;
        rate = 0.0F;
    } else {
        rate = aobj->framerate;
        aobj->curr_frame = GC_FADDS(aobj->curr_frame, aobj->framerate);
    }

    if (GC_FALLS_THROUGH(aobj->flags & AOBJ_LOOP) && GC_FALLS_THROUGH(aobj->end_frame <= aobj->curr_frame)) {
        if (GC_FALLS_THROUGH(aobj->rewind_frame < aobj->end_frame)) {
            f32 past_rewind;
            f32 loop_length;

            HSD_FObjStopAnimAll(aobj->fobj, object, update, rate);
            past_rewind = GC_FSUBS(aobj->curr_frame, aobj->rewind_frame);
            loop_length = GC_FSUBS(aobj->end_frame, aobj->rewind_frame);
            /* fmod gives a double: the original adds the rewind frame in double precision, then rounds once. */
            aobj->curr_frame = GC_FRSP(GC_FADD(aobj->rewind_frame, fmod(past_rewind, loop_length)));
            HSD_FObjReqAnimAll(aobj->fobj, aobj->curr_frame);
        } else {
            aobj->curr_frame = aobj->end_frame;
        }
        rate = 0.0F;
        aobj->flags |= AOBJ_REWINDED;
    } else {
        aobj->flags &= ~AOBJ_REWINDED;
    }

    if (GC_FALLS_THROUGH(aobj->flags & AOBJ_NO_UPDATE))
        HSD_FObjInterpretAnimAll(aobj->fobj, object, NULL, rate);
    else
        HSD_FObjInterpretAnimAll(aobj->fobj, object, update, rate);

    if (GC_FALLS_THROUGH(!(aobj->flags & AOBJ_LOOP)) && GC_FALLS_THROUGH(aobj->end_frame <= aobj->curr_frame))
        HSD_AObjStopAnim(aobj, object, update);

    /* One test of the flag for each count, as the original makes them. */
    if (GC_FALLS_THROUGH(aobj->flags & AOBJ_NO_ANIM))
        aobj_ended_count++;
    else
        aobj_running_count++;
}

/* One more reference to an object; the count must not reach the "not counted" value. */
static inline void HSD_ObjRefInc(PTR(HSD_Obj) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->ref_count++;
        if (GC_FALLS_THROUGH(object->ref_count == HSD_OBJ_NOREF))
            __assert(GC_TEXT(object_header_file, "object.h"), 93,
                     GC_TEXT(object_assert_noref, "HSD_OBJ(o)->ref_count != HSD_OBJ_NOREF"));
    }
}

/* A new animation from its description (null: none): its flags, frames and curves, and the joint it drives, taken
 * from the ID table if it is already loaded (one more reference), loaded from its description otherwise. */
PTR(HSD_AObj) HSD_AObjLoadDesc(PTR(HSD_AObjDesc) desc)
{
    PTR(HSD_Obj) object;
    PTR(HSD_AObj) aobj;

    if (GC_FALLS_THROUGH(desc != NULL)) {
        aobj = GC_CALL(HSD_AObjAlloc)();
        HSD_AObjSetFlags(aobj, desc->flags);
        GC_CALL(HSD_AObjSetRewindFrame)(aobj, 0.0F);
        GC_CALL(HSD_AObjSetEndFrame)(aobj, desc->end_frame);
        HSD_AObjSetFObj(aobj, HSD_FObjLoadDesc(desc->fobjdesc));
        if (GC_FALLS_THROUGH(desc->obj.id != 0)) {
            object = GC_PTR_CAST(HSD_Obj, HSD_IDGetDataFromTable(NULL, desc->obj.id, NULL));
            if (GC_FALLS_THROUGH(object != NULL))
                HSD_ObjRefInc(object);
            else
                object = GC_PTR_CAST(HSD_Obj, HSD_JObjLoadJoint(desc->obj.joint));
            HSD_AObjSetObject(aobj, object);
        }
        return aobj;
    }
    return NULL;
}

/* Removes the animation: its curves, its reference to the object it drives, then the animation itself. */
void HSD_AObjRemove(PTR(HSD_AObj) aobj)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    HSD_AObjSetFObj(aobj, NULL);
    HSD_AObjSetObject(aobj, NULL);
    GC_CALL(HSD_AObjFree)(aobj);
}

/* A new animation, cleared: stopped, at rate 1. */
PTR(HSD_AObj) HSD_AObjAlloc(void)
{
    PTR(HSD_AObj) aobj = GC_PTR_CAST(HSD_AObj, HSD_ObjAlloc(GC_ADDRESS_OF(aobj_alloc_data)));

    if (GC_FALLS_THROUGH(aobj == NULL))
        __assert(AOBJ_FILE, 489, GC_TEXT(aobj_assert_new, "new"));
    memset(aobj, 0, sizeof(HSD_AObj));
    aobj->flags = AOBJ_NO_ANIM;
    aobj->framerate = 1.0F;
    return aobj;
}

/* Gives the animation's memory back to its pool. */
void HSD_AObjFree(PTR(HSD_AObj) aobj)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    HSD_ObjFree(GC_ADDRESS_OF(aobj_alloc_data), aobj);
}

/* --- HSD_ForeachAnim and its helpers ---------------------------------------------------------------------------
 * Each helper walks the objects of one kind, and of the kinds they hold, and calls `func` on the animation of each one
 * whose kind is in `mask`, with the argument list `arg_type` says. The original compiler inlines every helper below
 * except the four called from HSD_ForeachAnim and JObjForeachAnim (CObj, LObj, DObj, JObj), so every loop and test
 * here appears several times in its code, each copy with its own jump table. */

/* Calls `func` on one animation of `object` (of kind `type`), with the argument list of `arg_type`. */
static void callbackForeachFunc(PTR(HSD_AObj) aobj, PTR(void) object, HSD_Type type, PTR(void) func,
                                AObj_Arg_Type arg_type, PTR(callbackArg) arg)
{
    switch (GC_PATH_JUMP_TABLE(arg_type, AOBJ_ARG_COUNT)) {
    case AOBJ_ARG_A:
        ((AObjCallbackA)func)(aobj);
        return;
    case AOBJ_ARG_AF:
        ((AObjCallbackAF)func)(aobj, arg->f);
        return;
    case AOBJ_ARG_AV:
        ((AObjCallbackAV)func)(aobj, arg->v);
        return;
    case AOBJ_ARG_AU:
        ((AObjCallbackAU)func)(aobj, arg->d);
        return;
    case AOBJ_ARG_AO:
        ((AObjCallbackAO)func)(aobj, object);
        return;
    case AOBJ_ARG_AOT:
        ((AObjCallbackAOT)func)(aobj, object, type);
        return;
    case AOBJ_ARG_AOF:
        ((AObjCallbackAOF)func)(aobj, object, arg->f);
        return;
    case AOBJ_ARG_AOV:
        ((AObjCallbackAOV)func)(aobj, object, arg->v);
        return;
    case AOBJ_ARG_AOU:
        ((AObjCallbackAOU)func)(aobj, object, arg->d);
        return;
    case AOBJ_ARG_AOTF:
        ((AObjCallbackAOTF)func)(aobj, object, type, arg->f);
        return;
    case AOBJ_ARG_AOTV:
        ((AObjCallbackAOTV)func)(aobj, object, type, arg->v);
        return;
    case AOBJ_ARG_AOTU:
        ((AObjCallbackAOTU)func)(aobj, object, type, arg->d);
        return;
    }
}

static void FogForeachAnim(PTR(HSD_Fog) fog, s32 mask, PTR(void) func, AObj_Arg_Type arg_type, PTR(callbackArg) arg)
{
    if (GC_FALLS_THROUGH(mask & FOG_MASK) && GC_FALLS_THROUGH(fog != NULL) && GC_FALLS_THROUGH(fog->aobj != NULL))
        callbackForeachFunc(fog->aobj, fog, FOG_TYPE, func, arg_type, arg);
}

static void TObjForeachAnim(PTR(HSD_TObj) tobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    for (; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(mask & TOBJ_MASK) && GC_FALLS_THROUGH(tobj->aobj != NULL))
            callbackForeachFunc(tobj->aobj, tobj, TOBJ_TYPE, func, arg_type, arg);
    }
}

static void RObjForeachAnim(PTR(HSD_RObj) robj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    for (; GC_TAKEN(robj != NULL); robj = robj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(mask & ROBJ_MASK) && GC_FALLS_THROUGH(robj->aobj != NULL))
            callbackForeachFunc(robj->aobj, robj, ROBJ_TYPE, func, arg_type, arg);
    }
}

static void WObjForeachAnim(PTR(HSD_WObj) wobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    if (GC_TAKEN(wobj == NULL))
        return;
    if (GC_FALLS_THROUGH(mask & WOBJ_MASK) && GC_FALLS_THROUGH(wobj->aobj != NULL))
        callbackForeachFunc(wobj->aobj, wobj, WOBJ_TYPE, func, arg_type, arg);
    RObjForeachAnim(wobj->robj, mask, func, arg_type, arg);
}

/* A camera, its eye position and its interest. */
static void CObjForeachAnim(PTR(HSD_CObj) cobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    if (GC_FALLS_THROUGH(mask & COBJ_MASK) && GC_FALLS_THROUGH(cobj->aobj != NULL))
        callbackForeachFunc(cobj->aobj, cobj, COBJ_TYPE, func, arg_type, arg);
    WObjForeachAnim(cobj->eyepos, mask, func, arg_type, arg);
    WObjForeachAnim(cobj->interest, mask, func, arg_type, arg);
}

/* A list of lights, with the position and interest of each. */
static void LObjForeachAnim(PTR(HSD_LObj) lobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    for (; GC_TAKEN(lobj != NULL); lobj = lobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(mask & LOBJ_MASK) && GC_FALLS_THROUGH(lobj->aobj != NULL))
            callbackForeachFunc(lobj->aobj, lobj, LOBJ_TYPE, func, arg_type, arg);
        WObjForeachAnim(lobj->position, mask, func, arg_type, arg);
        WObjForeachAnim(lobj->interest, mask, func, arg_type, arg);
    }
}

/* A list of polygon sets, each with its own animation in this game. */
static void PObjForeachAnim(PTR(HSD_PObj) pobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    for (; GC_TAKEN(pobj != NULL); pobj = pobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(mask & POBJ_MASK) && GC_FALLS_THROUGH(pobj->aobj != NULL))
            callbackForeachFunc(pobj->aobj, pobj, POBJ_TYPE, func, arg_type, arg);
    }
}

/* A material and its textures. */
static void MObjForeachAnim(PTR(HSD_MObj) mobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    if (GC_TAKEN(mobj == NULL))
        return;
    if (GC_FALLS_THROUGH(mask & MOBJ_MASK) && GC_FALLS_THROUGH(mobj->aobj != NULL))
        callbackForeachFunc(mobj->aobj, mobj, MOBJ_TYPE, func, arg_type, arg);
    TObjForeachAnim(mobj->tobj, mask, func, arg_type, arg);
}

/* A list of display objects, with the material and the polygon sets of each. */
static void DObjForeachAnim(PTR(HSD_DObj) dobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    for (; GC_TAKEN(dobj != NULL); dobj = dobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(mask & DOBJ_MASK) && GC_FALLS_THROUGH(dobj->aobj != NULL))
            callbackForeachFunc(dobj->aobj, dobj, DOBJ_TYPE, func, arg_type, arg);
        MObjForeachAnim(dobj->mobj, mask, func, arg_type, arg);
        PObjForeachAnim(dobj->pobj, mask, func, arg_type, arg);
    }
}

/* Whether the joint's union holds display objects (neither particles nor a spline). */
static inline s32 HSD_JObjHoldsDObj(PTR(HSD_JObj) jobj)
{
    return (jobj->flags & (JOBJ_PTCL | JOBJ_SPLINE)) ? 0 : 1;
}

/* A joint, its display objects and constraints, then its children's trees (not those of an instance, which shares
 * them with another joint). */
static void JObjForeachAnim(PTR(HSD_JObj) jobj, s32 mask, PTR(void) func, AObj_Arg_Type arg_type,
                            PTR(callbackArg) arg)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(AOBJ_FILE, 715, GC_TEXT(aobj_assert_obj, "obj"));
    if (GC_FALLS_THROUGH(mask & JOBJ_MASK) && GC_FALLS_THROUGH(jobj->aobj != NULL))
        callbackForeachFunc(jobj->aobj, jobj, JOBJ_TYPE, func, arg_type, arg);
    if (GC_FALLS_THROUGH(HSD_JObjHoldsDObj(jobj)))
        GC_CALL(DObjForeachAnim)(jobj->u.dobj, mask, func, arg_type, arg);
    RObjForeachAnim(jobj->robj, mask, func, arg_type, arg);
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_INSTANCE))) {
        /* `jobj` walks the children (the original reuses the parameter); tested at the bottom only. */
        for (jobj = jobj->child; GC_TAKEN(jobj != NULL); jobj = jobj->next)
            GC_CALL(JObjForeachAnim)(jobj, mask, func, arg_type, arg);
    }
}

/* Calls `func` on every animation of the tree of `object` (of kind `type`) whose kind is in `mask`; the argument list
 * of `arg_type` takes its extra argument from the variable arguments (a double for F, read as a float). */
void HSD_ForeachAnim(PTR(void) object, HSD_Type type, s32 mask, PTR(void) func, AObj_Arg_Type arg_type, ...)
{
    va_list list;
    callbackArg arg;

    if (GC_TAKEN(object == NULL))
        return;

    va_start(list, arg_type);
    switch (GC_PATH_JUMP_TABLE(arg_type, AOBJ_ARG_COUNT)) {
    case AOBJ_ARG_A:
    case AOBJ_ARG_AO:
    case AOBJ_ARG_AOT:
        break;
    case AOBJ_ARG_AF:
    case AOBJ_ARG_AOF:
    case AOBJ_ARG_AOTF:
        arg.f = va_arg(list, f64);
        break;
    case AOBJ_ARG_AV:
    case AOBJ_ARG_AOV:
    case AOBJ_ARG_AOTV:
        arg.v = AOBJ_VA_POINTER(list);
        break;
    case AOBJ_ARG_AU:
    case AOBJ_ARG_AOU:
    case AOBJ_ARG_AOTU:
        arg.d = va_arg(list, u32);
        break;
    default:
        HSD_Panic(AOBJ_FILE, 826, GC_TEXT(aobj_panic_argument, "unexpected argument format.\n"));
        break;
    }

    switch (GC_PATH_JUMP_TABLE(type, WOBJ_TYPE + 1)) {
    case JOBJ_TYPE:
        GC_CALL(JObjForeachAnim)(GC_PTR_CAST(HSD_JObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case DOBJ_TYPE:
        GC_CALL(DObjForeachAnim)(GC_PTR_CAST(HSD_DObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case MOBJ_TYPE:
        MObjForeachAnim(GC_PTR_CAST(HSD_MObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case POBJ_TYPE:
        PObjForeachAnim(GC_PTR_CAST(HSD_PObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case TOBJ_TYPE:
        TObjForeachAnim(GC_PTR_CAST(HSD_TObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case LOBJ_TYPE:
        GC_CALL(LObjForeachAnim)(GC_PTR_CAST(HSD_LObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case COBJ_TYPE:
        GC_CALL(CObjForeachAnim)(GC_PTR_CAST(HSD_CObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case ROBJ_TYPE:
        RObjForeachAnim(GC_PTR_CAST(HSD_RObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case WOBJ_TYPE:
        WObjForeachAnim(GC_PTR_CAST(HSD_WObj, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    case FOG_TYPE:
        FogForeachAnim(GC_PTR_CAST(HSD_Fog, object), mask, func, arg_type, GC_ADDRESS_OF(arg));
        break;
    default:
        HSD_Panic(AOBJ_FILE, 862, GC_TEXT(aobj_panic_type, "unexpected type of object.\n"));
        break;
    }
    va_end(list);
}

/* The setters of the frame rate, the rewind frame and the end frame; nothing without an animation. */
void HSD_AObjSetRate(PTR(HSD_AObj) aobj, f32 rate)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    aobj->framerate = rate;
}

void HSD_AObjSetRewindFrame(PTR(HSD_AObj) aobj, f32 frame)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    aobj->rewind_frame = frame;
}

void HSD_AObjSetEndFrame(PTR(HSD_AObj) aobj, f32 frame)
{
    if (GC_TAKEN(aobj == NULL))
        return;
    aobj->end_frame = frame;
}
