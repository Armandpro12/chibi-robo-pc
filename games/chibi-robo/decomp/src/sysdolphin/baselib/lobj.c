/* HSD light objects (sysdolphin/baselib/lobj.c): the lights of a scene, the active lights given to the GX library and
 * their masks, light descriptions and animations, and the light class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * lobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's lobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0) and doldecomp/melee's sysdolphin (names
 * only, project rules); no code or comment copied. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). This game's lobj.c differs from melee's: the colour tracks of an
 * animation are clamped, light vectors are normalized with a check, the set-up of the active lights is simpler, and
 * the light class has an update function. Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The HSD C units save and restore registers through _savegpr_NN/_restgpr_NN (as dobj.c; clang never sees it). */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "lobj.h"

#if GC_ORIGINAL_COMPILER
/* The light class: its info_init, every other field zero until LObjInfoInit fills them. */
void LObjInfoInit(void);
HSD_LObjInfo hsdLObj = { { { LObjInfoInit } } };

/* Zero-initialised data of the unit, and the parent class (object.c). */
extern HSD_ClassInfo hsdObj;
extern HSD_LObjInfo* default_class;
extern HSD_SList* current_lights;
extern HSD_LObj* active_lights[GX_MAX_LIGHT];
extern s32 nb_active_lights;
extern s32 lightmask_diffuse;
extern s32 lightmask_specular;
extern s32 lightmask_attnfunc;
extern s32 lightmask_alpha;

/* Functions of other units and libraries this unit calls. */
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjRemove(HSD_AObj* aobj);
HSD_AObj* HSD_AObjLoadDesc(HSD_AObjDesc* desc);
void HSD_WObjInterpretAnim(HSD_WObj* wobj);
void HSD_WObjReqAnim(HSD_WObj* wobj, f32 frame);
void HSD_WObjAddAnim(HSD_WObj* wobj, HSD_WObjAnim* anim);
HSD_WObj* HSD_WObjAlloc(void);
HSD_WObj* HSD_WObjLoadDesc(HSD_WObjDesc* desc);
void HSD_WObjSetPosition(HSD_WObj* wobj, Vec3* position);
void HSD_WObjGetPosition(HSD_WObj* wobj, Vec3* position);
HSD_SList* HSD_SListRemove(HSD_SList* list);
HSD_SList* HSD_SListAllocAndPrepend(HSD_SList* list, void* data);
HSD_ClassInfo* hsdSearchClassInfo(char* name);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void PSVECAdd(Vec3* a, Vec3* b, Vec3* sum);
void PSVECSubtract(Vec3* a, Vec3* b, Vec3* difference);
void PSVECNormalize(Vec3* source, Vec3* unit);
void PSMTXMultVec(MtxPtr matrix, Vec3* source, Vec3* result);
void PSMTXMultVecSR(MtxPtr matrix, Vec3* source, Vec3* result);
void GXInitLightColor(GXLightObj* light, GXColor color);
void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightAttn(GXLightObj* light, f32 angle_constant, f32 angle_linear, f32 angle_quadratic, f32 dist_constant,
                     f32 dist_linear, f32 dist_quadratic);
void GXInitLightDistAttn(GXLightObj* light, f32 ref_dist, f32 ref_br, s32 dist_func);
void GXInitLightSpot(GXLightObj* light, f32 cutoff, s32 spot_func);
void GXLoadLightObjImm(GXLightObj* light, s32 id);
void OSReport(const char* format, ...);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);
#endif

/* A failed assertion of this unit at `line` (the original's line), with the text of its condition. */
#define LOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(lobj_file, "lobj.c"), line, expression)
#define LOBJ_ASSERT_ZERO GC_TEXT(lobj_assert_zero, "0")

/* Smallest normal single as a double (2^-126), and the single epsilon (2^-23). */
#define LOBJ_FLT_MIN 1.1754943508222875e-38
#define LOBJ_FLT_EPSILON 1.1920928955078125e-07F

#if GC_ORIGINAL_COMPILER
/* Null test of a vector, with its branch marker. The original compiler drops it where it inlines the function on a
 * local (its address is never null); the clang companion follows that (lobj_exports.cpp). */
#define LOBJ_NULL_VECTOR(marker, vector) marker(!(vector))
/* HSD_LObjSetup's branch on an ambient light, and its call where HSD_LObjSetupInit inlines it: the original's branch is
 * the opposite one there, which the clang companion marks. */
#define LOBJ_SETUP_AMBIENT(condition) (condition)
#define LOBJ_SETUP_INLINED(lobj, color, shininess) HSD_LObjSetup(lobj, color, shininess)
#endif

/* The light's type: ambient, infinite, point or spot. */
static inline u32 HSD_LObjGetType(PTR(HSD_LObj) lobj)
{
    return lobj->flags & LOBJ_TYPE_MASK;
}

/* Priority of a light in the current list (its low byte). */
static inline u8 HSD_LObjGetPriority(PTR(HSD_LObj) lobj)
{
    if (GC_FALLS_THROUGH(lobj == NULL))
        __assert(GC_TEXT(lobj_header_file, "lobj.h"), 355, GC_TEXT(lobj_assert_lobj, "lobj"));
    return lobj->priority;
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

/* Normalizes `source` into `unit`, unless a pointer is null or every component is below the smallest normal single in
 * magnitude: then -1 and nothing written; 0 when done. */
static inline s32 HSD_VecNormalize(Vec3* source, Vec3* unit)
{
    if (LOBJ_NULL_VECTOR(GC_TAKEN, source) || LOBJ_NULL_VECTOR(GC_FALLS_THROUGH, unit))
        return -1;
    if (GC_FALLS_THROUGH(GC_FABS(source->x) <= LOBJ_FLT_MIN) && GC_FALLS_THROUGH(GC_FABS(source->y) <= LOBJ_FLT_MIN)
        && GC_FALLS_THROUGH(GC_FABS(source->z) <= LOBJ_FLT_MIN))
        return -1;
    PSVECNormalize(source, unit);
    return 0;
}

/* The same normalization for vectors known to exist (locals): only the magnitude test. */
static inline s32 HSD_VecNormalizeLocal(Vec3* source, Vec3* unit)
{
    if (GC_FALLS_THROUGH(GC_FABS(source->x) <= LOBJ_FLT_MIN) && GC_FALLS_THROUGH(GC_FABS(source->y) <= LOBJ_FLT_MIN)
        && GC_FALLS_THROUGH(GC_FABS(source->z) <= LOBJ_FLT_MIN))
        return -1;
    PSVECNormalize(source, unit);
    return 0;
}

/* An animation value of a colour component, clamped to [0, 1]. */
static inline f32 HSD_ClampUnit(f32 value)
{
    if (GC_FALLS_THROUGH(value <= 0.0F))
        return 0.0F;
    if (GC_FALLS_THROUGH(value >= 1.0F))
        return 1.0F;
    return value;
}

void HSD_LObjSetFlags(PTR(HSD_LObj) lobj, u32 flags)
{
    if (GC_TAKEN(lobj == NULL))
        return;
    lobj->flags |= flags;
}

/* Masks of the GX lights (one bit each) that light the diffuse colour, take a distance or angle attenuation, light
 * the alpha and the specular highlights, set by HSD_LObjSetupInit [hypothesis on the meaning: from the names]. */
s32 HSD_LObjGetLightMaskDiffuse(void)
{
    return lightmask_diffuse;
}

s32 HSD_LObjGetLightMaskAttnFunc(void)
{
    return lightmask_attnfunc;
}

s32 HSD_LObjGetLightMaskAlpha(void)
{
    return lightmask_alpha;
}

s32 HSD_LObjGetLightMaskSpecular(void)
{
    return lightmask_specular;
}

s32 HSD_LObjGetNbActive(void)
{
    return nb_active_lights;
}

/* The active light of a GX light identifier, null if none. */
PTR(HSD_LObj) HSD_LObjGetActiveByID(s32 id)
{
    s32 index = GC_CALL(HSD_LightID2Index)(id);
    if (GC_FALLS_THROUGH(0 <= index) && GC_FALLS_THROUGH(index < GX_MAX_LIGHT))
        return active_lights[index];
    else
        return NULL;
}

/* The active light in slot `index` (the eight GX lights, not the ambient slot), null outside them. */
PTR(HSD_LObj) HSD_LObjGetActiveByIndex(s32 index)
{
    if (GC_FALLS_THROUGH(0 <= index) && GC_FALLS_THROUGH(index < GX_MAX_LIGHT - 1))
        return active_lights[index];
    else
        return NULL;
}

/* Gives a light the value of one of its animation tracks: visibility, attenuation, spot and distance parameters
 * (raw coefficients when the light has LOBJ_RAW_PARAM), colour components (clamped to [0, 1], then scaled to a
 * byte). */
void LObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value)
{
    PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, object);

    if (GC_TAKEN(lobj == NULL))
        return;

    switch (GC_PATH_SWITCH(type, update_func_path)) {
    case HSD_A_L_VIS:
        if (GC_FALLS_THROUGH(value->fv >= 0.5))
            lobj->flags &= ~LOBJ_HIDDEN;
        else
            lobj->flags |= LOBJ_HIDDEN;
        break;
    case HSD_A_L_A0:
    case HSD_A_L_CUTOFF:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.angle_attn_constant = value->fv;
        else
            lobj->u.point.cutoff = value->fv;
        break;
    case HSD_A_L_A1:
    case HSD_A_L_REFDIST:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.angle_attn_linear = value->fv;
        else
            lobj->u.point.ref_dist = value->fv;
        break;
    case HSD_A_L_A2:
    case HSD_A_L_REFBRIGHT:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.angle_attn_quadratic = value->fv;
        else
            lobj->u.point.ref_br = value->fv;
        break;
    case HSD_A_L_K0:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.dist_attn_constant = value->fv;
        break;
    case HSD_A_L_K1:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.dist_attn_linear = value->fv;
        break;
    case HSD_A_L_K2:
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM))
            lobj->u.attn.dist_attn_quadratic = value->fv;
        break;
    case HSD_A_L_LITC_R:
        lobj->color.r = (u8)GC_FMULS(255.0F, HSD_ClampUnit(value->fv));
        break;
    case HSD_A_L_LITC_G:
        lobj->color.g = (u8)GC_FMULS(255.0F, HSD_ClampUnit(value->fv));
        break;
    case HSD_A_L_LITC_B:
        lobj->color.b = (u8)GC_FMULS(255.0F, HSD_ClampUnit(value->fv));
        break;
    case HSD_A_L_LITC_A:
        lobj->color.a = (u8)GC_FMULS(255.0F, HSD_ClampUnit(value->fv));
        break;
    }
}

/* Plays one frame of the light's animation and of its position and interest objects. */
void HSD_LObjAnim(PTR(HSD_LObj) lobj)
{
    if (lobj != NULL) {
        HSD_AObjInterpretAnim(lobj->aobj, lobj, GC_PTR_CAST(HSD_LObjInfo, lobj->parent.parent.class_info)->update);
        HSD_WObjInterpretAnim(GC_CALL(HSD_LObjGetPositionWObj)(lobj));
        HSD_WObjInterpretAnim(GC_CALL(HSD_LObjGetInterestWObj)(lobj));
    }
}

/* Starts the light's animation, and those of its position and interest objects, at `frame`. */
void HSD_LObjReqAnim(PTR(HSD_LObj) lobj, f32 frame)
{
    if (GC_FALLS_THROUGH(lobj != NULL)) {
        HSD_AObjReqAnim(lobj->aobj, frame);
        HSD_WObjReqAnim(GC_CALL(HSD_LObjGetPositionWObj)(lobj), frame);
        HSD_WObjReqAnim(GC_CALL(HSD_LObjGetInterestWObj)(lobj), frame);
    }
}

/* Direction from the light's position to its interest, normalized; straight up the z axis when it cannot be
 * normalized. A missing position or interest counts as the origin. */
void HSD_LObjGetLightVector(PTR(HSD_LObj) lobj, Vec3* direction)
{
    Vec3 position = { 0.0F, 0.0F, 0.0F };
    Vec3 interest = { 0.0F, 0.0F, 0.0F };

    if (GC_TAKEN(lobj == NULL))
        return;
    GC_CALL(HSD_LObjGetPosition)(lobj, &position);
    GC_CALL(HSD_LObjGetInterest)(lobj, &interest);
    PSVECSubtract(&interest, &position, direction);
    if (GC_FALLS_THROUGH(HSD_VecNormalize(direction, direction) != 0)) {
        direction->x = 0.0F;
        direction->y = 0.0F;
        direction->z = 1.0F;
    }
}

/* Gives the GX library a light's colour and specular shininess when they changed, then loads its light objects
 * that are out of date. A hidden or ambient light is not given. */
void HSD_LObjSetup(PTR(HSD_LObj) lobj, GXColor color, f32 shininess)
{
    u32 flags = lobj->flags;

    if (GC_TAKEN(flags & LOBJ_HIDDEN) || LOBJ_SETUP_AMBIENT(HSD_LObjGetType(lobj) == LOBJ_AMBIENT))
        return;

    if (GC_FALLS_THROUGH(flags & (LOBJ_DIFFUSE | LOBJ_ALPHA))) {
        if (GC_TAKEN(lobj->hw_color.r != color.r) || GC_TAKEN(lobj->hw_color.g != color.g)
            || GC_TAKEN(lobj->hw_color.b != color.b) || GC_FALLS_THROUGH(lobj->hw_color.a != color.a)) {
            GXInitLightColor(&lobj->lightobj, color);
            lobj->hw_color = color;
            lobj->flags |= LOBJ_DIFF_DIRTY;
        }
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_DIFF_DIRTY)) {
            GXLoadLightObjImm(&lobj->lightobj, lobj->id);
            lobj->flags &= ~LOBJ_DIFF_DIRTY;
        }
    }

    if (GC_FALLS_THROUGH(lobj->spec_id != GX_LIGHT_NULL)) {
        if (GC_FALLS_THROUGH(lobj->shininess != shininess)) {
            f32 one_half = 0.5F; /* a variable: the original's operand order */
            f32 half_shininess = GC_FMULS(shininess, one_half);
            lobj->shininess = shininess;
            GXInitLightAttn(&lobj->spec_lightobj, 0.0F, 0.0F, 1.0F, half_shininess, 0.0F,
                            GC_FSUBS(1.0F, half_shininess));
            lobj->flags |= LOBJ_SPEC_DIRTY;
        }
        if (GC_FALLS_THROUGH(lobj->flags & LOBJ_SPEC_DIRTY)) {
            GXLoadLightObjImm(&lobj->spec_lightobj, lobj->spec_id);
            lobj->flags &= ~LOBJ_SPEC_DIRTY;
        }
    }
}

/* NonMatching (CodeWarrior): the original keeps four saved registers; this source needs a fifth for the flag that
 * skips the half vector's normalization, which the original reaches by a branch (no goto, project rules). */
/* Points the specular light of every active light half-way between the light and the eye, for the joint at the
 * translation of `matrix` (view space): the eye direction is from the joint, straight down the z axis when it cannot
 * be normalized; the half vector is straight up when it cannot. */
void HSD_LObjSetupSpecularInit(MtxPtr matrix)
{
    s32 index;
    s32 count;
    Vec3 eye;
    Vec3 joint;

    joint.x = matrix[0][3];
    joint.y = matrix[1][3];
    joint.z = matrix[2][3];
    if (GC_FALLS_THROUGH(HSD_VecNormalizeLocal(&joint, &eye) != 0)) {
        eye.x = 0.0F;
        eye.y = 0.0F;
        eye.z = -1.0F;
    }

    count = nb_active_lights;
    for (index = 0; GC_TAKEN(index < count); index++) { /* original: tested at the bottom only */
        Vec3 half;
        Vec3 light_direction;
        s32 normalize_half = 1;
        PTR(HSD_LObj) lobj = HSD_LObjGetActiveByIndex(index);

        if (GC_TAKEN(lobj->spec_id == GX_LIGHT_NULL))
            continue;

        switch (GC_PATH_SWITCH(HSD_LObjGetType(lobj), specular_type_path)) {
        case LOBJ_POINT:
        case LOBJ_SPOT:
            PSVECSubtract(&joint, &lobj->lvec, &light_direction);
            if (GC_FALLS_THROUGH(HSD_VecNormalizeLocal(&light_direction, &light_direction) == 0)) {
                PSVECAdd(&light_direction, &eye, &half);
            } else {
                half.x = 0.0F;
                half.y = 0.0F;
                half.z = 1.0F;
                normalize_half = 0;
            }
            break;
        case LOBJ_INFINITE:
            PSVECAdd(&lobj->lvec, &eye, &half);
            break;
        default:
            LOBJ_ASSERT_FAILED(634, LOBJ_ASSERT_ZERO);
        }
        if (normalize_half && GC_FALLS_THROUGH(HSD_VecNormalizeLocal(&half, &half) != 0)) {
            half.x = 0.0F;
            half.y = 0.0F;
            half.z = 1.0F;
        }
        GXInitLightDir(&lobj->spec_lightobj, half.x, half.y, half.z);
        lobj->flags |= LOBJ_SPEC_DIRTY;
    }
}

/* Clears the active light table. */
static inline void HSD_LObjClearActive(void)
{
    s32 index;
    for (index = 0; index < GX_MAX_LIGHT; index++)
        active_lights[index] = NULL;
    nb_active_lights = 0;
}

/* Makes a light active: the ambient light takes the last slot if it is free, the others the next slot; the light
 * takes the GX light of its slot. */
static inline void HSD_LObjSetActive(PTR(HSD_LObj) lobj)
{
    s32 slot;

    if (GC_FALLS_THROUGH(HSD_LObjGetType(lobj) == LOBJ_AMBIENT)) {
        slot = GX_MAX_LIGHT - 1;
        if (!GC_TAKEN(active_lights[GX_MAX_LIGHT - 1] == NULL))
            return;
    } else {
        slot = nb_active_lights++;
    }
    active_lights[slot] = lobj;
    lobj->id = GC_CALL(HSD_Index2LightID)(slot);
}

/* The hardware light of an active light's diffuse and alpha parts: its colour, and its GX light in the masks it
 * belongs to. */
static inline void setup_diffuse_lightobj(PTR(HSD_LObj) lobj)
{
    GXInitLightColor(&lobj->lightobj, lobj->color);
    lobj->hw_color = lobj->color;
    lobj->flags |= LOBJ_DIFF_DIRTY;
    switch (GC_PATH_SWITCH(HSD_LObjGetType(lobj), specular_type_path)) {
    case LOBJ_INFINITE:
        break;
    case LOBJ_POINT:
    case LOBJ_SPOT:
        lightmask_attnfunc |= lobj->id;
        break;
    default:
        LOBJ_ASSERT_FAILED(664, LOBJ_ASSERT_ZERO);
    }
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_DIFFUSE))
        lightmask_diffuse |= lobj->id;
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_ALPHA))
        lightmask_alpha |= lobj->id;
}

/* The hardware light of a light's specular part, on the GX light `spec_id` (none: nothing to do): its colour, a
 * default shininess, and its position (point, spot) or direction (infinite) in view space. */
static void setup_spec_lightobj(PTR(HSD_LObj) lobj, MtxPtr view, s32 spec_id)
{
    f32 one_half = 0.5F; /* a variable: the original's operand order */
    f32 half_shininess;

    lobj->spec_id = spec_id;
    if (GC_TAKEN(spec_id == GX_LIGHT_NULL))
        return;

    GXInitLightColor(&lobj->spec_lightobj, lobj->color);
    lobj->shininess = 50.0F;
    half_shininess = GC_FMULS(lobj->shininess, one_half);
    GXInitLightAttn(&lobj->spec_lightobj, 0.0F, 0.0F, 1.0F, half_shininess, 0.0F, GC_FSUBS(1.0F, half_shininess));
    switch (GC_PATH_SWITCH(HSD_LObjGetType(lobj), specular_type_path)) {
    case LOBJ_POINT:
    case LOBJ_SPOT:
        GC_CALL(HSD_LObjGetPosition)(lobj, &lobj->lvec);
        PSMTXMultVec(view, &lobj->lvec, &lobj->lvec);
        break;
    case LOBJ_INFINITE:
        HSD_LObjGetLightVector(lobj, &lobj->lvec);
        PSMTXMultVecSR(view, &lobj->lvec, &lobj->lvec);
        PSVECNormalize(&lobj->lvec, &lobj->lvec);
        break;
    default:
        LOBJ_ASSERT_FAILED(704, LOBJ_ASSERT_ZERO);
    }
    lobj->flags |= LOBJ_SPEC_DIRTY;
    lightmask_specular |= spec_id;
}

/* The hardware lights of an infinite light: a point very far along its direction, no attenuation. */
static inline void setup_infinite_lightobj(PTR(HSD_LObj) lobj, MtxPtr view)
{
    f32 distance = 1048576.0F; /* 2^20 */
    Vec3 position;

    GC_CALL(HSD_LObjGetPosition)(lobj, &position);
    position.x = GC_FMULS(position.x, distance);
    position.y = GC_FMULS(position.y, distance);
    position.z = GC_FMULS(position.z, distance);
    PSMTXMultVec(view, &position, &position);
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_DIFFUSE)) {
        GXInitLightPos(&lobj->lightobj, position.x, position.y, position.z);
        GXInitLightAttn(&lobj->lightobj, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F);
    }
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_SPECULAR))
        GXInitLightPos(&lobj->spec_lightobj, position.x, position.y, position.z);
}

/* The hardware lights of a point light: its colour and position, then its distance attenuation, raw or computed by
 * the GX library from a reference distance and brightness (kept above zero). */
static inline void setup_point_lightobj(PTR(HSD_LObj) lobj, MtxPtr view)
{
    Vec3 position;

    GXInitLightColor(&lobj->lightobj, lobj->color);
    lobj->hw_color = lobj->color;
    GC_CALL(HSD_LObjGetPosition)(lobj, &position);
    PSMTXMultVec(view, &position, &position);
    GXInitLightPos(&lobj->lightobj, position.x, position.y, position.z);
    GXInitLightPos(&lobj->spec_lightobj, position.x, position.y, position.z);
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM)) {
        GXInitLightAttn(&lobj->lightobj, 1.0F, 0.0F, 0.0F, lobj->u.attn.dist_attn_constant,
                        lobj->u.attn.dist_attn_linear, lobj->u.attn.dist_attn_quadratic);
    } else {
        f32 ref_br;
        f32 ref_dist;
        s32 dist_func;

        ref_dist = lobj->u.point.ref_dist;
        ref_br = lobj->u.point.ref_br;
        dist_func = lobj->u.point.dist_func;

        if (GC_FALLS_THROUGH(ref_dist < LOBJ_FLT_EPSILON))
            ref_dist = LOBJ_FLT_EPSILON;
        if (GC_FALLS_THROUGH(ref_br < LOBJ_FLT_EPSILON))
            ref_br = LOBJ_FLT_EPSILON;
        GXInitLightDistAttn(&lobj->lightobj, ref_dist, ref_br, dist_func);
        GXInitLightSpot(&lobj->lightobj, 0.0F, 0);
        GXInitLightDistAttn(&lobj->spec_lightobj, ref_dist, ref_br, dist_func);
    }
}

/* The hardware lights of a spot light: as a point light, with its direction and its cone. */
static inline void setup_spot_lightobj(PTR(HSD_LObj) lobj, MtxPtr view)
{
    Vec3 position;
    Vec3 direction;

    GC_CALL(HSD_LObjGetPosition)(lobj, &position);
    PSMTXMultVec(view, &position, &position);
    HSD_LObjGetLightVector(lobj, &direction);
    PSMTXMultVecSR(view, &direction, &direction);
    PSVECNormalize(&direction, &direction);
    GXInitLightPos(&lobj->lightobj, position.x, position.y, position.z);
    GXInitLightPos(&lobj->spec_lightobj, position.x, position.y, position.z);
    GXInitLightDir(&lobj->lightobj, direction.x, direction.y, direction.z);
    if (GC_FALLS_THROUGH(lobj->flags & LOBJ_RAW_PARAM)) {
        GXInitLightAttn(&lobj->lightobj, lobj->u.attn.angle_attn_constant, lobj->u.attn.angle_attn_linear,
                        lobj->u.attn.angle_attn_quadratic, lobj->u.attn.dist_attn_constant,
                        lobj->u.attn.dist_attn_linear, lobj->u.attn.dist_attn_quadratic);
    } else {
        f32 ref_br;
        f32 ref_dist;
        f32 cutoff;
        s32 spot_func;
        s32 dist_func;

        ref_dist = lobj->u.point.ref_dist;
        ref_br = lobj->u.point.ref_br;
        cutoff = lobj->u.point.cutoff;
        spot_func = lobj->u.point.point_func;
        dist_func = lobj->u.point.dist_func;

        if (GC_FALLS_THROUGH(ref_dist < LOBJ_FLT_EPSILON))
            ref_dist = LOBJ_FLT_EPSILON;
        if (GC_FALLS_THROUGH(ref_br < LOBJ_FLT_EPSILON))
            ref_br = LOBJ_FLT_EPSILON;
        GXInitLightDistAttn(&lobj->lightobj, ref_dist, ref_br, dist_func);
        GXInitLightDistAttn(&lobj->spec_lightobj, ref_dist, ref_br, dist_func);
        GXInitLightSpot(&lobj->lightobj, cutoff, spot_func);
    }
}

/* NonMatching (CodeWarrior): same instructions in the same order; the original keeps the active light table, the view
 * matrix, `parts` and `count` in other saved registers. */
/* Makes the lights of the current list active for a camera, and gives them to the GX library in its view space. The
 * eight GX lights go to the lights in list order, then, while some are left, to the specular part of the lights that
 * have another part too. A light that is only specular uses its own GX light for it. */
void HSD_LObjSetupInit(PTR(HSD_CObj) cobj)
{
    s32 count;
    MtxPtr view = cobj->view_mtx;
    s32 index;
    PTR(HSD_SList) node;
    s32 used_lights = 0;

    lightmask_diffuse = 0;
    lightmask_specular = 0;
    lightmask_attnfunc = 0;
    lightmask_alpha = 0;
    HSD_LObjClearActive();

    for (node = current_lights; GC_FALLS_THROUGH(used_lights < GX_MAX_LIGHT - 1) && GC_TAKEN(node != NULL);
         node = node->next) { /* original: tested at the bottom only */
        PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, node->data);
        u32 parts;
        u32 type;

        if (GC_TAKEN(lobj == NULL) || GC_TAKEN(lobj->flags & LOBJ_HIDDEN))
            continue;
        parts = lobj->flags & (LOBJ_DIFFUSE | LOBJ_SPECULAR | LOBJ_ALPHA);
        type = HSD_LObjGetType(lobj);
        if (GC_TAKEN(parts == 0))
            continue;

        HSD_LObjSetActive(lobj);
        used_lights = nb_active_lights;
        lobj->spec_id = GX_LIGHT_NULL;

        switch (GC_PATH_SWITCH(type, setup_type_path)) {
        case LOBJ_AMBIENT:
            continue;
        case LOBJ_INFINITE:
            setup_infinite_lightobj(lobj, view);
            break;
        case LOBJ_POINT:
            setup_point_lightobj(lobj, view);
            break;
        case LOBJ_SPOT:
            setup_spot_lightobj(lobj, view);
            break;
        }

        if (GC_FALLS_THROUGH(parts & (LOBJ_DIFFUSE | LOBJ_ALPHA)))
            setup_diffuse_lightobj(lobj);
        else if (GC_FALLS_THROUGH(parts & LOBJ_SPECULAR))
            setup_spec_lightobj(lobj, view, lobj->id);
    }

    /* The GX lights ran out before the ambient light was met: look for it in the rest of the list. */
    if (GC_FALLS_THROUGH(HSD_LObjGetActiveByID(GX_LIGHT_AMBIENT) == NULL)) {
        for (; GC_TAKEN(node != NULL); node = node->next) { /* original: tested at the bottom only */
            PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, node->data);

            if (GC_TAKEN(lobj == NULL) || GC_TAKEN(lobj->flags & LOBJ_HIDDEN))
                continue;
            if (GC_TAKEN(HSD_LObjGetType(lobj) != LOBJ_AMBIENT) || GC_TAKEN(!(lobj->flags & (LOBJ_DIFFUSE | LOBJ_ALPHA))))
                continue;
            HSD_LObjSetActive(lobj);
            break;
        }
    }

    count = nb_active_lights;
    for (index = 0; GC_FALLS_THROUGH(used_lights < GX_MAX_LIGHT - 1) && GC_TAKEN(index < count); index++) {
        PTR(HSD_LObj) lobj = HSD_LObjGetActiveByIndex(index); /* original: tested at the bottom only */
        if (GC_FALLS_THROUGH(lobj != NULL) && GC_FALLS_THROUGH(lobj->flags & LOBJ_SPECULAR)
            && GC_FALLS_THROUGH(lobj->flags & (LOBJ_DIFFUSE | LOBJ_ALPHA)))
            setup_spec_lightobj(lobj, view, GC_CALL(HSD_Index2LightID)(used_lights++));
    }

    for (index = 0; GC_TAKEN(index < count); index++) { /* original: tested at the bottom only */
        PTR(HSD_LObj) lobj = HSD_LObjGetActiveByIndex(index);
        if (GC_FALLS_THROUGH(lobj != NULL))
            LOBJ_SETUP_INLINED(lobj, lobj->color, lobj->shininess);
    }
}

/* Takes a light out of the current list, and out of the active light table, dropping the list's reference. */
static inline void HSD_LObjDeleteCurrent(PTR(HSD_LObj) lobj)
{
    PTR(HSD_SList)* link;
    s32 index;

    if (GC_TAKEN(lobj == NULL))
        return;
    for (link = &current_lights; GC_TAKEN(*link != NULL); link = &(*link)->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH((*link)->data == lobj)) {
            for (index = 0; index < GX_MAX_LIGHT; index++) { /* unrolled by the original: no test of the bound */
                if (GC_FALLS_THROUGH(lobj == active_lights[index]))
                    active_lights[index] = NULL;
            }
            *link = HSD_SListRemove(*link);
            HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, lobj));
            return;
        }
    }
}

/* Puts a light in the current list (once), before the first light of a higher priority, with a reference. */
static inline void HSD_LObjAddCurrent(PTR(HSD_LObj) lobj)
{
    PTR(HSD_SList) node;
    PTR(HSD_SList)* link;

    if (GC_TAKEN(lobj == NULL))
        return;
    for (node = current_lights; GC_TAKEN(node != NULL); node = node->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(node->data == lobj)) {
            HSD_LObjDeleteCurrent(lobj);
            break;
        }
    }
    HSD_ObjRefInc(GC_PTR_CAST(HSD_Obj, lobj));
    /* The original reads the new light's priority first (both reads only assert a non-null light). */
    for (link = &current_lights; GC_TAKEN(*link != NULL); link = &(*link)->next) { /* tested at the bottom only */
        if (GC_TAKEN(HSD_LObjGetPriority(GC_PTR_CAST(HSD_LObj, (*link)->data)) > HSD_LObjGetPriority(lobj)))
            break;
    }
    *link = HSD_SListAllocAndPrepend(*link, lobj);
}

/* NonMatching (CodeWarrior): the clearing of the active table is written through a moving pointer in the original. */
/* Replaces the current light list by every light of the list `lobj` (by priority), and clears the active lights
 * [hypothesis on the name: melee has no name for it]. */
void HSD_LObjSetCurrentAll(PTR(HSD_LObj) lobj)
{
    PTR(HSD_LObj) light;

    HSD_LObjClearActive();
    while (GC_TAKEN(current_lights != NULL)) { /* tested at the bottom only */
        HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, current_lights->data));
        current_lights = HSD_SListRemove(current_lights);
    }
    for (light = lobj; GC_TAKEN(light != NULL); light = light->next) /* tested at the bottom only */
        HSD_LObjAddCurrent(light);
}

/* The first light of the current list with the type of `flags`, null if none. */
PTR(HSD_LObj) HSD_LObjGetCurrentByType(u16 flags)
{
    u32 type = flags & LOBJ_TYPE_MASK;
    PTR(HSD_SList) node = current_lights;

    while (GC_TAKEN(node != NULL)) { /* original: tested at the bottom, bne back to the body */
        PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, node->data);
        if (GC_TAKEN(type == (lobj->flags & LOBJ_TYPE_MASK)))
            return lobj;
        node = node->next;
    }
    return NULL;
}

/* Slot of the active light table of a GX light identifier: 0 to 7 for the eight lights, 8 for the ambient light.
 * Any other identifier fails an assertion. */
s32 HSD_LightID2Index(s32 id)
{
    s32 index;

    switch (GC_PATH_SWITCH(id, light_id_to_index_path)) {
    case GX_LIGHT0:
        index = 0;
        break;
    case GX_LIGHT1:
        index = 1;
        break;
    case GX_LIGHT2:
        index = 2;
        break;
    case GX_LIGHT3:
        index = 3;
        break;
    case GX_LIGHT4:
        index = 4;
        break;
    case GX_LIGHT5:
        index = 5;
        break;
    case GX_LIGHT6:
        index = 6;
        break;
    case GX_LIGHT7:
        index = 7;
        break;
    case GX_LIGHT_AMBIENT:
        index = 8;
        break;
    default:
        LOBJ_ASSERT_FAILED(1192, LOBJ_ASSERT_ZERO);
    }
    return index;
}

/* GX light identifier of a slot of the active light table (the reverse of HSD_LightID2Index); none past the last. */
s32 HSD_Index2LightID(u32 index)
{
    switch (GC_PATH_JUMP_TABLE(index, GX_MAX_LIGHT)) {
    case 0:
        return GX_LIGHT0;
    case 1:
        return GX_LIGHT1;
    case 2:
        return GX_LIGHT2;
    case 3:
        return GX_LIGHT3;
    case 4:
        return GX_LIGHT4;
    case 5:
        return GX_LIGHT5;
    case 6:
        return GX_LIGHT6;
    case 7:
        return GX_LIGHT7;
    case 8:
        return GX_LIGHT_AMBIENT;
    default:
        return GX_LIGHT_NULL;
    }
}

/* Sets the light's colour (no test of a missing light, as in the original). */
void HSD_LObjSetColor(PTR(HSD_LObj) lobj, GXColor color)
{
    lobj->color = color;
}

void HSD_LObjGetColor(PTR(HSD_LObj) lobj, PTR(GXColor) color)
{
    *color = lobj->color;
}

void HSD_LObjSetSpot(PTR(HSD_LObj) lobj, f32 cutoff, s32 spot_func)
{
    if (GC_FALLS_THROUGH(lobj != NULL)) {
        lobj->u.point.cutoff = cutoff;
        lobj->u.point.point_func = spot_func;
    }
}

void HSD_LObjSetDistAttn(PTR(HSD_LObj) lobj, f32 ref_dist, f32 ref_br, s32 dist_func)
{
    if (GC_FALLS_THROUGH(lobj != NULL)) {
        lobj->u.point.ref_dist = ref_dist;
        lobj->u.point.ref_br = ref_br;
        lobj->u.point.dist_func = dist_func;
    }
}

static inline void HSD_LObjSetAttnA(PTR(HSD_LObj) lobj, f32 constant, f32 linear, f32 quadratic)
{
    if (lobj == NULL)
        return;
    lobj->u.attn.angle_attn_constant = constant;
    lobj->u.attn.angle_attn_linear = linear;
    lobj->u.attn.angle_attn_quadratic = quadratic;
}

static inline void HSD_LObjSetAttnK(PTR(HSD_LObj) lobj, f32 constant, f32 linear, f32 quadratic)
{
    if (lobj == NULL)
        return;
    lobj->u.attn.dist_attn_constant = constant;
    lobj->u.attn.dist_attn_linear = linear;
    lobj->u.attn.dist_attn_quadratic = quadratic;
}

/* Sets all six raw attenuation coefficients. */
static inline void HSD_LObjSetAttn(PTR(HSD_LObj) lobj, f32 angle_constant, f32 angle_linear, f32 angle_quadratic,
                                   f32 dist_constant, f32 dist_linear, f32 dist_quadratic)
{
    HSD_LObjSetAttnA(lobj, angle_constant, angle_linear, angle_quadratic);
    HSD_LObjSetAttnK(lobj, dist_constant, dist_linear, dist_quadratic);
}

/* Sets the light's position (a world object allocated on first use). */
void HSD_LObjSetPosition(PTR(HSD_LObj) lobj, Vec3* position)
{
    if (GC_FALLS_THROUGH(lobj == NULL))
        LOBJ_ASSERT_FAILED(1391, GC_TEXT(lobj_assert_lobj, "lobj"));
    if (GC_FALLS_THROUGH(lobj->position == NULL)) {
        lobj->position = HSD_WObjAlloc();
        if (GC_FALLS_THROUGH(lobj->position == NULL))
            LOBJ_ASSERT_FAILED(1394, GC_TEXT(lobj_assert_position, "lobj->position"));
    }
    HSD_WObjSetPosition(lobj->position, position);
}

/* The light's position into `position`: 1, or 0 (nothing written) without a light or a position. */
s32 HSD_LObjGetPosition(PTR(HSD_LObj) lobj, PTR(Vec3) position)
{
    if (GC_FALLS_THROUGH(lobj != NULL) && GC_FALLS_THROUGH(lobj->position != NULL)) {
        HSD_WObjGetPosition(lobj->position, position);
        return 1;
    }
    return 0;
}

/* Sets the light's point of interest (a world object allocated on first use). */
void HSD_LObjSetInterest(PTR(HSD_LObj) lobj, Vec3* interest)
{
    if (GC_FALLS_THROUGH(lobj == NULL))
        LOBJ_ASSERT_FAILED(1427, GC_TEXT(lobj_assert_lobj, "lobj"));
    if (GC_FALLS_THROUGH(lobj->interest == NULL)) {
        lobj->interest = HSD_WObjAlloc();
        if (GC_FALLS_THROUGH(lobj->interest == NULL))
            LOBJ_ASSERT_FAILED(1430, GC_TEXT(lobj_assert_interest, "lobj->interest"));
    }
    HSD_WObjSetPosition(lobj->interest, interest);
}

/* The light's point of interest into `interest`: 1, or 0 (nothing written) without a light or an interest. */
s32 HSD_LObjGetInterest(PTR(HSD_LObj) lobj, PTR(Vec3) interest)
{
    if (GC_FALLS_THROUGH(lobj != NULL) && GC_FALLS_THROUGH(lobj->interest != NULL)) {
        HSD_WObjGetPosition(lobj->interest, interest);
        return 1;
    }
    return 0;
}

#if GC_ORIGINAL_COMPILER
s32 hsdIsDescendantOf(PTR(void) info, PTR(void) ancestor_info);

/* RECONSTRUCTED_STRIPPED: removed by the original linker; rebuilt for the original compiler only, body limited to the
 * assertion its string imposes [hypothesis] (same string in GGTE01 and GGTP01; the line is not known). Name from
 * doldecomp/melee (names only). */
void HSD_LObjSetDefaultClass(PTR(HSD_LObjInfo) info)
{
    if (!hsdIsDescendantOf(info, &hsdLObj))
        LOBJ_ASSERT_FAILED(0, "hsdIsDescendantOf(info, &hsdLObj)");
}
#endif

/* Class of the new lights: the default class if one is set, else the light class. */
static inline PTR(HSD_LObjInfo) HSD_LObjGetDefaultClass(void)
{
    return default_class ? default_class : GC_ADDRESS_OF(hsdLObj);
}

static PTR(HSD_LObj) HSD_LObjAlloc(void)
{
    PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, hsdNew(GC_PTR_CAST(HSD_ClassInfo, HSD_LObjGetDefaultClass())));
    if (lobj == NULL)
        LOBJ_ASSERT_FAILED(1500, GC_TEXT(lobj_assert_new, "new"));
    return lobj;
}

PTR(HSD_WObj) HSD_LObjGetPositionWObj(PTR(HSD_LObj) lobj)
{
    if (GC_FALLS_THROUGH(lobj != NULL))
        return lobj->position;
    return NULL;
}

PTR(HSD_WObj) HSD_LObjGetInterestWObj(PTR(HSD_LObj) lobj)
{
    if (GC_FALLS_THROUGH(lobj != NULL))
        return lobj->interest;
    return NULL;
}

/* Gives the light another position object, dropping its reference to the old one. */
static inline void HSD_LObjSetPositionWObj(PTR(HSD_LObj) lobj, PTR(HSD_WObj) wobj)
{
    if (lobj == NULL)
        return;
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, lobj->position));
    lobj->position = wobj;
}

static inline void HSD_LObjSetInterestWObj(PTR(HSD_LObj) lobj, PTR(HSD_WObj) wobj)
{
    if (lobj == NULL)
        return;
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, lobj->interest));
    lobj->interest = wobj;
}

/* Loads a light from its description (the light class's `load`): colour, flags, then by type its position and
 * interest objects and its attenuation (raw coefficients when the description has LOBJ_LIGHT_ATTN). An unknown type
 * is reported, then stops the game. */
s32 LObjLoad(PTR(HSD_LObj) lobj, PTR(HSD_LightDesc) desc)
{
    HSD_LObjSetColor(lobj, desc->color);
    HSD_LObjSetFlags(lobj, desc->flags);
    switch (desc->flags & LOBJ_TYPE_MASK) {
    case LOBJ_AMBIENT:
        break;
    case LOBJ_INFINITE:
        HSD_LObjSetPositionWObj(lobj, HSD_WObjLoadDesc(desc->position));
        break;
    case LOBJ_POINT:
        HSD_LObjSetPositionWObj(lobj, HSD_WObjLoadDesc(desc->position));
        if (desc->attnflags & LOBJ_LIGHT_ATTN) {
            HSD_LObjSetFlags(lobj, LOBJ_RAW_PARAM);
            HSD_LObjSetAttnK(lobj, desc->u.attn->dist_attn_constant, desc->u.attn->dist_attn_linear,
                             desc->u.attn->dist_attn_quadratic);
        } else {
            HSD_LObjSetDistAttn(lobj, desc->u.point->ref_dist, desc->u.point->ref_br, desc->u.point->dist_func);
        }
        break;
    case LOBJ_SPOT:
        HSD_LObjSetPositionWObj(lobj, HSD_WObjLoadDesc(desc->position));
        HSD_LObjSetInterestWObj(lobj, HSD_WObjLoadDesc(desc->interest));
        if (desc->attnflags & LOBJ_LIGHT_ATTN) {
            HSD_LObjSetFlags(lobj, LOBJ_RAW_PARAM);
            HSD_LObjSetAttn(lobj, desc->u.attn->angle_attn_constant, desc->u.attn->angle_attn_linear,
                            desc->u.attn->angle_attn_quadratic, desc->u.attn->dist_attn_constant,
                            desc->u.attn->dist_attn_linear, desc->u.attn->dist_attn_quadratic);
        } else {
            HSD_LObjSetDistAttn(lobj, desc->u.spot->ref_dist, desc->u.spot->ref_br, desc->u.spot->dist_func);
            HSD_LObjSetSpot(lobj, desc->u.spot->cutoff, desc->u.spot->point_func);
        }
        break;
    default:
        OSReport(GC_TEXT(lobj_unexpected_flags, "unexpected lightdesc flags (%x)\n"), desc->flags);
        HSD_Panic(GC_TEXT(lobj_file, "lobj.c"), 1632, GC_TEXT(lobj_empty_message, ""));
        break;
    }
    return 0;
}

/* Makes the lights of a description list (each of the class its description names, else of the default class),
 * linked in the same order; returns the first. */
PTR(HSD_LObj) HSD_LObjLoadDesc(PTR(HSD_LightDesc) desc)
{
    PTR(HSD_LObj) first;
    PTR(HSD_LObj)* link = &first;

    for (; desc != NULL; desc = desc->next) {
        PTR(HSD_ClassInfo) info;

        if (desc->class_name == NULL || (info = hsdSearchClassInfo(desc->class_name)) == NULL) {
            *link = HSD_LObjAlloc();
        } else {
            *link = GC_PTR_CAST(HSD_LObj, hsdNew(info));
            if (*link == NULL)
                LOBJ_ASSERT_FAILED(1666, GC_TEXT(lobj_assert_link, "*p"));
        }
        GC_PTR_CAST(HSD_LObjInfo, (*link)->parent.parent.class_info)->load(*link, desc);
        link = &(*link)->next;
    }
    *link = NULL;
    return first;
}

/* Gives a light its animation, and its position and interest objects theirs (the light's previous animation
 * removed). */
void HSD_LObjAddAnim(PTR(HSD_LObj) lobj, PTR(HSD_LightAnim) anim)
{
    if (lobj == NULL)
        return;
    if (anim != NULL) {
        if (lobj->aobj != NULL)
            HSD_AObjRemove(lobj->aobj);
        lobj->aobj = HSD_AObjLoadDesc(anim->aobjdesc);
        HSD_WObjAddAnim(HSD_LObjGetPositionWObj(lobj), anim->position_anim);
        HSD_WObjAddAnim(HSD_LObjGetInterestWObj(lobj), anim->interest_anim);
    }
}

/* Releases a light (the light class's `release`): its animation, its references to its position and interest
 * objects, then what the parent class releases. */
void LObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_LObj) lobj = GC_PTR_CAST(HSD_LObj, object);

    HSD_AObjRemove(lobj->aobj);
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, HSD_LObjGetPositionWObj(lobj)));
    HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, HSD_LObjGetInterestWObj(lobj)));
    hsdLObj.parent.head.parent->release(object);
}

/* Forgets what refers to a class being forgotten (the light class's `amnesia`): the default class, the current
 * light list for the light class itself; then the parent class's. */
void LObjAmnesia(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(info == GC_PTR_CAST(HSD_ClassInfo, default_class)))
        default_class = NULL;
    if (GC_FALLS_THROUGH(info == GC_ADDRESS_OF(hsdLObj.parent)))
        current_lights = NULL;
    hsdLObj.parent.head.parent->amnesia(info);
}

/* Sets up the light class: a child of the object class, and its functions. */
void LObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdLObj.parent), GC_ADDRESS_OF(hsdObj),
                     GC_TEXT(lobj_library_name, "sysdolphin_base_library"),
                     GC_TEXT(lobj_class_name, "hsd_lobj"), sizeof(HSD_LObjInfo), sizeof(HSD_LObj));
    hsdLObj.parent.release = GC_GUEST_FUNCTION(lobj_release_function, LObjRelease);
    hsdLObj.parent.amnesia = GC_GUEST_FUNCTION(lobj_amnesia_function, LObjAmnesia);
    hsdLObj.load = GC_GUEST_FUNCTION(lobj_load_function, LObjLoad);
    hsdLObj.update = GC_GUEST_FUNCTION(lobj_update_function, LObjUpdateFunc);
}
