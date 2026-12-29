// Types of game/menu.cpp: the menu of the saves, and views of a texture used to copy it.
//
// MenuSave is a name of the game's type descriptors (RTTI); field names are [hypothesis]. Written from the disassembly
// of both versions; the layouts are the same in US and PAL.
#ifndef GAME_MENU_H
#define GAME_MENU_H

#include "game.h"

#if GC_ORIGINAL_COMPILER
typedef signed long long s64;
#else
using gc::s64;
#endif

// The menu of the saves: only the fields MenuSave_Reset sets. All but the last one are those of CMenu, its base class
// (cmenu.h). Where its vtable pointer is, is not known from this unit.
struct MenuSave {
    BE(s32) word_0; // roles not known yet
    BE(f32) float_4;
    BE(s32) word_8;
    BE(u8) fields_not_used_here[0x138 - 0xC];
    BE(s32) word_138;
    BE(s32) word_13c;
    BE(f32) float_140;
    BE(f32) float_144;
    BE(u8) fields_not_used_here_b[0x28C - 0x148];
    BE(s32) word_28c; // -1: none [hypothesis]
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
