// Types of game/menucursor.cpp: what the screen shows over the game (HudState), the three InfoPoint objects, the first
// values of the unit's local vectors.
//
// InfoPoint is a name of the game's type descriptors (RTTI); the other names and every field name are [hypothesis].
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MENUCURSOR_H
#define GAME_MENUCURSOR_H

#include "game.h"

// The first member of the display and the one after it: only their second virtual function is known, by its call.
class HudPart {
public:
    BE(u8) fields_not_used_here[0x30];
    GC_VTABLE_POINTER

    GC_VIRTUAL_DESTRUCTOR(HudPart)
    GC_VIRTUAL(Reset, 1) void Reset();
};

#define HUD_CURSOR_COUNT 4
#define SCAN_LINE_HISTORY_COUNT 10

// A part of the game's state, 0x8F38 bytes after its start in both versions (all the calls of HudGauge_Show and
// HudPanel_Show give this address); its class is not known. Three parts of the display have a word there that says what
// they are asked to do. The fields named by their offset are set by HudState_Reset; their roles are not known yet.
struct HudState {
    HudPart part_a;
    HudPart part_b;
    BE(u8) fields_not_used_here[0x98 - 0x68];
    BE(s32) word_98;
    BE(s32) word_9c;
    BE(s32) word_a0;
    BE(s32) word_a4;
    Vec vec_a8;
    BE(s32) word_b4;
    BE(s32) word_b8;
    BE(s32) panel_request; // a HUD_* value
    BE(f32) float_c0;
    BE(f32) float_c4;
    BE(f32) panel_offset;
    BE(f32) float_cc;
    BE(f32) float_d0;
    BE(s32) word_d4;
    BE(s32) word_d8;
    BE(f32) float_dc;
    BE(f32) floats_e0[HUD_CURSOR_COUNT]; // five fields for each of four things
    BE(s32) words_f0[HUD_CURSOR_COUNT];
    BE(u8) bytes_100[HUD_CURSOR_COUNT];
    BE(f32) floats_104[HUD_CURSOR_COUNT];
    BE(f32) floats_114[HUD_CURSOR_COUNT];
    BE(u8) byte_124;
    Vec vec_128;
    BE(u8) byte_134;
    BE(f32) float_138;
    BE(f32) float_13c;
    BE(f32) float_140;
    BE(f32) float_144;
    BE(s32) clock_request; // a HUD_* value
    BE(f32) float_14c;
    BE(s32) word_150;
    BE(s32) word_154;
    BE(u8) byte_158;
    BE(u8) fields_not_used_here_b[0x164 - 0x159];
    BE(s32) day_length;      // in minutes: 5, 10 or 15 [hypothesis]
    BE(s32) next_day_length; // the same, for the third way to show the clock
    BE(f32) float_16c;
    Vec vec_170;
    BE(s32) word_17c;
    BE(s32) word_180;
    BE(s32) word_184;
    BE(s32) word_188;
    BE(f32) float_18c;
    Vec vec_190;
    BE(s32) word_19c;
    BE(s32) gauge_request; // a HUD_* value
    BE(f32) float_1a4;
    Vec vec_1a8;
    BE(s32) word_1b4;
    BE(f32) timer_opacity; // 0 to 1; 0: the time is not drawn
    BE(f32) timer_frames;  // the time HudTimer_Draw writes, in frames
    BE(u8) byte_1c0;
    BE(s32) word_1c4;
    BE(f32) scan_line_opacity; // the same as timer_opacity
    BE(f32) float_1cc;
    BE(s32) word_1d0;
    BE(f32) float_1d4;
};

// The requests: the first way, the second one, and one more for the panel. What makes the ways different is not known.
// The clock uses the third way to show itself, and has a last pair of requests of its own.
enum {
    HUD_SHOW_FIRST_WAY = 1,
    HUD_HIDE_FIRST_WAY = 2,
    HUD_SHOW_SECOND_WAY = 3,
    HUD_HIDE_SECOND_WAY = 4,
    HUD_SHOW_THIRD_WAY = 5,
    HUD_HIDE_THIRD_WAY = 6,
    HUD_SHOW_LAST_WAY = 7,
    HUD_HIDE_LAST_WAY = 8
};

// The kinds of InfoPoint: the number of a texture of the display, which is its icon.
enum {
    INFO_POINT_MIDDLE = 0x98,
    INFO_POINT_LOW = 0x99,
    INFO_POINT_HIGH = 0x9A
};

// Something the display points out [hypothesis, from the class's name] (0x88 bytes): an icon at the end of an arc, then
// a line with a number on it. The second vector of each pair is where the first one goes [hypothesis].
class InfoPoint {
public:
    BE(s32) kind;    // INFO_POINT_*
    BE(s32) texture; // the number of the icon's texture
    BE(s32) word_8;  // roles not known yet
    BE(s32) word_c;
    BE(s32) word_10;
    BE(f32) opacity; // 0 to 1; 0: nothing is drawn
    BE(s32) word_18;
    BE(f32) value; // the number, written without its fraction
    BE(f32) float_20;
    BE(f32) line_length;
    BE(f32) full_line_length; // what the digits of the number need
    Vec arc_place;
    Vec arc_target;
    Vec digits_place;
    Vec digits_target;
    Vec icon_place;
    Vec icon_target;
    BE(u8) shown;
    BE(u8) byte_75;
    BE(s32) state;
    BE(f32) icon_opacity;
    BE(s32) word_80;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(InfoPoint) { GC_SET_VTABLE(InfoPoint_vtable); }
    GAME_DESTRUCTOR(InfoPoint)
};

// A window: the ten points of its outline, which cut its corners.
#define WINDOW_OUTLINE_COUNT 10
struct WindowOutline {
    Vec points[WINDOW_OUTLINE_COUNT];
};

// A textured piece of the frame of a window: which part of the texture, then where and how big it is.
struct WindowFramePart {
    BE(f32) texture_x;
    BE(f32) texture_y;
    BE(f32) texture_scale_x;
    BE(f32) texture_scale_y;
    BE(f32) x;
    BE(f32) y;
    BE(f32) width;
    BE(f32) height;
};
#define WINDOW_FRAME_PART_COUNT 8
struct WindowFrame {
    WindowFramePart parts[WINDOW_FRAME_PART_COUNT];
};

// The first values of the unit's local vectors and tables, in the order of the program's data. The numbers that depend
// on the arguments are written over them.
struct MenucursorConstants {
    BE(u8) fields_not_used_here[0x48]; // for functions not decompiled yet
    Vec vec_128;                       // those of the fields of HudState that have these names
    Vec vec_170;
    Vec vec_190;
    Vec vec_1a8;
    BE(u8) fields_not_used_here_b[0x2A0 - 0x78];
    WindowOutline outline_points; // one by one, then the whole table
    WindowOutline outline;
    WindowFrame frame;
};

#endif
