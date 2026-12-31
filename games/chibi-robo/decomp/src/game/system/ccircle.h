// Types of game/system/ccircle.cpp: where a primitive is drawn.
//
// The class has no name in the game's type descriptors: PrimitiveTransform is [hypothesis], as the names of its fields,
// which come from what the function does with them. Written from the disassembly of both versions; the layouts are the
// same in US and PAL.
#ifndef GAME_SYSTEM_CCIRCLE_H
#define GAME_SYSTEM_CCIRCLE_H

// Before game.h: this folder's units include cfile.h first (see game.h); a unit of game/ has it already.
#ifndef GAME_GAME_H
#include "cfile.h"
#include "../game.h"
#endif

// How the primitive faces the camera [hypothesis].
enum { BILLBOARD_FULL = 1, BILLBOARD_TURNED = 2 };

// The order of the product of the three rotations. Which axis each matrix turns around is [hypothesis].
enum {
    ROTATION_ORDER_XYZ,
    ROTATION_ORDER_XZY,
    ROTATION_ORDER_YXZ,
    ROTATION_ORDER_YZX,
    ROTATION_ORDER_ZXY,
    ROTATION_ORDER_ZYX
};

// The place of a primitive (0x164 bytes): the matrices it is made of, and their product, kept until one changes.
struct PrimitiveTransform {
    BE(s32) changed; // the product has to be computed again
    BE(u8) billboard; // BILLBOARD_*, another value: none
    BE(u8) fields_not_used_here[3];
    BE(f32) billboard_angle; // for BILLBOARD_TURNED
    Mtx34 translation;
    Mtx34 scale;
    Mtx34 rotation_x;
    Mtx34 rotation_y;
    Mtx34 rotation_z;
    Mtx34 model;
    Mtx34 model_view;
    BE(s32) rotation_order; // ROTATION_ORDER_*
    PTR(Mtx34) replacement; // used as it is instead of the product, unless null
};

// A circle: where it is, and the centre of its drawing. It is the class CCircle of the game's type descriptors.
struct CircleObject {
    PrimitiveTransform transform;
    PTR(const BE(u32)) vtable;
    BE(u8) fields_not_used_here[8];
    Vec centre;
};

#endif
