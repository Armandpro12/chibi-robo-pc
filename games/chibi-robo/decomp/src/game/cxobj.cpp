// The joint of a game object (game/cxobj.cpp): the methods of CXObj that move, turn and scale it, the ones a cursor
// replaces, and three small methods of XObj.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cxobj_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI), except VecHistory [hypothesis]; Class_Method names say what the function was seen
// to do [hypothesis], a number at their end is the place in the vtable. HSD names are the library's. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cxobj.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void Cursor_SetScaleXYZ(Cursor* cursor, f32 x, f32 y, f32 z, s32 force);
void Cursor_SetScale(Cursor* cursor, const Vec* scale, s32 force);
void XObj_NoOp35(XObj* object);
s32 XObj_ReturnSecondArgument62(XObj* object, s32 first, s32 second);
s32 XObj_GetAnmQueueWord(XObj* object);
void CXObj_SetRotationY(CXObj* object, f32 angle, s32 force);
void CXObj_SetRotationZ(CXObj* object, f32 angle, s32 force);
void CXObj_SetTranslateXYZ(CXObj* object, f32 x, f32 y, f32 z, s32 force);
void CXObj_SetTranslate(CXObj* object, const Vec* translate, s32 force);
void CXObj_SetRotation(CXObj* object, const Vec* rotate, s32 force);
void VecHistory_Clear(VecHistory* history);
void CXObj_SetScaleXYZ(CXObj* object, f32 x, f32 y, f32 z, s32 force);
void CXObj_SetScale(CXObj* object, const Vec* scale, s32 force);

// Functions of the HSD and C libraries this unit calls.
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void __assert(const char* file, s32 line, const char* expression);
}

// Zero-initialised data of the unit.
extern Vec vec_zero_translate;
extern Vec vec_zero_cursor_scale;
extern Vec vec_zero_scale;
#endif

// Flags of an HSD joint: the first two are jobj.h's; the names of the others come from their effect here [hypothesis],
// except the third one's, which an assertion of jobj.h gives.
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_USE_QUATERNION 0x00020000u   // its rotation is a quaternion, otherwise three angles
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

// --- jobj.h's inline functions, as this unit's functions use them (texts and line numbers of the assertions: jobj.h's)

static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), line, GC_TEXT(cxobj_jobj, "jobj"));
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
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 938, GC_TEXT(cxobj_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, PTR(Vec) scale)
{
    AssertJObj(jobj, 790);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 791, GC_TEXT(cxobj_scale, "scale"));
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

static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 657, GC_TEXT(cxobj_rotate, "rotate"));
    StoreRotation(jobj, rotate);
}

// The same with a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    StoreRotation(jobj, rotate);
}

static inline void AssertHoldsAngles(PTR(HSD_JObj) jobj, s32 line)
{
    AssertJObj(jobj, line);
    if (GC_FALLS_THROUGH(jobj->flags & JOBJ_USE_QUATERNION))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), line + 1,
                 GC_TEXT(cxobj_jobj_flags_jobj_use_quaternion, "!(jobj->flags & JOBJ_USE_QUATERNION)"));
}

static inline void HSD_JObjSetRotationY(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 696);
    jobj->rotate.y = angle;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetRotationZ(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 716);
    jobj->rotate.z = angle;
    SRTChanged(jobj);
}

// The joint's rotation from the object's angles, for a joint that holds a quaternion.
static inline void SetJointQuaternion(PTR(CXObj) object)
{
    GC_GUEST_LOCAL(Quaternion, quaternion);
    EulerToQuat(GC_ADDRESS_OF(object->rotate), GC_ADDRESS_OF(quaternion));
    HSD_JObjSetRotationFromLocal(object->jobj, GC_ADDRESS_OF(quaternion));
}

// --- cursors --------------------------------------------------------------------------------------------------------

// The setters of this unit keep the value in two vectors of the object, whether it has a joint or not. Then they change
// the object's own copy and its joint; that is not done when both hold the value already, unless `force`. A cursor's
// images point down the screen: its scale is turned over [hypothesis on why].
void Cursor_SetScaleXYZ(PTR(Cursor) cursor, f32 x, f32 y, f32 z, s32 force)
{
    y = -y;
    cursor->group3_object_vec.Set(x, y, z);
    cursor->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(cursor->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec scale = vec_zero_cursor_scale;
            scale.Set(x, y, z);
            if (GC_TAKEN(!cursor->scale.DiffersFrom(scale)))
                return;
        }
        cursor->scale.Set(x, y, z);
        HSD_JObjSetScale(cursor->jobj, GC_ADDRESS_OF(cursor->scale));
    }
}

void Cursor_SetScale(PTR(Cursor) cursor, PTR(const Vec) scale, s32 force)
{
    f32 x = scale->x;
    f32 y = -scale->y;
    f32 z = scale->z;
    cursor->group3_object_vec.Set(x, y, z);
    cursor->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(cursor->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec wanted = vec_zero_cursor_scale;
            wanted.Set(x, y, z);
            if (GC_TAKEN(!cursor->scale.DiffersFrom(wanted)))
                return;
        }
        cursor->scale.Set(x, y, z);
        HSD_JObjSetScale(cursor->jobj, GC_ADDRESS_OF(cursor->scale));
    }
}

// --- small methods of the objects -----------------------------------------------------------------------------------

void XObj_NoOp35(PTR(XObj) object)
{
}

s32 XObj_ReturnSecondArgument62(PTR(XObj) object, s32 first, s32 second)
{
    return second;
}

s32 XObj_GetAnmQueueWord(PTR(XObj) object)
{
    return object->anm_queue.first_word;
}

// --- rotation, translation ------------------------------------------------------------------------------------------

// Turn the object around one axis.
void CXObj_SetRotationY(PTR(CXObj) object, f32 angle, s32 force)
{
    object->group2_object_vec.y = angle;
    object->group2_vec_a.y = angle;
    if (GC_FALLS_THROUGH(object->jobj != NULL) &&
        (GC_TAKEN(force) || GC_FALLS_THROUGH(angle != object->rotate.y))) {
        object->rotate.y = angle;
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationY(object->jobj, angle);
    }
}

void CXObj_SetRotationZ(PTR(CXObj) object, f32 angle, s32 force)
{
    object->group2_object_vec.z = angle;
    object->group2_vec_a.z = angle;
    if (GC_FALLS_THROUGH(object->jobj != NULL) &&
        (GC_TAKEN(force) || GC_FALLS_THROUGH(angle != object->rotate.z))) {
        object->rotate.z = angle;
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationZ(object->jobj, angle);
    }
}

// Move the object.
void CXObj_SetTranslateXYZ(PTR(CXObj) object, f32 x, f32 y, f32 z, s32 force)
{
    object->group1_object_vec.Set(x, y, z);
    object->group1_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec translate = vec_zero_translate;
            translate.Set(x, y, z);
            if (GC_TAKEN(!object->translate.DiffersFrom(translate)))
                return;
        }
        object->translate.Set(x, y, z);
        HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
    }
}

void CXObj_SetTranslate(PTR(CXObj) object, PTR(const Vec) translate, s32 force)
{
    f32 x = translate->x;
    f32 y = translate->y;
    f32 z = translate->z;
    object->group1_object_vec.Set(x, y, z);
    object->group1_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->translate.DiffersFrom(*translate))) {
            object->translate.CopyFrom(*translate);
            HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
        }
    }
}

// Turns the object; the angles are converted for a joint that holds a quaternion. For a joint that holds angles, the
// original copies four words: the joint's fourth one, unused, receives the vtable pointer that follows the angles.
void CXObj_SetRotation(PTR(CXObj) object, PTR(const Vec) rotate, s32 force)
{
    f32 x = rotate->x;
    f32 y = rotate->y;
    f32 z = rotate->z;
    object->group2_object_vec.Set(x, y, z);
    object->group2_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->rotate.DiffersFrom(*rotate))) {
            object->rotate.CopyFrom(*rotate);
            if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
                SetJointQuaternion(object);
            else
                HSD_JObjSetRotation(object->jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(object->rotate)));
        }
    }
}

// --- vectors, scale -------------------------------------------------------------------------------------------------

void VecHistory_Clear(PTR(VecHistory) history)
{
    history->count = 0;
    history->last.Set(0.0f, 0.0f, 0.0f);
}

// Scale the object.
void CXObj_SetScaleXYZ(PTR(CXObj) object, f32 x, f32 y, f32 z, s32 force)
{
    object->group3_object_vec.Set(x, y, z);
    object->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec scale = vec_zero_scale;
            scale.Set(x, y, z);
            if (GC_TAKEN(!object->scale.DiffersFrom(scale)))
                return;
        }
        object->scale.Set(x, y, z);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

void CXObj_SetScale(PTR(CXObj) object, PTR(const Vec) scale, s32 force)
{
    f32 x = scale->x;
    f32 y = scale->y;
    f32 z = scale->z;
    object->group3_object_vec.Set(x, y, z);
    object->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->scale.DiffersFrom(*scale))) {
            object->scale.CopyFrom(*scale);
            HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
        }
    }
}
