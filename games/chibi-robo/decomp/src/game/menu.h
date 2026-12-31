// Types of game/menu.cpp: the menus of this unit, what it draws with, and views of a texture used to copy it.
//
// MenuStageSelect, MenuSave and MenuPC are names of the game's type descriptors (RTTI); the other names and every field
// name are [hypothesis]. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MENU_H
#define GAME_MENU_H

#include "main_game.h"
#include "cmenu.h"

#if GC_ORIGINAL_COMPILER
typedef signed long long s64;
#else
using gc::s64;
#endif

// The menus: only the fields of their own this unit reaches.
class MenuStageSelect : public CMenu {};

class MenuSave : public CMenu {
public:
    BE(u8) fields_not_used_here[0x28C - 0x14C];
    BE(s32) word_28c; // -1: none [hypothesis]
};

class MenuPC : public CMenu {
public:
    BE(u8) fields_not_used_here[0x384 - 0x14C];
    BE(s32) word_384; // roles not known yet
    BE(u8) fields_not_used_here_b[0x3A4 - 0x388];
    BE(s32) word_3a4;
};

// A record other functions of the unit work with; roles not known yet, and it may be longer.
struct MenuRecord {
    BE(s32) word_0;
    BE(s32) word_4;
    BE(f32) float_8;
    BE(f32) float_c;
    BE(s32) words_10[8];
    BE(u8) fields_not_used_here[0x40 - 0x30];
    BE(s32) state;
    BE(u8) byte_44;
};

// Flags by number, 32 to a word.
struct MenuFlags {
    BE(u32) words[0x210 / 4]; // as many as fit before the next known variable
};

// What Menu_DrawFrame draws: six bands, each made of four points. It gives only the first half to the drawing.
struct FramePoint {
    BE(f32) coordinates[3];
};
struct ColoredVertex {
    FramePoint position;
    BE(u32) color; // red, green, blue, alpha
};
#define FRAME_VERTEX_COUNT 24
struct FrameVertices {
    ColoredVertex vertices[FRAME_VERTEX_COUNT];
};
struct FramePositions {
    FramePoint positions[FRAME_VERTEX_COUNT];
};

// The constant data of the unit, from its start: the values Menu_DrawFrame gives its vertices before it sets them.
struct MenuConstants {
    BE(u8) fields_not_used_here[0x1C30];
    FramePositions frame_positions;
    FrameVertices frame_vertices;
};

// The parts of a texture (CTexObj) the original copies whole.
struct TextureWords {
    BE(u32) words[8];
};
struct TexturePair {
    BE(u32) words[2];
};
struct TextureMatrices {
    Mtx34 matrices[4];
};

#endif
