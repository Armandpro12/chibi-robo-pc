// A character that holds two other objects (game/xobjactortoy.cpp): five of its methods, and the functions of an
// object made of a joint (CJObj) this unit holds a copy of.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjactortoy_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: the class from the game's
// type descriptors (RTTI), the methods from what they were seen to do [hypothesis]. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobjactortoy.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void XObjActorToy_ResetAction(XObjActorToy* actor);
void XObjActorToy_ClearStateMethod(XObjActorToy* actor);
void CJObj_SetJObj(CJObj* object, HSD_JObj* jobj);
void XObjActorToy_UpdatePartVisibility(XObjActorToy* actor);
void XObjActorToy_Reset(XObjActorToy* actor);
void XObjActorToy_ResetState(XObjActorToy* actor);

// The methods of the base class (game/xobjactor.cpp).
void XObjActor_ClearMotion(XObjActor* actor);
void XObjActor_Reset(XObjActor* actor);
void XObjActor_ResetState(XObjActor* actor);

// Functions of other units and libraries this unit calls.
void HSD_JObjSetFlags(HSD_JObj* jobj, u32 flags);
void HSD_JObjClearFlags(HSD_JObj* jobj, u32 flags);
void __assert(const char* file, int line, const char* expression);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern ActorToyConstants actor_toy_constants;
extern StateMethod toy_first_state_method;
extern ToySounds toy_sounds;
// Two vectors of the unit, zero-initialised.
extern Vec toy_zero_position;
extern Vec toy_zero_angles;

// Single operations gcsrc.h has no name for (fdivs), or that the companion rounds as the console does.
#define TOY_FDIVS(a, b) ((a) / (b))

// The end of a local CJObj, which the original compiler adds on its own (the companion writes the same stores).
#define DESTROY_LOCAL_JOBJ(object) ((void)0)

// Inlined in this unit, as the original does; game.cpp holds the copy.
inline CJObj::~CJObj()
{
}
#endif

#define JOINT_INLINES_READ
#include "joint_inlines.h"

#define JOBJ_HIDDEN 0x00000010u // neither the joint nor what is under it is drawn
#define TOY_STATUS_SHOWS_PART 8
#define TOY_STATUS_FIRST 1 // [hypothesis on the name]

// Where the object's record says it is, and its angles in radians.
static inline Vec GetCoordPosition(const CoordInfo& info)
{
    Vec position = toy_zero_position;
    PTR(const ObjectCoord) coord = info.coord;

    position.x = TOY_FDIVS((f32)coord->position_x, 100.0f);
    position.y = TOY_FDIVS((f32)coord->position_y, 100.0f);
    position.z = TOY_FDIVS((f32)coord->position_z, 100.0f);
    return position;
}

static inline Vec GetCoordAngles(PTR(const ObjectCoord) coord)
{
    Vec angles = toy_zero_angles;

    angles.x = GC_FMULS(0.017453292f, (f32)coord->angle_x);
    angles.y = GC_FMULS(0.017453292f, (f32)coord->angle_y);
    angles.z = GC_FMULS(0.017453292f, (f32)coord->angle_z);
    return angles;
}

// Slot 85 of the vtable: the first state and the first place of the toy; what follows depends on its model.
void XObjActorToy_ResetAction(PTR(XObjActorToy) actor)
{
    actor->status.flags = 0;
    actor->status_b.flags = 0;
    actor->status_a.flags = 0;
    actor->number_a = 0.0f;
    actor->motion_speed = 0.0f;
    actor->number_b = 0.0f;
    actor->state_method = toy_first_state_method;
    XObjActor_ClearMotion(actor);
    actor->group1_object_vec.x = GetCoordPosition(actor->coord_info).x;
    actor->group1_object_vec.y = GetCoordPosition(actor->coord_info).y;
    actor->group1_object_vec.z = GetCoordPosition(actor->coord_info).z;
    GC_VIRTUAL_CALL(actor, SetTranslate)(GC_ADDRESS_OF(actor->group1_object_vec), 0);
    for (s32 i = 0; i < TOY_RECORD_COUNT; i++) { // unrolled in the original: no branch
        actor->records[i].number = -1;
        actor->records[i].first_word = 0;
        actor->records[i].second_word = 0;
    }
    switch (GC_PATH_SWITCH(actor->attr_info.GetModelId(), toy_action_path)) {
    case 0xF:
        actor->status_b.flags |= TOY_STATUS_FIRST;
        break;
    case 0x117:
        actor->status_b.flags &= ~TOY_STATUS_SHOWS_PART;
        break;
    case 0x156:
        actor->number_a = GetCoordAngles(actor->coord_info.coord).y;
        break;
    case 0x157:
        actor->number_a = GetCoordAngles(actor->coord_info.coord).y;
        break;
    case 0x16C:
        actor->number_a = GetCoordAngles(actor->coord_info.coord).y;
        break;
    // Nothing for these ones.
    case 0x6F:
    case 0x110:
    case 0x159:
    case 0x1D3:
    case 0x1FB:
    case 0x1FC:
    case 0x25E:
    case 0x26C:
    case 0x26D:
    case 0x485:
        break;
    }
    actor->vec.Set(0.0f, 0.0f, 0.0f);
    actor->word_1fa4 = 0;
}

// Slot 82 of the vtable: no state.
void XObjActorToy_ClearStateMethod(PTR(XObjActorToy) actor)
{
    actor->state_method = __ptmf_null;
}

// Gives a joint to the object, which reads its translation, rotation and scale.
static inline void SetJoint(CJObj& object, PTR(HSD_JObj) jobj)
{
    object.jobj = jobj;
    object.ReadJoint();
}

void CJObj_SetJObj(PTR(CJObj) object, PTR(HSD_JObj) jobj)
{
    SetJoint(*object, jobj);
}

// Constructs the object without a joint.
GC_CONSTRUCTOR_OF(CJObj)
{
    GC_SET_VTABLE(CJObj_vtable);
    GC_CONSTRUCT(CVec, translate);
    GC_CONSTRUCT(CVec, rotate);
    GC_CONSTRUCT(CVec, scale);
    jobj = NULL;
    translate.Set(0.0f, 0.0f, 0.0f);
    rotate.Set(0.0f, 0.0f, 0.0f);
    scale.Set(0.0f, 0.0f, 0.0f);
}

// Shows one of the character's parts, or hides another one, by a flag.
void XObjActorToy_UpdatePartVisibility(PTR(XObjActorToy) actor)
{
    CJObj part;
    GC_CONSTRUCT(CJObj, part);

    if (GC_FALLS_THROUGH((actor->status_b.flags & TOY_STATUS_SHOWS_PART) != 0)) {
        JointPath3 path = actor_toy_constants.part_with_flag;
        SetJoint(part, FindJoint(actor->jobj, 3, path.steps));
        HSD_JObjClearFlags(part.jobj, JOBJ_HIDDEN);
    } else {
        JointPath3 path = actor_toy_constants.part_without_flag;
        SetJoint(part, FindJoint(actor->jobj, 3, path.steps));
        HSD_JObjSetFlags(part.jobj, JOBJ_HIDDEN);
    }
    DESTROY_LOCAL_JOBJ(part);
}

// Slot 36 of the vtable: the sounds depend on the toy's model.
void XObjActorToy_Reset(PTR(XObjActorToy) actor)
{
    PTR(ToySounds) sounds = GC_ADDRESS_OF(toy_sounds);

    XObjActor_Reset(actor);
    actor->word_c8c = 0;
    actor->word_1f90 = 0;
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(actor->object_a), Reset)();
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(actor->object_b), Reset)();
    switch (GC_PATH_SWITCH(actor->attr_info.GetModelId(), toy_sounds_path)) {
    case 0x6F:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_6f[0]);
        break;
    case 0x110:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_110[0]);
        break;
    case 0x117:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_117[0]);
        break;
    case 0x159:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_159[0]);
        break;
    case 0x1FB:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_1fb[0]);
        break;
    case 0x1FC:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_1fc[0]);
        break;
    case 0x25E:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_25e[0]);
        break;
    case 0x317:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_317[0]);
        break;
    case 0x26C:
    case 0x485:
        actor->anim_sfx_lines = GC_ADDRESS_OF(sounds->model_26c[0]);
        break;
    default:
        actor->anim_sfx_lines = NULL;
        break;
    }
}

// Slot 35 of the vtable.
void XObjActorToy_ResetState(PTR(XObjActorToy) actor)
{
    XObjActor_ResetState(actor);
    actor->word_c8c = 0;
    actor->word_1f90 = 0;
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(actor->object_a), ResetState)();
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(actor->object_b), ResetState)();
}
