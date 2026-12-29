// The HSD camera object and the display mode the game's camera works on (game/system/ccamera.cpp); CCamera and CStack
// are in game.h.
//
// Names: sysdolphin/baselib/cobj.h and video.h, whose layouts these are (the original compiler cannot include them from
// this folder). Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CCAMERA_H
#define GAME_SYSTEM_CCAMERA_H

#include "decomp/gcsrc.h"
#include "cfile.h"
#include "../game.h"
#include "hsd_object.h"

// A camera's viewport and its scissor box, in pixels.
struct HSD_CObjViewport {
    BE(f32) left;
    BE(f32) right;
    BE(f32) top;
    BE(f32) bottom;
};
struct HSD_CObjScissor {
    BE(u16) left;
    BE(u16) right;
    BE(u16) top;
    BE(u16) bottom;
};

// What a camera's projection needs: the sides of the viewing volume (frustum and orthographic projections), or the
// angle of view and the ratio of the picture's sides (perspective).
struct HSD_CObjProjection {
    BE(f32) top_or_view_angle;
    BE(f32) bottom_or_aspect;
    BE(f32) left;
    BE(f32) right;
};

// A camera of the HSD library (0x8C bytes), also the start of a CCamera.
struct HSD_CObj {
    HSD_Obj parent;
    BE(u32) flags;
    HSD_CObjViewport viewport;
    HSD_CObjScissor scissor;
    PTR(void) eyepos;
    PTR(void) interest;
    Vec up;
    BE(f32) near_plane;
    BE(f32) far_plane;
    HSD_CObjProjection projection;
    BE(u8) projection_type; // one of the PROJ_* values below
    Mtx34 view_mtx;
    PTR(void) aobj;
    PTR(void) inverse_view_mtx;
};
enum { PROJ_PERSPECTIVE = 1, PROJ_FRUSTUM = 2, PROJ_ORTHO = 3 };

// The start of a display mode of the graphics library.
struct DisplayMode {
    BE(u32) viTVmode;
    BE(u16) fbWidth;
    BE(u16) efbHeight;
    BE(u16) xfbHeight;
    BE(u16) viXOrigin;
    BE(u16) viYOrigin;
    BE(u16) viWidth;
    BE(u16) viHeight;
};

#endif
