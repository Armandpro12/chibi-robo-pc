// Types of game/cmenu.cpp: the base class of the menus, a record with flags, the place an object starts from.
//
// CMenu and CStatus are names of the game's type descriptors (RTTI); the other names and every field name are
// [hypothesis]. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CMENU_H
#define GAME_CMENU_H

#include "game.h"

// The base class of the menus: only the fields CMenu_Reset sets. Where its vtable pointer is, is not known from this
// unit.
struct CMenu {
    BE(s32) word_0; // roles not known yet
    BE(f32) float_4;
    BE(s32) word_8;
    BE(u8) fields_not_used_here[0x138 - 0xC];
    BE(s32) word_138;
    BE(s32) word_13c;
    BE(f32) float_140;
    BE(f32) float_144;
};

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
