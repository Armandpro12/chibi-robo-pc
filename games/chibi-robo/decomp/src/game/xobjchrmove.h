// What the unit of the robot's movements (game/xobjchrmove.cpp) works with: the state of one of the robot's actions,
// the buttons it reads, a glow, and what the robot takes for its target.
//
// Every name is [hypothesis], except those of the headers included here: they say what the code decompiled so far does
// with them. fields_not_used_here holds the bytes this code does not reach; a type ends after the last field reached.
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_XOBJCHRMOVE_H
#define GAME_XOBJCHRMOVE_H

#include "xobjchr.h"

// What all the robot's actions have in common (XAction). SetRobot is XAction_SetRobot in xobjchr.cpp; the name of the
// other one says when it is called.
class ChrActionBase {
public:
    PTR(XObjChr) robot;
    BE(s32) state; // 0: nothing to do
    GC_VTABLE_POINTER

    GC_VIRTUAL(SetRobot, 0) void SetRobot(PTR(XObjChr) robot);
    GC_VIRTUAL(EndReset, 1) void EndReset();
};

// One of the two circles of a ring; only its address is used here.
struct ChrRingCircle {
    BE(u8) fields_not_used_here[0x34];
};

// One of the robot's actions. The functions of this unit that take one are given it by the same callers; whether all
// the actions share the last fields is not known yet.
class ChrAction : public ChrActionBase {
public:
    BE(u8) fields_not_used_here[0x2C - 0xC];
    BE(u32) ring_wanted; // not zero: the ring appears in the state 0
    Vec vec_30;          // reset to zero, as the next one; roles not known yet
    Vec vec_3c;
    ChrRingCircle ring_circles[2];
    BE(f32) ring_strength; // from 0 to 1
    BE(f32) ring_angle_a;
    BE(f32) ring_angle_b;
    BE(f32) number_bc; // reset to "not a number"; role not known yet
};

// An action on an object. ChrTarget may be the same object, seen by other functions.
class ChrTargetAction : public ChrActionBase {
public:
    BE(u8) fields_not_used_here[0x20 - 0xC];
    PTR(XObj) target;
    BE(u8) fields_not_used_here_b[0x2C - 0x24];
    BE(f32) state_number; // set to zero with some of the new states
    BE(u8) fields_not_used_here_c[0x48 - 0x30];
    BE(s16) short_48; // reset to -1; roles of this one and of the next ones not known yet
    BE(u8) fields_not_used_here_d[0x60 - 0x4A];
    BE(s32) word_60;
    BE(u8) fields_not_used_here_e[0x6C - 0x64];
    BE(s32) word_6c;
    BE(u8) fields_not_used_here_f[0x74 - 0x70];
    BE(s32) word_74;
};

// What the robot's actions read of the controller.
struct ChrButtons {
    BE(u8) fields_not_used_here[0x4];
    BE(u32) held_buttons; // the console's button bits; an action ends when one is no longer there
    BE(u8) fields_not_used_here_b[0x14 - 0x8];
    BE(u32) buttons; // the same bits; starts the actions
    BE(u8) fields_not_used_here_c[0x34 - 0x18];
    BE(f32) stick_x;
    BE(f32) stick_y;
};

struct ChrGlow {
    BE(s32) active;
    Vec position; // from the place it is drawn around, before it is turned
    BE(f32) strength; // from 0 to 1
};

// Discs of light drawn on the screen where a position is seen, two for each group.
#define CHR_HALO_GROUP_COUNT 10
#define CHR_HALO_COUNT 2
struct ChrHalo {
    Vec position;
    BE(f32) strength; // not positive: not drawn
    BE(f32) radius;
    BE(u32) color; // red, green, blue, alpha
};
struct ChrHaloGroup {
    BE(u8) fields_not_used_here[0xB4];
    ChrHalo halos[CHR_HALO_COUNT];
    BE(u8) fields_not_used_here_b[0xD84 - 0xE4];
};
struct ChrHalos {
    BE(u8) fields_not_used_here[0x30];
    ChrHaloGroup groups[CHR_HALO_GROUP_COUNT];
};

// The band around the glow's disc: at each step around it, a point near the disc's edge, then one outside.
#define GLOW_STEP_COUNT 25
struct ColoredVertex {
    Vec position;
    BE(u32) color; // red, green, blue, alpha
};
struct GlowBand {
    ColoredVertex vertices[2 * GLOW_STEP_COUNT];
};

// An object the robot can act on, and what it does with it [hypothesis].
struct ChrTarget {
    BE(u8) fields_not_used_here[0x20];
    PTR(XObj) object;
    BE(s32) use; // CHR_TARGET_USE_ENDED: no longer counts as a target
};

#endif // GAME_XOBJCHRMOVE_H
