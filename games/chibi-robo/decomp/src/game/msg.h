// Types of game/msg.cpp: the window that shows the messages.
//
// The class has no name in the game's type descriptors that this unit shows: every name is [hypothesis]. Written from
// the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MSG_H
#define GAME_MSG_H

#include "game.h"

// One of the 400 records of the window, taken for its characters; where a record starts is [hypothesis].
#define MESSAGE_CHARACTER_COUNT 400
struct MessageCharacter {
    BE(s16) angle_a; // degrees, two copies of the same at first
    BE(s16) angle_b;
    BE(u8) fields_not_used_here[0x2AC - 4];
};

// Three bytes, taken for a colour [hypothesis].
struct MessageColor {
    BE(u8) red, green, blue;
};

// Two of its functions are called on a part of the game's state, 0x5D0E8 bytes after its start.
struct MessageWindow {
    BE(u8) fields_not_used_here[0x804];
    BE(s32) word_804; // roles of the numbered fields not known yet
    BE(u8) fields_not_used_here_b[0x898 - 0x808];
    BE(s32) word_898;
    BE(u8) fields_not_used_here_c[0x8A4 - 0x89C];
#if GC_ORIGINAL_COMPILER
    u8 option_a : 1;
    u8 option_b : 1;
    u8 option_c : 1;
    u8 option_d : 1;
    u8 option_e : 1;
    u8 option_f : 1;
#else
    gc::bitword<u8> options; // the byte the original reads
#endif
    BE(u8) fields_not_used_here_d[0x15EE - 0x8A5];
    MessageCharacter characters[MESSAGE_CHARACTER_COUNT];
    BE(u8) fields_not_used_here_e[0x4450C - (0x15EE + 400 * 0x2AC)];
    BE(s32) word_4450c;
    BE(f32) float_44510;
    BE(f32) float_44514;
    BE(s32) word_44518;
    BE(s32) word_4451c;
    BE(s32) word_44520;
    Vec vec_44524;
    BE(u8) fields_not_used_here_f[0x44570 - 0x44530];
    BE(f32) line_height; // [hypothesis on the name]
    BE(f32) float_44574; // "not a number" at first
    BE(u32) color; // red in its highest byte, then green, blue, alpha
    BE(f32) float_4457c;
    BE(f32) float_44580;
    BE(f32) float_44584;
    BE(u8) byte_44588;
    BE(u8) fields_not_used_here_g[3];
    BE(s32) word_4458c;
    BE(u8) fields_not_used_here_h[0x445AC - 0x44590];
    BE(s32) word_445ac;
    BE(f32) float_445b0;
    BE(f32) float_445b4;
    BE(f32) float_445b8;
    BE(u8) fields_not_used_here_i[4];
    BE(s32) word_445c0;
    BE(f32) float_445c4;
    BE(f32) float_445c8;
    BE(u8) fields_not_used_here_j[4];
    BE(s32) word_445d0;
    BE(s32) word_445d4;
    BE(s32) word_445d8;
    MessageColor colors[3];
    BE(u8) fields_not_used_here_k[3];
    BE(s32) word_445e8;
    BE(s32) word_445ec;
    BE(s32) word_445f0;
    BE(u8) fields_not_used_here_l[4];
    BE(s32) word_445f8;
    BE(s32) word_445fc;
    BE(f32) x; // of the screen, in pixels [hypothesis]
    BE(f32) y;
    BE(s32) word_44608;
    Vec vec_4460c;
};

#if GC_ORIGINAL_COMPILER
#define WINDOW_SET_OPTION(window, name, bit, value) ((window)->name = (value))
#else
#define WINDOW_SET_OPTION(window, name, bit, value) ((window)->options.set(gc::bits<u8, bit, 1>{}, (value)))
#endif

#endif
