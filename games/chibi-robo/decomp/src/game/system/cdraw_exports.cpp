// Clang companion of cdraw.cpp (a sprite and a tile kept together): binds the vtables to guest memory, compiles the
// unit inside a namespace, then exports its function to the gateway (same pattern as game_exports.cpp). Never compiled
// by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cdraw {

#include "cdraw.h"

static_assert(offsetof(SpriteAndTile, sprite.texture.vtable) == 0xFC &&
                  offsetof(SpriteAndTile, sprite.primitive.vtable) == 0x264 &&
                  offsetof(SpriteAndTile, tile.primitive.vtable) == 0x3EC,
              "guest layout of SpriteAndTile");

// The vtables (the game's, in its memory): only their addresses are used.
template <auto Id, std::size_t Words> static PTR(const BE(u32)) vtable_address() {
    return GC_PTR_CAST(const BE(u32), (gc::global<gc::array<BE(u32), Words>, Id>{}.address()));
}
#define __vt__7CTexObj (vtable_address<global_id::game_vt_7_c_tex_obj, 3>())
#define __vt__10CPrimitive (vtable_address<global_id::game_vt_10_c_primitive, 4>())
#define __vt__7CSprite (vtable_address<global_id::game_vt_7_c_sprite, 4>())
#define __vt__5CTile (vtable_address<global_id::cdraw_vt_5_c_tile, 4>())

#include "cdraw.cpp"

#undef __vt__7CTexObj
#undef __vt__10CPrimitive
#undef __vt__7CSprite
#undef __vt__5CTile

} // namespace game_cdraw

GC_DECOMP_EXPORT(ct_13_sprite_and_tile_fv,
                 gcsrc::constructor_entry<&game_cdraw::SpriteAndTile::gc_construct_SpriteAndTile>::call,
                 gc::abi::flag_none);
