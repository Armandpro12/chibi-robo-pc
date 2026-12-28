/* HSD world positions (sysdolphin/baselib/wobj.c): a point in the world (a camera's eye or interest, a light's position
 * or interest): allocation, loading from a description, animation (by coordinate or along a joint's path), and the
 * world position class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * wobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's wobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols (CC0 1.0)
 * and doldecomp/melee's sysdolphin (names only, project rules); this game's map calls HSD_RObjRemoveAll HSD_RObjRemove
 * [hypothesis on which is right]. The code was written from the disassembly of both versions (identical in US and PAL,
 * the addresses aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "wobj.h"

#if GC_ORIGINAL_COMPILER
/* The world position class: its info_init, every other field zero until WObjInfoInit fills them. */
void WObjInfoInit(void);
HSD_WObjInfo hsdWObj = { { { WObjInfoInit } } };

/* Zero-initialised data of the unit, and the parent class (object.c). */
extern HSD_ClassInfo hsdObj;
extern PTR(HSD_ClassInfo) default_class;

/* Functions of other units and libraries this unit calls. */
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
HSD_AObj* HSD_AObjLoadDesc(HSD_AObjDesc* desc);
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_RObjReqAnimAll(HSD_RObj* robj, f32 frame);
void HSD_RObjAddAnimAll(HSD_RObj* robj, HSD_RObjAnimJoint* anim);
void HSD_RObjAnimAll(HSD_RObj* robj);
void HSD_RObjRemoveAll(HSD_RObj* robj);
HSD_RObj* HSD_RObjLoadDesc(HSD_RObjDesc* desc);
void HSD_RObjResolveRefsAll(HSD_RObj* robj, HSD_RObjDesc* desc);
void HSD_JObjSetupMatrixSub(HSD_JObj* jobj);
void splArcLengthPoint(Vec3* point, HSD_Spline* spline, f32 place);
void PSMTXMultVec(MtxPtr m, Vec3* source, Vec3* result);
HSD_ClassInfo* hsdSearchClassInfo(char* name);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void __assert(char* file, s32 line, char* expression);

/* Copies a position. The original copies the words of x and y, then the word of z: wobj_exports.cpp keeps that order
 * (it matters when the two overlap). */
#define COPY_POSITION(result, source) (*(result) = *(source))
#endif

#define WOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(wobj_file, "wobj.c"), line, expression)

/* The world position's class. */
static inline PTR(HSD_WObjInfo) HSD_WObjGetInfo(PTR(HSD_WObj) wobj)
{
    return GC_PTR_CAST(HSD_WObjInfo, wobj->parent.parent.class_info);
}

/* Starts the animations of a world position and of its constraints at `frame`. */
void HSD_WObjReqAnim(PTR(HSD_WObj) wobj, f32 frame)
{
    if (GC_FALLS_THROUGH(wobj != NULL)) {
        HSD_AObjReqAnim(wobj->aobj, frame);
        HSD_RObjReqAnimAll(wobj->robj, frame);
    }
}

/* Gives a world position the animation `anim` (nothing if either pointer is null): replaces its own animation, and
 * adds the constraints' animations. */
void HSD_WObjAddAnim(PTR(HSD_WObj) wobj, PTR(HSD_WObjAnim) anim)
{
    if (GC_FALLS_THROUGH(wobj != NULL) && GC_FALLS_THROUGH(anim != NULL)) {
        if (GC_FALLS_THROUGH(wobj->aobj != NULL))
            HSD_AObjRemove(wobj->aobj);
        wobj->aobj = HSD_AObjLoadDesc(anim->aobjdesc);
        HSD_RObjAddAnimAll(wobj->robj, anim->robjanim);
    }
}

/* Applies an animated value to a world position (the world position class's `update`): a place on the path of the joint
 * its animation follows (clamped to 0..1), or one coordinate. */
void WObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value)
{
    PTR(HSD_WObj) wobj = GC_PTR_CAST(HSD_WObj, object);
    PTR(HSD_JObj) jp;
    GC_GUEST_LOCAL(Vec3, pos);

    if (GC_TAKEN(wobj == NULL))
        return;
    switch (GC_PATH_SWITCH(type, animated_property_path)) {
    case HSD_A_W_PATH:
        if (GC_FALLS_THROUGH(value->fv < 0.0))
            value->fv = 0.0f;
        if (GC_FALLS_THROUGH(1.0 < value->fv))
            value->fv = 1.0f;
        if (GC_FALLS_THROUGH(wobj->aobj == NULL))
            WOBJ_ASSERT_FAILED(152, GC_TEXT(wobj_assert_aobj, "wobj->aobj"));
        jp = GC_PTR_CAST(HSD_JObj, wobj->aobj->hsd_obj);
        if (GC_FALLS_THROUGH(jp == NULL))
            WOBJ_ASSERT_FAILED(154, GC_TEXT(wobj_assert_jp, "jp"));
        if (GC_FALLS_THROUGH(jp->u.spline == NULL))
            WOBJ_ASSERT_FAILED(155, GC_TEXT(wobj_assert_spline, "jp->u.spline"));
        splArcLengthPoint(&pos, jp->u.spline, value->fv);
        GC_CALL(HSD_WObjSetPosition)(wobj, GC_ADDRESS_OF(pos));
        wobj->flags |= WOBJ_POSITION_ON_PATH;
        break;
    case HSD_A_W_TRAX:
        GC_CALL(HSD_WObjSetPositionX)(wobj, value->fv);
        break;
    case HSD_A_W_TRAY:
        GC_CALL(HSD_WObjSetPositionY)(wobj, value->fv);
        break;
    case HSD_A_W_TRAZ:
        GC_CALL(HSD_WObjSetPositionZ)(wobj, value->fv);
        break;
    }
}

/* Plays one frame of the world position's animation (through its class's update function) and of its
 * constraints'. */
void HSD_WObjInterpretAnim(PTR(HSD_WObj) wobj)
{
    if (GC_FALLS_THROUGH(wobj != NULL)) {
        HSD_AObjInterpretAnim(wobj->aobj, wobj, HSD_WObjGetInfo(wobj)->update);
        HSD_RObjAnimAll(wobj->robj);
    }
}

/* Loads a world position from its description (the world position class's `load`): its position, then its
 * constraints (the previous ones removed) and their references. */
s32 WObjLoad(PTR(HSD_WObj) wobj, PTR(HSD_WObjDesc) desc)
{
    GC_CALL(HSD_WObjSetPosition)(wobj, GC_ADDRESS_OF(desc->pos));
    if (GC_FALLS_THROUGH(wobj->robj != NULL))
        HSD_RObjRemoveAll(wobj->robj);
    wobj->robj = HSD_RObjLoadDesc(desc->robjdesc);
    HSD_RObjResolveRefsAll(wobj->robj, desc->robjdesc);
    return 0;
}

/* Sets up a world position from its description (nothing if either pointer is null): the same steps as WObjLoad,
 * which the original compiler inlines here (its body appears whole in this function's machine code). Written from the
 * original's machine code; its author did not read cbr_decomp's or Melee's version of this function in that task. */
void HSD_WObjInit(PTR(HSD_WObj) wobj, PTR(HSD_WObjDesc) desc)
{
    if (GC_TAKEN(wobj == NULL) || GC_FALLS_THROUGH(desc == NULL))
        return;
    WObjLoad(wobj, desc);
}

/* Loads a world position from its description, in the class it names if one is registered under that name (otherwise
 * the default class). Null without a description. */
PTR(HSD_WObj) HSD_WObjLoadDesc(PTR(HSD_WObjDesc) desc)
{
    if (GC_FALLS_THROUGH(desc != NULL)) {
        PTR(HSD_WObj) wobj;
        PTR(HSD_ClassInfo) info;

        if (GC_TAKEN(desc->class_name == NULL) ||
            GC_FALLS_THROUGH((info = hsdSearchClassInfo(desc->class_name)) == NULL)) {
            wobj = GC_CALL(HSD_WObjAlloc)();
        } else {
            wobj = GC_PTR_CAST(HSD_WObj, hsdNew(info));
            if (GC_FALLS_THROUGH(wobj == NULL))
                WOBJ_ASSERT_FAILED(260, GC_TEXT(wobj_assert_wobj, "wobj"));
        }
        HSD_WObjGetInfo(wobj)->load(wobj, desc);
        return wobj;
    }
    return NULL;
}

/* Moves the world position to `*pos` (nothing if either pointer is null). */
void HSD_WObjSetPosition(PTR(HSD_WObj) wobj, PTR(Vec3) pos)
{
    if (GC_TAKEN(wobj == NULL) || GC_FALLS_THROUGH(pos == NULL))
        return;
    COPY_POSITION(GC_ADDRESS_OF(wobj->pos), pos);
    wobj->flags |= WOBJ_POSITION_CHANGED;
    wobj->flags &= ~WOBJ_POSITION_ON_PATH;
}

/* Whether the joint's matrix has to be computed again (jobj.h's inline function). */
static inline s32 HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj)
{
    s32 dirty;

    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(jobj_header_file, "jobj.h"), 605, GC_TEXT(jobj_header_assert_jobj, "jobj"));
    dirty = 0;
    if (GC_FALLS_THROUGH((jobj->flags & JOBJ_USER_DEF_MTX) == 0) && GC_FALLS_THROUGH((jobj->flags & JOBJ_MTX_DIRTY) != 0))
        dirty = 1;
    return dirty;
}

/* Computes the joint's matrix if it is out of date (jobj.h's inline function). */
static inline void HSD_JObjSetupMatrix(PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(jobj == NULL) || GC_TAKEN(!HSD_JObjMtxIsDirty(jobj)))
        return;
    HSD_JObjSetupMatrixSub(jobj);
}

/* Brings a position read on a path into world space, through the matrix of the joint that holds the path. Only inlined
 * in the original [hypothesis on the name]. */
static inline void HSD_WObjLeavePath(PTR(HSD_WObj) wobj)
{
    if (GC_FALLS_THROUGH((wobj->flags & WOBJ_POSITION_ON_PATH) != 0)) {
        if (GC_FALLS_THROUGH(wobj->aobj != NULL)) {
            PTR(HSD_JObj) jobj = GC_PTR_CAST(HSD_JObj, wobj->aobj->hsd_obj);

            if (GC_FALLS_THROUGH(jobj != NULL)) {
                HSD_JObjSetupMatrix(jobj);
                PSMTXMultVec(jobj->mtx, GC_ADDRESS_OF(wobj->pos), GC_ADDRESS_OF(wobj->pos));
            }
        }
        wobj->flags &= ~WOBJ_POSITION_ON_PATH;
    }
}

/* Moves the world position to `x` on the X axis; the other two coordinates are first brought into world space. */
void HSD_WObjSetPositionX(PTR(HSD_WObj) wobj, f32 x)
{
    if (GC_FALLS_THROUGH(wobj != NULL)) {
        HSD_WObjLeavePath(wobj);
        wobj->pos.x = x;
        wobj->flags |= WOBJ_POSITION_CHANGED;
    }
}

/* Moves the world position to `y` on the Y axis; the other two coordinates are first brought into world space. */
void HSD_WObjSetPositionY(PTR(HSD_WObj) wobj, f32 y)
{
    if (GC_FALLS_THROUGH(wobj != NULL)) {
        HSD_WObjLeavePath(wobj);
        wobj->pos.y = y;
        wobj->flags |= WOBJ_POSITION_CHANGED;
    }
}

/* Moves the world position to `z` on the Z axis; the other two coordinates are first brought into world space. */
void HSD_WObjSetPositionZ(PTR(HSD_WObj) wobj, f32 z)
{
    if (GC_FALLS_THROUGH(wobj != NULL)) {
        HSD_WObjLeavePath(wobj);
        wobj->pos.z = z;
        wobj->flags |= WOBJ_POSITION_CHANGED;
    }
}

/* The world position, in world space, into `*pos` (nothing if either pointer is null). */
void HSD_WObjGetPosition(PTR(HSD_WObj) wobj, PTR(Vec3) pos)
{
    if (GC_TAKEN(wobj == NULL) || GC_FALLS_THROUGH(pos == NULL))
        return;
    HSD_WObjLeavePath(wobj);
    COPY_POSITION(pos, GC_ADDRESS_OF(wobj->pos));
}

/* A new world position of the default class (the world position class if none is set). */
PTR(HSD_WObj) HSD_WObjAlloc(void)
{
    PTR(HSD_WObj) wobj = GC_PTR_CAST(
        HSD_WObj, hsdNew(GC_FALLS_THROUGH(default_class != NULL) ? default_class : GC_ADDRESS_OF(hsdWObj.parent)));

    if (GC_FALLS_THROUGH(wobj == NULL))
        WOBJ_ASSERT_FAILED(599, GC_TEXT(wobj_assert_wobj, "wobj"));
    return wobj;
}

/* Releases a world position (the world position class's `release`): its constraints and animation, then what the
 * parent class releases. */
void WObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_WObj) wobj = GC_PTR_CAST(HSD_WObj, object);

    HSD_RObjRemoveAll(wobj->robj);
    HSD_AObjRemove(wobj->aobj);
    hsdWObj.parent.head.parent->release(object);
}

/* Forgets what refers to a class being forgotten (the world position class's `amnesia`): the default class; then the
 * parent class's. */
void WObjAmnesia(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(info == default_class))
        default_class = NULL;
    hsdWObj.parent.head.parent->amnesia(info);
}

#if GC_ORIGINAL_COMPILER
s32 hsdIsDescendantOf(PTR(void) info, PTR(void) ancestor_info);

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to the
 * assertion its string imposes [hypothesis] (same string in GGTE01 and GGTP01; the line is not known). Name from
 * doldecomp/melee (names only). */
void HSD_WObjSetDefaultClass(PTR(HSD_WObjInfo) info)
{
    if (!hsdIsDescendantOf(info, &hsdWObj))
        WOBJ_ASSERT_FAILED(0, "hsdIsDescendantOf(info, &hsdWObj)");
}
#endif

/* Sets up the world position class: a child of the class of reference-counted objects, and its functions. The class
 * name is the original's, spelling included. */
void WObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdWObj.parent), GC_ADDRESS_OF(hsdObj),
                     GC_TEXT(wobj_library_name, "sysdolphin_base_library"), GC_TEXT(wobj_class_name, "had_wobj"),
                     sizeof(HSD_WObjInfo), sizeof(HSD_WObj));
    hsdWObj.parent.release = GC_GUEST_FUNCTION(wobj_release_function, WObjRelease);
    hsdWObj.parent.amnesia = GC_GUEST_FUNCTION(wobj_amnesia_function, WObjAmnesia);
    hsdWObj.load = GC_GUEST_FUNCTION(wobj_load_function, WObjLoad);
    hsdWObj.update = GC_GUEST_FUNCTION(wobj_update_function, WObjUpdateFunc);
}
