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

// The sounds of the animations of the toys, by the number of their model, among other data of the unit.
struct ToySounds {
    BE(u8) fields_not_used_here[0x68];
    AnimSfxLine model_110[1]; // the number of lines is not known
    BE(u8) fields_not_used_here_b[0x374 - 0x80];
    AnimSfxLine model_6f[5]; // the numbers of lines: up to the next table [hypothesis]
    AnimSfxLine model_1fc[8];
    AnimSfxLine model_26c[2];
    AnimSfxLine model_159[2];
    AnimSfxLine model_117[12];
    AnimSfxLine model_1fb[4];
    AnimSfxLine model_317[8];
    AnimSfxLine model_25e[5];
};

#endif // GAME_XOBJACTORTOY_H
