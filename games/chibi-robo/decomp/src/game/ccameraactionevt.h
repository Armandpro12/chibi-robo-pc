// What the unit game/ccameraactionevt.cpp works with: the camera moved by an event, and its interpolations.
//
// The class names are the game's (RTTI), except the records'; every field name, and which interpolation class is at which
// place of a record, are [hypothesis]. The layouts are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONEVT_H
#define GAME_CCAMERAACTIONEVT_H

#include "xobjleticker.h"

// What the interpolations of a vector have in common; the numbers' are in game.h (CInterfaceInterpolation).
class CInterfaceVectorInterpolation {
public:
    GC_VTABLE_POINTER

    GC_VIRTUAL_DESTRUCTOR(CInterfaceVectorInterpolation)
    GC_VIRTUAL(Start, 1) void Start(Vec from, Vec to, f32 duration); // [hypothesis on the last one's role]
};

// The kinds of move, by the place of their interpolation in a record; the last one has none: the value is set at once.
#define INTERPOLATION_KIND_COUNT 3
#define INTERPOLATION_NONE 3

// The interpolations of one vector, one of each kind, and their addresses. Only their sizes are known.
struct VectorInterpolations {
    CInterfaceVectorInterpolation linear;
    BE(u8) linear_fields[0x34 - 4];
    CInterfaceVectorInterpolation ease_out;
    BE(u8) ease_out_fields[0x5C - 4];
    CInterfaceVectorInterpolation ease_in_out;
    BE(u8) ease_in_out_fields[0x98 - 4];
    PTR(CInterfaceVectorInterpolation) by_kind[INTERPOLATION_KIND_COUNT];
    BE(u32) fields_not_used_here;
};

// The same for one number.
struct NumberInterpolations {
    CInterfaceInterpolation linear;
    BE(u8) linear_fields[0x10 - 4];
    CInterfaceInterpolation ease_out;
    BE(u8) ease_out_fields[0x1C - 4];
    CInterfaceInterpolation ease_in_out;
    BE(u8) ease_in_out_fields[0x30 - 4];
    PTR(CInterfaceInterpolation) by_kind[INTERPOLATION_KIND_COUNT];
    BE(u32) fields_not_used_here;
};

class CCameraActionEvt : public CInterfaceCameraAction {
public:
    BE(s32) word_40; // role not known yet
    PTR(CInterfaceVectorInterpolation) vec_a_move; // the interpolations in use, NULL: none
    PTR(CInterfaceVectorInterpolation) vec_b_move;
    BE(s32) words_4c[3]; // the same for the three other values [hypothesis]
    BE(u32) flags;
    BE(u8) fields_not_used_here[0x64 - 0x5C];
    VectorInterpolations vec_a_moves;
    VectorInterpolations vec_b_moves;
    NumberInterpolations number_moves_a; // which of the action's two numbers each one is for is not known yet
    NumberInterpolations number_moves_b;
    VectorInterpolations vec_c_moves; // [hypothesis]: the vector left

    GAME_DESTRUCTOR(CCameraActionEvt)
};

#endif // GAME_CCAMERAACTIONEVT_H
