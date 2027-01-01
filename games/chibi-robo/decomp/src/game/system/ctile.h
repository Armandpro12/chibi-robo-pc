// Types of game/system/ctile.cpp: a tile.
//
// Field names are [hypothesis]: what the unit does with the field. Written from the disassembly of both versions; the
// layout is the same in US and PAL.
#ifndef GAME_SYSTEM_CTILE_H
#define GAME_SYSTEM_CTILE_H

#include "ccircle.h"

// A tile: where it is, and its centre. It is the class CTile of the game's type descriptors, which cdraw.h sees from
// its constructor only.
struct PlacedTile {
    PrimitiveTransform transform;
    PTR(const BE(u32)) vtable;
    BE(u8) fields_not_used_here[0x178 - 0x168];
    Vec centre;
};

#endif
