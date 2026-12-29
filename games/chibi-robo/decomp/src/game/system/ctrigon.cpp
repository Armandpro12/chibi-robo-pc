// Triangles read from display lists (game/system/ctrigon.cpp): the size of one vertex.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ctrigon_exports.cpp.
//
// Function order: the original's; the unit holds other functions around this one, not decompiled yet. The function's
// name says what it was seen to do [hypothesis]; the SDK and HSD names are the libraries'. Written from the disassembly
// of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ctrigon.h"

#if GC_ORIGINAL_COMPILER
extern "C" s32 VtxDesc_GetVertexSize(HSD_VtxDescList* desc, s32* position_size, s32* normal_size, s32* texture_size,
                                     s32* color_size);
#endif

// Returns the bytes one vertex takes in a display list described by `desc`, and gives those of its position, its
// normal, its texture coordinates and its colour (the last one listed of each kind; a null pointer: not wanted).
// Everything but a colour is taken to be an index, of one or two bytes.
s32 VtxDesc_GetVertexSize(PTR(HSD_VtxDescList) desc, PTR(BE(s32)) position_size, PTR(BE(s32)) normal_size,
                          PTR(BE(s32)) texture_size, PTR(BE(s32)) color_size)
{
    s32 size = 0;
    s32 position = 0;
    s32 normal = 0;
    s32 texture = 0;
    s32 color = 0;

    while (GC_FALLS_THROUGH(desc != NULL) && GC_TAKEN(desc->attr != GX_VA_NULL)) {
        switch (GC_PATH_JUMP_TABLE(desc->attr, GX_VA_NBT + 1)) {
        case GX_VA_PNMTXIDX:
        case GX_VA_TEX0MTXIDX:
        case GX_VA_TEX1MTXIDX:
        case GX_VA_TEX2MTXIDX:
        case GX_VA_TEX3MTXIDX:
        case GX_VA_TEX4MTXIDX:
        case GX_VA_TEX5MTXIDX:
        case GX_VA_TEX6MTXIDX:
        case GX_VA_TEX7MTXIDX:
            size += 1;
            break;
        case GX_VA_POS:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                position = 2;
                size += 2;
            } else {
                position = 1;
                size += 1;
            }
            break;
        case GX_VA_NRM:
        case GX_VA_NBT:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                normal = 2;
                size += 2;
            } else {
                normal = 1;
                size += 1;
            }
            break;
        case GX_VA_TEX0:
        case GX_VA_TEX1:
        case GX_VA_TEX2:
        case GX_VA_TEX3:
        case GX_VA_TEX4:
        case GX_VA_TEX5:
        case GX_VA_TEX6:
        case GX_VA_TEX7:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                texture = 2;
                size += 2;
            } else {
                texture = 1;
                size += 1;
            }
            break;
        case GX_VA_CLR0:
        case GX_VA_CLR1:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                color = 2;
                size += 2;
            } else if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX8)) {
                color = 1;
                size += 1;
            } else {
                switch (GC_PATH_SWITCH(desc->comp_type, color_format_path)) {
                case GX_RGB565:
                case GX_RGBA4:
                    color = 2;
                    size += 2;
                    break;
                case GX_RGB8:
                case GX_RGBA6:
                    color = 3;
                    size += 3;
                    break;
                case GX_RGBX8:
                case GX_RGBA8:
                    color = 4;
                    size += 4;
                    break;
                }
            }
            break;
        }
        desc++;
    }
    if (GC_FALLS_THROUGH(position_size != NULL))
        *position_size = position;
    if (GC_FALLS_THROUGH(normal_size != NULL))
        *normal_size = normal;
    if (GC_FALLS_THROUGH(texture_size != NULL))
        *texture_size = texture;
    if (GC_FALLS_THROUGH(color_size != NULL))
        *color_size = color;
    return size;
}
