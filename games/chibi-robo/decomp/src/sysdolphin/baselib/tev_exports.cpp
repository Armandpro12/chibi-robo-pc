// clang companion of tev.c (matching pilot P1, option A): compiles the unit's single source into the mixed executable.
//
// tev.c is written once for two compilers (runtime/core/decomp/gcsrc.h). Here, and only here, its names are bound to
// the guest: the unit's data to the game's globals (addresses per version from the globals table, never in the code),
// the GX library and C runtime calls to guest calls, the original's switch lowering to path replays for the oracle;
// then the unit's functions are exported to the hooks. The GX colours passed by value (GXSetChanAmbColor,
// GXSetChanMatColor, GXSetTevColorS10) go as the address of a copy in the call's guest frame, as the original passes
// them (gcsrc::call_guest, gc::abi::guest_frame).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_tev {

#include "tev.h"

// --- the unit's data: the game's globals ----------------------------------------------------------------------------
constexpr gc::global<BE(s32), global_id::hsd_state_current_tev> current_tev_global{};
constexpr gc::global<BE(s32), global_id::hsd_state_num_tex_gens> num_tex_gens_global{};
constexpr gc::global<BE(s32), global_id::hsd_state_prev_num_chans> prev_num_chans_global{};
constexpr gc::global<gc::array<TevReg, 4>, global_id::hsd_state_tev_registers> tev_reg_global{};
constexpr gc::global<gc::array<HSD_Chan, 4>, global_id::hsd_state_prev_ch> prev_ch_global{};
constexpr gc::global<gc::array<HSD_Chan, 4>, global_id::hsd_state_invalid_prev_ch> invalid_prev_ch_global{};
constexpr gc::global<gc::array<BE(s32), 2>, global_id::hsd_state_prev_amb_invalid> prev_amb_invalid_global{};
constexpr gc::global<gc::array<BE(s32), 2>, global_id::hsd_state_prev_mat_invalid> prev_mat_invalid_global{};
constexpr gc::global<TevAllocData, global_id::hsd_tev_alloc_data> tev_alloc_data_global{};
static_assert(sizeof(TevReg) == 0xC && sizeof(HSD_Chan) == 0x30, "guest layout of tev.c's data");
static_assert(sizeof(TevAllocData) == 0x84, "guest layout of the unit's allocation records");
static_assert(sizeof(HSD_TevDesc) == 0x74, "guest layout of HSD_TevDesc");

#define current_tev (*current_tev_global)
#define num_tex_gens (*num_tex_gens_global)
#define prev_num_chans (*prev_num_chans_global)
#define tev_reg (*tev_reg_global)
#define prev_ch (*prev_ch_global)
#define invalid_prev_ch (*invalid_prev_ch_global)
#define prev_amb_invalid (*prev_amb_invalid_global)
#define prev_mat_invalid (*prev_mat_invalid_global)
#define render_alloc_data ((*tev_alloc_data_global).render)
#define tevreg_alloc_data ((*tev_alloc_data_global).tevreg)
#define chan_alloc_data ((*tev_alloc_data_global).chan)

// --- guest functions called ------------------------------------------------------------------------------------------
constexpr gc::guest_function<global_id::gx_set_num_chans> gx_set_num_chans{};
constexpr gc::guest_function<global_id::gx_set_num_tex_gens> gx_set_num_tex_gens{};
constexpr gc::guest_function<global_id::gx_set_num_tev_stages> gx_set_num_tev_stages{};
constexpr gc::guest_function<global_id::gx_set_chan_ctrl> gx_set_chan_ctrl{};
constexpr gc::guest_function<global_id::gx_set_tev_order> gx_set_tev_order{};
constexpr gc::guest_function<global_id::gx_set_tev_op> gx_set_tev_op{};
constexpr gc::guest_function<global_id::gx_set_tev_color_op> gx_set_tev_color_op{};
constexpr gc::guest_function<global_id::gx_set_tev_color_in> gx_set_tev_color_in{};
constexpr gc::guest_function<global_id::gx_set_tev_alpha_op> gx_set_tev_alpha_op{};
constexpr gc::guest_function<global_id::gx_set_tev_alpha_in> gx_set_tev_alpha_in{};
constexpr gc::guest_function<global_id::gx_set_tev_swap_mode> gx_set_tev_swap_mode{};
constexpr gc::guest_function<global_id::gx_set_tev_kcolor_sel> gx_set_tev_kcolor_sel{};
constexpr gc::guest_function<global_id::gx_set_tev_kalpha_sel> gx_set_tev_kalpha_sel{};
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
// The two strings every assertion of tev.c passes (__FILE__ and "0"): the game's, in its small data.
constexpr gc::global<gc::array<BE(u8), 6>, global_id::hsd_tev_assert_file> assert_file{};
constexpr gc::global<gc::array<BE(u8), 2>, global_id::hsd_tev_assert_expression> assert_expression{};

// GXSetNum* take a byte: the original passes the low 8 bits (clrlwi), as the u8 parameter does here.
static void GXSetNumChans(u8 count) { gc::abi::call_guest<void>(gx_set_num_chans.address(), u32{count}); }
static void GXSetNumTexGens(u8 count) { gc::abi::call_guest<void>(gx_set_num_tex_gens.address(), u32{count}); }
static void GXSetNumTevStages(u8 count) { gc::abi::call_guest<void>(gx_set_num_tev_stages.address(), u32{count}); }

// GX calls with enumeration arguments (r3 onwards, in order); a GXBool (u8) is passed zero-extended, as the original
// loads it (lbz) or sets it (li).
static void GXSetChanCtrl(s32 chan, u8 enable, s32 amb_src, s32 mat_src, s32 light_mask, s32 diff_fn, s32 attn_fn) {
    gc::abi::call_guest<void>(gx_set_chan_ctrl.address(), chan, u32{enable}, amb_src, mat_src, light_mask, diff_fn,
                              attn_fn);
}
static void GXSetTevOrder(s32 stage, s32 coord, s32 map, s32 color) {
    gc::abi::call_guest<void>(gx_set_tev_order.address(), stage, coord, map, color);
}
static void GXSetTevOp(s32 stage, s32 mode) { gc::abi::call_guest<void>(gx_set_tev_op.address(), stage, mode); }
static void GXSetTevColorOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg) {
    gc::abi::call_guest<void>(gx_set_tev_color_op.address(), stage, op, bias, scale, u32{clamp}, out_reg);
}
static void GXSetTevColorIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    gc::abi::call_guest<void>(gx_set_tev_color_in.address(), stage, a, b, c, d);
}
static void GXSetTevAlphaOp(s32 stage, s32 op, s32 bias, s32 scale, u8 clamp, s32 out_reg) {
    gc::abi::call_guest<void>(gx_set_tev_alpha_op.address(), stage, op, bias, scale, u32{clamp}, out_reg);
}
static void GXSetTevAlphaIn(s32 stage, s32 a, s32 b, s32 c, s32 d) {
    gc::abi::call_guest<void>(gx_set_tev_alpha_in.address(), stage, a, b, c, d);
}
static void GXSetTevSwapMode(s32 stage, s32 ras_swap, s32 tex_swap) {
    gc::abi::call_guest<void>(gx_set_tev_swap_mode.address(), stage, ras_swap, tex_swap);
}
static void GXSetTevKColorSel(s32 stage, s32 sel) { gc::abi::call_guest<void>(gx_set_tev_kcolor_sel.address(), stage, sel); }
static void GXSetTevKAlphaSel(s32 stage, s32 sel) { gc::abi::call_guest<void>(gx_set_tev_kalpha_sel.address(), stage, sel); }

// HSD_ObjAllocInit of another unit (objalloc.c): the record's guest address, the object size and alignment.
static void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 align) {
    gc::abi::call_guest<void>(hsd_obj_alloc_init.address(), gc::address_of(*data), size, align);
}

// memcpy of guest objects: their guest addresses (the size is the guest size of the destination).
#define memcpy(destination, source, size)                                                                             \
    gc::abi::call_guest<void>(msl_memcpy.address(), gc::address_of(destination), gc::address_of(source), u32(size))

[[noreturn]] static void HSD_ASSERT_FAILED(s32 line) {
    gc::abi::call_no_return(msl_assert.address(), assert_file.address(), line, assert_expression.address());
}

// GX calls with a colour by value: the channel or register, then the colour (a copy in the call's guest frame).
constexpr gc::guest_function<global_id::gx_set_chan_amb_color> gx_set_chan_amb_color{};
constexpr gc::guest_function<global_id::gx_set_chan_mat_color> gx_set_chan_mat_color{};
constexpr gc::guest_function<global_id::gx_set_tev_color_s10> gx_set_tev_color_s10{};
static void GXSetChanAmbColor(s32 chan, GXColor color) {
    gcsrc::call_guest<void>(gx_set_chan_amb_color.address(), chan, color);
}
static void GXSetChanMatColor(s32 chan, GXColor color) {
    gcsrc::call_guest<void>(gx_set_chan_mat_color.address(), chan, color);
}
static void GXSetTevColorS10(s32 reg, GXColorS10 color) {
    gcsrc::call_guest<void>(gx_set_tev_color_s10.address(), reg, color);
}

// --- the original's switch lowering, replayed for the oracle's path walk ---------------------------------------------
// CodeWarrior lowers these switches to binary searches on the case values; each replay marks the original's
// conditional branches in its order (read in both versions' code) and returns the value unchanged.
static s32 channel_to_num_path(s32 channel) {
    if (GC_TAKEN(channel == GX_COLOR0A0))
        return channel;
    if (GC_TAKEN(channel > GX_COLOR0A0)) {
        if (GC_TAKEN(channel == GX_COLOR_NULL))
            return channel;
        if (GC_TAKEN(channel > GX_COLOR_NULL))
            return channel;
        GC_TAKEN(channel >= GX_COLOR1A1 + 1);
        return channel;
    }
    if (GC_TAKEN(channel == GX_COLOR1))
        return channel;
    if (GC_TAKEN(channel > GX_COLOR1)) {
        GC_TAKEN(channel >= GX_ALPHA1);
        return channel;
    }
    GC_TAKEN(channel >= GX_COLOR0);
    return channel;
}

static s32 tex_coord_id_to_num_path(s32 coord) {
    if (GC_TAKEN(coord == GX_TEXCOORD5))
        return coord;
    if (GC_TAKEN(coord > GX_TEXCOORD5)) {
        if (GC_TAKEN(coord == GX_TEXCOORD_NULL))
            return coord;
        if (GC_TAKEN(coord > GX_TEXCOORD_NULL))
            return coord;
        if (GC_TAKEN(coord == GX_TEXCOORD7))
            return coord;
        GC_TAKEN(coord > GX_TEXCOORD7);
        return coord;
    }
    if (GC_TAKEN(coord == GX_TEXCOORD2))
        return coord;
    if (GC_TAKEN(coord > GX_TEXCOORD2)) {
        GC_TAKEN(coord >= GX_TEXCOORD4);
        return coord;
    }
    if (GC_TAKEN(coord == GX_TEXCOORD0))
        return coord;
    GC_TAKEN(coord >= GX_TEXCOORD0);
    return coord;
}

// HSD_StateDisableChannelLighting: two range tests (bge to the default for 6 and up, bge to the pair case for 4 and
// up, then b to the default), read in both versions' code.
static s32 disable_channel_lighting_path(s32 chan) {
    if (GC_TAKEN(chan >= GX_COLOR1A1 + 1))
        return chan;
    GC_TAKEN(chan >= GX_COLOR0A0);
    return chan;
}

// HSD_SetTevRegAll's inlined switch: a binary search on 2, then 0 (below) or 4 (above), read in both versions' code.
static s32 index_to_tev_reg_path(s32 index) {
    if (GC_TAKEN(index == 2))
        return index;
    if (GC_TAKEN(index > 2)) {
        GC_TAKEN(index >= 4);
        return index;
    }
    if (GC_TAKEN(index == 0))
        return index;
    GC_TAKEN(index > 0);
    return index;
}

#include "tev.c"

#undef memcpy

} // namespace hsd_tev

GC_DECOMP_EXPORT(hsd_state_init_tev, hsd_tev::HSD_StateInitTev, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_get_num_tev_stages, hsd_tev::HSD_StateGetNumTevStages, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_state_invalidate_tev_stage, hsd_tev::HSD_StateInvalidateTevStage, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_tev_register, hsd_tev::HSD_StateInvalidateTevRegister, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_tex_coord_gen, hsd_tev::HSD_StateInvalidateTexCoordGen, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_set_num_chans, hsd_tev::HSD_StateSetNumChans, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_set_num_tex_gens, hsd_tev::HSD_StateSetNumTexGens, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_set_num_tev_stages, hsd_tev::HSD_StateSetNumTevStages, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_invalidate_color_channel, hsd_tev::HSD_StateInvalidateColorChannel, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_channel_to_num, hsd_tev::HSD_Channel2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tev_stage_to_index, hsd_tev::HSD_Index2TevStage, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tev_stage_to_num, hsd_tev::HSD_TevStage2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tex_coord_id_to_num, hsd_tev::HSD_TexCoordID2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_register_tex_gen, hsd_tev::HSD_StateRegisterTexGen, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_assign_tev, hsd_tev::HSD_StateAssignTev, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_render_init_alloc_data, hsd_tev::HSD_RenderInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_state_disable_channel_lighting, hsd_tev::HSD_StateDisableChannelLighting,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_tev_stage, hsd_tev::HSD_SetupTevStage, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_tev_stage_all, hsd_tev::HSD_SetupTevStageAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_channel, hsd_tev::HSD_SetupChannel, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_setup_channel_all, hsd_tev::HSD_SetupChannelAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_set_tev_reg_all, hsd_tev::HSD_SetTevRegAll, gc::abi::flag_path_marked);
