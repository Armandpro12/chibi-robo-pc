// What the unit game/ccameraactionscroll2.cpp works with: a camera action that slides [hypothesis, from the class's name].
//
// The class name is the game's (RTTI); that the functions work on it, and the field names, are [hypothesis]. The layouts
// are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONSCROLL2_H
#define GAME_CCAMERAACTIONSCROLL2_H

#include "xobjleticker.h"

// A record given to the action, copied whole; its fields are not known yet.
struct Scroll2Record {
    BE(u32) words[8];
};

class CCameraActionScroll2 : public CInterfaceCameraAction {
public:
    BE(u8) fields_not_used_here[0x8C - 0x40];
    Scroll2Record record;

    GAME_DESTRUCTOR(CCameraActionScroll2)
};

#define SCROLL2_TABLE_COUNT 256

#endif // GAME_CCAMERAACTIONSCROLL2_H
