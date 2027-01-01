// The wire's effect and the robot's plug (game/xobjwireeff.cpp): their first states, a point of a wire.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjwireeff_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "main_game.h"
#include "xobjwireeff.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjWireEff_Reset(XObjWireEff* object);
void XObjPlug_DrawWire(XObjPlug* object);
CVec Wire_GetPoint(Wire* wire, s32 index);
void XObjPlug_Reset(XObjPlug* object);
void XObjPlug_ResetState(XObjPlug* object);

// The method of the base class (game/xobj.cpp).
void XObj_Reset(XObj* object);

// Functions of other units and libraries this unit calls.
void Wire_Draw(Wire* wire, const Mtx34* view_matrix, f32 a, f32 b, f32 c);
void Wire_SetEnd(Wire* wire, s32 end, const Vec* source);
void Wire_PlaceInCircle(Wire* wire, f32 x, f32 y, f32 z);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void __assert(const char* file, int line, const char* expression);
}

// A vector returned by value.
#define CVEC_COPY(vec) (vec)

extern CGame MainGame;
// XObjPlug_DrawWire is compiled (see xobjwireeff_exports.cpp).
#define PLUG_DRAWS_WIRE 1
// The path, of one step, to the joint the plug's reset turns (the companion reads the game's own copy).
#define PLUG_JOINT_PATH(name) s32 name[1] = {0}

// A local CJObj made from a joint, and its end, which the original compiler adds on its own (the companion writes the
// same stores).
#define LOCAL_JOBJ(name, joint) CJObj name(joint)
#define DESTROY_LOCAL_JOBJ(object) ((void)0)

// Inlined in this unit, as the original does; game.cpp holds the copy.
inline CJObj::~CJObj()
{
}
#endif

#define JOINT_INLINES_READ
#include "joint_inlines.h"

#if !GC_ORIGINAL_COMPILER
// The stores of CJObj's constructor from a joint (game.h): vtable pointers, the joint, then what is read from it.
inline void CJObj::gc_construct_CJObj_from_joint(PTR(HSD_JObj) joint)
{
    GC_SET_VTABLE(CJObj_vtable);
    GC_CONSTRUCT(CVec, translate);
    GC_CONSTRUCT(CVec, rotate);
    GC_CONSTRUCT(CVec, scale);
    jobj = joint;
    ReadJoint();
}
#endif

// Flags of an HSD joint, as in cxobj.cpp.
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_USE_QUATERNION 0x00020000u   // its rotation is a quaternion, otherwise three angles
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

#define WIRE_EFF_STATUS 0x0000000000010000ULL // roles not known yet
#define PLUG_STATUS 0x0400000000000000ULL
#define PLUG_STATUS_HAS_WIRE 0x0000000000000001ULL // [hypothesis]

// Slot 36 of the vtable.
void XObjWireEff_Reset(PTR(XObjWireEff) object)
{
    XObj_Reset(object);
    object->status.flags &= ~WIRE_EFF_STATUS;
    object->word_980 = -1;
    object->word_988 = -1;
    object->word_98c = 0;
}

#if PLUG_DRAWS_WIRE
// Slot 46 of the vtable: draws the wire of a plug that has a joint.
void XObjPlug_DrawWire(PTR(XObjPlug) object)
{
    if (GC_FALLS_THROUGH(object->jobj != NULL))
        Wire_Draw(GC_ADDRESS_OF(object->wire), GC_ADDRESS_OF(MainGame.current_camera->view_matrix), 1.0f, 1.0f, 1.0f);
}
#endif

// Where one of the wire's points is.
CVec Wire_GetPoint(PTR(Wire) wire, s32 index)
{
    return CVEC_COPY(wire->points[index].position);
}

// --- the plug's joint -----------------------------------------------------------------------------------------------

// The other inline functions of jobj.h this unit's functions use (texts and line numbers of the assertions: jobj.h's).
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

// After a change of the joint's rotation.
static inline void SRTChanged(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        HSD_JObjSetMtxDirty(jobj);
}

// From a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    jobj->rotate.x = rotate->x;
    jobj->rotate.y = rotate->y;
    jobj->rotate.z = rotate->z;
    jobj->rotate.w = rotate->w;
    SRTChanged(jobj);
}

static inline void AssertHoldsAngles(PTR(HSD_JObj) jobj, s32 line)
{
    AssertJObj(jobj, line);
    if (GC_FALLS_THROUGH(jobj->flags & JOBJ_USE_QUATERNION))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), line + 1,
                 GC_TEXT(jobj_h_no_quaternion, "!(jobj->flags & JOBJ_USE_QUATERNION)"));
}

static inline void HSD_JObjSetRotationX(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 676);
    jobj->rotate.x = angle;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetRotationZ(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 716);
    jobj->rotate.z = angle;
    SRTChanged(jobj);
}

// The joint's rotation from the object's angles, for a joint that holds a quaternion.
static inline void SetJointQuaternion(CJObj& object)
{
    GC_GUEST_LOCAL(Quaternion, quaternion);
    EulerToQuat(GC_ADDRESS_OF(object.rotate), GC_ADDRESS_OF(quaternion));
    HSD_JObjSetRotationFromLocal(object.jobj, GC_ADDRESS_OF(quaternion));
}

// Turns the object and its joint around one axis; nothing is done when they are there already.
static inline void SetRotationX(CJObj& object, f32 angle)
{
    if (GC_FALLS_THROUGH(angle != object.rotate.x)) {
        object.rotate.x = angle;
        if (GC_FALLS_THROUGH(object.jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationX(object.jobj, angle);
    }
}

static inline void SetRotationZ(CJObj& object, f32 angle)
{
    if (GC_FALLS_THROUGH(angle != object.rotate.z)) {
        object.rotate.z = angle;
        if (GC_FALLS_THROUGH(object.jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationZ(object.jobj, angle);
    }
}

// The joint at the end of a path of one step. The original calls FindJoint (joint_inlines.h), whose loop on the steps
// its compiler removes: the companion has the same search without that loop, so that it marks no branch for it.
#if GC_ORIGINAL_COMPILER
#define FIND_CHILD_JOINT(jobj, path) FindJoint(jobj, 1, path)
#else
#define FIND_CHILD_JOINT(jobj, path) FindChildJoint(jobj, path)
static inline PTR(HSD_JObj) FindChildJoint(PTR(HSD_JObj) jobj, const BE(s32)* path)
{
    s32 sister;

    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    jobj = HSD_JObjGetChild(jobj);
    for (sister = 0; COUNTED_LOOP(sister == 0, sister < *path); sister++) {
        jobj = HSD_JObjGetNext(jobj);
        if (GC_FALLS_THROUGH(jobj == NULL))
            return NULL;
    }
    return jobj;
}
#endif

// Slot 36 of the vtable. A plug with a wire puts it around the first object of a table of the game, and straightens its
// own first joint around two axes; then only the wire's first end stays tied, to a place the plug holds.
void XObjPlug_Reset(PTR(XObjPlug) object)
{
    XObj_Reset(object);
    object->word_d3c = 0;
    if (GC_FALLS_THROUGH((object->status.flags & PLUG_STATUS_HAS_WIRE) != 0)) {
        Vec centre = MainGame.object_bc->group1_object_vec;

        Wire_PlaceInCircle(GC_ADDRESS_OF(object->wire), centre.x, centre.y, centre.z);
        PLUG_JOINT_PATH(path);
        LOCAL_JOBJ(child, FIND_CHILD_JOINT(object->jobj, path));
        SetRotationX(child, 0.0f);
        SetRotationZ(child, 0.0f);
        DESTROY_LOCAL_JOBJ(child);
    }
    Wire_SetEnd(GC_ADDRESS_OF(object->wire), 0, GC_ADDRESS_OF(object->wire_start));
    Wire_SetEnd(GC_ADDRESS_OF(object->wire), 1, NULL);
    Wire_SetEnd(GC_ADDRESS_OF(object->wire), 2, NULL);
    object->word_d38 = 0;
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(object->second_object), Reset)();
    object->word_16d8 = -1;
}

// Slot 35 of the vtable.
void XObjPlug_ResetState(PTR(XObjPlug) object)
{
    object->status.flags &= ~PLUG_STATUS;
}
