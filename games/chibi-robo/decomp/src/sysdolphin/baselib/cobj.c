/* HSD cameras (sysdolphin/baselib/cobj.c): the reference screen size, the accessors of a camera (eye position and
 * interest, inverse viewing matrix, field of view, near and far planes, scissor box, viewport, projection, flags), the
 * current camera, allocation, release, and the camera class. Part of the unit: its other functions are not written yet.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * cobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, reference size, strings) are program data, defined for the original compiler only; clang reads the
 * game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: cbr_decomp's cobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols (CC0 1.0)
 * and doldecomp/melee's sysdolphin (names only, project rules); this project, by effect, for HSD_CObjSetReferenceSize
 * (its parameters are named by its assertions). The code was written from the disassembly of both versions (identical
 * in US and PAL, the addresses aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "cobj.h"

#if GC_ORIGINAL_COMPILER
/* The camera class: its info_init, every other field zero until CObjInfoInit fills them. */
void CObjInfoInit(void);
HSD_CObjInfo hsdCObj = { { { CObjInfoInit } } };

/* The size of the screen the cameras are described for, with its initial value. */
s32 reference_width = 640;
s32 reference_height = 480;

/* Zero-initialised data of the unit, and the parent class (object.c). */
extern HSD_ClassInfo hsdObj;
extern HSD_ClassInfo* default_cobj_class;
extern HSD_CObj* current_cobj;

/* The camera class's functions, reached by their address: only CObjRelease is written so far. */
void CObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);
s32 CObjLoad(HSD_CObj* cobj, HSD_CObjDesc* desc);
void CObjRelease(HSD_Class* object);
void CObjAmnesia(HSD_ClassInfo* info);

/* Functions of other units and libraries this unit calls. */
u32 PSMTXInverse(MtxPtr source, HSD_CObjMtx* inverse);
void HSD_AObjRemove(HSD_AObj* aobj);
HSD_CObjMtx* HSD_MtxAlloc(void);
void HSD_MtxFree(HSD_CObjMtx* mtx);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void __assert(char* file, s32 line, char* expression);

/* Copies of a scissor box and of a viewport. The original copies the box's two words at once, and the viewport two
 * words at a time: cobj_exports.cpp keeps that order (it matters when the two overlap). */
#define COPY_SCISSOR(result, source) (*(result) = *(source))
#define COPY_VIEWPORT(result, source) (*(result) = *(source))
#endif

#define COBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(cobj_file, "cobj.c"), line, expression)

/* The three functions below are the reference counting of object.h, as lobj.c writes it: only inlined here. */
/* One reference less: says whether the object must be released (no reference left, or a count that is not
 * counted). */
static inline s32 HSD_ObjRefDec(PTR(HSD_Obj) object)
{
    s32 not_counted = object->ref_count == HSD_OBJ_NOREF;
    if (GC_FALLS_THROUGH(not_counted))
        return not_counted;
    return object->ref_count-- == 0;
}

/* Releases an object and gives its memory back, through its class. */
static inline void HSD_ObjDelete(PTR(HSD_Class) object)
{
    if (GC_FALLS_THROUGH(object != NULL)) {
        object->class_info->release(object);
        object->class_info->destroy(object);
    }
}

/* Drops one reference to an object, deleting it when none is left. */
static inline void HSD_ObjUnref(PTR(HSD_Obj) object)
{
    if (GC_FALLS_THROUGH(object != NULL) && GC_FALLS_THROUGH(HSD_ObjRefDec(object)))
        HSD_ObjDelete(GC_PTR_CAST(HSD_Class, object));
}

/* Sets the size of the screen the cameras are described for [hypothesis on its use]; both must be positive. */
void HSD_CObjSetReferenceSize(s32 ref_width, s32 ref_height)
{
    if (GC_FALLS_THROUGH(ref_width <= 0))
        COBJ_ASSERT_FAILED(47, GC_TEXT(cobj_assert_ref_width, "ref_width > 0"));
    if (GC_FALLS_THROUGH(ref_height <= 0))
        COBJ_ASSERT_FAILED(48, GC_TEXT(cobj_assert_ref_height, "ref_height > 0"));
    reference_width = ref_width;
    reference_height = ref_height;
}

/* The world position a camera looks at. Written here as the original inlines it. */
static inline PTR(HSD_WObj) HSD_CObjGetInterestWObj(PTR(HSD_CObj) cobj)
{
    if (GC_FALLS_THROUGH(cobj == NULL))
        COBJ_ASSERT_FAILED(700, GC_TEXT(cobj_assert_cobj, "cobj"));
    return cobj->interest;
}

/* The world position of a camera's eye. Written here as the original inlines it. */
static inline PTR(HSD_WObj) HSD_CObjGetEyePositionWObj(PTR(HSD_CObj) cobj)
{
    if (GC_FALLS_THROUGH(cobj == NULL))
        COBJ_ASSERT_FAILED(724, GC_TEXT(cobj_assert_cobj, "cobj"));
    return cobj->eyepos;
}

/* Makes the camera look at `*interest`. */
void HSD_CObjSetInterest(PTR(HSD_CObj) cobj, PTR(Vec3) interest)
{
    if (GC_FALLS_THROUGH(cobj == NULL))
        COBJ_ASSERT_FAILED(760, GC_TEXT(cobj_assert_cobj, "cobj"));
    HSD_WObjSetPosition(HSD_CObjGetInterestWObj(cobj), interest);
}

/* Moves the camera's eye to `*position`. */
void HSD_CObjSetEyePosition(PTR(HSD_CObj) cobj, PTR(Vec3) position)
{
    if (GC_FALLS_THROUGH(cobj == NULL))
        COBJ_ASSERT_FAILED(784, GC_TEXT(cobj_assert_cobj, "cobj"));
    HSD_WObjSetPosition(HSD_CObjGetEyePositionWObj(cobj), position);
}

/* Whether the camera's viewing matrix is out of date (1 or 0): its own flag, or its eye position or interest moved. */
s32 HSD_CObjMtxIsDirty(PTR(HSD_CObj) cobj)
{
    return GC_TAKEN((cobj->flags & COBJ_MTX_DIRTY) != 0) ||
           (GC_FALLS_THROUGH(cobj->eyepos != NULL) && GC_TAKEN((cobj->eyepos->flags & WOBJ_POSITION_CHANGED) != 0)) ||
           (GC_FALLS_THROUGH(cobj->interest != NULL) &&
            GC_FALLS_THROUGH((cobj->interest->flags & WOBJ_POSITION_CHANGED) != 0));
}

/* The inverse of the camera's viewing matrix, computed again if it is out of date, in a matrix the camera keeps. The
 * viewing matrix itself is taken as it is. */
PTR(HSD_CObjMtx) HSD_CObjGetInvViewingMtxPtrDirect(PTR(HSD_CObj) cobj)
{
    if (GC_FALLS_THROUGH((cobj->flags & COBJ_INVERSE_VIEW_MTX_DIRTY) != 0)) {
        if (GC_FALLS_THROUGH(cobj->inverse_view_mtx == NULL))
            cobj->inverse_view_mtx = HSD_MtxAlloc();
        PSMTXInverse(cobj->view_mtx, cobj->inverse_view_mtx);
        GC_CALL(HSD_CObjClearFlags)(cobj, COBJ_INVERSE_VIEW_MTX_DIRTY);
    }
    return cobj->inverse_view_mtx;
}

/* The field of view of a perspective camera; 0 for another projection or without a camera. */
f32 HSD_CObjGetFov(PTR(HSD_CObj) cobj)
{
    if (GC_TAKEN(cobj == NULL) || GC_FALLS_THROUGH(cobj->projection_type != PROJ_PERSPECTIVE))
        return 0.0f;
    return cobj->projection_param.perspective.fov;
}

/* Sets the field of view of a perspective camera; nothing for another projection or without a camera. */
void HSD_CObjSetFov(PTR(HSD_CObj) cobj, f32 fov)
{
    if (GC_TAKEN(cobj == NULL) || GC_FALLS_THROUGH(cobj->projection_type != PROJ_PERSPECTIVE))
        return;
    cobj->projection_param.perspective.fov = fov;
}

/* Sets the distance of the camera's near plane. */
void HSD_CObjSetNear(PTR(HSD_CObj) cobj, f32 near_plane)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->near_plane = near_plane;
}

/* Sets the distance of the camera's far plane. */
void HSD_CObjSetFar(PTR(HSD_CObj) cobj, f32 far_plane)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->far_plane = far_plane;
}

/* Sets the camera's scissor box from `*scissor`. */
void HSD_CObjSetScissor(PTR(HSD_CObj) cobj, PTR(HSD_CObjScissor) scissor)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    COPY_SCISSOR(GC_ADDRESS_OF(cobj->scissor), scissor);
}

/* Sets the camera's scissor box from its four sides. */
void HSD_CObjSetScissorx4(PTR(HSD_CObj) cobj, u16 left, u16 right, u16 top, u16 bottom)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->scissor.left = left;
    cobj->scissor.right = right;
    cobj->scissor.top = top;
    cobj->scissor.bottom = bottom;
}

/* Sets the camera's viewport from `*viewport`, in whole pixels. */
void HSD_CObjSetViewport(PTR(HSD_CObj) cobj, PTR(HSD_CObjViewportS16) viewport)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->viewport.left = (f32)viewport->left;
    cobj->viewport.right = (f32)viewport->right;
    cobj->viewport.top = (f32)viewport->top;
    cobj->viewport.bottom = (f32)viewport->bottom;
}

/* Sets the camera's viewport from `*viewport`. */
void HSD_CObjSetViewportf(PTR(HSD_CObj) cobj, PTR(HSD_CObjViewport) viewport)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    COPY_VIEWPORT(GC_ADDRESS_OF(cobj->viewport), viewport);
}

/* Sets the camera's viewport from its four sides. */
void HSD_CObjSetViewportfx4(PTR(HSD_CObj) cobj, f32 left, f32 right, f32 top, f32 bottom)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->viewport.left = left;
    cobj->viewport.right = right;
    cobj->viewport.top = top;
    cobj->viewport.bottom = bottom;
}

/* The camera's projection type; perspective without a camera. */
u8 HSD_CObjGetProjectionType(PTR(HSD_CObj) cobj)
{
    if (GC_FALLS_THROUGH(cobj == NULL))
        return PROJ_PERSPECTIVE;
    return cobj->projection_type;
}

/* Sets the camera's projection type; its parameters are left as they are. */
void HSD_CObjSetProjectionType(PTR(HSD_CObj) cobj, u8 projection_type)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->projection_type = projection_type;
}

/* Makes the camera orthographic, with the four sides of its viewing volume. */
void HSD_CObjSetOrtho(PTR(HSD_CObj) cobj, f32 top, f32 bottom, f32 left, f32 right)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->projection_type = PROJ_ORTHO;
    cobj->projection_param.ortho.top = top;
    cobj->projection_param.ortho.bottom = bottom;
    cobj->projection_param.ortho.left = left;
    cobj->projection_param.ortho.right = right;
}

/* The camera's flags. */
u32 HSD_CObjGetFlags(PTR(HSD_CObj) cobj)
{
    return cobj->flags;
}

/* Sets the flags of `flags` in the camera's flags. */
void HSD_CObjSetFlags(PTR(HSD_CObj) cobj, u32 flags)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->flags |= flags;
}

/* Clears the flags of `flags` in the camera's flags. */
void HSD_CObjClearFlags(PTR(HSD_CObj) cobj, u32 flags)
{
    if (GC_TAKEN(cobj == NULL))
        return;
    cobj->flags &= ~flags;
}

/* The current camera [hypothesis: the one being drawn]. */
PTR(HSD_CObj) HSD_CObjGetCurrent(void)
{
    return current_cobj;
}

/* A new camera of the default class (the camera class if none is set). */
PTR(HSD_CObj) HSD_CObjAlloc(void)
{
    PTR(HSD_CObj) cobj = GC_PTR_CAST(HSD_CObj, hsdNew(GC_FALLS_THROUGH(default_cobj_class != NULL)
                                                          ? default_cobj_class
                                                          : GC_ADDRESS_OF(hsdCObj.parent)));

    if (GC_FALLS_THROUGH(cobj == NULL))
        COBJ_ASSERT_FAILED(1936, GC_TEXT(cobj_assert_cobj, "cobj"));
    return cobj;
}

/* Sets up a new camera (the camera class's `init`): what the parent class sets up, its matrices to compute, then an eye
 * position and an interest of its own. Returns 0, or the parent class's error (negative). */
s32 CObjInit(PTR(HSD_Class) object)
{
    PTR(HSD_CObj) cobj = GC_PTR_CAST(HSD_CObj, object);
    s32 result = hsdCObj.parent.head.parent->init(object);

    if (GC_FALLS_THROUGH(result < 0))
        return result;
    /* The original compiler inlines it here (its body appears whole in this function's machine code). */
    HSD_CObjSetFlags(cobj, COBJ_INVERSE_VIEW_MTX_DIRTY | COBJ_MTX_DIRTY);
    cobj->eyepos = HSD_WObjAlloc();
    cobj->interest = HSD_WObjAlloc();
    return 0;
}

/* Releases a camera (the camera class's `release`): its animation, its references to its eye position and interest, its
 * inverse viewing matrix, then what the parent class releases. */
void CObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_CObj) cobj = GC_PTR_CAST(HSD_CObj, object);

    HSD_AObjRemove(cobj->aobj);
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, HSD_CObjGetEyePositionWObj(cobj)));
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, HSD_CObjGetInterestWObj(cobj)));
    if (GC_FALLS_THROUGH(cobj->inverse_view_mtx != NULL))
        HSD_MtxFree(cobj->inverse_view_mtx);
    hsdCObj.parent.head.parent->release(object);
}

/* NonMatching (CodeWarrior): only the offsets of the class names differ; the original's strings of functions not written
 * yet come before them. */
/* Sets up the camera class: a child of the class of reference-counted objects, and its functions. */
void CObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdCObj.parent), GC_ADDRESS_OF(hsdObj),
                     GC_TEXT(cobj_library_name, "sysdolphin_base_library"), GC_TEXT(cobj_class_name, "hsd_cobj"),
                     sizeof(HSD_CObjInfo), sizeof(HSD_CObj));
    hsdCObj.parent.init = GC_GUEST_FUNCTION(cobj_init_function, CObjInit);
    hsdCObj.parent.release = GC_GUEST_FUNCTION(cobj_release_function, CObjRelease);
    hsdCObj.parent.amnesia = GC_GUEST_FUNCTION(cobj_amnesia_function, CObjAmnesia);
    hsdCObj.load = GC_GUEST_FUNCTION(cobj_load_function, CObjLoad);
    hsdCObj.update = GC_GUEST_FUNCTION(cobj_update_func_function, CObjUpdateFunc);
}
