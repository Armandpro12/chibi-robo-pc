// Clang companion of cgxstate.cpp (settings of the graphics library kept by the game): binds the functions the unit
// calls to guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cgxstate {

// The vtables that the inline constructors of game.h store.
#define CGXSTATE_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CGXSTATE_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CGXSTATE_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CGXSTATE_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CGXSTATE_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CGXSTATE_VTABLE

#include "cgxstate.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CGXChannels, changed) == 0x30, "guest layout of CGXChannels");
static_assert(sizeof(HSD_TevDesc) == 0x74 && offsetof(HSD_TevDesc, coord) == 0xC && offsetof(HSD_TevDesc, u) == 0x18 &&
                  offsetof(HSD_TevConf, clr_scale) == 0x14 && offsetof(HSD_TevConf, clr_out_reg) == 0x20 &&
                  offsetof(HSD_TevConf, alpha_scale) == 0x38 && offsetof(HSD_TevConf, alpha_out_reg) == 0x44 &&
                  offsetof(HSD_TevConf, kasel) == 0x58,
              "guest layout of HSD_TevDesc");
static_assert(offsetof(CGXTev, stage_changed) == 0x74 && offsetof(CGXTev, coord_count) == 0x80 &&
                  offsetof(CGXTev, coord) == 0x84 && offsetof(CGXTev, coord_matrix) == 0x90,
              "guest layout of CGXTev");
static_assert(sizeof(TevOrder) == 0xC && sizeof(TevInputs) == 0x10 && offsetof(TevOperation, clamp) == 0xC &&
                  offsetof(TevOperation, out_reg) == 0x10,
              "guest layout of the settings given to CGXTev_Init");
static_assert(sizeof(HSD_PEDesc) == 0xC && offsetof(CGXPixel, description_changed) == 0xC &&
                  offsetof(CGXPixel, cull_mode) == 0x1C && offsetof(CGXPixel, line_width) == 0x20 &&
                  offsetof(CGXPixel, point_size) == 0x28 && offsetof(CGXPixel, point_texture_offset) == 0x2C,
              "guest layout of CGXPixel");
static_assert(sizeof(PixelBlend) == 0x10 && offsetof(PixelAlphaCompare, reference0) == 4 &&
                  offsetof(PixelAlphaCompare, comparison1) == 0xC && offsetof(PixelAlphaCompare, reference1) == 0x10 &&
                  sizeof(PixelAlphaCompare) == 0x14 && sizeof(PixelDstAlpha) == 2 &&
                  offsetof(PixelZMode, comparison) == 4 && offsetof(PixelZMode, update) == 8 &&
                  sizeof(PixelZMode) == 0xC && offsetof(PixelSize, texture_offset) == 4 && sizeof(PixelSize) == 8,
              "guest layout of the settings given to CGXPixel_Init");
static_assert(offsetof(TexturedSprite, vtable) == 0x164 && offsetof(TexturedSprite, texture) == 0x168 &&
                  offsetof(TexturedSprite, centre) == 0x17C,
              "guest layout of TexturedSprite");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CGXSTATE_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CGXSTATE_GUEST(void, PSMTXTranspose, global_id::ps_mtx_transpose)
CGXSTATE_GUEST(u32, PSMTXInverse, global_id::ps_mtx_inverse)
CGXSTATE_GUEST(void, GXSetTexCoordGen2, global_id::gx_set_tex_coord_gen2)
CGXSTATE_GUEST(void, GXSetNumTexGens, global_id::gx_set_num_tex_gens)
CGXSTATE_GUEST(void, GXDrawCylinder, global_id::gx_draw_cylinder)
CGXSTATE_GUEST(void, GXLoadNrmMtxImm, global_id::gx_load_nrm_mtx_imm)
CGXSTATE_GUEST(PTR(Mtx34), PrimitiveTransform_Load, global_id::primitive_transform_load)
CGXSTATE_GUEST(void, CTexObj_DrawQuad, global_id::c_tex_obj_draw_quad)
CGXSTATE_GUEST(void, HSD_StateInvalidate, global_id::hsd_state_invalidate)
CGXSTATE_GUEST(void, HSD_StateSetPointSize, global_id::hsd_state_set_point_size)
CGXSTATE_GUEST(void, HSD_StateSetCullMode, global_id::hsd_state_set_cull_mode)
CGXSTATE_GUEST(void, HSD_StateSetLineWidth, global_id::hsd_state_set_line_width)
CGXSTATE_GUEST(void, HSD_SetupPEMode, global_id::hsd_setup_pe_mode)
CGXSTATE_GUEST(void, HSD_SetupChannelAll, global_id::hsd_setup_channel_all)
CGXSTATE_GUEST(void, HSD_SetupTevStageAll, global_id::hsd_setup_tev_stage_all)
#undef CGXSTATE_GUEST

#include "cgxstate.cpp"

} // namespace game_cgxstate

GC_DECOMP_EXPORT(cgx_channels_apply, game_cgxstate::CGXChannels_Apply, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_tev_apply, game_cgxstate::CGXTev_Apply, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_tev_set_preset, game_cgxstate::CGXTev_SetPreset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_tev_set_order, game_cgxstate::CGXTev_SetOrder, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_tev_init, game_cgxstate::CGXTev_Init, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_apply, game_cgxstate::CGXPixel_Apply, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_line_width, game_cgxstate::CGXPixel_SetLineWidth, gc::abi::flag_none);
GC_DECOMP_EXPORT(cgx_pixel_set_cull_mode, game_cgxstate::CGXPixel_SetCullMode, gc::abi::flag_none);
GC_DECOMP_EXPORT(cgx_pixel_set_dst_alpha, game_cgxstate::CGXPixel_SetDstAlpha, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_z_mode, game_cgxstate::CGXPixel_SetZMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_alpha_compare, game_cgxstate::CGXPixel_SetAlphaCompare, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_blend_mode, game_cgxstate::CGXPixel_SetBlendMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_alpha_update, game_cgxstate::CGXPixel_SetAlphaUpdate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_set_color_update, game_cgxstate::CGXPixel_SetColorUpdate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cgx_pixel_init, game_cgxstate::CGXPixel_Init, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(primitive_transform_draw_cylinder, game_cgxstate::PrimitiveTransform_DrawCylinder, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_sprite_draw_texture, game_cgxstate::CSprite_DrawTexture, gc::abi::flag_path_marked);
