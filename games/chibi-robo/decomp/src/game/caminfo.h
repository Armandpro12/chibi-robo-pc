// Types of game/caminfo.cpp: the places a scene gives to its cameras (class CamInfoSet's name is [hypothesis]).
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CAMINFO_H
#define GAME_CAMINFO_H

#include "game.h"

// A camera's place as the scene's file gives it: integers, in hundredths. It is read through CamInfo (caminfo.cpp).
struct CamInfoRecord {
    BE(s32) group; // -1: the end of the records
    BE(s32) target_x, target_y, target_z;
    BE(s32) position_x, position_y, position_z;
    BE(s32) distance; // [hypothesis on the name]
};

// The same place, ready for the camera.
struct CamPoint {
    CVec position;
    CVec target;
    CVec angles; // only y is not zero: the direction from the target to the position
    BE(f32) distance;
    BE(s32) index;

    GC_CONSTRUCTOR(CamPoint);
};

// The points that follow each other with the same group number.
struct CamGroup {
    PTR(CamPoint) points;
    BE(s32) id;
    BE(s32) count;
    CVec centre; // of the points' targets

    GC_CONSTRUCTOR(CamGroup);
};

struct CamInfoSet {
    BE(u8) fields_not_used_here[0x2C];
    PTR(CamInfoRecord) records;
    PTR(CamPoint) points[2048];
    BE(s32) group_count;
    CamGroup groups[256];
};

#endif
