/* HSD display objects (sysdolphin/baselib/dobj.c): the current display object, the display object flags, the
 * animations of a list of display objects, loading from a description, drawing (material set-up then each polygon
 * object), vertex and triangle counts, and the display object class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * dobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's dobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols (CC0 1.0:
 * HSD_DObjCountVertices, HSD_PObjCountVertices) and doldecomp/melee's sysdolphin (names only, project rules). The code
 * was written from the disassembly of both versions (identical in US and PAL, the addresses aside). This game's dobj.c
 * differs from cbr_decomp's: a display object's animation is played with its own aobj too (through the class's update
 * function), and the functions that act on one display object exist only inlined into those that walk a list.
 * Assertion and panic lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw: the
 * console compiler is told so here rather than in the zone's option set (CodeWarrior pragma, probe of lot 5 over
 * the HSD C units: no function lost, eight gained). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "dobj.h"

#if GC_ORIGINAL_COMPILER
/* The display object class: its info_init, every other field zero until DObjInfoInit fills them. */
void DObjInfoInit(void);
HSD_DObjInfo hsdDObj = { { { DObjInfoInit } } };

/* Zero-initialised data of the unit, and the parent class (class.c). */
extern HSD_ClassInfo hsdClass;
extern PTR(HSD_ClassInfo) default_class;
extern PTR(HSD_DObj) current_dobj;

/* Functions of other units and libraries this unit calls. */
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
void HSD_AObjRemove(HSD_AObj* aobj);
void HSD_MObjSetCurrent(HSD_MObj* mobj);
void HSD_MObjRemoveAnimByFlags(HSD_MObj* mobj, u32 flags);
void HSD_MObjAddAnim(HSD_MObj* mobj, HSD_MatAnim* matanim);
void HSD_MObjReqAnimByFlags(HSD_MObj* mobj, f32 frame, u32 flags);
void HSD_MObjAnim(HSD_MObj* mobj);
HSD_MObj* HSD_MObjLoadDesc(HSD_MObjDesc* desc);
void HSD_MObjRemove(HSD_MObj* mobj);
void HSD_PObjRemoveAnimAllByFlags(HSD_PObj* pobj, u32 flags);
void HSD_PObjAddAnimAll(HSD_PObj* pobj, HSD_ShapeAnim* shapeanim);
void HSD_PObjReqAnimAllByFlags(HSD_PObj* pobj, f32 frame, u32 flags);
void HSD_PObjAnimAll(HSD_PObj* pobj);
HSD_PObj* HSD_PObjLoadDesc(HSD_PObjDesc* desc);
void HSD_PObjRemoveAll(HSD_PObj* pobj);
void HSD_PObjResolveRefsAll(HSD_PObj* pobj, HSD_PObjDesc* desc);
void HSD_PObjCountVertices(HSD_PObj* pobj, s32* vertices, s32* triangles);
HSD_ClassInfo* hsdSearchClassInfo(char* name);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void OSReport(const char* format, ...);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* A failed assertion of this unit at `line` (the original's line), with the text of its condition. */
#define DOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(dobj_file, "dobj.c"), line, expression)

/* The display object's class. */
static inline PTR(HSD_DObjInfo) HSD_DObjGetInfo(PTR(HSD_DObj) dobj)
{
    return GC_PTR_CAST(HSD_DObjInfo, dobj->parent.class_info);
}

/* A material's class. */
static inline PTR(HSD_MObjInfo) HSD_MObjGetInfo(PTR(HSD_MObj) mobj)
{
    return GC_PTR_CAST(HSD_MObjInfo, mobj->parent.class_info);
}

/* Makes `dobj` the display object being drawn (null: none) [hypothesis on the meaning: from the names and the caller,
 * the joint display function, which sets each display object of a joint before drawing it and clears it after]. */
void HSD_DObjSetCurrent(PTR(HSD_DObj) dobj)
{
    current_dobj = dobj;
}

/* Replaces the flags of `mask` in the display object's flags by those of `flags`; nothing if there is no display
 * object. */
void HSD_DObjModifyFlags(PTR(HSD_DObj) dobj, u32 flags, u32 mask)
{
    if (GC_TAKEN(dobj == NULL))
        return;
    dobj->flags = (dobj->flags & ~mask) | (flags & mask);
}

/* Removes the display object's own animation (flag 2, cbr_decomp's value) and those of its polygons and material that
 * the flags name. Only inlined in the original. */
static inline void HSD_DObjRemoveAnimByFlags(PTR(HSD_DObj) dobj, u32 flags)
{
    enum { DOBJ_ANIM = 0x2 }; /* beside MOBJ_ANIM and TOBJ_ANIM of mobj.h */

    if (GC_TAKEN(dobj == NULL))
        return;
    if (GC_FALLS_THROUGH(flags & DOBJ_ANIM)) {
        HSD_AObjRemove(dobj->aobj);
        dobj->aobj = NULL;
    }
    HSD_PObjRemoveAnimAllByFlags(dobj->pobj, flags);
    HSD_MObjRemoveAnimByFlags(dobj->mobj, flags);
}

/* HSD_DObjRemoveAnimByFlags on each display object of the list. */
void HSD_DObjRemoveAnimAllByFlags(PTR(HSD_DObj) dobj, u32 flags)
{
    PTR(HSD_DObj) dp;

    if (GC_TAKEN(dobj == NULL))
        return;
    for (dp = dobj; GC_TAKEN(dp != NULL); dp = dp->next) /* tested at the bottom only */
        HSD_DObjRemoveAnimByFlags(dp, flags);
}

/* Gives the display object's polygons their shape animation and its material its animation. Only inlined in the
 * original. */
static inline void HSD_DObjAddAnim(PTR(HSD_DObj) dobj, PTR(HSD_MatAnim) mat_anim, PTR(HSD_ShapeAnimDObj) sh_anim)
{
    if (GC_TAKEN(dobj == NULL))
        return;
    HSD_PObjAddAnimAll(dobj->pobj, GC_FALLS_THROUGH(sh_anim != NULL) ? sh_anim->shapeanim : NULL);
    HSD_MObjAddAnim(dobj->mobj, mat_anim);
}

/* HSD_DObjAddAnim on each display object of the list, with the matching links of the material animation list and of
 * the shape animation list (null once a list is shorter). */
void HSD_DObjAddAnimAll(PTR(HSD_DObj) dobj, PTR(HSD_MatAnim) matanim, PTR(HSD_ShapeAnimDObj) shapeanimdobj)
{
    PTR(HSD_DObj) dp;
    PTR(HSD_MatAnim) ma;
    PTR(HSD_ShapeAnimDObj) sd;

    if (GC_TAKEN(dobj == NULL))
        return;
    for (dp = dobj, ma = matanim, sd = shapeanimdobj; GC_TAKEN(dp != NULL); /* tested at the bottom only */
         dp = dp->next, ma = GC_FALLS_THROUGH(ma != NULL) ? ma->next : NULL,
        sd = GC_FALLS_THROUGH(sd != NULL) ? sd->next : NULL)
        HSD_DObjAddAnim(dp, ma, sd);
}

/* Starts the animations of the display object's polygons and material that the flags name, at `startframe`. Only
 * inlined in the original. */
static inline void HSD_DObjReqAnimByFlags(PTR(HSD_DObj) dobj, f32 startframe, u32 flags)
{
    if (GC_TAKEN(dobj == NULL))
        return;
    HSD_PObjReqAnimAllByFlags(dobj->pobj, startframe, flags);
    HSD_MObjReqAnimByFlags(dobj->mobj, startframe, flags);
}

/* HSD_DObjReqAnimByFlags on each display object of the list. */
void HSD_DObjReqAnimAllByFlags(PTR(HSD_DObj) dobj, f32 startframe, u32 flags)
{
    PTR(HSD_DObj) dp;

    if (GC_TAKEN(dobj == NULL))
        return;
    for (dp = dobj; GC_TAKEN(dp != NULL); dp = dp->next) /* tested at the bottom only */
        HSD_DObjReqAnimByFlags(dp, startframe, flags);
}

/* Plays one frame of the display object's own animation (through its class's update function), then of its polygons'
 * and its material's. Only inlined in the original. */
static inline void HSD_DObjAnim(PTR(HSD_DObj) dobj)
{
    if (GC_TAKEN(dobj == NULL))
        return;
    HSD_AObjInterpretAnim(dobj->aobj, dobj, HSD_DObjGetInfo(dobj)->update);
    HSD_PObjAnimAll(dobj->pobj);
    HSD_MObjAnim(dobj->mobj);
}

/* HSD_DObjAnim on each display object of the list. */
void HSD_DObjAnimAll(PTR(HSD_DObj) dobj)
{
    PTR(HSD_DObj) dp;

    if (GC_TAKEN(dobj == NULL))
        return;
    for (dp = dobj; GC_TAKEN(dp != NULL); dp = dp->next) /* tested at the bottom only */
        HSD_DObjAnim(dp);
}

/* Loads a display object from its description (the display object class's `load`): the rest of the list, the
 * material, the polygons; then the way it is drawn, from the material's blending (an unknown blending stops the
 * game). */
s32 DObjLoad(PTR(HSD_DObj) dobj, PTR(HSD_DObjDesc) desc)
{
    dobj->next = GC_CALL(HSD_DObjLoadDesc)(desc->next);
    dobj->mobj = HSD_MObjLoadDesc(desc->mobjdesc);
    dobj->pobj = HSD_PObjLoadDesc(desc->pobjdesc);
    if (GC_FALLS_THROUGH(dobj->mobj != NULL)) {
        switch (GC_PATH_SWITCH(dobj->mobj->rendermode & (RENDER_XLU | RENDER_NO_ZUPDATE), blending_path)) {
        case 0:
            HSD_DObjModifyFlags(dobj, DOBJ_TRSP_OPA, DOBJ_TRSP_MASK);
            break;
        case RENDER_XLU:
            HSD_DObjModifyFlags(dobj, DOBJ_TRSP_TEXEDGE, DOBJ_TRSP_MASK);
            break;
        case RENDER_XLU | RENDER_NO_ZUPDATE:
            HSD_DObjModifyFlags(dobj, DOBJ_TRSP_XLU, DOBJ_TRSP_MASK);
            break;
        default:
            OSReport(GC_TEXT(dobj_blending_report, "mobj has unexpected blending flags (0x%x)."),
                     dobj->mobj->rendermode);
            HSD_Panic(GC_TEXT(dobj_file, "dobj.c"), 319, GC_TEXT(dobj_empty_message, ""));
            break;
        }
    }
    return 0;
}

/* Loads a display object list from its description, each one in the class it names if one is registered under that
 * name (otherwise the default class). Null without a description. */
PTR(HSD_DObj) HSD_DObjLoadDesc(PTR(HSD_DObjDesc) desc)
{
    PTR(HSD_DObj) dobj;
    PTR(HSD_ClassInfo) info;

    if (GC_FALLS_THROUGH(desc == NULL))
        return NULL;
    if (GC_TAKEN(desc->class_name == NULL) ||
        GC_FALLS_THROUGH((info = hsdSearchClassInfo(desc->class_name)) == NULL)) {
        dobj = GC_CALL(HSD_DObjAlloc)();
    } else {
        dobj = GC_PTR_CAST(HSD_DObj, hsdNew(info));
        if (GC_FALLS_THROUGH(dobj == NULL))
            DOBJ_ASSERT_FAILED(385, GC_TEXT(dobj_assert_dobj, "dobj"));
    }
    HSD_DObjGetInfo(dobj)->load(dobj, desc);
    return dobj;
}

/* Releases a display object and gives its memory back, through its class. Only inlined in the original. */
static inline void HSD_DObjRemove(PTR(HSD_DObj) dobj)
{
    if (GC_FALLS_THROUGH(dobj != NULL)) {
        dobj->parent.class_info->release(GC_PTR_CAST(HSD_Class, dobj));
        dobj->parent.class_info->destroy(GC_PTR_CAST(HSD_Class, dobj));
    }
}

/* HSD_DObjRemove on each display object of the list. */
void HSD_DObjRemoveAll(PTR(HSD_DObj) dobj)
{
    PTR(HSD_DObj) next;

    for (; GC_TAKEN(dobj != NULL); dobj = next) { /* tested at the bottom only */
        next = dobj->next;
        HSD_DObjRemove(dobj);
    }
}

/* A new display object of the default class (the display object class if none is set). */
PTR(HSD_DObj) HSD_DObjAlloc(void)
{
    PTR(HSD_DObj) dobj = GC_PTR_CAST(
        HSD_DObj, hsdNew(GC_FALLS_THROUGH(default_class != NULL) ? default_class : GC_ADDRESS_OF(hsdDObj.parent)));
    if (GC_FALLS_THROUGH(dobj == NULL))
        DOBJ_ASSERT_FAILED(532, GC_TEXT(dobj_assert_dobj, "dobj"));
    return dobj;
}

/* Resolves the references of the display object's polygons (their envelopes) from its description. Only inlined in
 * the original. */
static inline void HSD_DObjResolveRefs(PTR(HSD_DObj) dobj, PTR(HSD_DObjDesc) desc)
{
    if (GC_TAKEN(dobj == NULL) || GC_TAKEN(desc == NULL))
        return;
    HSD_PObjResolveRefsAll(dobj->pobj, desc->pobjdesc);
}

/* HSD_DObjResolveRefs on each display object of the list with the matching description, while both lists last. */
void HSD_DObjResolveRefsAll(PTR(HSD_DObj) dobj, PTR(HSD_DObjDesc) desc)
{
    /* tested at the bottom only: the display object, then the description */
    for (; GC_FALLS_THROUGH(dobj != NULL) && GC_TAKEN(desc != NULL); dobj = dobj->next, desc = desc->next)
        HSD_DObjResolveRefs(dobj, desc);
}

/* Counts the vertices and the triangles of the polygons of every display object of the list (each output skipped if
 * its pointer is null). */
void HSD_DObjCountVertices(PTR(HSD_DObj) dobj, PTR(BE(s32)) vertex_count, PTR(BE(s32)) triangle_count)
{
    s32 total_vertices = 0;
    s32 total_triangles = 0;
    BE(s32) vertices;
    BE(s32) triangles;

    for (; GC_TAKEN(dobj != NULL); dobj = dobj->next) { /* tested at the bottom only */
        HSD_PObjCountVertices(dobj->pobj, &vertices, &triangles);
        total_vertices += vertices;
        total_triangles += triangles;
    }
    if (GC_FALLS_THROUGH(vertex_count != NULL))
        *vertex_count = total_vertices;
    if (GC_FALLS_THROUGH(triangle_count != NULL))
        *triangle_count = total_triangles;
}

/* Draws a display object (the display object class's `disp`): makes its material current and sets it up, unless the
 * render mode draws a shadow (RENDER_SHADOW), draws each polygon object through its class, then unsets the material. */
void HSD_DObjDisp(PTR(HSD_DObj) dobj, PTR(Mtx34) vmtx, PTR(Mtx34) pmtx, u32 rendermode)
{
    PTR(HSD_PObj) pobj;

    HSD_MObjSetCurrent(dobj->mobj);
    if (GC_FALLS_THROUGH((rendermode & RENDER_SHADOW) == 0))
        HSD_MObjGetInfo(dobj->mobj)->setup(dobj->mobj, rendermode);
    for (pobj = dobj->pobj; GC_TAKEN(pobj != NULL); pobj = pobj->next) /* tested at the bottom only */
        GC_PTR_CAST(HSD_PObjInfo, pobj->parent.class_info)->disp(pobj, vmtx, pmtx, rendermode);
    if (GC_FALLS_THROUGH((rendermode & RENDER_SHADOW) == 0))
        HSD_MObjGetInfo(dobj->mobj)->unset(dobj->mobj, rendermode);
    HSD_MObjSetCurrent(NULL);
}

/* Releases a display object (the display object class's `release`): its material, polygons and animation, then what
 * the parent class releases. */
void DObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_DObj) dobj = GC_PTR_CAST(HSD_DObj, object);

    HSD_MObjRemove(dobj->mobj);
    HSD_PObjRemoveAll(dobj->pobj);
    HSD_AObjRemove(dobj->aobj);
    hsdDObj.parent.head.parent->release(object);
}

/* Forgets what refers to a class being forgotten (the display object class's `amnesia`): the default class; then the
 * parent class's. */
void DObjAmnesia(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(info == default_class))
        default_class = NULL;
    hsdDObj.parent.head.parent->amnesia(info);
}

#if GC_ORIGINAL_COMPILER
s32 hsdIsDescendantOf(PTR(void) info, PTR(void) ancestor_info);

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to the
 * assertion its string imposes [hypothesis] (same string in GGTE01 and GGTP01; the line is not known). Name from
 * doldecomp/melee (names only). */
void HSD_DObjSetDefaultClass(PTR(HSD_DObjInfo) info)
{
    if (!hsdIsDescendantOf(info, &hsdDObj))
        DOBJ_ASSERT_FAILED(0, "hsdIsDescendantOf(info, &hsdDObj)");
}

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to the
 * failed search its two messages impose [hypothesis] (same strings in GGTE01 and GGTP01; the line is not known).
 * Descriptive name, none known. */
void HSD_DObjCheckPObjInList(PTR(HSD_DObj) dobj, PTR(HSD_PObj) pobj)
{
    PTR(HSD_PObj) link;

    for (link = dobj->pobj; link != NULL; link = link->next) {
        if (link == pobj)
            return;
    }
    OSReport("can not find specified pobj in link.\n");
    HSD_Panic("dobj.c", 0, "can not find specified pobj in link.");
}

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to the
 * assertion its string imposes [hypothesis] (same string in GGTE01 and GGTP01; the line is not known). Descriptive
 * name, none known. */
void HSD_DObjCheckMObj(PTR(HSD_DObj) dobj, PTR(HSD_MObj) mobj)
{
    if (dobj->mobj != mobj)
        DOBJ_ASSERT_FAILED(0, "dobj->mobj == mobj");
}
#endif

/* Sets up the display object class: a child of the class of classes, and its functions. */
void DObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdDObj.parent), GC_ADDRESS_OF(hsdClass),
                     GC_TEXT(dobj_library_name, "sysdolphin_base_library"), GC_TEXT(dobj_class_name, "hsd_dobj"),
                     sizeof(HSD_DObjInfo), sizeof(HSD_DObj));
    hsdDObj.parent.release = GC_GUEST_FUNCTION(dobj_release_function, DObjRelease);
    hsdDObj.parent.amnesia = GC_GUEST_FUNCTION(dobj_amnesia_function, DObjAmnesia);
    hsdDObj.disp = GC_GUEST_FUNCTION(dobj_disp_function, HSD_DObjDisp);
    hsdDObj.load = GC_GUEST_FUNCTION(dobj_load_function, DObjLoad);
}
