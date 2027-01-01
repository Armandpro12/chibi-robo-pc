// Types of game/system/ctrigon.cpp: how the vertices of a display list are described, and what sorts triangles.
//
// One header for two compilers (runtime/core/decomp/gcsrc.h). HSD_VtxDescList and the attribute names are the ones of
// sysdolphin/baselib/pobj.h, which the original compiler cannot include from this folder. Written from the disassembly
// of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CTRIGON_H
#define GAME_SYSTEM_CTRIGON_H

#include "cfile.h"
#include "../game.h"

// How one attribute of a vertex is given (0x18 bytes); a list of them ends with the attribute GX_VA_NULL.
struct HSD_VtxDescList {
    BE(s32) attr;      // one of the GX_VA_* values
    BE(s32) attr_type; // GX_INDEX8, GX_INDEX16; otherwise the value itself is in the display list
    BE(u8) fields_not_used_here[4];
    BE(s32) comp_type; // format of the components, here of a colour
    BE(u8) fields_not_used_here_b[8];
};

// The three vertices of a triangle.
struct TriangleCorners {
    Vec vertices[3];
};

// Triangles given one at a time, and how many of them were kept [hypothesis].
struct TriangleFilter {
    BE(u8) fields_not_used_here[0xC];
    // Writes the vertices of the current triangle.
    GC_FUNCTION_POINTER(void, get_vertices, (PTR(TriangleFilter) self, PTR(Vec) vertices));
    BE(u8) fields_not_used_here_b[0x24 - 0x10];
    BE(u32) accepted_count;
    BE(u32) rejected_count;
};

// Attributes of a vertex (GXAttr of the SDK).
enum {
    GX_VA_PNMTXIDX = 0,
    GX_VA_TEX0MTXIDX,
    GX_VA_TEX1MTXIDX,
    GX_VA_TEX2MTXIDX,
    GX_VA_TEX3MTXIDX,
    GX_VA_TEX4MTXIDX,
    GX_VA_TEX5MTXIDX,
    GX_VA_TEX6MTXIDX,
    GX_VA_TEX7MTXIDX,
    GX_VA_POS = 9,
    GX_VA_NRM = 10,
    GX_VA_CLR0 = 11,
    GX_VA_CLR1 = 12,
    GX_VA_TEX0 = 13,
    GX_VA_TEX1,
    GX_VA_TEX2,
    GX_VA_TEX3,
    GX_VA_TEX4,
    GX_VA_TEX5,
    GX_VA_TEX6,
    GX_VA_TEX7,
    GX_VA_NBT = 25,
    GX_VA_NULL = 0xFF
};

// How an attribute is given (GXAttrType), and the formats of a colour given directly (GXCompType).
enum { GX_INDEX8 = 2, GX_INDEX16 = 3 };
enum { GX_RGB565 = 0, GX_RGB8 = 1, GX_RGBX8 = 2, GX_RGBA4 = 3, GX_RGBA6 = 4, GX_RGBA8 = 5 };

#endif
