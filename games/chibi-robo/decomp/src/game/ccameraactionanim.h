// What the unit game/ccameraactionanim.cpp works with: the camera that does what an animated camera object does.
//
// The class name is the game's (RTTI); the field names are [hypothesis]. The layouts are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONANIM_H
#define GAME_CCAMERAACTIONANIM_H

#include "xobjleticker.h"

class CCameraActionAnim : public CInterfaceCameraAction {
public:
    PTR(CCamera) camera;     // the object's, NULL: none
    PTR(XObjCamera) object;  // taken for this class because its camera comes right after its XObj part [hypothesis]

    GAME_DESTRUCTOR(CCameraActionAnim)
};

#endif // GAME_CCAMERAACTIONANIM_H
