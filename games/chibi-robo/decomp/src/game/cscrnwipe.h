// Classes of game/cscrnwipe.cpp: the wipes drawn over the whole screen (a coloured shape that grows or shrinks), and a
// small record that shakes the screen.
//
// One header for two compilers, as game.h, whose rules hold here too: names of classes from the game's type descriptors
// (RTTI) except the ones marked [hypothesis]; field names are [hypothesis]. Written from the disassembly of both
// versions; the layouts are the same in US and PAL.
#ifndef GAME_CSCRNWIPE_H
#define GAME_CSCRNWIPE_H

#include "xobjs.h"

// A pair of numbers, one for each direction of the screen [hypothesis].
struct ScreenPair {
    BE(f32) x, y;
};

// A wipe (0x64 bytes), base of the circle, tile, texture and custom ones. It is a screen colour, whose three values are
// the current colour, the one it goes to and what it gains at each frame; then the same three values for the size of
// the shape.
class CScrnWipe : public CScrnColor {
public:
    BE(s32) active;
    BE(s32) stops_at_target_size; // the wipe is no longer active once its size does not change any more
    ScreenPair center;            // only cleared here
    ScreenPair size;
    ScreenPair target_size;
    ScreenPair size_speed;
    BE(f32) angle;
    BE(f32) angle_speed;

    GAME_DESTRUCTOR(CScrnWipe)
};

// The wipe with the robot's eyes [hypothesis, from the class's name], with two angles that turn all the time.
class CScrnRoboeyes : public CScrnWipe {
public:
    BE(f32) slow_angle;
    BE(f32) fast_angle;

    GAME_DESTRUCTOR(CScrnRoboeyes)
};

// Shakes the screen [hypothesis, as its name; it has no vtable]: a vector that goes to its target, and a sign that
// changes at each update. The vectors are taken for CVec objects because they are 0x10 bytes apart.
struct ScreenShake {
    CVec amplitude;
    CVec target_amplitude;
    CVec amplitude_speed;
    BE(s32) sign; // 1 or -1
};

#endif
