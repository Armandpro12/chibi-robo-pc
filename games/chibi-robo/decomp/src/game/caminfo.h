// Types of game/caminfo.cpp: the places a scene gives to its cameras (class CamInfoSet's name is [hypothesis]).
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_CAMINFO_H
#define GAME_CAMINFO_H

#include "main_game.h"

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

// An area as the scene's file gives it (0x34 bytes), in hundredths: a quadrilateral seen from above, between two
// heights. It is read through CamAreaInfo (caminfo.cpp).
struct CamAreaCorner {
    BE(s32) x, z;
};
struct CamAreaRecord {
    BE(u8) fields_not_used_here[4];
    CamAreaCorner corners[4];
    BE(s32) top;
    BE(s32) bottom;
    BE(s16) kind;  // CAM_AREA_*, or -1: chosen by the height
    BE(u16) flags; // CAM_AREA_FOLLOWED or others not known yet
    BE(u8) fields_not_used_here_b[4];
};
enum { CAM_AREA_FOLLOWED = 0x4 }; // [hypothesis on the name]: the flag of the areas that change the camera
enum { CAM_AREA_OWN_DISTANCE = 1, CAM_AREA_USUAL_DISTANCE = 7 }; // [hypothesis on the names]

#define NO_AREA (-1)

struct CamInfoSet {
    BE(u8) fields_not_used_here[4];
    BE(s32) current_area; // the number of an area among followed_areas, or NO_AREA
    BE(s32) previous_area;
    BE(s32) last_area; // the last one that was not NO_AREA
    BE(f32) distance;  // of the camera [hypothesis]
    BE(u8) fields_not_used_here_b[0x1C - 0x14];
    PTR(CamAreaRecord) areas;
    BE(s32) area_count;
    PTR(CamAreaRecord) followed_areas; // the first one is not used
    BE(s32) followed_area_count;
    PTR(CamInfoRecord) records;
    PTR(CamPoint) points[2048];
    BE(s32) group_count;
    CamGroup groups[256];
};

#endif
