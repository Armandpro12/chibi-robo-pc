// A controller as the game reads it once a frame (game/system/cpad.cpp): CPadOne.
//
// Class names: the game's type descriptors (RTTI). Field names are [hypothesis]: what the two methods do with the
// field. Written from the disassembly of both versions.
#ifndef GAME_SYSTEM_CPAD_H
#define GAME_SYSTEM_CPAD_H

#include "decomp/gcsrc.h"

// The state of a controller in the HSD library (HSD_PadStatus of sysdolphin/baselib/controller.h, 0x44 bytes); only
// the fields this unit reaches are described.
struct PadStatus {
    BE(u32) button; // held: the console's buttons, then the directions of the two sticks as buttons
    BE(u8) fields_not_used_here[0x20 - 4];
    BE(f32) normal_stick_x;
    BE(f32) normal_stick_y;
    BE(f32) normal_sub_stick_x;
    BE(f32) normal_sub_stick_y;
    BE(f32) normal_analog_l;
    BE(f32) normal_analog_r;
    BE(u8) fields_not_used_here_b[0x41 - 0x38];
    BE(u8) can_rumble;
    BE(u8) fields_not_used_here_c[2];
};

// The directions that repeat while they are held: up, down, left, right.
enum { REPEATED_DIRECTION_COUNT = 4 };

// One controller (0x54 bytes). Each set of buttons is kept twice: as read, and with the stick directions added to the
// direction buttons (`..._merged`).
class CPadOne {
public:
    BE(u8) port; // the controller's number
    BE(u8) fields_not_used_here[3];
    BE(u32) held;
    BE(u32) held_merged;
    BE(u32) last_held; // at the update before
    BE(u32) last_held_merged;
    BE(u32) pressed; // since the update before
    BE(u32) pressed_merged;
    BE(u32) repeated; // pressed, or a direction held long enough
    BE(u32) repeated_merged;
    BE(s32) repeat_delay[REPEATED_DIRECTION_COUNT]; // frames before the direction repeats
    BE(f32) stick_x;
    BE(f32) stick_y;
    BE(f32) sub_stick_x;
    BE(f32) sub_stick_y;
    BE(f32) analog_l;
    BE(f32) analog_r;
    BE(u32) can_rumble;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CPadOne); // in cprimitive.cpp
#if GC_ORIGINAL_COMPILER
    virtual ~CPadOne() {}
#endif
    GC_VIRTUAL(Init, 1) void Init(u8 port);       // CPadOne_Init
    GC_VIRTUAL(Reset, 2) void Reset();            // CPadOne_Reset
    GC_VIRTUAL(Update, 3) void Update(s32 frames); // CPadOne_Update
};

#endif
