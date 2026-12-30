// Clang companion of state.c (HSD render state): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_state {

#include "state.h"

static_assert(sizeof(HSD_Chan) == 0x30 && offsetof(HSD_Chan, chan) == 4 && offsetof(HSD_Chan, amb_color) == 0xC &&
                  offsetof(HSD_Chan, mat_color) == 0x10 && offsetof(HSD_Chan, enable) == 0x14 &&
                  offsetof(HSD_Chan, mat_src) == 0x1C && offsetof(HSD_Chan, light_mask) == 0x20,
              "channel settings, read in HSD_SetupChannelMode");
static_assert(sizeof(StateInvalidator) == 8 && offsetof(StateInvalidator, invalidate) == 4,
              "table of the invalidation functions (HSD_StateInvalidate)");
static_assert(offsetof(StateMaterial, diffuse) == 4 && offsetof(StateMaterial, specular) == 8 &&
                  offsetof(StateMaterial, alpha) == 0xC && offsetof(StateMaterial, shininess) == 0x10 &&
                  sizeof(StateMaterial) == 0x14,
              "material colours (HSD_SetMaterialColor, HSD_SetMaterialShininess)");
static_assert(offsetof(HSD_LObj, flags) == 8 && offsetof(HSD_LObj, color) == 0x10, "light fields");
static_assert(sizeof(HSD_PEDesc) == 0xC && offsetof(HSD_PEDesc, dst_alpha) == 3 && offsetof(HSD_PEDesc, z_comp) == 8,
              "pixel engine settings (HSD_SetupPEMode)");
static_assert(sizeof(HSD_TevDesc) == 0x74 && offsetof(HSD_TevDesc, stage) == 8 && offsetof(HSD_TevDesc, u) == 0x18,
              "TEV stage description (HSD_SetupRenderModeWithCustomPE)");

// Floating-point mode the game runs with (gc_float.h).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<HSD_Chan, STATE_CHANNEL_COUNT>, global_id::hsd_state_state_channels>
    state_channels_global{};
#define specular_channel ((*state_channels_global)[0])
#define diffuse_channel ((*state_channels_global)[1])
#define alpha_channel ((*state_channels_global)[2])
#define vertex_alpha_channel ((*state_channels_global)[3])
#define unlit_channel ((*state_channels_global)[4])
#define unlit_alpha_channel ((*state_channels_global)[5])
constexpr gc::global<gc::array<StateInvalidator, STATE_INVALIDATOR_COUNT>,
                     global_id::hsd_state_state_invalidators> state_invalidators_global{};
#define state_invalidators (*state_invalidators_global)
constexpr gc::global<StateMaterial, global_id::hsd_state_state_material> state_material_global{};
#define state_material (*state_material_global)
constexpr gc::global<GXColor, global_id::hsd_state_state_default_ambient> state_default_ambient_global{};
#define state_default_ambient (*state_default_ambient_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_dither> state_dither_global{};
#define state_dither (*state_dither_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_z_comp_loc> state_z_comp_loc_global{};
#define state_z_comp_loc (*state_z_comp_loc_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_dst_alpha> state_dst_alpha_global{};
#define state_dst_alpha (*state_dst_alpha_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_dst_alpha_enable> state_dst_alpha_enable_global{};
#define state_dst_alpha_enable (*state_dst_alpha_enable_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_alpha_update> state_alpha_update_global{};
#define state_alpha_update (*state_alpha_update_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_color_update> state_color_update_global{};
#define state_color_update (*state_color_update_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_alpha_ref1> state_alpha_ref1_global{};
#define state_alpha_ref1 (*state_alpha_ref1_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_alpha_comp1> state_alpha_comp1_global{};
#define state_alpha_comp1 (*state_alpha_comp1_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_alpha_op> state_alpha_op_global{};
#define state_alpha_op (*state_alpha_op_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_alpha_ref0> state_alpha_ref0_global{};
#define state_alpha_ref0 (*state_alpha_ref0_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_alpha_comp0> state_alpha_comp0_global{};
#define state_alpha_comp0 (*state_alpha_comp0_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_z_update> state_z_update_global{};
#define state_z_update (*state_z_update_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_z_func> state_z_func_global{};
#define state_z_func (*state_z_func_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_z_enable> state_z_enable_global{};
#define state_z_enable (*state_z_enable_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_blend_logic_op> state_blend_logic_op_global{};
#define state_blend_logic_op (*state_blend_logic_op_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_blend_dst> state_blend_dst_global{};
#define state_blend_dst (*state_blend_dst_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_blend_src> state_blend_src_global{};
#define state_blend_src (*state_blend_src_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_blend_type> state_blend_type_global{};
#define state_blend_type (*state_blend_type_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_cull_mode> state_cull_mode_global{};
#define state_cull_mode (*state_cull_mode_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_point_tex_offset> state_point_tex_offset_global{};
#define state_point_tex_offset (*state_point_tex_offset_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_point_size> state_point_size_global{};
#define state_point_size (*state_point_size_global)
constexpr gc::global<BE(s32), global_id::hsd_state_state_line_tex_offset> state_line_tex_offset_global{};
#define state_line_tex_offset (*state_line_tex_offset_global)
constexpr gc::global<BE(u8), global_id::hsd_state_state_line_width> state_line_width_global{};
#define state_line_width (*state_line_width_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define STATE_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
STATE_GUEST(void, GXSetLineWidth, global_id::gx_set_line_width)
STATE_GUEST(void, GXSetPointSize, global_id::gx_set_point_size)
STATE_GUEST(void, GXSetCullMode, global_id::gx_set_cull_mode)
STATE_GUEST(void, GXSetAlphaCompare, global_id::gx_set_alpha_compare)
STATE_GUEST(void, GXSetBlendMode, global_id::gx_set_blend_mode)
STATE_GUEST(void, GXSetColorUpdate, global_id::gx_set_color_update)
STATE_GUEST(void, GXSetAlphaUpdate, global_id::gx_set_alpha_update)
STATE_GUEST(void, GXSetZMode, global_id::gx_set_z_mode)
STATE_GUEST(void, GXSetZCompLoc, global_id::gx_set_z_comp_loc)
STATE_GUEST(void, GXSetDither, global_id::gx_set_dither)
STATE_GUEST(void, GXSetDstAlpha, global_id::gx_set_dst_alpha)
STATE_GUEST(void, HSD_ClearVtxDesc, global_id::hsd_clear_vtx_desc)
STATE_GUEST(void, HSD_SetupChannel, global_id::hsd_setup_channel)
STATE_GUEST(void, HSD_StateDisableChannelLighting, global_id::hsd_state_disable_channel_lighting)
STATE_GUEST(void, HSD_StateSetNumChans, global_id::hsd_state_set_num_chans)
STATE_GUEST(void, HSD_StateSetNumTexGens, global_id::hsd_state_set_num_tex_gens)
STATE_GUEST(s32, HSD_StateGetNumTevStages, global_id::hsd_state_get_num_tev_stages)
STATE_GUEST(u32, HSD_StateAssignTev, global_id::hsd_state_assign_tev_call)
STATE_GUEST(void, HSD_StateSetNumTevStages, global_id::hsd_state_set_num_tev_stages)
STATE_GUEST(void, HSD_SetupTevStage, global_id::hsd_setup_tev_stage_call)
STATE_GUEST(void, HSD_SetTevRegAll, global_id::hsd_set_tev_reg_all)
STATE_GUEST(s32, HSD_LObjGetLightMaskDiffuse, global_id::hsd_lobj_get_light_mask_diffuse)
STATE_GUEST(s32, HSD_LObjGetLightMaskAlpha, global_id::hsd_lobj_get_light_mask_alpha)
STATE_GUEST(s32, HSD_LObjGetLightMaskSpecular, global_id::hsd_lobj_get_light_mask_specular)
STATE_GUEST(s32, HSD_LObjGetNbActive, global_id::hsd_lobj_get_nb_active)
STATE_GUEST(PTR(HSD_LObj), HSD_LObjGetActiveByID, global_id::hsd_lobj_get_active_by_id)
STATE_GUEST(PTR(HSD_LObj), HSD_LObjGetActiveByIndex, global_id::hsd_lobj_get_active_by_index)
STATE_GUEST(void, HSD_LObjSetup, global_id::hsd_lobj_setup)
STATE_GUEST(void, HSD_MulColor, global_id::hsd_mul_color)
#undef STATE_GUEST

#include "state.c"

#undef GC_FP_MODE
#undef specular_channel
#undef diffuse_channel
#undef alpha_channel
#undef vertex_alpha_channel
#undef unlit_channel
#undef unlit_alpha_channel
#undef state_invalidators
#undef state_material
#undef state_default_ambient
#undef state_dither
#undef state_z_comp_loc
#undef state_dst_alpha
#undef state_dst_alpha_enable
#undef state_alpha_update
#undef state_color_update
#undef state_alpha_ref1
#undef state_alpha_comp1
#undef state_alpha_op
#undef state_alpha_ref0
#undef state_alpha_comp0
#undef state_z_update
#undef state_z_func
#undef state_z_enable
#undef state_blend_logic_op
#undef state_blend_dst
#undef state_blend_src
#undef state_blend_type
#undef state_cull_mode
#undef state_point_tex_offset
#undef state_point_size
#undef state_line_tex_offset
#undef state_line_width

// The colours of HSD_SetMaterialColor come by value: the guest passes the address of its caller's copy of each one.
static void set_material_color_entry(gc::ptr<const GXColor> ambient, gc::ptr<const GXColor> diffuse,
                                     gc::ptr<const GXColor> specular, f32 alpha) {
    HSD_SetMaterialColor(*ambient, *diffuse, *specular, alpha);
}

} // namespace hsd_state

GC_DECOMP_EXPORT(hsd_state_invalidate, hsd_state::HSD_StateInvalidate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_invalidate_render_mode, hsd_state::_HSD_StateInvalidateRenderMode, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_vtx_attr, hsd_state::_HSD_StateInvalidateVtxAttr, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_primitive, hsd_state::_HSD_StateInvalidatePrimitive, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_set_alpha_update, hsd_state::HSD_StateSetAlphaUpdate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_color_update, hsd_state::HSD_StateSetColorUpdate, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_point_size, hsd_state::HSD_StateSetPointSize, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_z_mode, hsd_state::HSD_StateSetZMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_cull_mode, hsd_state::HSD_StateSetCullMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_line_width, hsd_state::HSD_StateSetLineWidth, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_set_material_shininess, hsd_state::HSD_SetMaterialShininess, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_set_material_color, hsd_state::set_material_color_entry, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_setup_render_mode_with_custom_pe, hsd_state::HSD_SetupRenderModeWithCustomPE,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_pe_mode, hsd_state::HSD_SetupPEMode, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_channel_mode, hsd_state::HSD_SetupChannelMode, gc::abi::flag_path_marked);
