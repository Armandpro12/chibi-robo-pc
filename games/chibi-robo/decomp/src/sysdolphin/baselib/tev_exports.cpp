// clang companion of tev.c (matching pilot P1, option A): compiles the unit's single source into the mixed executable.
//
// tev.c is written once for two compilers (runtime/core/decomp/gcsrc.h). Here, and only here, its names are bound to
// the guest: the unit's data to the game's globals (addresses per version from the globals table, never in the code),
// the GX library and C runtime calls to guest calls, the original's switch lowering to path replays for the oracle;
// then the functions already verified are exported to the hooks. Functions of the unit that are not exported yet
// (HSD_RenderInitAllocData, HSD_SetupChannel, HSD_StateDisableChannelLighting, HSD_SetupChannelAll, HSD_SetupTevStage, HSD_SetupTevStageAll, HSD_SetTevRegAll) are
// compiled but never called: their guest calls are not bound yet and stop the game if reached (unbound_call).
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
static_assert(sizeof(TevReg) == 0xC && sizeof(HSD_Chan) == 0x30, "guest layout of tev.c's data");
static_assert(sizeof(HSD_TevDesc) == 0x74, "guest layout of HSD_TevDesc");

#define current_tev (*current_tev_global)
#define num_tex_gens (*num_tex_gens_global)
#define prev_num_chans (*prev_num_chans_global)
#define tev_reg (*tev_reg_global)
#define prev_ch (*prev_ch_global)
#define invalid_prev_ch (*invalid_prev_ch_global)
#define prev_amb_invalid (*prev_amb_invalid_global)
#define prev_mat_invalid (*prev_mat_invalid_global)

// --- guest functions called ------------------------------------------------------------------------------------------
constexpr gc::guest_function<global_id::gx_set_num_chans> gx_set_num_chans{};
constexpr gc::guest_function<global_id::gx_set_num_tex_gens> gx_set_num_tex_gens{};
constexpr gc::guest_function<global_id::gx_set_num_tev_stages> gx_set_num_tev_stages{};
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
// The two strings every assertion of tev.c passes (__FILE__ and "0"): the game's, in its small data.
constexpr gc::global<gc::array<BE(u8), 6>, global_id::hsd_tev_assert_file> assert_file{};
constexpr gc::global<gc::array<BE(u8), 2>, global_id::hsd_tev_assert_expression> assert_expression{};

// GXSetNum* take a byte: the original passes the low 8 bits (clrlwi), as the u8 parameter does here.
static void GXSetNumChans(u8 count) { gc::abi::call_guest<void>(gx_set_num_chans.address(), u32{count}); }
static void GXSetNumTexGens(u8 count) { gc::abi::call_guest<void>(gx_set_num_tex_gens.address(), u32{count}); }
static void GXSetNumTevStages(u8 count) { gc::abi::call_guest<void>(gx_set_num_tev_stages.address(), u32{count}); }

// memcpy of guest objects: their guest addresses (the size is the guest size of the destination).
#define memcpy(destination, source, size)                                                                             \
    gc::abi::call_guest<void>(msl_memcpy.address(), gc::address_of(destination), gc::address_of(source), u32(size))

[[noreturn]] static void HSD_ASSERT_FAILED(s32 line) {
    gc::abi::call_no_return(msl_assert.address(), assert_file.address(), line, assert_expression.address());
}

// Calls of the functions not exported yet: bound in a later batch (guest functions and structures by value).
[[noreturn]] static void unbound_call(const char* name) {
    gc::detail::fault(name, 0u, 4u);
}
template <class... A> static void HSD_ObjAllocInit(A...) { unbound_call("tev.c: HSD_ObjAllocInit not bound"); }
#define TEV_UNBOUND_GX(name)                                                                                           \
    template <class... A> static void name(A...) { unbound_call("tev.c: " #name " not bound"); }
TEV_UNBOUND_GX(GXSetChanAmbColor)
TEV_UNBOUND_GX(GXSetChanMatColor)
TEV_UNBOUND_GX(GXSetChanCtrl)
TEV_UNBOUND_GX(GXSetTevOrder)
TEV_UNBOUND_GX(GXSetTevOp)
TEV_UNBOUND_GX(GXSetTevColorOp)
TEV_UNBOUND_GX(GXSetTevColorIn)
TEV_UNBOUND_GX(GXSetTevAlphaOp)
TEV_UNBOUND_GX(GXSetTevAlphaIn)
TEV_UNBOUND_GX(GXSetTevSwapMode)
TEV_UNBOUND_GX(GXSetTevKColorSel)
TEV_UNBOUND_GX(GXSetTevKAlphaSel)
TEV_UNBOUND_GX(GXSetTevColorS10)
// Zero-initialized data of the unit (defined in tev.c for the original compiler only): not in the globals table yet.
template <class T> static T& unbound_data(const char* name) {
    unbound_call(name);
}
#define render_alloc_data unbound_data<HSD_ObjAllocData>("tev.c: render_alloc_data not bound")
#define tevreg_alloc_data unbound_data<HSD_ObjAllocData>("tev.c: tevreg_alloc_data not bound")
#define chan_alloc_data unbound_data<HSD_ObjAllocData>("tev.c: chan_alloc_data not bound")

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

// Switches of functions not exported yet (HSD_SetTevRegAll's inlined one, HSD_StateDisableChannelLighting): no path
// graph is walked for them; replays to write when they are exported.
static s32 index_to_tev_reg_path(s32 index) {
    return index;
}
static s32 disable_channel_lighting_path(s32 chan) {
    return chan;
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
GC_DECOMP_EXPORT(hsd_tev_stage_to_index, hsd_tev::HSD_TevStage2Index, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tev_stage_to_num, hsd_tev::HSD_TevStage2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_tex_coord_id_to_num, hsd_tev::HSD_TexCoordID2Num, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_register_tex_gen, hsd_tev::HSD_StateRegisterTexGen, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_state_assign_tev, hsd_tev::HSD_StateAssignTev, gc::abi::flag_none);
