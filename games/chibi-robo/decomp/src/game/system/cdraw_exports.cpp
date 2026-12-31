// Clang companion of cdraw.cpp (a sprite and a tile kept together, the settings of the pixel engine): binds the
// vtables and the functions the unit calls to guest memory, compiles the unit inside a namespace, then exports its
// functions to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cdraw {

// The vtables that the inline constructors of game.h store.
#define CDRAW_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CDRAW_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CDRAW_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CDRAW_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CDRAW_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CDRAW_VTABLE

#include "cdraw.h"

static_assert(offsetof(SpriteAndTile, sprite.texture.vtable) == 0xFC &&
                  offsetof(SpriteAndTile, sprite.primitive.vtable) == 0x264 &&
                  offsetof(SpriteAndTile, tile.primitive.vtable) == 0x3EC,
              "guest layout of SpriteAndTile");
static_assert(offsetof(DrawContext, default_pixel) == (VERSION == 1 ? 0x50 : 0x4C) &&
                  offsetof(DrawContext, pixel) == (VERSION == 1 ? 0x294 : 0x290),
              "guest layout of DrawContext");

// The vtables (the game's, in its memory): only their addresses are used.
template <auto Id, std::size_t Words> static PTR(const BE(u32)) vtable_address() {
    return GC_PTR_CAST(const BE(u32), (gc::global<gc::array<BE(u32), Words>, Id>{}.address()));
}
#define __vt__7CTexObj (vtable_address<global_id::game_vt_7_c_tex_obj, 3>())
#define __vt__10CPrimitive (vtable_address<global_id::game_vt_10_c_primitive, 4>())
#define __vt__7CSprite (vtable_address<global_id::game_vt_7_c_sprite, 4>())
#define __vt__5CTile (vtable_address<global_id::cdraw_vt_5_c_tile, 4>())

// --- functions of other units (guest code) --------------------------------------------------------------------------
// The structures passed by value go to the call's guest frame, except the two bytes of PixelDstAlpha, which are not
// whole words: a guest local holds that copy, as the original's stack does.
constexpr gc::guest_function<global_id::cgx_pixel_init> CGXPixel_Init_function{};
static void CGXPixel_Init(PTR(CGXPixel) pixel, u8 color_update, u8 alpha_update, const PixelBlend& blend,
                          const PixelAlphaCompare& alpha_compare, const PixelDstAlpha& dst_alpha,
                          const PixelZMode& z_mode, u8 z_before_texture, u8 dither, s32 cull_mode,
                          const PixelSize& line, const PixelSize& point) {
    GC_GUEST_LOCAL(PixelDstAlpha, dst_alpha_copy);
    dst_alpha_copy = dst_alpha;
    gcsrc::call_guest<void>(CGXPixel_Init_function.address(), pixel, color_update, alpha_update, blend, alpha_compare,
                            GC_ADDRESS_OF(dst_alpha_copy), z_mode, z_before_texture, dither, cull_mode, line, point);
}

#include "cdraw.cpp"

#undef __vt__7CTexObj
#undef __vt__10CPrimitive
#undef __vt__7CSprite
#undef __vt__5CTile

} // namespace game_cdraw

GC_DECOMP_EXPORT(ct_13_sprite_and_tile_fv,
                 gcsrc::constructor_entry<&game_cdraw::SpriteAndTile::gc_construct_SpriteAndTile>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(draw_context_init_pixel, game_cdraw::DrawContext_InitPixel, gc::abi::flag_path_marked);
