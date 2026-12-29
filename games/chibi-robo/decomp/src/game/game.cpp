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
#include "xobj_constructors.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
// Methods of the unit, under the names of the tables.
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
s32 DVDSetAutoFatalMessaging(s32 enable);
s32 DVDChangeDir(const char* path);
u32 ARInit(u32* block_table, u32 block_count);
void ARQInit(void);
void HSD_LObjSetInterest(HSD_LObj* lobj, Vec* interest);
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
    cleared_first = 0;
    cleared_last = 0;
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
