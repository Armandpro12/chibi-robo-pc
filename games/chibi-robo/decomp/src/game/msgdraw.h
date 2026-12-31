// Types of game/msgdraw.cpp: the texts of a message window, with the window's background and the characters.
//
// The class has no name in the game's type descriptors that this unit shows: every name is [hypothesis]. Its first
// fields and its last ones are those of MessageWindow (msg.h), from 0x8A0 bytes after the start of that one
// [hypothesis: the same code gives both their first values]. Written from the disassembly of both versions; the layouts
// are the same in US and PAL.
#ifndef GAME_MSGDRAW_H
#define GAME_MSGDRAW_H

#include "main_game.h"
#include "system/ccircle.h"

// The size of a window and of its lines.
#define MESSAGE_LINE_COUNT 10
struct MessageStyle {
    BE(u8) fields_not_used_here[0x830];
    BE(f32) line_widths[MESSAGE_LINE_COUNT];
    BE(f32) text_height;
    BE(u8) fields_not_used_here_b[0x880 - 0x85C];
    BE(f32) width;
    BE(u8) fields_not_used_here_c[4];
    BE(f32) height;
};

// The sprite that draws a character: the class CSprite of the game's type descriptors, seen as its virtual functions
// see it (TexturedSprite in system/cgxstate.h).
class CharacterSpritePlace {
public:
    PrimitiveTransform transform;
    GC_VTABLE_POINTER

#if GC_ORIGINAL_COMPILER
    virtual ~CharacterSpritePlace() {}
#endif
    GC_VIRTUAL(Init, 1)
    void Init(f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x, f32 angle_y,
              f32 angle_z); // CSprite_Init
};
class CharacterSprite : public CharacterSpritePlace {
public:
    PTR(CTexObj) texture;
    BE(u8) fields_not_used_here[0x17C - 0x16C];
    Vec centre;
};

#define TEXT_CHARACTER_COUNT 400
struct TextCharacter {
    CTexObj texture;
    CharacterSprite sprite;
    BE(u32) color; // red in its highest byte, then green, blue, alpha
    BE(s32) word_28c; // role not known yet
    BE(u8) fields_not_used_here[0x2A2 - 0x290];
    BE(s16) angle_a; // degrees, two copies of the same at first
    BE(s16) angle_b;
    BE(u8) fields_not_used_here_b[0x2AC - 0x2A6];
};

#define TEXT_TEXTURE_COUNT 5
struct MessageText {
    PTR(MessageStyle) style;
#if GC_ORIGINAL_COMPILER
    u8 option_a : 1; // roles of the options and of the numbered fields not known yet
    u8 option_b : 1;
    u8 option_c : 1;
    u8 option_d : 1;
    u8 has_line_widths : 1;
    u8 option_f : 1;
#else
    gc::bitword<u8> options; // the byte the original reads
#endif
    BE(u8) fields_not_used_here[3];
    CTexObj background;
    BE(f32) background_x; // where the part of the image that is shown starts
    BE(f32) background_y;
    BE(f32) background_scale_x;
    BE(f32) background_scale_y;
    BE(u8) fields_not_used_here_b[0xAA8 - 0x118];
    BE(s32) word_aa8;
    TextCharacter characters[TEXT_CHARACTER_COUNT];
    CTexObj textures[TEXT_TEXTURE_COUNT];
    BE(s32) word_43c6c;
    BE(f32) float_43c70;
    BE(f32) float_43c74;
    BE(s32) word_43c78;
    BE(s32) line; // the current one
    BE(s32) word_43c80;
    Vec vec_43c84;
    BE(f32) x; // from the middle of the window
    BE(f32) float_43c94;
    BE(f32) width;
    BE(f32) y;
    BE(f32) float_43ca0;
    BE(f32) height;
    BE(f32) line_y[MESSAGE_LINE_COUNT];
    BE(f32) line_height;
    BE(f32) float_43cd4; // "not a number" at first
    BE(u32) color; // red in its highest byte, then green, blue, alpha
    BE(f32) float_43cdc;
    BE(f32) float_43ce0;
    BE(f32) float_43ce4;
    BE(u8) byte_43ce8;
    BE(u8) fields_not_used_here_c[3];
    BE(s32) word_43cec;
    BE(u8) fields_not_used_here_d[0x43D0C - 0x43CF0];
    BE(s32) word_43d0c;
    BE(f32) float_43d10;
    BE(f32) float_43d14;
    BE(f32) float_43d18;
};

#if GC_ORIGINAL_COMPILER
#define TEXT_SET_OPTION(text, name, bit, value) ((text)->name = (value))
#define TEXT_OPTION(text, name, bit) ((text)->name)
#else
#define TEXT_SET_OPTION(text, name, bit, value) ((text)->options.set(gc::bits<u8, bit, 1>{}, (value)))
#define TEXT_OPTION(text, name, bit) ((text)->options.get(gc::bits<u8, bit, 1>{}))
#endif

#endif
