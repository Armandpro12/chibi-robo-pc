// The robot's movements (game/xobjchrmove.cpp): the ring and the speed of its actions, a glow, the vectors of its
// joint, the tests on its target.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjchrmove_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: every name is [hypothesis]
// and says what the function was seen to do; the text of the assertions comes from sysdolphin's jobj.h. Written from
// the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "main_game.h"
#include "xobjchrmove.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void ChrAction_NoOp(ChrAction* action);
void ChrAction_UpdateRing(ChrAction* action, u32 frames);
void ChrAction_StopWithTool3(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_SetSpeedByState(ChrAction* action, ChrButtons* input, f32* speed);
void ChrGlow_Update(ChrGlow* glow, s32 is_on, u32 frames);
void ChrAction_LeaveState5(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_ChooseRing(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_Stop(ChrAction* action, ChrButtons* input, f32* speed);
void CXObj_ReadJointGroups(CXObj* object);
GameBool ChrTarget_IsSubtype38(ChrTarget* target);
GameBool ChrTarget_IsSubtype16(ChrTarget* target);
GameBool ChrTarget_IsSubtype15(ChrTarget* target);
GameBool ChrTarget_IsSubtype10(ChrTarget* target);

void __assert(const char* file, s32 line, const char* condition);
}

extern CGame MainGame;
#endif

// a * c + b and b - a * c with one rounding (fmadds, fnmsubs), as in xobjchr.cpp.
#if GC_ORIGINAL_COMPILER
#define CHR_FMADDS(a, c, b) ((a) * (c) + (b))
#define CHR_FNMSUBS(a, c, b) ((b) - (a) * (c))
#else
#define CHR_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define CHR_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#endif

#define BUTTON_B 0x200u // the console's button bit
#define STATUS_IS_TARGET 0x0000400000000000ull // [hypothesis]
#define TARGET_TYPE 8
#define CHR_TARGET_USE_ENDED 0xF // [hypothesis]

// --- the robot's actions --------------------------------------------------------------------------------------------

// A step with nothing to do.
void ChrAction_NoOp(PTR(ChrAction) action)
{
}

// Moves the ring of an action for `frames` frames: it appears and turns while it is wanted, then fades out.
void ChrAction_UpdateRing(PTR(ChrAction) action, u32 frames)
{
    if (GC_FALLS_THROUGH(action->state == 0) && GC_FALLS_THROUGH(action->ring_wanted != 0) &&
        GC_FALLS_THROUGH(action->robot->stops_ring == 0)) {
        if (GC_FALLS_THROUGH(action->ring_strength < 1.0f)) {
            f32 strength = CHR_FMADDS(0.05f, (f32)frames, action->ring_strength);
            action->ring_strength = strength;
            if (GC_FALLS_THROUGH(strength > 1.0f))
                action->ring_strength = 1.0f;
        }
        action->ring_angle_a = GC_FSUBS(action->ring_angle_a, GC_FMULS(0.08726646f, (f32)frames));
        action->ring_angle_b = GC_FSUBS(action->ring_angle_b, GC_FMULS(0.08726646f, (f32)frames));
    } else if (GC_FALLS_THROUGH(action->ring_strength > 0.0f)) {
        f32 strength = CHR_FNMSUBS(0.05f, (f32)frames, action->ring_strength);
        action->ring_strength = strength;
        if (GC_FALLS_THROUGH(strength < 0.0f))
            action->ring_strength = 0.0f;
    }
}

// The number of what the robot holds.
static inline s32 GetHeldTool(PTR(XObjChr) robot)
{
    if (GC_FALLS_THROUGH(robot->next_tool >= 0))
        return robot->next_tool;
    return robot->tool;
}

static inline GameBool IsInState(PTR(ChrAction) action, s32 state)
{
    return state == action->state;
}

// The robot does not move in the states 1 to 5 when it holds the tool 3.
void ChrAction_StopWithTool3(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(GetHeldTool(action->robot) == 3)) {
        if (GC_TAKEN(IsInState(action, 1)) || GC_FALLS_THROUGH(IsInState(action, 2)))
            *speed = 0.0f;
        else if (GC_TAKEN(IsInState(action, 3)) || GC_TAKEN(IsInState(action, 4)) ||
                 GC_FALLS_THROUGH(IsInState(action, 5)))
            *speed = 0.0f;
    }
}

// Full speed in the states 4 to 8, none in the others; the state 0 leaves the speed as it is.
void ChrAction_SetSpeedByState(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(IsInState(action, 4)))
        *speed = 1.0f;
    else if (GC_FALLS_THROUGH(IsInState(action, 6)))
        *speed = 1.0f;
    else if (GC_TAKEN(IsInState(action, 7)) || GC_TAKEN(IsInState(action, 8)) ||
             GC_FALLS_THROUGH(IsInState(action, 5)))
        *speed = 1.0f;
    else if (GC_FALLS_THROUGH(action->state != 0))
        *speed = 0.0f;
}

// Moves a glow for `frames` frames: slowly to its full strength while it is on, faster to zero, where it ends.
void ChrGlow_Update(PTR(ChrGlow) glow, s32 is_on, u32 frames)
{
    if (GC_FALLS_THROUGH(glow->active != 0)) {
        if (GC_FALLS_THROUGH(is_on != 0)) {
            if (GC_FALLS_THROUGH(glow->strength < 1.0f)) {
                f32 strength = CHR_FMADDS(0.01f, (f32)frames, glow->strength);
                glow->strength = strength;
                if (GC_FALLS_THROUGH(strength > 1.0f))
                    glow->strength = 1.0f;
            }
        } else if (GC_FALLS_THROUGH(glow->strength > 0.0f)) {
            f32 strength = CHR_FNMSUBS(0.05f, (f32)frames, glow->strength);
            glow->strength = strength;
            if (GC_FALLS_THROUGH(strength < 0.0f)) {
                glow->strength = 0.0f;
                glow->active = 0;
            }
        }
    }
}

// One of the first two state words is set, and not the third one.
static inline GameBool HasStateOnly(PTR(CGame) game)
{
    return (GC_TAKEN(game->state_word_a != 0) || GC_FALLS_THROUGH(game->state_word_b != 0)) &&
           GC_FALLS_THROUGH(game->state_word_c == 0);
}

// The same test as CGame_IsFlag1AloneSet (game/xobjchr.cpp).
static inline GameBool IsPausedByFlag0(PTR(CGame) game)
{
    return GC_FALLS_THROUGH((game->flags & 1) != 0) && GC_FALLS_THROUGH((game->flags & 0x22) == 0) &&
           GC_FALLS_THROUGH(!HasStateOnly(game));
}

// In the state 5, the button B asks for the state 8, and two of the robot's animations stop it; it does not move in the
// other states, but for the state 0, which leaves the speed as it is.
void ChrAction_LeaveState5(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(action->state == 5)) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0)) {
            if (GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0))
                action->state = 8;
            if (GC_TAKEN(action->robot->animation == 0x8A) || GC_FALLS_THROUGH(action->robot->animation == 0x8C))
                *speed = 0.0f;
        }
    } else if (GC_FALLS_THROUGH(action->state != 0)) {
        *speed = 0.0f;
    }
}

// In the state 5, the ring is wanted while the button B is down; the speed as above.
void ChrAction_ChooseRing(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    action->ring_wanted = 0;
    if (GC_FALLS_THROUGH(action->state == 5)) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) && GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0))
            action->ring_wanted = 1;
    } else if (GC_FALLS_THROUGH(action->state != 0)) {
        *speed = 0.0f;
    }
}

// The robot does not move, but for the state 0, which leaves the speed as it is.
void ChrAction_Stop(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(action->state != 0))
        *speed = 0.0f;
}

// --- the vectors of a joint -----------------------------------------------------------------------------------------

// The inline functions of sysdolphin's jobj.h, with its texts and line numbers. The original compiler left no trace of
// the test of the destination in the first and the last one.
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), line, GC_TEXT(jobj_h_jobj, "jobj"));
}

static inline void HSD_JObjGetTranslation(PTR(HSD_JObj) jobj, Quaternion* translate)
{
    AssertJObj(jobj, 996);
    translate->x = jobj->translate.x;
    translate->y = jobj->translate.y;
    translate->z = jobj->translate.z;
}

static inline void HSD_JObjGetRotation(PTR(HSD_JObj) jobj, Quaternion* rotate)
{
    AssertJObj(jobj, 733);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 734, GC_TEXT(jobj_h_rotate, "rotate"));
    rotate->x = jobj->rotate.x;
    rotate->y = jobj->rotate.y;
    rotate->z = jobj->rotate.z;
    rotate->w = jobj->rotate.w;
}

static inline void HSD_JObjGetScale(PTR(HSD_JObj) jobj, Quaternion* scale)
{
    AssertJObj(jobj, 849);
    scale->x = jobj->scale.x;
    scale->y = jobj->scale.y;
    scale->z = jobj->scale.z;
}

// Puts a value in a group of three vectors, with no change to come.
static inline void SetGroup(CObjVec& object_vec, CVec& vec_a, CVec& vec_b, f32 x, f32 y, f32 z)
{
    object_vec.Set(x, y, z);
    vec_a.Set(x, y, z);
    vec_b.Set(0.0f, 0.0f, 0.0f);
}

// The three groups of the object take its joint's translation, rotation and scale, read one after the other into the
// same local.
void CXObj_ReadJointGroups(PTR(CXObj) object)
{
    Quaternion value;

    HSD_JObjGetTranslation(object->jobj, &value);
    SetGroup(object->group1_object_vec, object->group1_vec_a, object->group1_vec_b, value.x, value.y, value.z);
    HSD_JObjGetRotation(object->jobj, &value);
    SetGroup(object->group2_object_vec, object->group2_vec_a, object->group2_vec_b, value.x, value.y, value.z);
    HSD_JObjGetScale(object->jobj, &value);
    SetGroup(object->group3_object_vec, object->group3_vec_a, object->group3_vec_b, value.x, value.y, value.z);
}

// --- the robot's target ---------------------------------------------------------------------------------------------

// The type and the subtype an attribute record gives, 0 without a record.
static inline s16 GetType(PTR(ObjectAttribute) attribute)
{
    if (GC_FALLS_THROUGH(attribute != NULL))
        return attribute->type;
    return 0;
}

static inline s16 GetSubtype(PTR(ObjectAttribute) attribute)
{
    if (GC_FALLS_THROUGH(attribute != NULL))
        return attribute->subtype;
    return 0;
}

// The same for the target, -1 without a record. The record is tested twice, as in the original.
static inline s16 GetTargetType(PTR(const ChrTarget) target)
{
    if (GC_FALLS_THROUGH(target->object->attr_info.attribute != NULL))
        return GetType(target->object->attr_info.attribute);
    return -1;
}

static inline s16 GetTargetSubtype(PTR(const ChrTarget) target)
{
    if (GC_FALLS_THROUGH(target->object->attr_info.attribute != NULL))
        return GetSubtype(target->object->attr_info.attribute);
    return -1;
}

static inline bool HasTarget(PTR(const ChrTarget) target)
{
    bool result = false;

    if (GC_FALLS_THROUGH(target->object != NULL) &&
        GC_FALLS_THROUGH((target->object->status.flags & STATUS_IS_TARGET) != 0))
        result = true;
    return result;
}

static inline bool HasTargetOfType(PTR(const ChrTarget) target, s32 type)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTarget(target)) && GC_FALLS_THROUGH(GetTargetType(target) == type))
        result = true;
    return result;
}

static inline bool HasTargetOfSubtype(PTR(const ChrTarget) target, s32 type, s32 subtype)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTargetOfType(target, type)) && GC_FALLS_THROUGH(GetTargetSubtype(target) == subtype))
        result = true;
    return result;
}

static inline bool IsTargetOfSubtype(PTR(const ChrTarget) target, s32 subtype)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTargetOfSubtype(target, TARGET_TYPE, subtype)) &&
        GC_FALLS_THROUGH(target->use != CHR_TARGET_USE_ENDED))
        result = true;
    return result;
}

// The robot's target is an object of a given subtype.
GameBool ChrTarget_IsSubtype38(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x38);
}

GameBool ChrTarget_IsSubtype16(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x16);
}

GameBool ChrTarget_IsSubtype15(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x15);
}

GameBool ChrTarget_IsSubtype10(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x10);
}
