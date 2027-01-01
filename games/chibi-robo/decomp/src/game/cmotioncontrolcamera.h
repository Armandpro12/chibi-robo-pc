// What the unit game/cmotioncontrolcamera.cpp works with: the camera whose moves are made by a camera action.
//
// The class name is the game's (RTTI); that these functions are its own, and the field names, are [hypothesis]. The
// layouts are the same in US and PAL.
#ifndef GAME_CMOTIONCONTROLCAMERA_H
#define GAME_CMOTIONCONTROLCAMERA_H

#include "ccameraactionarea.h"

// Yes or no: the original's `bool`; the gateway only takes bytes.
#if GC_ORIGINAL_COMPILER
typedef bool MotionBool;
#else
typedef u8 MotionBool;
#endif

class CMotionControlCamera : public CCamera {
public:
    BE(u8) fields_not_used_here_f[0x1D0 - 0x194];
    PTR(CInterfaceCameraAction) action; // the one that moves the camera, NULL: none

    GAME_DESTRUCTOR(CMotionControlCamera)
};

#endif // GAME_CMOTIONCONTROLCAMERA_H
