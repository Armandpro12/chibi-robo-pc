// The objects of a scene (game/system/cobj.cpp): moves the joint of a CXObj to its targets, turns one joint of an
// object, takes a scene from an archive, changes the flags of a joint's materials and polygons.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cobj_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes
// from the game's type descriptors (RTTI), except JointTurn and TriangleRef [hypothesis]; Class_Method names say what
// the function was seen to do [hypothesis]; HSD names are the library's, the texts and the line numbers of the jobj.h
// assertions are that header's. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cobj.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 JointTurn_Update(JointTurn* turn, u32 frames);
void JointTurn_Init(JointTurn* turn, CXObjIntp* object, s32 depth, const s32* path, char axis);
u8 CXObjIntp_UpdateScale(CXObjIntp* object, u32 frames);
u8 CXObjIntp_UpdateTranslate(CXObjIntp* object, u32 frames);
u8 CXObjIntp_UpdateRotation(CXObjIntp* object, u32 frames);
void CXObjIntp_ResetJoints(CXObj* object);
void CXObjIntp_AddJointValue(CXObjIntp* object, HSD_JObj* jobj, u32 kind, f32 value);
void CXObj_RemoveAnimation(CXObjIntp* object);
void CXObj_TurnToY(CXObj* object, f32 angle, f32 speed);
u8 CXObj_UpdateScale(CXObj* object, u32 frames);
u8 CXObj_UpdateTranslate(CXObj* object, u32 frames);
u8 CXObj_UpdateRotation(CXObj* object, u32 frames);
void CXObj_SetJObj(CXObj* object, HSD_JObj* jobj);
void CXObjIntp_Reset(CXObjIntp* object, u32 word_38);
void XCObjInfoInit(void);
u8 CObjVec_Update(MovingVec* moving, u32 frames);
void JObj_ClearPObjFlags(HSD_JObj* jobj, u32 flags);
void JObj_SetPObjFlags(HSD_JObj* jobj, u32 flags);
void JObj_ClearMObjFlags(HSD_JObj* jobj, u32 flags);
void JObj_SetMObjFlags(HSD_JObj* jobj, u32 flags);
HSD_AnimJoint* CJArchive_FindAnimJoint(CJArchive* archive, s32 animation, s32 depth, const s32* path);
void CJArchive_SetScene(CJArchive* archive, s32 model, s32 scene);
void CountOne(void* object, s32* count);
void TriangleRef_GetVertices(TriangleRef* triangle, Vec* vertices);

// Functions of other units and libraries this unit calls.
void XCObjMakeTExp(void);
void JObj_ResetTree(HSD_Joint* description, HSD_JObj* jobj);
void CXObj_ReadJointGroups(CXObj* object);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
void HSD_JObjRemoveAnimAll(HSD_JObj* jobj);
HSD_DObj* HSD_JObjGetDObj(HSD_JObj* jobj);
void HSD_PObjClearFlags(HSD_PObj* pobj, u32 flags);
void HSD_PObjSetFlags(HSD_PObj* pobj, u32 flags);
void HSD_MObjClearFlags(HSD_MObj* mobj, u32 flags);
void HSD_MObjSetFlags(HSD_MObj* mobj, u32 flags);
char* HSD_ArchiveGetPublic(HSD_Archive* archive, s32 index);
void* HSD_ArchiveGetPublicAddress(HSD_Archive* archive, char* symbols);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void PSMTXMultVecArray(const Mtx34* matrix, const Vec* source, Vec* destination, u32 count);
f64 atan2(f64 y, f64 x);
void OSReport(const char* format, ...);
void OSPanic(const char* file, s32 line, const char* format, ...);
void __assert(const char* file, s32 line, const char* expression);

extern HSD_MObjInfo hsdMObj;
HSD_MObjInfo x_cobj_info = { XCObjInfoInit };
}

// What the original compiler makes of __FUNCTION__ in JointTurn_Init, whose name in the game is Init.
static char init_function_name[] = "Init";

// a * c + b and b - a * c with one rounding (fmadds, fnmsubs).
#define COBJ_FMADDS(a, c, b) ((a) * (c) + (b))
#define COBJ_FNMSUBS(a, c, b) ((b) - (a) * (c))
// value + number, value - number, value + a * c (one rounding) and value - a * c (one rounding), kept in value.
#define COBJ_ADD(value, number) ((value) += (number))
#define COBJ_SUBTRACT(value, number) ((value) -= (number))
#define COBJ_ADD_PRODUCT(value, a, c) ((value) += (a) * (c))
#define COBJ_SUBTRACT_PRODUCT(value, a, c) ((value) -= (a) * (c))
// The condition of a loop the original tests before the first turn, then at the end of each one; the same when it
// knows that there is a first turn.
#define COUNTED_TURN(first_turn, condition) (condition)
#define KNOWN_FIRST_TURN(first_turn, condition) (condition)
#endif

#define TWO_PI 6.2831855f
#define PI 3.1415927f

// Flags of an HSD joint (names: sysdolphin/baselib/jobj.h; the others from their effect here [hypothesis]).
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_USE_QUATERNION 0x00020000u   // its rotation is a quaternion, otherwise three angles
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

// --- jobj.h's inline functions, as this unit uses them --------------------------------------------------------------

#define JOINT_INLINES_READ
#include "../joint_inlines.h"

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
static inline void TransformChanged(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        HSD_JObjSetMtxDirty(jobj);
}

static inline void HSD_JObjSetTranslate(PTR(HSD_JObj) jobj, PTR(Vec) translate)
{
    AssertJObj(jobj, 937);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 938, GC_TEXT(jobj_h_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    TransformChanged(jobj);
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, PTR(Vec) scale)
{
    AssertJObj(jobj, 790);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 791, GC_TEXT(jobj_h_scale, "scale"));
    jobj->scale.x = scale->x;
    jobj->scale.y = scale->y;
    jobj->scale.z = scale->z;
    TransformChanged(jobj);
}

// The rest of the joint's rotation setter, after its assertions.
static inline void StoreRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    jobj->rotate.x = rotate->x;
    jobj->rotate.y = rotate->y;
    jobj->rotate.z = rotate->z;
    jobj->rotate.w = rotate->w;
    TransformChanged(jobj);
}

static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 657, GC_TEXT(jobj_h_rotate, "rotate"));
    StoreRotation(jobj, rotate);
}

// The same with a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    StoreRotation(jobj, rotate);
}

// --- the transformation of an object given to its joint --------------------------------------------------------------

static inline void ApplyTranslate(PTR(CXObj) object)
{
    object->translate.Set(object->group1_object_vec.x, object->group1_object_vec.y, object->group1_object_vec.z);
    HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
}

static inline void ApplyScale(PTR(CXObj) object)
{
    object->scale.Set(object->group3_object_vec.x, object->group3_object_vec.y, object->group3_object_vec.z);
    HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
}

// The angles are converted for a joint that holds a quaternion. For a joint that holds angles, the original copies
// four words: the joint's fourth one, unused, receives the vtable pointer that follows the angles.
static inline void ApplyRotation(PTR(CXObj) object)
{
    object->rotate.Set(object->group2_object_vec.x, object->group2_object_vec.y, object->group2_object_vec.z);
    if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION)) {
        GC_GUEST_LOCAL(Quaternion, quaternion);
        EulerToQuat(GC_ADDRESS_OF(object->rotate), GC_ADDRESS_OF(quaternion));
        HSD_JObjSetRotationFromLocal(object->jobj, GC_ADDRESS_OF(quaternion));
    } else {
        HSD_JObjSetRotation(object->jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(object->rotate)));
    }
}

// --- angles and values that go to a target ---------------------------------------------------------------------------

// The same angle from 0 (included) to a full turn (excluded).
static inline f32 NormalizeAngle(f32 angle)
{
    while (GC_TAKEN(angle < 0.0f))
        COBJ_ADD(angle, TWO_PI);
    while (GC_TAKEN(angle >= TWO_PI))
        angle = GC_FSUBS(angle, TWO_PI);
    return angle;
}

static inline f32 Distance(f32 first, f32 second)
{
    f32 distance = GC_FSUBS(first, second);
    if (GC_FALLS_THROUGH(distance < 0.0f))
        distance = -distance;
    return distance;
}

// Brings `value` nearer to `target`, by `speed` for each frame, not past it.
#define MOVE_TOWARD(value, target, speed, frames)                                                                      \
    if (GC_FALLS_THROUGH((value) < (target))) {                                                                        \
        if (GC_FALLS_THROUGH(COBJ_ADD_PRODUCT(value, speed, (f32)(frames)) > (target)))                                \
            (value) = (target);                                                                                        \
    } else if (GC_FALLS_THROUGH((value) > (target))) {                                                                 \
        if (GC_FALLS_THROUGH(COBJ_SUBTRACT_PRODUCT(value, speed, (f32)(frames)) < (target)))                           \
            (value) = (target);                                                                                        \
    }

// Whether a component is not at its target, with a speed that lets it move.
static inline u8 IsMoving(PTR(MovingVec) moving)
{
    s32 is_moving = 0;

    if ((GC_FALLS_THROUGH(moving->value.x != moving->target.x) && GC_TAKEN(0.0f != moving->speed.x)) ||
        (GC_FALLS_THROUGH(moving->value.y != moving->target.y) && GC_TAKEN(0.0f != moving->speed.y)) ||
        (GC_FALLS_THROUGH(moving->value.z != moving->target.z) && GC_FALLS_THROUGH(0.0f != moving->speed.z)))
        is_moving = 1;
    return is_moving;
}

// Moves the vector for `frames` frames; whether it had still to move.
static inline u8 MoveVec(PTR(MovingVec) moving, u32 frames)
{
    u8 has_moved = IsMoving(moving);
    MOVE_TOWARD(moving->value.x, moving->target.x, moving->speed.x, frames)
    MOVE_TOWARD(moving->value.y, moving->target.y, moving->speed.y, frames)
    MOVE_TOWARD(moving->value.z, moving->target.z, moving->speed.z, frames)
    return has_moved;
}

// --- one joint that turns -------------------------------------------------------------------------------------------

// Gives a value to one track of a joint: takes the first free place of the object's list, if there is one.
static inline void AddJointValue(PTR(CXObjIntp) object, PTR(HSD_JObj) jobj, u32 kind, f32 value)
{
    s32 i;

    for (i = 0; i < 10; i++) {
        if (GC_FALLS_THROUGH(object->joint_values[i].jobj == NULL)) {
            object->joint_values[i].jobj = jobj;
            object->joint_values[i].kind = kind;
            object->joint_values[i].value = value;
            break;
        }
        (void)GC_TAKEN(i + 1 < 10); // the original counts the turns down in CTR (bdnz)
    }
    object->has_joint_values = 1;
}

// Turns the joint for `frames` frames, by the shorter way: a tenth of the angle left for each frame, at least a
// hundredth of a radian. The target follows the watched object, if any. Returns 0 when the joint is stopped.
s32 JointTurn_Update(PTR(JointTurn) turn, u32 frames)
{
    if (GC_FALLS_THROUGH(turn->state == 0))
        return 0;

    if (GC_FALLS_THROUGH(turn->watched != NULL)) {
        PTR(CXObjIntp) object = turn->object;
        f32 direction = GC_FRSP(atan2(GC_FSUBS(turn->watched->group1_object_vec.x, object->group1_object_vec.x),
                                      GC_FSUBS(turn->watched->group1_object_vec.z, object->group1_object_vec.z)));
        turn->target_angle = GC_FSUBS(direction, object->group2_object_vec.y);
    }
    turn->angle = NormalizeAngle(turn->angle);
    turn->target_angle = NormalizeAngle(turn->target_angle);

    f32 difference = Distance(turn->target_angle, turn->angle);
    f32 distance = difference;
    if (GC_FALLS_THROUGH(difference > 0.0f)) {
        if (GC_FALLS_THROUGH(difference >= TWO_PI))
            distance = GC_FSUBS(difference, TWO_PI);
        if (GC_FALLS_THROUGH(distance > PI)) {
            if (GC_FALLS_THROUGH(turn->target_angle < turn->angle))
                COBJ_ADD(turn->target_angle, TWO_PI);
            else
                COBJ_SUBTRACT(turn->target_angle, TWO_PI);
        }
    }

    if (GC_FALLS_THROUGH(distance >= 0.001f)) {
        turn->step = GC_FMULS(0.1f, Distance(turn->target_angle, turn->angle));
        if (GC_FALLS_THROUGH(turn->step < 0.01f))
            turn->step = 0.01f;
        MOVE_TOWARD(turn->angle, turn->target_angle, turn->step, frames)
    } else {
        s16 state = turn->state;
        if (GC_FALLS_THROUGH(state > 0)) {
            if (GC_FALLS_THROUGH(state == 2))
                turn->state = 0;
            else
                turn->state = -state;
        }
        turn->step = 0.0f;
        turn->angle = turn->target_angle;
    }
    AddJointValue(turn->object, turn->jobj, turn->kind, turn->angle);
    return turn->state != 0;
}

// The joint at the end of a path of `depth` steps under the object's one, null if there is none. A step goes down to
// the first child, then passes over as many of its sisters as the path says.
static inline PTR(HSD_JObj) FindJoint(PTR(CXObjIntp) object, s32 depth, PTR(const BE(s32)) path)
{
    PTR(HSD_JObj) jobj = object->jobj;

    if (!GC_TAKEN(jobj != NULL))
        return NULL;
    for (s32 step = 0; GC_TAKEN(step < depth); path++, step++) {
        jobj = HSD_JObjGetChild(jobj);
        for (s32 sister = 0; COUNTED_TURN(sister == 0, sister < *path); sister++) {
            jobj = HSD_JObjGetNext(jobj);
            if (GC_FALLS_THROUGH(jobj == NULL))
                return NULL;
        }
    }
    return jobj;
}

// Prepares a stopped turn of the joint at the end of the path, around the axis called x, y or z.
void JointTurn_Init(PTR(JointTurn) turn, PTR(CXObjIntp) object, s32 depth, PTR(const BE(s32)) path, char axis)
{
    turn->state = 0;
    turn->step = 0.0f;
    turn->target_angle = 0.0f;
    turn->angle = 0.0f;
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        turn->object = object;
        if (GC_FALLS_THROUGH(turn->object != NULL))
            turn->jobj = FindJoint(turn->object, depth, path);
    }
    switch (GC_PATH_SWITCH(axis, axis_path)) {
    case 'x':
    case 'X':
        turn->kind = JOINT_TURN_X;
        break;
    case 'y':
    case 'Y':
        turn->kind = JOINT_TURN_Y;
        break;
    case 'z':
    case 'Z':
        turn->kind = JOINT_TURN_Z;
        break;
    default:
        OSReport(GC_TEXT(cobj_halt, "\n!!!HALT!!!\n"));
        OSPanic(GC_TEXT(cobj_cobj_cpp, "cobj.cpp"), 1253, GC_TEXT(cobj_s_s, "%s%s"),
                GC_TEXT(system_cobj_panic_prefix, ""), init_function_name);
        break;
    }
    turn->watched = NULL;
}

// --- objects --------------------------------------------------------------------------------------------------------

// These three are the ones of CXObj below, which also give the scale, the position or the angles to the second joint
// when the object has one.
u8 CXObjIntp_UpdateScale(PTR(CXObjIntp) object, u32 frames)
{
    u8 has_moved = GC_CALL(CXObj_UpdateScale)(object, frames);
    if (GC_FALLS_THROUGH(object->interpolated.jobj != NULL))
        GC_VIRTUAL_CALL(&object->interpolated, SetJointScale)(GC_ADDRESS_OF(object->group3_object_vec), 0);
    return has_moved;
}

u8 CXObjIntp_UpdateTranslate(PTR(CXObjIntp) object, u32 frames)
{
    u8 has_moved = GC_CALL(CXObj_UpdateTranslate)(object, frames);
    if (GC_FALLS_THROUGH(object->interpolated.jobj != NULL))
        GC_VIRTUAL_CALL(&object->interpolated, SetJointTranslate)(GC_ADDRESS_OF(object->group1_object_vec), 0);
    return has_moved;
}

u8 CXObjIntp_UpdateRotation(PTR(CXObjIntp) object, u32 frames)
{
    u8 has_moved = GC_CALL(CXObj_UpdateRotation)(object, frames);
    if (GC_FALLS_THROUGH(object->interpolated.jobj != NULL))
        GC_VIRTUAL_CALL(&object->interpolated, SetJointRotation)(GC_ADDRESS_OF(object->group2_object_vec), 0);
    return has_moved;
}

// Puts the joints back as the model describes them, then gives the object's transformation to the first one.
void CXObjIntp_ResetJoints(PTR(CXObj) object)
{
    JObj_ResetTree(object->archive.joint, object->jobj);
    ApplyTranslate(object);
    ApplyScale(object);
    ApplyRotation(object);
}

void CXObjIntp_AddJointValue(PTR(CXObjIntp) object, PTR(HSD_JObj) jobj, u32 kind, f32 value)
{
    AddJointValue(object, jobj, kind, value);
}

// A method of CXObj, although the number of the animation is described in CXObjIntp, which has the same method.
void CXObj_RemoveAnimation(PTR(CXObjIntp) object)
{
    object->animation = -1;
    HSD_JObjRemoveAnimAll(object->jobj);
}

// Has the object turn around the y axis to `angle`, by the shorter way, at `speed` for each frame; at once when the
// speed is 0.
void CXObj_TurnToY(PTR(CXObj) object, f32 angle, f32 speed)
{
    object->group2_vec_a.y = angle;
    object->group2_vec_b.y = speed;
    if (GC_FALLS_THROUGH(0.0f == speed)) {
        object->group2_object_vec.y = angle;
        return;
    }
    f32 current = NormalizeAngle(object->group2_object_vec.y);
    f32 target = NormalizeAngle(object->group2_vec_a.y);
    object->group2_object_vec.y = current;
    object->group2_vec_a.y = target;
    if (GC_TAKEN(target == current))
        return;
    f32 distance = Distance(target, current);
    if (GC_FALLS_THROUGH(distance >= TWO_PI))
        distance = GC_FSUBS(distance, TWO_PI);
    if (GC_FALLS_THROUGH(distance > PI)) {
        if (GC_FALLS_THROUGH(target < current))
            object->group2_vec_a.y = GC_FADDS(TWO_PI, target);
        else
            object->group2_vec_a.y = GC_FSUBS(target, TWO_PI);
    }
}

// These three move the object's scale, position and angles to their targets for `frames` frames, and give them to the
// joint when it holds others. They return whether the object had still to move.
u8 CXObj_UpdateScale(PTR(CXObj) object, u32 frames)
{
    u8 has_moved = MoveVec(GC_PTR_CAST(MovingVec, GC_ADDRESS_OF(object->group3_object_vec)), frames);
    if (GC_FALLS_THROUGH(object->scale.DiffersFrom(object->group3_object_vec)))
        ApplyScale(object);
    return has_moved;
}

u8 CXObj_UpdateTranslate(PTR(CXObj) object, u32 frames)
{
    u8 has_moved = MoveVec(GC_PTR_CAST(MovingVec, GC_ADDRESS_OF(object->group1_object_vec)), frames);
    if (GC_FALLS_THROUGH(object->translate.DiffersFrom(object->group1_object_vec)))
        ApplyTranslate(object);
    return has_moved;
}

u8 CXObj_UpdateRotation(PTR(CXObj) object, u32 frames)
{
    u8 has_moved = MoveVec(GC_PTR_CAST(MovingVec, GC_ADDRESS_OF(object->group2_object_vec)), frames);
    if (GC_FALLS_THROUGH(object->rotate.DiffersFrom(object->group2_object_vec)))
        ApplyRotation(object);
    return has_moved;
}

// Gives a joint to the object, which reads its transformation, then the start and the targets of its three groups of
// vectors.
void CXObj_SetJObj(PTR(CXObj) object, PTR(HSD_JObj) jobj)
{
    object->jobj = jobj;
    object->ReadJoint();
    CXObj_ReadJointGroups(object);
}

// Forgets the archive and gives the fields their first values: at the origin, not turned, at the model's own size, no
// animation. The joints and the values to give to them are left as they are.
void CXObjIntp_Reset(PTR(CXObjIntp) object, u32 word_38)
{
    GC_VIRTUAL_CALL(&object->archive, Reset)();
    object->word_38 = word_38;
    object->word_3c = 0;
    object->group1_object_vec.Set(0.0f, 0.0f, 0.0f);
    object->group1_vec_a.Set(0.0f, 0.0f, 0.0f);
    object->group1_vec_b.Set(0.0f, 0.0f, 0.0f);
    object->group2_object_vec.Set(0.0f, 0.0f, 0.0f);
    object->group2_vec_a.Set(0.0f, 0.0f, 0.0f);
    object->group2_vec_b.Set(0.0f, 0.0f, 0.0f);
    object->group3_object_vec.Set(1.0f, 1.0f, 1.0f);
    object->group3_vec_a.Set(1.0f, 1.0f, 1.0f);
    object->group3_vec_b.Set(0.0f, 0.0f, 0.0f);
    object->animation = -1;
    object->float_160 = 0.0f;
    object->float_15c = 0.0f;
    object->second_color = 0;
    object->first_color = 0xFFFFFF00;
}

// --- the class x_cobj -----------------------------------------------------------------------------------------------

// Fills the description of the class: a material with its own TEV expression.
void XCObjInfoInit(void)
{
    hsdInitClassInfo(GC_PTR_CAST(HSD_ClassInfo, GC_ADDRESS_OF(x_cobj_info)),
                     GC_PTR_CAST(HSD_ClassInfo, GC_ADDRESS_OF(hsdMObj)), GC_TEXT(cobj_x_cobj_class, "x_cobj_class"),
                     GC_TEXT(cobj_x_cobj, "x_cobj"), sizeof(HSD_MObjInfo), sizeof(XCObj));
    x_cobj_info.make_texp = GC_GUEST_FUNCTION(x_cobj_make_texp_function, XCObjMakeTExp);
}

// --- vectors, flags --------------------------------------------------------------------------------------------------

u8 CObjVec_Update(PTR(MovingVec) moving, u32 frames)
{
    return MoveVec(moving, frames);
}

static inline PTR(HSD_DObj) HSD_DObjGetNext(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj != NULL) ? dobj->next : static_cast<PTR(HSD_DObj)>(NULL);
}

static inline PTR(HSD_MObj) HSD_DObjGetMObj(PTR(HSD_DObj) dobj)
{
    if (GC_FALLS_THROUGH(dobj != NULL))
        return dobj->mobj;
    return NULL;
}

static inline PTR(HSD_PObj) HSD_DObjGetPObj(PTR(HSD_DObj) dobj)
{
    if (GC_FALLS_THROUGH(dobj != NULL))
        return dobj->pobj;
    return NULL;
}

// These four change the flags of the polygons, then of the materials, of all the display objects of a joint. Of the
// polygons of a display object, only the first one's flags are given.
void JObj_ClearPObjFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    PTR(HSD_DObj) dobj;

    for (dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj != NULL); dobj = HSD_DObjGetNext(dobj)) {
        PTR(HSD_PObj) pobj = HSD_DObjGetPObj(dobj);
        if (GC_FALLS_THROUGH(pobj != NULL))
            HSD_PObjClearFlags(pobj, flags);
    }
}

void JObj_SetPObjFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    PTR(HSD_DObj) dobj;

    for (dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj != NULL); dobj = HSD_DObjGetNext(dobj)) {
        PTR(HSD_PObj) pobj = HSD_DObjGetPObj(dobj);
        if (GC_FALLS_THROUGH(pobj != NULL))
            HSD_PObjSetFlags(pobj, flags);
    }
}

void JObj_ClearMObjFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    PTR(HSD_DObj) dobj;

    for (dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj != NULL); dobj = HSD_DObjGetNext(dobj)) {
        PTR(HSD_MObj) mobj = HSD_DObjGetMObj(dobj);
        if (GC_FALLS_THROUGH(mobj != NULL))
            HSD_MObjClearFlags(mobj, flags);
    }
}

void JObj_SetMObjFlags(PTR(HSD_JObj) jobj, u32 flags)
{
    PTR(HSD_DObj) dobj;

    for (dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj != NULL); dobj = HSD_DObjGetNext(dobj)) {
        PTR(HSD_MObj) mobj = HSD_DObjGetMObj(dobj);
        if (GC_FALLS_THROUGH(mobj != NULL))
            HSD_MObjSetFlags(mobj, flags);
    }
}

// --- scenes of an archive -------------------------------------------------------------------------------------------

// The joint animation of the number `animation`, whose thousands are left out; null if there is none.
static inline PTR(HSD_AnimJoint) GetAnimJoint(PTR(CJArchive) archive, s32 animation)
{
    if (GC_FALLS_THROUGH(animation >= 0)) {
        animation %= 1000;
        if (GC_FALLS_THROUGH(animation < archive->animation_count)) {
            if (GC_FALLS_THROUGH(archive->joint_animations != NULL))
                return archive->joint_animations[animation];
            return NULL;
        }
    }
    return NULL;
}

// The part of an animation for the joint at the end of a path (FindJoint), null if there is none.
PTR(HSD_AnimJoint) CJArchive_FindAnimJoint(PTR(CJArchive) archive, s32 animation, s32 depth, PTR(const BE(s32)) path)
{
    PTR(HSD_AnimJoint) joint = GetAnimJoint(archive, animation);

    if (GC_FALLS_THROUGH(joint == NULL))
        return NULL;
    for (s32 step = 0; GC_TAKEN(step < depth); path++, step++) {
        joint = joint->child;
        for (s32 sister = 0; COUNTED_TURN(sister == 0, sister < *path); sister++) {
            joint = joint->next;
            if (GC_FALLS_THROUGH(joint == NULL))
                return NULL;
        }
    }
    return joint;
}

static inline PTR(Scene) GetScene(PTR(HSD_Archive) archive, s32 scene)
{
    return GC_PTR_CAST(Scene, HSD_ArchiveGetPublicAddress(archive, HSD_ArchiveGetPublic(archive, scene)));
}

static inline PTR(HSD_Joint) GetSceneJoint(PTR(HSD_Archive) archive, s32 number, s32 model)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->models[model]->joint;
    return NULL;
}

static inline PTR(PTR(HSD_AnimJoint)) GetSceneJointAnimations(PTR(HSD_Archive) archive, s32 number, s32 model)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->models[model]->joint_animations;
    return NULL;
}

static inline PTR(PTR(HSD_MatAnimJoint)) GetSceneMaterialAnimations(PTR(HSD_Archive) archive, s32 number, s32 model)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->models[model]->material_animations;
    return NULL;
}

static inline PTR(PTR(HSD_ShapeAnimJoint)) GetSceneShapeAnimations(PTR(HSD_Archive) archive, s32 number, s32 model)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->models[model]->shape_animations;
    return NULL;
}

static inline PTR(SceneObject) GetSceneCamera(PTR(HSD_Archive) archive, s32 number)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->camera;
    return NULL;
}

static inline PTR(SceneObject) GetSceneLight(PTR(HSD_Archive) archive, s32 number, s32 light)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->lights[light];
    return NULL;
}

static inline PTR(SceneObject) GetSceneFog(PTR(HSD_Archive) archive, s32 number)
{
    PTR(Scene) scene = GetScene(archive, number);
    if (GC_FALLS_THROUGH(scene != NULL))
        return scene->fog;
    return NULL;
}

// Takes one model of a scene, its camera, its lights and its fog, and counts the animations of each one. The number of
// animations of the model is the length of the first of its three lists that exists.
void CJArchive_SetScene(PTR(CJArchive) archive, s32 model, s32 scene)
{
    archive->joint = GetSceneJoint(archive->archive, scene, model);
    archive->joint_animations = GetSceneJointAnimations(archive->archive, scene, model);
    archive->material_animations = GetSceneMaterialAnimations(archive->archive, scene, model);
    archive->shape_animations = GetSceneShapeAnimations(archive->archive, scene, model);
    if (GC_FALLS_THROUGH(archive->joint_animations != NULL)) {
        archive->animation_count = 0;
        for (;;) {
            if (GC_TAKEN(archive->joint_animations[archive->animation_count] == NULL))
                break;
            archive->animation_count += 1;
        }
    } else if (GC_FALLS_THROUGH(archive->material_animations != NULL)) {
        archive->animation_count = 0;
        for (;;) {
            if (GC_TAKEN(archive->material_animations[archive->animation_count] == NULL))
                break;
            archive->animation_count += 1;
        }
    } else if (GC_FALLS_THROUGH(archive->shape_animations != NULL)) {
        archive->animation_count = 0;
        for (;;) {
            if (GC_TAKEN(archive->shape_animations[archive->animation_count] == NULL))
                break;
            archive->animation_count += 1;
        }
    } else {
        archive->animation_count = 0;
    }

    archive->scene_camera = GetSceneCamera(archive->archive, scene);
    if (GC_FALLS_THROUGH(archive->scene_camera != NULL) &&
        GC_FALLS_THROUGH(archive->scene_camera->animations != NULL)) {
        archive->camera_animation_count = 0;
        for (;;) {
            if (GC_TAKEN(archive->scene_camera->animations[archive->camera_animation_count] == NULL))
                break;
            archive->camera_animation_count += 1;
        }
    } else {
        archive->camera_animation_count = 0;
    }

    for (s32 i = 0; KNOWN_FIRST_TURN(i == 0, i < 8); i++) {
        archive->scene_lights[i] = GetSceneLight(archive->archive, scene, i);
        if (GC_TAKEN(archive->scene_lights[i] == NULL))
            break;
        if (GC_FALLS_THROUGH(archive->scene_lights[i]->animations != NULL)) {
            archive->light_animation_counts[i] = 0;
            for (;;) {
                if (GC_TAKEN(archive->scene_lights[i]->animations[archive->light_animation_counts[i]] == NULL))
                    break;
                archive->light_animation_counts[i] += 1;
            }
        } else {
            archive->light_animation_counts[i] = 0;
        }
    }

    // The original counts the camera's animations here, not the fog's.
    archive->scene_fog = GetSceneFog(archive->archive, scene);
    if (GC_FALLS_THROUGH(archive->scene_fog != NULL) && GC_FALLS_THROUGH(archive->scene_fog->animations != NULL)) {
        archive->fog_animation_count = 0;
        for (;;) {
            if (GC_TAKEN(archive->scene_camera->animations[archive->fog_animation_count] == NULL))
                break;
            archive->fog_animation_count += 1;
        }
    } else {
        archive->fog_animation_count = 0;
    }
}

// --- small functions ------------------------------------------------------------------------------------------------

// Adds one to the counter: a function given to a walk, which calls it for each object [hypothesis].
void CountOne(PTR(void) object, PTR(BE(s32)) count)
{
    *count += 1;
}

// Writes the three vertices of the triangle, placed by its matrix if it has one.
void TriangleRef_GetVertices(PTR(TriangleRef) triangle, PTR(Vec) vertices)
{
    PTR(Mtx34) matrix = triangle->matrix;
    PTR(Vec) second = triangle->vertices[1];
    PTR(Vec) third = triangle->vertices[2];

    vertices[0].CopyFrom(*triangle->vertices[0]);
    vertices[1].CopyFrom(*second);
    vertices[2].CopyFrom(*third);
    if (GC_FALLS_THROUGH(matrix != NULL))
        PSMTXMultVecArray(matrix, vertices, vertices, 3);
}
