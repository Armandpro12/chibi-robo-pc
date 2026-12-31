// Classes of game/cscrnwipe.cpp: the wipes drawn over the whole screen (a coloured shape that grows or shrinks), and a
// small record that shakes the screen.
//
// One header for two compilers, as game.h, whose rules hold here too: names of classes from the game's type descriptors
// (RTTI) except the ones marked [hypothesis]; field names are [hypothesis]. Written from the disassembly of both
// versions; the layouts of the wipes are the same in US and PAL.
#ifndef GAME_CSCRNWIPE_H
#define GAME_CSCRNWIPE_H

#include "xobjs.h"
#include "main_game.h"

// A pair of numbers, one for each direction of the screen [hypothesis].
struct ScreenPair {
    BE(f32) x, y;
};

// A wipe (0x64 bytes), base of the circle, tile, texture and custom ones. It is a screen colour, whose three values are
// the current colour, the one it goes to and what it gains at each frame; then the same three values for the size of
// the shape.
class CScrnWipe : public CScrnColor {
public:
    BE(s32) active;
    BE(s32) stops_at_target_size; // the wipe is no longer active once its size does not change any more
    ScreenPair center;            // of the shape
    ScreenPair size;
    ScreenPair target_size;
    ScreenPair size_speed;
    BE(f32) angle;
    BE(f32) angle_speed;

    GAME_DESTRUCTOR(CScrnWipe)
};

// The wipe with the robot's eyes [hypothesis, from the class's name], with two angles that turn all the time.
class CScrnRoboeyes : public CScrnWipe {
public:
    BE(f32) slow_angle;
    BE(f32) fast_angle;

    GAME_DESTRUCTOR(CScrnRoboeyes)
};

// The wipe whose shape is a texture.
class CScrnWipeTex : public CScrnWipe {
public:
    CTexObj texture;

    GAME_DESTRUCTOR(CScrnWipeTex)
};

// The wipe whose shape is a grid of ellipses over the whole screen, all of the same size.
class CScrnWipeCustom : public CScrnWipe {
public:
    GAME_DESTRUCTOR(CScrnWipeCustom)
};

// The wipe whose shape is a rectangle that may turn.
class CScrnWipeTile : public CScrnWipe {
public:
    GAME_DESTRUCTOR(CScrnWipeTile)
};

// --- what the wipes draw --------------------------------------------------------------------------------------------

// The four corners of a rectangle, as large as the screen (640 by 448) where it was read.
struct ScreenCorners {
    Vec corners[4];
};
// Two values one of the drawing functions' variables gets one after the other: only the second one is used.
struct ScreenCornerValues {
    ScreenCorners second;
    ScreenCorners first;
};

struct ColoredVertex {
    Vec position;
    BE(u32) color; // red, green, blue, alpha
};

// The soft edge of the ellipse: a strip of triangles around it, two points for each of its 64 sides, and the first two
// again.
#define ELLIPSE_SIDE_COUNT 64
struct EllipseEdgePoints {
    ColoredVertex inner;
    ColoredVertex outer;
};
struct EllipseEdge {
    EllipseEdgePoints points[ELLIPSE_SIDE_COUNT + 1];
};

// The soft edge of the rectangle: a strip of triangles around it.
#define TILE_EDGE_VERTEX_COUNT 18
struct TileEdgePositions {
    Vec positions[TILE_EDGE_VERTEX_COUNT];
};
struct TileEdgeColors {
    GXColor colors[TILE_EDGE_VERTEX_COUNT];
};

// The constant data of the unit, from its start.
struct ScreenShapes {
    BE(u8) fields_not_used_here[0x48];
    ScreenCornerValues color;        // CScrnColor_Draw
    ScreenCornerValues depth;        // what a wipe draws first in the depth buffer
    ScreenCornerValues wipe_color;   // what a wipe draws last
    ScreenCornerValues ellipse_mask; // what the last three draw first in the alpha of the image
    ScreenCornerValues tile_mask;
    TileEdgePositions tile_edge_positions; // before their x and y are set
    TileEdgeColors tile_edge_colors;
    ScreenCornerValues texture_mask;
};

// Shakes the screen [hypothesis, as its name; it has no vtable]: a vector that goes to its target, and a sign that
// changes at each update. The vectors are taken for CVec objects because they are 0x10 bytes apart.
struct ScreenShake {
    CVec amplitude;
    CVec target_amplitude;
    CVec amplitude_speed;
    BE(s32) sign; // 1 or -1
};

#endif
