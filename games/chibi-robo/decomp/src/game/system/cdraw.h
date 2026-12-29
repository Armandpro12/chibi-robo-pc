// Types of game/system/cdraw.cpp: a sprite and a tile kept together.
//
// The classes are seen from their constructors only: the places of their vtable pointers. In the game's type
// descriptors (RTTI) they are CTexObj, CPrimitive, CSprite and CTile; they have other names here because game.h
// describes CPrimitive with the sprite's texture in front of it, and the tile has none. SpriteAndTile has no name in
// the type descriptors: [hypothesis]. Written from the disassembly of both versions; the layouts are the same in US and
// PAL.
#ifndef GAME_SYSTEM_CDRAW_H
#define GAME_SYSTEM_CDRAW_H

#include "decomp/gcsrc.h"

struct TextureBase {
    BE(u8) fields_not_used_here[0xFC];
    PTR(const BE(u32)) vtable;

    GC_CONSTRUCTOR(TextureBase);
};

struct PrimitiveBase {
    BE(u8) fields_not_used_here[0x164];
    PTR(const BE(u32)) vtable;

    GC_CONSTRUCTOR(PrimitiveBase);
};

struct SpriteObject {
    TextureBase texture;
    PrimitiveBase primitive;

    GC_CONSTRUCTOR(SpriteObject);
};

struct TileObject {
    PrimitiveBase primitive;

    GC_CONSTRUCTOR(TileObject);
};

struct SpriteAndTile {
    SpriteObject sprite;
    BE(u8) fields_not_used_here[0x20]; // where the tile starts is deduced from the size of a primitive [hypothesis]
    TileObject tile;

    GC_CONSTRUCTOR(SpriteAndTile);
};

#endif
