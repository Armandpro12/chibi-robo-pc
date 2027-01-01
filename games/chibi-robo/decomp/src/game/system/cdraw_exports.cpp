// Clang companion of cdraw.cpp (a sprite and a tile kept together, the settings the game draws with): binds the
// vtables, the data and the functions the unit calls to guest memory, compiles the unit inside a namespace, then
// exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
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
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// DrawContext: the offsets of the US version; the European one has 4 more bytes at the start.
#define CDRAW_AT(field, us_offset) (offsetof(DrawContext, field) == (us_offset) + (VERSION == 1 ? 4 : 0))
static_assert(CDRAW_AT(current_camera, 0x44) && CDRAW_AT(word_48, 0x48) && CDRAW_AT(default_pixel, 0x4C) &&
                  CDRAW_AT(tev_stages, 0x80) && sizeof(TevSlot) == 0x98 && CDRAW_AT(channels, 0x1B0) &&
                  sizeof(ChannelSlot) == 0x38 && CDRAW_AT(pixel, 0x290) && CDRAW_AT(tev, 0x294) &&
                  CDRAW_AT(channels_in_use, 0x298) && CDRAW_AT(drawing_shapes, 0x29C) && CDRAW_AT(texture, 0x3E0) &&
                  CDRAW_AT(sprite, 0x4E0) && CDRAW_AT(sprite_texture, 0x648) && CDRAW_AT(second_primitive, 0x668) &&
                  CDRAW_AT(vertex_arrays, 0x7D4) && CDRAW_AT(fourth_primitive, 0x940) &&
                  CDRAW_AT(fifth_primitive, 0xABC) && CDRAW_AT(sixth_primitive, 0xC40) &&
                  CDRAW_AT(last_primitives, 0xDC8) && sizeof(PlacedPrimitive) == 0x168 &&
                  offsetof(PlacedPrimitive, gc_vtable) == 0x164 && CDRAW_AT(word_17a0, 0x17A0) &&
                  CDRAW_AT(uses_first_scale, 0x17A4) && CDRAW_AT(first_scale, 0x17A8) && CDRAW_AT(second_scale, 0x17AC),
              "guest layout of DrawContext");
#undef CDRAW_AT
static_assert(sizeof(ChannelControl) == 0x18 && offsetof(ChannelControl, ambient_source) == 4 &&
                  offsetof(HSD_Chan, amb_color) == 0xC && offsetof(HSD_Chan, mat_color) == 0x10 &&
                  offsetof(HSD_Chan, enable) == 0x14 && offsetof(HSD_Chan, amb_src) == 0x18 &&
                  offsetof(HSD_Chan, attn_fn) == 0x28 && sizeof(HSD_Chan) == 0x30 &&
                  offsetof(CGXChannels, changed) == 0x30,
              "guest layout of the colour channels");
static_assert(offsetof(DrawDefaults, blend) == 0x24 && offsetof(DrawDefaults, alpha_compare) == 0x34 &&
                  offsetof(DrawDefaults, z_mode) == 0x48 && offsetof(DrawDefaults, first_stage) == 0x54 &&
                  offsetof(TevDefaults, color_operation) == 0xC && offsetof(TevDefaults, color_inputs) == 0x20 &&
                  offsetof(TevDefaults, alpha_operation) == 0x30 && offsetof(TevDefaults, alpha_inputs) == 0x44 &&
                  offsetof(DrawDefaults, second_stage) == 0xA8 && offsetof(DrawDefaults, color0) == 0xFC &&
                  offsetof(DrawDefaults, alpha0) == 0x114 && offsetof(DrawDefaults, color1) == 0x12C &&
                  offsetof(DrawDefaults, alpha1) == 0x144 && sizeof(DrawDefaults) == 0x15C,
              "guest layout of the first settings");
static_assert(offsetof(VideoState, gamma) == 0x44 && offsetof(VideoState, clear_color) == 0x48 &&
                  offsetof(VideoState, clear_z) == 0x4C,
              "guest layout of the video library's state");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The vtables (the game's, in its memory): only their addresses are used.
template <auto Id, std::size_t Words> static PTR(const BE(u32)) vtable_address() {
    return GC_PTR_CAST(const BE(u32), (gc::global<gc::array<BE(u32), Words>, Id>{}.address()));
}
#define __vt__7CTexObj (vtable_address<global_id::game_vt_7_c_tex_obj, 3>())
#define __vt__10CPrimitive (vtable_address<global_id::game_vt_10_c_primitive, 4>())
#define __vt__7CSprite (vtable_address<global_id::game_vt_7_c_sprite, 4>())
#define __vt__5CTile (vtable_address<global_id::cdraw_vt_5_c_tile, 4>())

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<VideoState, global_id::hsd_video_hsd_vi> hsd_vi_global{};
#define hsd_vi (*hsd_vi_global)
constexpr gc::global<const DrawDefaults, global_id::cdraw_draw_default_settings> draw_default_settings_global{};
#define draw_default_settings (*draw_default_settings_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_background_color> draw_background_color_global{};
#define draw_background_color (*draw_background_color_global)
constexpr gc::global<const BE(u8), global_id::cdraw_draw_default_color_update> draw_default_color_update_global{};
#define draw_default_color_update (*draw_default_color_update_global)
constexpr gc::global<const BE(u8), global_id::cdraw_draw_default_alpha_update> draw_default_alpha_update_global{};
#define draw_default_alpha_update (*draw_default_alpha_update_global)
constexpr gc::global<const PixelDstAlpha, global_id::cdraw_draw_default_dst_alpha> draw_default_dst_alpha_global{};
#define draw_default_dst_alpha (*draw_default_dst_alpha_global)
constexpr gc::global<const BE(u8), global_id::cdraw_draw_default_z_before_texture>
    draw_default_z_before_texture_global{};
#define draw_default_z_before_texture (*draw_default_z_before_texture_global)
constexpr gc::global<const BE(u8), global_id::cdraw_draw_default_dither> draw_default_dither_global{};
#define draw_default_dither (*draw_default_dither_global)
constexpr gc::global<const BE(s32), global_id::cdraw_draw_default_cull_mode> draw_default_cull_mode_global{};
#define draw_default_cull_mode (*draw_default_cull_mode_global)
constexpr gc::global<const PixelSize, global_id::cdraw_draw_default_line> draw_default_line_global{};
#define draw_default_line (*draw_default_line_global)
constexpr gc::global<const PixelSize, global_id::cdraw_draw_default_point> draw_default_point_global{};
#define draw_default_point (*draw_default_point_global)
constexpr gc::global<const BE(u32), global_id::cdraw_draw_first_tev_stage> draw_first_tev_stage_global{};
#define draw_first_tev_stage (*draw_first_tev_stage_global)
constexpr gc::global<const BE(u32), global_id::cdraw_draw_second_tev_stage> draw_second_tev_stage_global{};
#define draw_second_tev_stage (*draw_second_tev_stage_global)
constexpr gc::global<const BE(s32), global_id::cdraw_draw_color0_channel> draw_color0_channel_global{};
#define draw_color0_channel (*draw_color0_channel_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_color0_ambient> draw_color0_ambient_global{};
#define draw_color0_ambient (*draw_color0_ambient_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_color0_material> draw_color0_material_global{};
#define draw_color0_material (*draw_color0_material_global)
constexpr gc::global<const BE(s32), global_id::cdraw_draw_alpha0_channel> draw_alpha0_channel_global{};
#define draw_alpha0_channel (*draw_alpha0_channel_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_alpha0_ambient> draw_alpha0_ambient_global{};
#define draw_alpha0_ambient (*draw_alpha0_ambient_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_alpha0_material> draw_alpha0_material_global{};
#define draw_alpha0_material (*draw_alpha0_material_global)
constexpr gc::global<const BE(s32), global_id::cdraw_draw_color1_channel> draw_color1_channel_global{};
#define draw_color1_channel (*draw_color1_channel_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_color1_ambient> draw_color1_ambient_global{};
#define draw_color1_ambient (*draw_color1_ambient_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_color1_material> draw_color1_material_global{};
#define draw_color1_material (*draw_color1_material_global)
constexpr gc::global<const BE(s32), global_id::cdraw_draw_alpha1_channel> draw_alpha1_channel_global{};
#define draw_alpha1_channel (*draw_alpha1_channel_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_alpha1_ambient> draw_alpha1_ambient_global{};
#define draw_alpha1_ambient (*draw_alpha1_ambient_global)
constexpr gc::global<const GXColor, global_id::cdraw_draw_alpha1_material> draw_alpha1_material_global{};
#define draw_alpha1_material (*draw_alpha1_material_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CDRAW_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CDRAW_GUEST(void, GXSetPixelFmt, global_id::gx_set_pixel_fmt)
CDRAW_GUEST(void, GXSetClipMode, global_id::gx_set_clip_mode)
CDRAW_GUEST(void, HSD_ZListSetSortModes, global_id::hsd_zlist_set_sort_modes)
CDRAW_GUEST(void, HSD_SetRenderPixelFormat, global_id::hsd_set_render_pixel_format)
CDRAW_GUEST(void, Draw_SetVertexFormat, global_id::draw_set_vertex_format)
CDRAW_GUEST(void, PrimitiveTransform_Init, global_id::primitive_transform_init)
CDRAW_GUEST(void, Primitive_DrawLitVertexArrays, global_id::primitive_draw_lit_vertex_arrays)
CDRAW_GUEST(void, Primitive_DrawVertexArrays, global_id::primitive_draw_vertex_arrays)
CDRAW_GUEST(void, HSD_StateInvalidate, global_id::hsd_state_invalidate)
CDRAW_GUEST(void, HSD_StateSetPointSize, global_id::hsd_state_set_point_size)
CDRAW_GUEST(void, HSD_StateSetCullMode, global_id::hsd_state_set_cull_mode)
CDRAW_GUEST(void, HSD_StateSetLineWidth, global_id::hsd_state_set_line_width)
CDRAW_GUEST(void, HSD_SetupPEMode, global_id::hsd_setup_pe_mode)
CDRAW_GUEST(void, HSD_SetupChannelAll, global_id::hsd_setup_channel_all)
CDRAW_GUEST(void, HSD_SetupTevStageAll, global_id::hsd_setup_tev_stage_all)
CDRAW_GUEST(void, GXSetNumTexGens, global_id::gx_set_num_tex_gens)
CDRAW_GUEST(void, GXSetTexCoordGen2, global_id::gx_set_tex_coord_gen2)
#undef CDRAW_GUEST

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

constexpr gc::guest_function<global_id::cgx_tev_init> CGXTev_Init_function{};
static void CGXTev_Init(PTR(CGXTev) tev, u32 stage, const TevOrder& order, const TevOperation& color_operation,
                        const TevInputs& color_inputs, const TevOperation& alpha_operation,
                        const TevInputs& alpha_inputs) {
    gcsrc::call_guest<void>(CGXTev_Init_function.address(), tev, stage, order, color_operation, color_inputs,
                            alpha_operation, alpha_inputs);
}

// Structures given by value (see cdraw.cpp).
#define BY_VALUE(type) PTR(const type)
#define ADDRESS_OF_VALUE(value) (value)
#define INLINED_VALUE(type) const type&

// The unit's own DrawContext_InitChannel, called through the gateway with the address of a copy of each structure.
void DrawContext_InitChannel(PTR(DrawContext) self, PTR(CGXChannels) channels, s32 which,
                             PTR(const ChannelControl) control, PTR(const GXColor) ambient,
                             PTR(const GXColor) material);
static void CALL_INIT_CHANNEL(PTR(DrawContext) self, PTR(CGXChannels) channels, s32 which,
                              const ChannelControl& control, const GXColor& ambient, const GXColor& material) {
    gcsrc::with_guest_arguments([](auto... a) { gc::abi::call<&DrawContext_InitChannel>(a...); }, self, channels, which,
                                control, ambient, material);
}

// The original's branches of DrawContext_InitChannel's switch, in its order (signed compares).
static s32 channel_path(s32 which) {
    if (GC_TAKEN(which == 4))
        return which;
    if (GC_TAKEN(which >= 4))
        GC_TAKEN(which >= 6);
    else
        GC_TAKEN(which >= 0);
    return which;
}

#include "cdraw.cpp"

#undef __vt__7CTexObj
#undef __vt__10CPrimitive
#undef __vt__7CSprite
#undef __vt__5CTile
#undef hsd_vi
#undef draw_default_settings
#undef draw_background_color
#undef draw_default_color_update
#undef draw_default_alpha_update
#undef draw_default_dst_alpha
#undef draw_default_z_before_texture
#undef draw_default_dither
#undef draw_default_cull_mode
#undef draw_default_line
#undef draw_default_point
#undef draw_first_tev_stage
#undef draw_second_tev_stage
#undef draw_color0_channel
#undef draw_color0_ambient
#undef draw_color0_material
#undef draw_alpha0_channel
#undef draw_alpha0_ambient
#undef draw_alpha0_material
#undef draw_color1_channel
#undef draw_color1_ambient
#undef draw_color1_material
#undef draw_alpha1_channel
#undef draw_alpha1_ambient
#undef draw_alpha1_material
#undef BY_VALUE
#undef ADDRESS_OF_VALUE
#undef INLINED_VALUE

} // namespace game_cdraw

GC_DECOMP_EXPORT(ct_13_sprite_and_tile_fv,
                 gcsrc::constructor_entry<&game_cdraw::SpriteAndTile::gc_construct_SpriteAndTile>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(draw_context_set_scale, game_cdraw::DrawContext_SetScale, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(draw_context_draw_vertex_arrays, game_cdraw::DrawContext_DrawVertexArrays, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(draw_context_init_channel, game_cdraw::DrawContext_InitChannel, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(draw_context_init_tev, game_cdraw::DrawContext_InitTev, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(draw_context_init_pixel, game_cdraw::DrawContext_InitPixel, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(draw_context_init, game_cdraw::DrawContext_Init, gc::abi::flag_path_marked);
