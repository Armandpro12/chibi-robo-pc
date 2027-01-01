// What the unit game/ccameraactionchase.cpp works with: the camera that follows an object.
//
// The class name is the game's (RTTI); the field names are [hypothesis]. The layouts are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONCHASE_H
#define GAME_CCAMERAACTIONCHASE_H

#include "ccameraactionevt.h"

class CCameraActionChase : public CInterfaceCameraAction {
public:
    BE(u32) fields_not_used_here;
    BE(f32) number_44; // reset to 105 and one half; roles not known yet
    BE(f32) number_48;

    GAME_DESTRUCTOR(CCameraActionChase)
};

#endif // GAME_CCAMERAACTIONCHASE_H
