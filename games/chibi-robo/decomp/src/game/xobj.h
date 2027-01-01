// What the unit game/xobj.cpp works with besides the classes of game.h.
#ifndef GAME_XOBJ_H
#define GAME_XOBJ_H

#include "main_game.h"

// The fields this unit reaches of HSD records that sysdolphin/baselib/dobj.h and mobj.h describe whole (the
// original compiler does not find these headers' own includes from this folder).
struct HSD_PEDesc {
    BE(u8) flags; // PE_* below
    BE(u8) fields_not_used_here[2];
    BE(u8) dst_alpha;
};
struct HSD_MObj {
    BE(u8) fields_not_used_here[0x10];
    PTR(HSD_PEDesc) pe;
};
struct HSD_DObj {
    BE(u32) fields_not_used_here;
    PTR(HSD_DObj) next;
    PTR(HSD_MObj) mobj;
};

// What the materials of a joint write into the alpha of the picture (the name is [hypothesis]).
struct DstAlphaSettings {
    BE(s32) enabled;
    BE(u32) alpha; // from 0 to 255
};

// Points given together to the matrix library.
#define BOX_CORNER_COUNT 8
#define QUAD_CORNER_COUNT 4
struct BoxCorners {
    Vec corners[BOX_CORNER_COUNT];
};
struct QuadCorners {
    Vec corners[QUAD_CORNER_COUNT];
};

// The edge of an object's shadow: a strip of triangles around it, two points for each of its 12 sides, and the first
// two again.
struct ColoredVertex {
    Vec position;
    BE(u32) color; // red, green, blue, alpha
};
#define SHADOW_SIDE_COUNT 12
struct ShadowEdgePoints {
    ColoredVertex inner;
    ColoredVertex outer;
};
struct ShadowEdge {
    ShadowEdgePoints points[SHADOW_SIDE_COUNT + 1];
};

#define OBJECT_STATUS_SHADOW 0x8                      // the object has a shadow [hypothesis]
#define OBJECT_STATUS_ANIMATED 0x0008000000000000ULL // cleared when the object loses its animation [hypothesis]

#endif // GAME_XOBJ_H
