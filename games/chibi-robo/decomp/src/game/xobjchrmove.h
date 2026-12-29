// What the unit of the robot's movements (game/xobjchrmove.cpp) works with: the state of one of the robot's actions,
// the buttons it reads, a glow, and what the robot takes for its target.
//
// Every name is [hypothesis], except those of the headers included here: they say what the code decompiled so far does
// with them. fields_not_used_here holds the bytes this code does not reach; a type ends after the last field reached.
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_XOBJCHRMOVE_H
#define GAME_XOBJCHRMOVE_H

#include "xobjchr.h"

// One of the robot's actions. The functions of this unit that take one are given it by the same callers; whether all
// the actions share the last fields is not known yet.
struct ChrAction {
    PTR(XObjChr) robot;
    BE(s32) state; // 0: nothing to do
    BE(u8) fields_not_used_here[0x2C - 0x8];
    BE(u32) ring_wanted; // not zero: the ring appears in the state 0
    BE(u8) fields_not_used_here_b[0xB0 - 0x30];
    BE(f32) ring_strength; // from 0 to 1
    BE(f32) ring_angle_a;
    BE(f32) ring_angle_b;
};

// What the robot's actions read of the controller.
struct ChrButtons {
    BE(u8) fields_not_used_here[0x14];
    BE(u32) buttons; // the console's button bits
};

struct ChrGlow {
    BE(s32) active;
    BE(u8) fields_not_used_here[0x10 - 0x4];
    BE(f32) strength; // from 0 to 1
};

// An object the robot can act on, and what it does with it [hypothesis].
struct ChrTarget {
    BE(u8) fields_not_used_here[0x20];
    PTR(XObj) object;
    BE(s32) use; // CHR_TARGET_USE_ENDED: no longer counts as a target
};

#endif // GAME_XOBJCHRMOVE_H
