// What the unit game/xobjactortoy.cpp works with: the classes are in xobjs.h and game.h.
#ifndef GAME_XOBJACTORTOY_H
#define GAME_XOBJACTORTOY_H

#include "xobjs.h"

struct JointPath3 {
    BE(s32) steps[3];
};

// The constants of the unit's functions. Only the paths of two joints are used here.
struct ActorToyConstants {
    BE(u8) fields_not_used_here[0x1F0];
    JointPath3 part_with_flag; // the joint to show when the character's flag is set
    JointPath3 part_without_flag; // the joint to hide when it is not
    BE(u8) fields_not_used_here_b[0x380 - 0x208];
};

#endif // GAME_XOBJACTORTOY_H
