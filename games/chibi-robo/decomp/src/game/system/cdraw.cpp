// Drawing (game/system/cdraw.cpp): the constructor of the pairs of a sprite and a tile, and the settings of the pixel
// engine.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cdraw_exports.cpp, which binds the vtables and
// the functions the unit calls to guest memory.
//
// The unit holds other functions around these, not decompiled yet. Names of the vtables: the game's type descriptors
// (RTTI); SpriteAndTile and DrawContext are [hypothesis]. Written from the disassembly of both
// versions (the same code in US and PAL, but for the place of the fields of DrawContext).
#include "decomp/gcsrc.h"
#include "cdraw.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
extern const u32 __vt__7CTexObj[3];
extern const u32 __vt__10CPrimitive[4];
extern const u32 __vt__7CSprite[4];
extern const u32 __vt__5CTile[4];

void DrawContext_InitPixel(DrawContext* self, CGXPixel* pixel, u8 color_update, u8 alpha_update,
                           const PixelBlend* blend, const PixelAlphaCompare* alpha_compare,
                           const PixelDstAlpha* dst_alpha, const PixelZMode* z_mode, u8 z_before_texture, u8 dither,
                           s32 cull_mode, const PixelSize* line, const PixelSize* point);

void CGXPixel_Init(CGXPixel* self, u8 color_update, u8 alpha_update, PixelBlend blend, PixelAlphaCompare alpha_compare,
                   PixelDstAlpha dst_alpha, PixelZMode z_mode, u8 z_before_texture, u8 dither, s32 cull_mode,
                   PixelSize line, PixelSize point);
}
#endif

inline GC_CONSTRUCTOR_OF(TextureBase)
{
    vtable = __vt__7CTexObj;
}

inline GC_CONSTRUCTOR_OF(PrimitiveBase)
{
    vtable = __vt__10CPrimitive;
}

inline GC_CONSTRUCTOR_OF(SpriteObject)
{
    GC_CONSTRUCT(TextureBase, texture);
    GC_CONSTRUCT(PrimitiveBase, primitive);
    primitive.vtable = __vt__7CSprite;
}

inline GC_CONSTRUCTOR_OF(TileObject)
{
    GC_CONSTRUCT(PrimitiveBase, primitive);
    primitive.vtable = __vt__5CTile;
}

// Called by address only, for each element of an array. The other fields are left as they are.
GC_CONSTRUCTOR_OF(SpriteAndTile)
{
    GC_CONSTRUCT(SpriteObject, sprite);
    GC_CONSTRUCT(TileObject, tile);
}

// Selects a description of the pixel engine (`pixel`, or the object's own one if it is null) and sets all of it. The
// original receives the structures by value, and gives a copy of each one in its turn.
void DrawContext_InitPixel(PTR(DrawContext) self, PTR(CGXPixel) pixel, u8 color_update, u8 alpha_update,
                           PTR(const PixelBlend) blend, PTR(const PixelAlphaCompare) alpha_compare,
                           PTR(const PixelDstAlpha) dst_alpha, PTR(const PixelZMode) z_mode, u8 z_before_texture,
                           u8 dither, s32 cull_mode, PTR(const PixelSize) line, PTR(const PixelSize) point)
{
    if (GC_FALLS_THROUGH(pixel != NULL))
        self->pixel = pixel;
    else
        self->pixel = GC_ADDRESS_OF(self->default_pixel);
    CGXPixel_Init(self->pixel, color_update, alpha_update, *blend, *alpha_compare, *dst_alpha, *z_mode,
                  z_before_texture, dither, cull_mode, *line, *point);
}
