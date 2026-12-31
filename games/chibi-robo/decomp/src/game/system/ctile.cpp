// A tile (game/system/ctile.cpp [hypothesis on the name and the bounds of the file]): its place.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ctile_exports.cpp.
//
// The unit holds other functions, not decompiled yet. Names: the class CTile from the game's type descriptors (RTTI),
// the function from what it was seen to do [hypothesis]. Written from the disassembly of both versions (identical code
// in US and PAL).
#include "decomp/gcsrc.h"
#include "ctile.h"
#include "primitive_place.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CTile_Init(PlacedTile* self, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x,
                f32 angle_y, f32 angle_z);

extern Vec tile_default_centre; // zero
}
#endif

// Gives the tile its place (the angles are in radians), with its centre at the origin.
void CTile_Init(PTR(PlacedTile) self, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x,
                f32 angle_y, f32 angle_z)
{
    InitTransform(GC_ADDRESS_OF(self->transform), x, y, z, scale_x, scale_y, scale_z, angle_x, angle_y, angle_z);
    Vec centre = tile_default_centre;
    self->centre.CopyFrom(centre);
}
