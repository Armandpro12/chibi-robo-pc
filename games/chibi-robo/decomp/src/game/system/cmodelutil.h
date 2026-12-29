// Types of game/system/cmodelutil.cpp: helpers for the models.
//
// One header for two compilers, as game.h, whose rules hold here too: names marked [hypothesis] are not the game's.
// Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CMODELUTIL_H
#define GAME_SYSTEM_CMODELUTIL_H

#include "cfile.h"
#include "../game.h"

struct HSD_DObj; // display objects of the HSD library, reached only through its functions

// A record ordered by a number; what the records are is not known here [hypothesis on the names].
struct SortedRecord {
    BE(u8) fields_not_used_here[0x10];
    BE(f32) key;
};

// An image of the HSD library (sysdolphin/baselib/tobj.h).
struct HSD_ImageDesc {
    PTR(void) image_ptr;
    BE(u16) width;
    BE(u16) height;
    BE(u32) format;
    BE(u32) mipmap; // this field and the next two: names from their place [hypothesis]
    BE(f32) min_lod;
    BE(f32) max_lod;
};

enum { GX_TF_RGB565 = 4 };

enum { TOON_TEXTURE_WIDTH = 256 };

// A texture of one row of greys, from dark to light by steps, that toon shading reads [hypothesis on the name]. The
// console keeps the texels in tiles of 4 by 4; only the first row of each tile is written.
struct ToonTexture {
    BE(u16) texels[TOON_TEXTURE_WIDTH * 4];
    HSD_ImageDesc image;
};

#endif
