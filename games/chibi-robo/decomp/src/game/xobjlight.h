// The object that holds lights. The class name is the game's (RTTI), the field names are [hypothesis].
#ifndef GAME_XOBJLIGHT_H
#define GAME_XOBJLIGHT_H

#include "xobjs.h"

#define OBJECT_LIGHT_COUNT 8

class XObjLight : public XObj {
public:
    BE(s32) light_count;
    CLight lights[OBJECT_LIGHT_COUNT];
    BE(s32) light_numbers[OBJECT_LIGHT_COUNT]; // -1: none

    GC_CONSTRUCTOR(XObjLight);
    GAME_DESTRUCTOR(XObjLight)
};

#endif // GAME_XOBJLIGHT_H
