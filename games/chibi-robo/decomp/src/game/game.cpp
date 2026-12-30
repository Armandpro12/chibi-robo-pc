// The game's main C++ unit (game/game.cpp): constructors of its base classes (game.h), the setters of a joint's
// translation, rotation and scale, small methods of the camera, the light, the camera actions and the interpolations,
// and the start of the disc and auxiliary memory libraries.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through game_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. A constructor's
// steps (GC_CONSTRUCT, GC_SET_VTABLE) are the ones the original compiler adds on its own, in its order. Names: classes
// from the game's type descriptors (RTTI); Class_Method names say what the function was seen to do [hypothesis], the
// numbers in the camera actions' names are the place in their vtable or in the object. HSD, SDK and C library names are
// the libraries'. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "game.h"
#include "main_game.h"
#include "xobj_constructors.h"
#include "xobjlight.h"
#include "xobjmap.h"

class CScrnFade; // the class of a function that does nothing: nothing of it is read here

#if GC_ORIGINAL_COMPILER
extern "C" {
// Methods of the unit, under the names of the tables.
s32 CGame_GetMode8(CGame* game);
CCamera* GetMotionCamera(CGame* game);
s32 CGame_GetWordBeforeFlags(CGame* game);
CCamera* CGame_GetCamera(CGame* game);
u32* CGame_GetMember14(CGame* game);
void XObj_NoOp46(XObj* object);
void CLight_SetPosition(CLight* light, f32 x, f32 y, f32 z);
void CCamera_SetVecA4(CCamera* camera, f32 x, f32 y, f32 z);
CVec CVec_Add(const CVec* vec, const Vec* other);
CVec CVec_Scale(const CVec* vec, f32 scale);
void CGame_ListActiveObjects(CGame* game);
void CGame_SelectLights(CGame* game);
void CCamera_SetScissor(CCamera* camera, u16 left, u16 right, u16 top, u16 bottom);
void CCamera_SetViewport(CCamera* camera, f32 left, f32 right, f32 top, f32 bottom);
void CScrnFade_NoOp1(CScrnFade* fade);
void CCamera_SetFov(CCamera* camera, f32 fov);
void CCamera_SetFloatE4(CCamera* camera, f32 value);
void FbSubwin_Clear(FbSubwin* window);
void CCamera_SetVec94(CCamera* camera, f32 x, f32 y, f32 z);
void FbMirror_NoOp1(FbMirror* mirror);
f32 CCameraActionArea_GetGlobalDistance(CCameraAction* action);
void CCameraActionAnim_NoOp1(CCameraAction* action);
void CCameraActionDefault_NoOp5(CCameraAction* action);
void CCameraActionAnim_NoOp6(CCameraAction* action);
void CCameraAction_SetVecA(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetVecB(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetVecC(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetFloat30(CCameraAction* action, f32 value);
void CCameraAction_SetFloat34(CCameraAction* action, f32 value);
s32 CCameraAction_ReturnZero18(CCameraAction* action);
s32 CCameraAction_GetResult(CCameraAction* action);
f32 CCameraAction_GetConstant20(CCameraAction* action);
s32 CCameraAction_ReturnZero21(CCameraAction* action);
s32 CInterpolationEaseOutDivide_Start(CInterpolationEaseOutDivide* interpolation, f32 value, f32 target, f32 divisor);
s32 CInterpolationEaseOutDivide_Update(CInterpolationEaseOutDivide* interpolation);
f32 CInterpolationEaseOutDivide_GetValue(CInterpolationEaseOutDivide* interpolation);
void CJObj_SetTranslate(CJObj* object, const Vec* translate, s32 force);
void CJObj_SetScaleXYZ(CJObj* object, f32 x, f32 y, f32 z, s32 force);
void CJObj_SetScale(CJObj* object, const Vec* scale, s32 force);
void CJObj_SetRotation(CJObj* object, const Vec* rotate, s32 force);
void CLight_SetInterest(CLight* light, f32 x, f32 y, f32 z);
void CCamera_SetScale(CCamera* camera, f32 x, f32 y, f32 z);
void CCamera_SetVecB4(CCamera* camera, f32 x, f32 y, f32 z);
void init_dvd(void);
void init_aram(void);
void vi_draw_done_xfb(s32 idx);

// Functions of the SDK and of the HSD library this unit calls.
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSVECAdd(const Vec* vec, const Vec* other, Vec* result);
void PSVECScale(const Vec* vec, Vec* result, f32 scale);
s32 DVDSetAutoFatalMessaging(s32 enable);
s32 DVDChangeDir(const char* path);
u32 ARInit(u32* block_table, u32 block_count);
void ARQInit(void);
void HSD_LObjSetInterest(HSD_LObj* lobj, Vec* interest);
void HSD_LObjSetPosition(HSD_LObj* lobj, Vec* position);
void HSD_CObjSetFov(HSD_CObj* cobj, f32 fov);
void HSD_CObjSetScissorx4(HSD_CObj* cobj, u16 left, u16 right, u16 top, u16 bottom);
void HSD_CObjSetViewportfx4(HSD_CObj* cobj, f32 left, f32 right, f32 top, f32 bottom);
void HSD_CObjSetProjectionType(HSD_CObj* cobj, u8 projection_type);
void HSD_ShadowSetActive(HSD_Shadow* shadow, s32 active);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
void HSD_VIDrawDoneXFB(s32 idx);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void __assert(const char* file, s32 line, const char* expression);
}

// Zero-initialised data of the unit.
extern Vec vec_zero_template;
extern GameWork game_work;
extern u32 aram_block_table[8];
#endif

// Operations gcsrc.h has no name for: a * c + b with one rounding (fmadds), the single quotient (fdivs).
#if GC_ORIGINAL_COMPILER
#define GAME_FMADDS(a, c, b) ((a) * (c) + (b))
#define GAME_FDIVS(a, b) ((a) / (b))
#else
#define GAME_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define GAME_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

// Flags of an HSD joint: the first two are jobj.h's; the names of the others come from their effect here [hypothesis].
#define JOBJ_MTX_DIRTY 0x00000040u    // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u // its matrix is set by the game, never computed
#define JOBJ_ROTATE_IS_QUATERNION 0x00020000u // its rotation is a quaternion, otherwise three angles
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u     // a new scale, rotation or translation does not change its matrix

// Flags of the state of an object [hypothesis on the names, from the lists they decide].
#define OBJECT_STATUS_ACTIVE 1
#define OBJECT_STATUS_LISTED_FIRST 0x4000

// The kind of projection of an HSD camera, by its number in sysdolphin/baselib/cobj.h.
#define PROJ_ORTHO 3

// Declares the local CVec `name`, a copy of `*vec` made by the copy constructor the original compiler adds: the three
// components as words, then the vtable pointer. Its address may be given to other code.
#if GC_ORIGINAL_COMPILER
#define LOCAL_VEC_COPY(name, vec) CVec name(*(vec))
#else
#define LOCAL_VEC_COPY(name, vec)                                                                                      \
    GC_GUEST_LOCAL(CVec, name);                                                                                        \
    static_cast<Vec&>(name) = *(vec);                                                                                  \
    GC_CONSTRUCT(CVec, name)
#endif

// --- the game's state -----------------------------------------------------------------------------------------------

// __dt__4CVecFv comes before these functions: the original compiler makes it (game_exports.cpp has clang's).

static inline bool IsInRange(s32 value, s32 first, s32 end)
{
    return GC_FALLS_THROUGH(value >= first) && GC_FALLS_THROUGH(value < end);
}

static inline bool IsEitherWordInRange(PTR(CGame) game)
{
    bool in_range = false;
    if (GC_TAKEN(IsInRange(game->word_472c, 1, 15)) || GC_FALLS_THROUGH(IsInRange(game->word_4930, 1, 23)))
        in_range = true;
    return in_range;
}

// 1 when one of two numbers is in its range, otherwise 2 [hypothesis on the name: what the numbers are is not known].
s32 CGame_GetMode8(PTR(CGame) game)
{
    return IsEitherWordInRange(game) ? 1 : 2;
}

PTR(CCamera) GetMotionCamera(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->motion_camera);
}

s32 CGame_GetWordBeforeFlags(PTR(CGame) game)
{
    return game->word_before_flags;
}

PTR(CCamera) CGame_GetCamera(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->camera);
}

PTR(BE(u32)) CGame_GetMember14(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->member_14);
}

// A virtual function with nothing to do in the base class.
void XObj_NoOp46(PTR(XObj) object)
{
}

// --- light, camera and vectors --------------------------------------------------------------------------------------

// Moves the light. The object starts with its HSD light object.
void CLight_SetPosition(PTR(CLight) light, f32 x, f32 y, f32 z)
{
    light->vec_a.Set(x, y, z);
    HSD_LObjSetPosition(GC_PTR_CAST(HSD_LObj, light), GC_ADDRESS_OF(light->vec_a));
}

void CCamera_SetVecA4(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_b.Set(x, y, z);
}

// The sum of two vectors, computed in a copy of the first one.
CVec CVec_Add(PTR(const CVec) vec, PTR(const Vec) other)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECAdd(GC_ADDRESS_OF(result), other, GC_ADDRESS_OF(result));
    return result;
}

CVec CVec_Scale(PTR(const CVec) vec, f32 scale)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECScale(GC_ADDRESS_OF(result), GC_ADDRESS_OF(result), scale);
    return result;
}

// --- objects and lights of the scene --------------------------------------------------------------------------------

// Lists the active objects of the scene in the first group, each one with its number: first the ones with the flag
// OBJECT_STATUS_LISTED_FIRST, then the others. Two special objects come last, without a number.
void CGame_ListActiveObjects(PTR(CGame) game)
{
    s32 count = 0;
    s32 i;
    for (i = 0; GC_TAKEN(i < game->object_count); i++) {
        PTR(XObj) object = game->objects[i];
        if (GC_FALLS_THROUGH(object != game->object_bc) && GC_FALLS_THROUGH(object != game->object_94) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_LISTED_FIRST) != 0)) {
            game->object_groups[0].objects[count] = object;
            game->object_groups[0].shorts[count] = i;
            count++;
        }
    }
    for (i = 0; GC_TAKEN(i < game->object_count); i++) {
        PTR(XObj) object = game->objects[i];
        if (GC_FALLS_THROUGH(object != game->object_bc) && GC_FALLS_THROUGH(object != game->object_94) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_LISTED_FIRST) == 0)) {
            game->object_groups[0].objects[count] = object;
            game->object_groups[0].shorts[count] = i;
            count++;
        }
    }
    if (GC_FALLS_THROUGH((game->object_bc->status.flags & OBJECT_STATUS_ACTIVE) != 0))
        game->object_groups[0].objects[count++] = game->object_bc;
    if (GC_FALLS_THROUGH((game->object_94->status.flags & OBJECT_STATUS_ACTIVE) != 0))
        game->object_groups[0].objects[count++] = game->object_94;
    game->object_groups[0].count = count;
}

// The first light of an object that holds lights, or null when it has none.
static inline PTR(CLight) FirstMapLight(PTR(XObjMap) map)
{
    return GC_FALLS_THROUGH(map->light_count > 0) ? GC_ADDRESS_OF(map->lights[0]) : NULL;
}

static inline PTR(CLight) FirstObjectLight(PTR(XObjLight) object)
{
    return GC_FALLS_THROUGH(object->light_count > 0) ? GC_ADDRESS_OF(object->lights[0]) : NULL;
}

static inline bool HasActiveShadow(PTR(CLight) light)
{
    return GC_FALLS_THROUGH(light->shadow.hsd_shadow != NULL) && GC_FALLS_THROUGH(light->shadow.in_use != 0);
}

// Chooses the lights of the scene: those of the map, otherwise those of the light object, otherwise the game's own
// ones. With lights of the scene, the cameras of their shadows become orthographic and the shadows of the game's own
// lights stop.
void CGame_SelectLights(PTR(CGame) game)
{
    PTR(CLight) light;
    game->lights_in_use = NULL;
    PTR(XObjMap) map = GC_PTR_CAST(XObjMap, game->object_d0);
    if (GC_FALLS_THROUGH((map->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
        GC_FALLS_THROUGH(FirstMapLight(map) != NULL)) {
        game->lights_in_use = FirstMapLight(GC_PTR_CAST(XObjMap, game->object_d0));
    } else {
        PTR(XObjLight) object = GC_PTR_CAST(XObjLight, game->object_a8);
        if (GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0))
            game->lights_in_use = FirstObjectLight(object);
    }
    if (GC_FALLS_THROUGH(game->lights_in_use != NULL)) {
        for (light = game->lights_in_use; GC_TAKEN(light != NULL); light = light->next) {
            if (GC_FALLS_THROUGH(HasActiveShadow(light)))
                HSD_CObjSetProjectionType(light->shadow.hsd_shadow->camera, PROJ_ORTHO);
        }
        for (light = GC_ADDRESS_OF(game->lights[0]); GC_TAKEN(light != NULL); light = light->next) {
            if (GC_FALLS_THROUGH(HasActiveShadow(light)))
                HSD_ShadowSetActive(light->shadow.hsd_shadow, light->shadow.in_use = 0);
        }
    } else {
        game->lights_in_use = GC_ADDRESS_OF(game->lights[0]);
    }
}

// --- camera, effects on the screen ----------------------------------------------------------------------------------

// The part of the screen the camera draws in. A CCamera starts with its HSD camera object.
void CCamera_SetScissor(PTR(CCamera) camera, u16 left, u16 right, u16 top, u16 bottom)
{
    HSD_CObjSetScissorx4(GC_PTR_CAST(HSD_CObj, camera), left, right, top, bottom);
}

void CCamera_SetViewport(PTR(CCamera) camera, f32 left, f32 right, f32 top, f32 bottom)
{
    HSD_CObjSetViewportfx4(GC_PTR_CAST(HSD_CObj, camera), left, right, top, bottom);
}

void CScrnFade_NoOp1(PTR(CScrnFade) fade)
{
}

void CCamera_SetFov(PTR(CCamera) camera, f32 fov)
{
    camera->fov = fov;
    HSD_CObjSetFov(GC_PTR_CAST(HSD_CObj, camera), fov);
}

void CCamera_SetFloatE4(PTR(CCamera) camera, f32 value)
{
    camera->float_e4 = value;
}

void FbSubwin_Clear(PTR(FbSubwin) window)
{
    window->word_124 = 0;
    window->float_130 = 0.0f;
}

void CCamera_SetVec94(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_a.Set(x, y, z);
}

void FbMirror_NoOp1(PTR(FbMirror) mirror)
{
}

// --- camera actions -------------------------------------------------------------------------------------------------

// The distance all the area actions share, kept in the game's state.
f32 CCameraActionArea_GetGlobalDistance(PTR(CCameraAction) action)
{
    return game_work.camera_area_distance;
}

// Virtual functions with nothing to do in these classes.
void CCameraActionAnim_NoOp1(PTR(CCameraAction) action)
{
}

void CCameraActionDefault_NoOp5(PTR(CCameraAction) action)
{
}

void CCameraActionAnim_NoOp6(PTR(CCameraAction) action)
{
}

// Set the action's three vectors.
void CCameraAction_SetVecA(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_a.Set(x, y, z);
}

void CCameraAction_SetVecB(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_b.Set(x, y, z);
}

void CCameraAction_SetVecC(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_c.Set(x, y, z);
}

// Set the action's two numbers.
void CCameraAction_SetFloat30(PTR(CCameraAction) action, f32 value)
{
    action->float_a = value;
}

void CCameraAction_SetFloat34(PTR(CCameraAction) action, f32 value)
{
    action->float_b = value;
}

// Default answers of the virtual functions the actions may override.
s32 CCameraAction_ReturnZero18(PTR(CCameraAction) action)
{
    return 0;
}

s32 CCameraAction_GetResult(PTR(CCameraAction) action)
{
    return action->result;
}

f32 CCameraAction_GetConstant20(PTR(CCameraAction) action)
{
    return 12.0f;
}

s32 CCameraAction_ReturnZero21(PTR(CCameraAction) action)
{
    return 0;
}

// --- interpolation by division --------------------------------------------------------------------------------------

// Starts from `value` toward `target`. Returns 0, with nothing changed, if `divisor` is not positive, else 1.
s32 CInterpolationEaseOutDivide_Start(PTR(CInterpolationEaseOutDivide) interpolation, f32 value, f32 target,
                                      f32 divisor)
{
    if (GC_FALLS_THROUGH(divisor <= 0.0f))
        return 0;
    interpolation->value = value;
    interpolation->target = target;
    interpolation->divisor = divisor;
    return 1;
}

// One step toward the target. Returns 1 once the value moves by less than a thousandth, else 0.
s32 CInterpolationEaseOutDivide_Update(PTR(CInterpolationEaseOutDivide) interpolation)
{
    f32 divisor = interpolation->divisor;
    f32 previous = interpolation->value;
    if (GC_FALLS_THROUGH(divisor > 0.0f))
        interpolation->value =
            GAME_FDIVS(GAME_FMADDS(previous, GC_FSUBS(divisor, 1.0f), interpolation->target), divisor);
    if (GC_FALLS_THROUGH(GC_FRSP(GC_FABS(GC_FSUBS(interpolation->value, previous))) < 0.001f))
        return 1;
    return 0;
}

f32 CInterpolationEaseOutDivide_GetValue(PTR(CInterpolationEaseOutDivide) interpolation)
{
    return interpolation->value;
}

// --- game objects: the joint and its transformation -----------------------------------------------------------------

// The compiler destroys the members, last one first, and frees the memory for a `delete`. Under clang, the same steps
// are written out in game_exports.cpp.
#if GC_ORIGINAL_COMPILER
CJObj::~CJObj()
{
}
#endif

// jobj.h's inline functions, as this unit's functions use them (the texts and line numbers of their assertions are
// jobj.h's).
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), line, GC_TEXT(game_jobj, "jobj"));
}

static inline bool HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj)
{
    AssertJObj(jobj, 605);
    return GC_FALLS_THROUGH(!(jobj->flags & JOBJ_USER_DEF_MTX)) && GC_FALLS_THROUGH(jobj->flags & JOBJ_MTX_DIRTY);
}

static inline void HSD_JObjSetMtxDirty(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(!HSD_JObjMtxIsDirty(jobj)))
        HSD_JObjSetMtxDirtySub(jobj);
}

// After a change of the joint's scale, rotation or translation.
static inline void SRTChanged(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        HSD_JObjSetMtxDirty(jobj);
}

static inline void HSD_JObjSetTranslate(PTR(HSD_JObj) jobj, PTR(Vec) translate)
{
    AssertJObj(jobj, 937);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 938, GC_TEXT(game_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, PTR(Vec) scale)
{
    AssertJObj(jobj, 790);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 791, GC_TEXT(game_scale, "scale"));
    jobj->scale.x = scale->x;
    jobj->scale.y = scale->y;
    jobj->scale.z = scale->z;
    SRTChanged(jobj);
}

// The rest of the joint's rotation setter, after its assertions.
static inline void StoreRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    jobj->rotate.x = rotate->x;
    jobj->rotate.y = rotate->y;
    jobj->rotate.z = rotate->z;
    jobj->rotate.w = rotate->w;
    SRTChanged(jobj);
}

// Moves the object: its own copy, then its joint. Nothing is done when it is there already, unless `force`.
void CJObj_SetTranslate(PTR(CJObj) object, PTR(const Vec) translate, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->translate.DiffersFrom(*translate))) {
        object->translate.CopyFrom(*translate);
        HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
    }
}

// The original builds the vector to compare from a zero one, then sets its three components.
static inline bool ScaleDiffersFrom(PTR(CJObj) object, f32 x, f32 y, f32 z)
{
    Vec scale = vec_zero_template;
    scale.Set(x, y, z);
    return object->scale.DiffersFrom(scale);
}

// Scales the object, as CJObj_SetTranslate moves it.
void CJObj_SetScaleXYZ(PTR(CJObj) object, f32 x, f32 y, f32 z, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(ScaleDiffersFrom(object, x, y, z))) {
        object->scale.Set(x, y, z);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

void CJObj_SetScale(PTR(CJObj) object, PTR(const Vec) scale, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->scale.DiffersFrom(*scale))) {
        object->scale.CopyFrom(*scale);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 657, GC_TEXT(game_rotate, "rotate"));
    StoreRotation(jobj, rotate);
}

// The same with a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    StoreRotation(jobj, rotate);
}

// Turns the object, as CJObj_SetTranslate moves it; the angles are converted for a joint that holds a quaternion. For a
// joint that holds angles, the original copies four words: the joint's fourth one, unused, receives the vtable pointer
// that follows the angles.
void CJObj_SetRotation(PTR(CJObj) object, PTR(const Vec) rotate, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->rotate.DiffersFrom(*rotate))) {
        object->rotate.CopyFrom(*rotate);
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_ROTATE_IS_QUATERNION)) {
            GC_GUEST_LOCAL(Quaternion, quaternion);
            EulerToQuat(GC_ADDRESS_OF(object->rotate), GC_ADDRESS_OF(quaternion));
            HSD_JObjSetRotationFromLocal(object->jobj, GC_ADDRESS_OF(quaternion));
        } else {
            HSD_JObjSetRotation(object->jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(object->rotate)));
        }
    }
}

// --- constructors ---------------------------------------------------------------------------------------------------

// The inline constructors of the bases and members first: the original has no function for them, or only the copy of an
// inline one (CTexObj, CFile). Those of CVec, CCamera and CInterpolationEaseInOut, which other units inline too, are
// in game.h; those of XObj, its bases and its members are in xobj_constructors.h.
inline GC_CONSTRUCTOR_OF(CTexObj)
{
    GC_SET_VTABLE(CTexObj_vtable);
}

// No file is open; the first ReadEx starts a read (state 1).
inline GC_CONSTRUCTOR_OF(CFile)
{
    GC_SET_VTABLE(CFile_vtable);
    archive = NULL;
    entry_num = -1;
    buffer = NULL;
    status = 0;
    state = 1;
}

inline GC_CONSTRUCTOR_OF(CColor)
{
    GC_SET_VTABLE(CColor_vtable);
}

inline GC_CONSTRUCTOR_OF(CShadow)
{
    GC_SET_VTABLE(CShadow_vtable);
    GC_CONSTRUCT(CCamera, camera);
    in_use = 0;
    hsd_shadow = 0;
}

inline GC_CONSTRUCTOR_OF(PrimitiveImage)
{
    GC_CONSTRUCT(CTexObj, texture);
}

inline GC_CONSTRUCTOR_OF(CPrimitive)
{
    GC_CONSTRUCT(PrimitiveImage, *this);
    GC_SET_VTABLE(CPrimitive_vtable);
}

inline GC_CONSTRUCTOR_OF(CFbTexEff)
{
    GC_SET_VTABLE(CFbTexEff_vtable);
    GC_CONSTRUCT(CTexObj, texture);
}

inline GC_CONSTRUCTOR_OF(FbMirror)
{
    GC_CONSTRUCT(CFbTexEff, *this);
    GC_SET_VTABLE(FbMirror_vtable);
    GC_CONSTRUCT(CCamera, camera);
}

// The constructors of the unit, in the original's order.
GC_CONSTRUCTOR_OF(FbMirrorEx)
{
    GC_CONSTRUCT(FbMirror, *this);
    GC_SET_VTABLE(FbMirrorEx_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationNone)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationNone_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationEaseOutDivide)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationEaseOutDivide_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationEaseOut)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationEaseOut_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationLinear)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationLinear_vtable);
}

GC_CONSTRUCTOR_OF(CSprite)
{
    GC_CONSTRUCT(CPrimitive, *this);
    GC_SET_VTABLE(CSprite_vtable);
}

GC_CONSTRUCTOR_OF(CursorHolder)
{
    GC_CONSTRUCT_CALL(Cursor, cursor);
}

GC_CONSTRUCTOR_OF(Cursor)
{
    GC_CONSTRUCT_CALL(XObj, *this);
    GC_SET_VTABLE(Cursor_vtable);
}

GC_CONSTRUCTOR_OF(CObjArchive)
{
    GC_SET_VTABLE(CObjArchive_vtable);
    GC_CONSTRUCT(CFile, file);
    loaded = 0;
}

GC_CONSTRUCTOR_OF(CGenerator)
{
    GC_SET_VTABLE(CGenerator_vtable);
    id = -1;
    generator = 0;
}

GC_CONSTRUCTOR_OF(MenuEx)
{
    GC_SET_VTABLE(MenuEx_vtable);
    GC_CONSTRUCT_CALL(MenuCursor, cursor);
}

GC_CONSTRUCTOR_OF(MenuCursor)
{
    GC_CONSTRUCT_CALL(Cursor, *this);
    GC_SET_VTABLE(MenuCursor_vtable);
}

GC_CONSTRUCTOR_OF(CLight)
{
    GC_SET_VTABLE(CLight_vtable);
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, interest);
    GC_CONSTRUCT(CVec, vec_b);
    GC_CONSTRUCT(CColor, color_a);
    GC_CONSTRUCT(CColor, color_b);
    GC_CONSTRUCT(CShadow, shadow);
}

GC_CONSTRUCTOR_OF(CStopwatch)
{
    GC_SET_VTABLE(CStopwatch_vtable);
}

GC_CONSTRUCTOR_OF(CGsChannel)
{
    GC_SET_VTABLE(CGsChannel_vtable);
}

GC_CONSTRUCTOR_OF(CGsTevStage)
{
    GC_SET_VTABLE(CGsTevStage_vtable);
}

// Constructed when the program starts: under the original compiler, by the function it makes for the unit's global
// objects (__sinit_game_cpp).
#if GC_ORIGINAL_COMPILER
GameRecord game_record;
#else
static void construct_game_record()
{
    GC_CONSTRUCT(GameRecord, game_record);
}
#endif

// --- light and camera -----------------------------------------------------------------------------------------------

// Aims the light at a point. The object starts with its HSD light object.
void CLight_SetInterest(PTR(CLight) light, f32 x, f32 y, f32 z)
{
    light->interest.Set(x, y, z);
    HSD_LObjSetInterest(GC_PTR_CAST(HSD_LObj, light), GC_ADDRESS_OF(light->interest));
}

// Sets the camera's scale and the matrix made from it.
void CCamera_SetScale(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->scale.Set(x, y, z);
    PSMTXScale(GC_ADDRESS_OF(camera->scale_matrix), x, y, z);
}

void CCamera_SetVecB4(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_c.Set(x, y, z);
}

// --- start of the libraries, display --------------------------------------------------------------------------------

// The game's files are read from this directory of the disc; the SDK shows the disc errors itself.
void init_dvd(void)
{
    DVDSetAutoFatalMessaging(1);
    DVDChangeDir(GC_TEXT(game_qp, "/qp/"));
}

// Auxiliary memory, with room for 8 allocated blocks, and its transfer queue.
void init_aram(void)
{
    ARInit(aram_block_table, 8);
    ARQInit();
}

// The image of the external frame buffer `idx` is drawn.
void vi_draw_done_xfb(s32 idx)
{
    HSD_VIDrawDoneXFB(idx);
}

#if GC_ORIGINAL_COMPILER
// Not a function of the original. The original holds a copy of these inline constructors because functions not
// decompiled yet construct arrays of their objects [hypothesis]; until they are, this makes the compiler emit the
// copies, so that they are compared. Scaffolding: to be removed when the functions that construct these arrays are
// decompiled, since they will make the compiler emit the copies themselves.
void EmitInlineConstructors(s32 count)
{
    new CInterpolationEaseInOut[count];
    new CTexObj[count];
    new CVec[count];
    new CFile[count];
    new CCamera[count];
}
#endif
