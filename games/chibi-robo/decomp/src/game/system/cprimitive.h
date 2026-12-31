// Types of game/system/cprimitive.cpp: the four controllers, and the part of the HSD library's state that is set up
// for them.
//
// Class names: the game's type descriptors (RTTI), except PadSet [hypothesis]. Field names are [hypothesis], those of
// PadLibrary are sysdolphin/baselib/controller.h's (the original compiler cannot include it from this folder). Written
// from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CPRIMITIVE_H
#define GAME_SYSTEM_CPRIMITIVE_H

#include "cfile.h"
#include "../game.h"
#include "ccircle.h"
#include "cpad.h"

enum { PAD_COUNT = 4 };

// What the HSD library writes in the game's memory: one read of the controllers, an entry of the pool of rumble lists.
struct PadQueueEntry {
    BE(u8) fields_not_used_here[0x34];
};
struct PadRumbleNode {
    BE(u8) fields_not_used_here[0x20];
};

// The object CurrentPad designates.
struct PadSet {
    PadQueueEntry queue[1];
    PadRumbleNode rumble_lists[4];
    CPadOne controllers[PAD_COUNT];
};

// The settings of the HSD library's controllers (HSD_PadLibraryData).
struct PadLibrary {
    BE(u8) fields_not_used_here[0x14];
    BE(u8) stick_to_buttons_off;
    BE(s8) stick_button_threshold;
    BE(u8) fields_not_used_here_b[2];
    BE(f32) stick_button_overlap; // in radians
    BE(u8) clamp_off;
    BE(u8) stick_shift;
    BE(s8) stick_max;
    BE(s8) stick_min;
    BE(u8) analog_lr_shift;
    BE(u8) analog_lr_max;
    BE(u8) analog_lr_min;
    BE(u8) fields_not_used_here_c[3];
    BE(s8) stick_scale;
    BE(u8) analog_lr_scale;
    BE(u8) fields_not_used_here_d[0x34 - 0x28];
};

// What a function uses to read one of the current controllers.
class CPad {
public:
    PTR(CPadOne) controller;
    GC_VTABLE_POINTER

    // The constructor from the controller's number, which the macros of gcsrc.h have no form for.
#if GC_ORIGINAL_COMPILER
    CPad(u8 number);
#else
    void gc_construct_CPad(u8 number);
#endif
    GAME_DESTRUCTOR(CPad)
};

#endif
