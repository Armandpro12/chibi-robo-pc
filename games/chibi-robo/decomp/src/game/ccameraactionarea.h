// What the unit game/ccameraactionarea.cpp works with: the camera of an area of the scene [hypothesis, from the name].
//
// The class name is the game's (RTTI); the field names are [hypothesis]. The layouts are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONAREA_H
#define GAME_CCAMERAACTIONAREA_H

#include "main_game.h"
#include "xobjleticker.h"

class CCameraActionArea : public CInterfaceCameraAction {
public:
    BE(u32) fields_not_used_here;
    BE(s32) word_44; // the roles of the words are not known yet
    BE(s32) word_48;
    BE(s32) word_4c;
    BE(u32) fields_not_used_here_b;
    BE(s32) word_54;
    BE(s32) word_58;
    BE(s32) word_5c;
    BE(s32) word_60;
    PTR(XObj) object; // the player's character [hypothesis]

    GAME_DESTRUCTOR(CCameraActionArea)
    GAME_SLOT(23)
    GC_VIRTUAL(GetGlobalDistance, 24) f32 GetGlobalDistance(); // CCameraActionArea_GetGlobalDistance
};

#endif // GAME_CCAMERAACTIONAREA_H
