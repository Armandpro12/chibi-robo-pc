// The HSD objects the game's light works on (game/system/clight.cpp); CLight and CShadow are in game.h.
//
// Names: sysdolphin/baselib/lobj.h, wobj.h and shadow.h, whose layouts these are (the original compiler cannot include
// them from this folder). Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CLIGHT_H
#define GAME_SYSTEM_CLIGHT_H

#include "decomp/gcsrc.h"
#include "cfile.h"
#include "../game.h"
#include "hsd_object.h"

// A position of the HSD library (0x20 bytes).
struct HSD_WObj {
    HSD_Obj parent;
    BE(u32) flags;
    Vec pos;
    PTR(void) aobj; // its animation
    PTR(void) robj; // its constraints
};

// The attenuation of a light, and the graphics library's light object.
struct LightAttenuation {
    BE(f32) coefficients[6];
};
struct GXLightObj {
    BE(u32) words[16];
};

// A light of the HSD library (0xD4 bytes), also the start of a CLight.
struct HSD_LObj {
    HSD_Obj parent;
    BE(u16) flags; // the type (LOBJ_AMBIENT...) in the low two bits
    BE(u16) priority;
    PTR(HSD_LObj) next;
    GXColor color;
    GXColor hw_color;
    PTR(HSD_WObj) position;
    PTR(HSD_WObj) interest;
    LightAttenuation attenuation;
    BE(f32) shininess;
    Vec lvec;
    PTR(void) aobj;
    BE(s32) id;
    GXLightObj lightobj;
    BE(s32) spec_id;
    GXLightObj spec_lightobj;
};

enum {
    LOBJ_AMBIENT = 0,
    LOBJ_INFINITE = 1,
    LOBJ_POINT = 2,
    LOBJ_SPOT = 3,
    LOBJ_TYPE_MASK = 3,
    LOBJ_DIFFUSE = 0x4,
    LOBJ_SPECULAR = 0x8
};

// The shadow of a light in the HSD library: the fields this unit reaches.
struct ShadowObject {
    BE(u8) fields_not_used_here[4];
    PTR(void) view; // the camera it is drawn from
    BE(u8) fields_not_used_here_b[0x24 - 8];
    PTR(HSD_LObj) light;
};

#endif
