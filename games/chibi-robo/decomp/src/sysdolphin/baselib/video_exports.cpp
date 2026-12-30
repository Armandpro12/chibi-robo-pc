// Clang companion of video.c (HSD video): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_video {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "video.h"

static_assert(sizeof(GXRenderModeObj) == 0x3C && sizeof(HSD_VIXFB) == 0x60 && sizeof(HSD_VIInfo) == 0x200,
              "sizes: the copy of HSD_VISetConfigure, the stride of the frame buffers, the size of hsd_vi");
static_assert(offsetof(GXRenderModeObj, fbWidth) == 4 && offsetof(GXRenderModeObj, xfbHeight) == 8 &&
                  offsetof(GXRenderModeObj, viHeight) == 0x10 && offsetof(GXRenderModeObj, field_rendering) == 0x18 &&
                  offsetof(GXRenderModeObj, aa) == 0x19,
              "offsets of the display mode read by initialize.c");
static_assert(sizeof(HSD_VIStatus) == 0x54 && sizeof(HSD_VIData) == 0x58 && sizeof(HSD_VIEFB) == 0x5C,
              "sizes of the records HSD_VIInit copies whole");
static_assert(offsetof(HSD_VIStatus, black) == 0x3C && offsetof(HSD_VIStatus, vertical_filter) == 0x40 &&
                  offsetof(HSD_VIStatus, gamma) == 0x44 && offsetof(HSD_VIStatus, clear_color) == 0x48 &&
                  offsetof(HSD_VIStatus, clear_z) == 0x4C && offsetof(HSD_VIStatus, color_update) == 0x50 &&
                  offsetof(HSD_VIStatus, alpha_update) == 0x51 && offsetof(HSD_VIStatus, z_update) == 0x52 &&
                  offsetof(HSD_VIData, changed) == 0x54 && offsetof(GXRenderModeObj, efbHeight) == 6 &&
                  offsetof(GXRenderModeObj, sample_pattern) == 0x1A && offsetof(GXRenderModeObj, vfilter) == 0x32,
              "offsets of the settings read by HSD_VICopyEFB2XFBPtr and HSD_VIInit");
static_assert(offsetof(HSD_VIInfo, current) == 0 && offsetof(HSD_VIInfo, xfb) == 0x58 &&
                  offsetof(HSD_VIXFB, buffer) == 0 && offsetof(HSD_VIXFB, status) == 4 &&
                  offsetof(HSD_VIXFB, data) == 8 && offsetof(HSD_VIInfo, efb) == 0x178 &&
                  offsetof(HSD_VIEFB, data) == 4 && offsetof(HSD_VIInfo, xfb_count) == 0x1D4 &&
                  offsetof(HSD_VIInfo, pre_retrace_callback) == 0x1D8 &&
                  offsetof(HSD_VIInfo, post_retrace_callback) == 0x1DC &&
                  offsetof(HSD_VIInfo, draw_done_waiting) == 0x1E0 &&
                  offsetof(HSD_VIInfo, draw_done_argument) == 0x1E4 &&
                  offsetof(HSD_VIInfo, draw_done_callback) == 0x1E8 &&
                  offsetof(HSD_VIInfo, retraces_per_second) == 0x1EC && offsetof(HSD_VIInfo, counter) == 0x1F0,
              "offsets of the video state read or written in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_VIInfo, global_id::hsd_video_hsd_vi> hsd_vi_global{};
#define hsd_vi (*hsd_vi_global)
using vi_data_bytes = gc::array<BE(u8), VI_DATA_SIZE>;
constexpr gc::global<vi_data_bytes, global_id::hsd_video_vi_data> vi_data_global{};
#define vi_data (*vi_data_global)

// Texts the unit passes to the assertion and panic functions (GC_TEXT names of video.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x2B, global_id::hsd_video_p_xfb_idx_status_hsd_vi_xfb_waitdone> video_assert_waitdone{};
constexpr text<0x8, global_id::hsd_video_file_video_c> video_file{};
constexpr text<0x21, global_id::hsd_video_unexpected_type_of_render_pass> video_panic_pass{};

// The unit's callbacks HSD_VIInit gives to the libraries (their guest addresses).
constexpr gc::guest_function<global_id::hsd_vi_pre_retrace_cb_function> hsd_vi_pre_retrace_cb_function{};
constexpr gc::guest_function<global_id::hsd_vi_post_retrace_cb_function> hsd_vi_post_retrace_cb_function{};
constexpr gc::guest_function<global_id::hsd_vi_gx_draw_done_cb_function> hsd_vi_gx_draw_done_cb_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define VIDEO_GUEST(result, name, id)                                                                                 \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
VIDEO_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
VIDEO_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
VIDEO_GUEST(void, VIInit, global_id::vi_init)
VIDEO_GUEST(void, VIConfigure, global_id::vi_configure)
VIDEO_GUEST(void, VIFlush, global_id::vi_flush)
VIDEO_GUEST(void, VISetBlack, global_id::vi_set_black)
VIDEO_GUEST(u32, VIGetTvFormat, global_id::vi_get_tv_format)
VIDEO_GUEST(void, GXSetDispCopyGamma, global_id::gx_set_disp_copy_gamma)
VIDEO_GUEST(void, GXSetCopyClear, global_id::gx_set_copy_clear)
VIDEO_GUEST(void, GXSetCopyClamp, global_id::gx_set_copy_clamp)
VIDEO_GUEST(void, GXPixModeSync, global_id::gx_pix_mode_sync)
#undef VIDEO_GUEST

// The functions given bytes, half-words or a computed number, with the console's argument types.
constexpr gc::guest_function<global_id::gx_set_copy_filter> gx_set_copy_filter{};
template <class P, class V> static void GXSetCopyFilter(u8 aa, P& sample_pattern, u8 vertical_filter, V& vfilter) {
    gcsrc::call_guest<void>(gx_set_copy_filter.address(), aa, gc::address_of(sample_pattern[0][0]), vertical_filter,
                            gc::address_of(vfilter[0]));
}
constexpr gc::guest_function<global_id::gx_set_disp_copy_src> gx_set_disp_copy_src{};
static void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height) {
    gcsrc::call_guest<void>(gx_set_disp_copy_src.address(), left, top, width, height);
}
constexpr gc::guest_function<global_id::gx_set_disp_copy_y_scale> gx_set_disp_copy_y_scale{};
static u32 GXSetDispCopyYScale(f32 scale) {
    return gcsrc::call_guest<u32>(gx_set_disp_copy_y_scale.address(), scale);
}
constexpr gc::guest_function<global_id::gx_set_disp_copy_dst> gx_set_disp_copy_dst{};
static void GXSetDispCopyDst(u16 width, u16 height) {
    gcsrc::call_guest<void>(gx_set_disp_copy_dst.address(), width, height);
}
constexpr gc::guest_function<global_id::gx_copy_disp> gx_copy_disp{};
static void GXCopyDisp(PTR(void) destination, u8 clear) {
    gcsrc::call_guest<void>(gx_copy_disp.address(), destination, clear);
}
constexpr gc::guest_function<global_id::hsd_state_set_color_update> hsd_state_set_color_update{};
static void HSD_StateSetColorUpdate(s32 enable) {
    gcsrc::call_guest<void>(hsd_state_set_color_update.address(), enable);
}
constexpr gc::guest_function<global_id::hsd_state_set_alpha_update> hsd_state_set_alpha_update{};
static void HSD_StateSetAlphaUpdate(s32 enable) {
    gcsrc::call_guest<void>(hsd_state_set_alpha_update.address(), enable);
}
constexpr gc::guest_function<global_id::hsd_state_set_z_mode> hsd_state_set_z_mode{};
static void HSD_StateSetZMode(s32 enable, s32 func, s32 update_enable) {
    gcsrc::call_guest<void>(hsd_state_set_z_mode.address(), enable, func, update_enable);
}

// The functions given a callback: its guest address.
constexpr gc::guest_function<global_id::vi_set_pre_retrace_callback> vi_set_pre_retrace_callback{};
template <class F> static void VISetPreRetraceCallback(F callback) {
    gcsrc::call_guest<void>(vi_set_pre_retrace_callback.address(), callback.address());
}
constexpr gc::guest_function<global_id::vi_set_post_retrace_callback> vi_set_post_retrace_callback{};
template <class F> static void VISetPostRetraceCallback(F callback) {
    gcsrc::call_guest<void>(vi_set_post_retrace_callback.address(), callback.address());
}
constexpr gc::guest_function<global_id::gx_set_draw_done_callback> gx_set_draw_done_callback{};
template <class F> static void GXSetDrawDoneCallback(F callback) {
    gcsrc::call_guest<void>(gx_set_draw_done_callback.address(), callback.address());
}

// Assertions and panics stop the game.
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// The original's branches of HSD_VICopyEFB2XFBPtr's switch (GC_PATH_SWITCH), in its order.
static HSD_RenderPass copy_pass_path(HSD_RenderPass pass) {
    const s32 value = static_cast<s32>(pass);
    if (GC_TAKEN(value == HSD_RP_TOPHALF))
        return pass;
    if (GC_TAKEN(value >= HSD_RP_TOPHALF)) {
        GC_TAKEN(value >= HSD_RP_OFFSCREEN);
        return pass;
    }
    GC_TAKEN(value >= HSD_RP_SCREEN);
    return pass;
}

// The branches of the copy of a record in the original: a loop of `turns` turns, tested at its bottom.
static void copy_loop_path(std::size_t turns) {
    for (; turns > 0; turns--)
        GC_TAKEN(turns > 1);
}
#define COPY_LOOP_PATH(turns) copy_loop_path(turns)
#define LOOP_END_PATH(another_turn) (void)GC_TAKEN(another_turn)

// The single quotient of the CPU (gc_float.h, in the mode above).
#define VIDEO_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define BUFFER_AT(buffer, offset) (GC_PTR_CAST(BE(u8), buffer) + (offset))

#include "video.c"

#undef COPY_LOOP_PATH
#undef LOOP_END_PATH
#undef VIDEO_FDIVS
#undef BUFFER_AT
#undef vi_data
#undef hsd_vi

} // namespace hsd_video

GC_DECOMP_EXPORT(hsd_vi_set_user_post_retrace_callback, hsd_video::HSD_VISetUserPostRetraceCallback,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_set_user_gx_draw_done_callback, hsd_video::HSD_VISetUserGXDrawDoneCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_get_draw_done_waiting_flag, hsd_video::HSD_VIGetDrawDoneWaitingFlag, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_copy_efb2_xfb_ptr, hsd_video::HSD_VICopyEFB2XFBPtr, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vi_draw_done_xfb, hsd_video::HSD_VIDrawDoneXFB, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vi_set_configure, hsd_video::HSD_VISetConfigure, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_set_black, hsd_video::HSD_VISetBlack, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_init, hsd_video::HSD_VIInit, gc::abi::flag_path_marked);
