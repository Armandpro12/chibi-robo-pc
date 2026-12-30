// Types of game/ccameraactionmap2.cpp: the camera of a room (CCameraActionMap).
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CCAMERAACTIONMAP2_H
#define GAME_CCAMERAACTIONMAP2_H

#include "main_game.h"

// A place the camera can go to [hypothesis].
struct MapPoint {
    CVec position;
    BE(u8) fields_not_used_here[0x20 - 0x10];
};

// The wall the camera is behind of [hypothesis].
struct WallHit {
    BE(u8) fields_not_used_here[0xC];
    BE(s32) box;    // its number among the walls' boxes
    BE(s32) corner; // the first one of the side
    Vec normal;
};

// Only the fields reached here are described; the first ones are those of every camera action, whose class, in game.h,
// ends with the vector's fields.
struct CCameraActionMap : public CCameraAction {
    BE(u8) fields_not_used_here[0x40 - 0x3C];
    BE(s32) word_40;
    BE(u8) fields_not_used_here_b[0x48 - 0x44];
    CVec vec_48;
    BE(u8) fields_not_used_here_c[0x70 - 0x58];
    Vec vec_70;
    BE(u8) fields_not_used_here_d[0x84 - 0x7C];
    BE(f32) distance; // from the camera to what it looks at, at the same height
    BE(u8) fields_not_used_here_e[0xD8 - 0x88];
    CVec vec_d8;
    BE(u8) fields_not_used_here_f[0x570 - 0xE8];
    MapPoint points[32];
    BE(s32) point_count;
    BE(u8) fields_not_used_here_g[0x97C - 0x974];
    PTR(WallHit) wall; // NULL: none
    BE(u8) fields_not_used_here_h[0x984 - 0x980];
    Vec wall_ends[2];
    BE(s32) wall_way; // 1 or -1: which end is the first one
    BE(u8) fields_not_used_here_i[0xF28 - 0x9A0];
    BE(s32) word_f28;
    BE(u8) fields_not_used_here_j[0xF68 - 0xF2C];
    CVec vec_f68; // six copies of the action's first and third vectors
    CVec vec_f78;
    CVec vec_f88;
    CVec vec_f98;
    CVec vec_fa8;
    CVec vec_fb8;
};

#endif
