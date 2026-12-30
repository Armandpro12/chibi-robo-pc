// The object of a map. The class name is the game's (RTTI), the field names are [hypothesis].
#ifndef GAME_XOBJMAP_H
#define GAME_XOBJMAP_H

#include "xobjs.h"

#define MAP_WORD_COUNT 16
#define MAP_LIGHT_COUNT 8

class XObjMap : public XObj {
public:
    BE(s32) words[MAP_WORD_COUNT]; // cleared with the object, as the next one; roles not known yet
    BE(s32) word_9c0;
    BE(u8) fields_not_used_here[0xB84 - 0x9C4];
    BE(s32) light_count;
    CLight lights[MAP_LIGHT_COUNT];
    BE(s32) light_numbers[MAP_LIGHT_COUNT]; // -1: none

    GC_CONSTRUCTOR(XObjMap);
    GAME_DESTRUCTOR(XObjMap)
};

#endif // GAME_XOBJMAP_H
