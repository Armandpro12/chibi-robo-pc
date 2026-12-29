// Types of game/menucursor.cpp: parts of what the screen shows over the game, seen from the functions that show or hide
// them, and the three InfoPoint objects.
//
// InfoPoint is a name of the game's type descriptors (RTTI); the other names and every field name are [hypothesis].
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MENUCURSOR_H
#define GAME_MENUCURSOR_H

#include "game.h"

// A part of the game's state, 0x8F38 bytes after its start in both versions (all the calls of the two functions below
// give this address); its class is not known. Two parts of the display have a word there that says what they are asked
// to do.
struct HudState {
    BE(u8) fields_not_used_here[0xBC];
    BE(s32) panel_request; // a HUD_* value
    BE(u8) fields_not_used_here_b[0xC8 - 0xC0];
    BE(f32) panel_offset;
    BE(u8) fields_not_used_here_c[0x1A0 - 0xCC];
    BE(s32) gauge_request; // the same
};

// The requests: the first way, the second one, and one more for the panel. What makes the ways different is not known.
enum {
    HUD_SHOW_FIRST_WAY = 1,
    HUD_HIDE_FIRST_WAY = 2,
    HUD_SHOW_SECOND_WAY = 3,
    HUD_HIDE_SECOND_WAY = 4,
    HUD_SHOW_THIRD_WAY = 5,
    HUD_HIDE_THIRD_WAY = 6
};

// Something the display points out [hypothesis, from the class's name] (0x88 bytes).
class InfoPoint {
public:
    BE(u8) fields_not_used_here[0x74];
    BE(u8) shown;
    BE(u8) fields_not_used_here_b[3];
    BE(s32) state;
    BE(u8) fields_not_used_here_c[0x84 - 0x7C];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(InfoPoint) { GC_SET_VTABLE(InfoPoint_vtable); }
    GAME_DESTRUCTOR(InfoPoint)
};

#endif
