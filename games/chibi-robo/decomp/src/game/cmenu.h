// Types of game/cmenu.cpp: the base class of the menus, a record with flags, the place an object starts from.
//
// CMenu and CStatus are names of the game's type descriptors (RTTI); the other names and every field name are
// [hypothesis]. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CMENU_H
#define GAME_CMENU_H

#include "game.h"

// The base class of the menus (0x14C bytes): a texture of the display's file, with its place and its size on the
// screen.
class CMenu {
public:
    BE(s32) word_0; // roles not known yet
    BE(f32) float_4;
    BE(s32) word_8; // not zero: the menu is open [hypothesis]
    BE(s32) word_c;
    BE(f32) x; // where the texture is
    BE(f32) y;
    BE(f32) width; // its size on the screen
    BE(f32) height;
    CTexObj texture;
    BE(f32) texture_x; // for the matrices of the texture: its translation, then its scale
    BE(f32) texture_y;
    BE(f32) texture_scale_x;
    BE(f32) texture_scale_y;
    BE(f32) float_130;
    BE(s32) word_134;
    BE(s32) word_138;
    BE(s32) word_13c;
    BE(f32) float_140;
    BE(f32) float_144;
    GC_VTABLE_POINTER

    // The first places of the vtable. In the sources they are free functions: MenuSave_Init..., CMenu_LoadTexture,
    // CMenu_Reset or the one of a derived class.
    GC_VIRTUAL(Init, 0) void Init();
    GC_VIRTUAL(LoadTexture, 1) s32 LoadTexture();
    GC_VIRTUAL(Reset, 2) void Reset();
};

// What the Init of every menu starts with: in the middle of the screen, 100 pixels wide and high.
static inline void InitMenuPlace(PTR(CMenu) self)
{
    self->word_c = 0;
    self->x = 320.0f;
    self->y = 224.0f;
    self->width = 100.0f;
    self->height = 100.0f;
    self->float_130 = 0.0f;
    self->word_134 = 0;
    GC_VIRTUAL_CALL(self, Reset)();
}

// 32 flags (sister of CStatus64 of game.h).
class CStatus {
public:
    BE(u32) flags;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CStatus)
    {
        GC_SET_VTABLE(CStatus_vtable);
        flags = 0;
    }
    GAME_DESTRUCTOR(CStatus)
};

// Flags after a word the constructor leaves as it is. The record has no vtable of its own.
struct StatusEntry {
    BE(u32) fields_not_used_here;
    CStatus status;

    GC_CONSTRUCTOR(StatusEntry);
};

// What the CoordInfo of an XObj designates, as far as this unit reads it: a position in hundredths.
struct StartCoord {
    BE(u8) fields_not_used_here[0x1C];
    BE(s32) x, y, z;
};

#endif
