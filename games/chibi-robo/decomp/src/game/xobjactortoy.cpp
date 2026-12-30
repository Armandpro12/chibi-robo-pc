// A character that holds two other objects (game/xobjactortoy.cpp): two of its methods, and the functions of an object
// made of a joint (CJObj) this unit holds a copy of.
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
void XObjActorToy_ClearStateMethod(XObjActorToy* actor);
void CJObj_SetJObj(CJObj* object, HSD_JObj* jobj);
void XObjActorToy_UpdatePartVisibility(XObjActorToy* actor);

// Functions of other units and libraries this unit calls.
void HSD_JObjSetFlags(HSD_JObj* jobj, u32 flags);
void HSD_JObjClearFlags(HSD_JObj* jobj, u32 flags);
void __assert(const char* file, int line, const char* expression);
}

// The original's null pointer to a method (the compiler's own constant).
extern StateMethod __ptmf_null;
extern ActorToyConstants actor_toy_constants;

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
