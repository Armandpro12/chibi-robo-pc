// A character that swings. The class name is the game's (RTTI), the field names are [hypothesis].
#ifndef GAME_XOBJACTOR3_H
#define GAME_XOBJACTOR3_H

#include "xobjs.h"

class XObjActor3 : public XObj {
public:
    BE(u8) fields_not_used_here[0xB88 - 0x980];
    BE(s32) swing_frames; // since the start: one turn of the angle every 60

    GC_CONSTRUCTOR(XObjActor3);
    GAME_DESTRUCTOR(XObjActor3)
};

// The methods of the character's states: the program holds their values in one table and copies them to another one
// when it starts, before anything runs. What precedes them is other data of the unit.
#define ACTOR3_STATE_COUNT 20
struct Actor3StateMethods {
    BE(u8) fields_not_used_here[0x130];
    StateMethod values[ACTOR3_STATE_COUNT];
    StateMethod methods[ACTOR3_STATE_COUNT];
};

#endif // GAME_XOBJACTOR3_H
