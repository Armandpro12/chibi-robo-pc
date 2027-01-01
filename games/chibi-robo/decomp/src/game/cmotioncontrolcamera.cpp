// The camera whose moves are made by a camera action (game/cmotioncontrolcamera.cpp): three small methods.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cmotioncontrolcamera_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. The unit's name and bounds are
// [hypothesis]. Names: the class from the game's type descriptors (RTTI), the methods from what they were seen to do
// [hypothesis], a number at their end is the place in the vtable. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cmotioncontrolcamera.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
f32 CMotionControlCamera_GetFovRatio(CMotionControlCamera* camera);
MotionBool CMotionControlCamera_IsAction(CMotionControlCamera* camera, s32 index);
void CMotionControlCamera_CallActionSlot6(CMotionControlCamera* camera);
}

extern CGame MainGame;

// The single quotient (fdivs), which gcsrc.h has no name for.
#define MOTION_FDIVS(a, b) ((a) / (b))
#endif

#define AREA_ACTION 1 // the place, in the list of actions, of the camera of an area [hypothesis]

// The camera's field of view divided by the global distance of the camera of an area; 1 when that distance is 0.
f32 CMotionControlCamera_GetFovRatio(PTR(CMotionControlCamera) camera)
{
    PTR(CCameraActionArea) area_action = GC_PTR_CAST(CCameraActionArea, MainGame.camera_actions[AREA_ACTION]);
    f32 distance = GC_VIRTUAL_CALL(area_action, GetGlobalDistance)();

    if (GC_FALLS_THROUGH(distance))
        return MOTION_FDIVS(camera->fov, distance);
    return 1.0f;
}

// Is the action in use the one at this place of the list?
MotionBool CMotionControlCamera_IsAction(PTR(CMotionControlCamera) camera, s32 index)
{
    return camera->action == MainGame.camera_actions[index];
}

// What slot 6 of the action's vtable does is not known yet.
void CMotionControlCamera_CallActionSlot6(PTR(CMotionControlCamera) camera)
{
    if (GC_FALLS_THROUGH(camera->action != NULL))
        GC_VIRTUAL_CALL(camera->action, NoOp6)();
}
