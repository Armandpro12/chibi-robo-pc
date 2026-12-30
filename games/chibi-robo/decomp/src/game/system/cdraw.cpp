// Drawing (game/system/cdraw.cpp): the constructor of the pairs of a sprite and a tile.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cdraw_exports.cpp, which binds the vtables to
// guest memory.
//
// The unit holds other functions around this one, not decompiled yet. Names of the vtables: the game's type descriptors
// (RTTI); SpriteAndTile is [hypothesis]. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cdraw.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
extern const u32 __vt__7CTexObj[3];
extern const u32 __vt__10CPrimitive[4];
extern const u32 __vt__7CSprite[4];
extern const u32 __vt__5CTile[4];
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
