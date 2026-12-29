// Clang companion of video.c (HSD video): binds the unit's data and the functions it calls to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_video {

#include "video.h"

static_assert(sizeof(GXRenderModeObj) == 0x3C && sizeof(HSD_VIXFB) == 0x60 && sizeof(HSD_VIInfo) == 0x200,
              "sizes: the copy of HSD_VISetConfigure, the stride of the frame buffers, the size of hsd_vi");
static_assert(offsetof(GXRenderModeObj, fbWidth) == 4 && offsetof(GXRenderModeObj, xfbHeight) == 8 &&
                  offsetof(GXRenderModeObj, viHeight) == 0x10 && offsetof(GXRenderModeObj, field_rendering) == 0x18 &&
                  offsetof(GXRenderModeObj, aa) == 0x19,
              "offsets of the display mode read by initialize.c");
static_assert(offsetof(HSD_VIInfo, black) == 0x3C && offsetof(HSD_VIInfo, changed) == 0x54 &&
                  offsetof(HSD_VIInfo, xfb) + offsetof(HSD_VIXFB, status) == 0x5C &&
                  offsetof(HSD_VIInfo, post_retrace_callback) == 0x1DC &&
                  offsetof(HSD_VIInfo, draw_done_waiting) == 0x1E0 && offsetof(HSD_VIInfo, draw_done_callback) == 0x1E8,
              "offsets of the video state read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_VIInfo, global_id::hsd_video_hsd_vi> hsd_vi_global{};
#define hsd_vi (*hsd_vi_global)

// Texts the unit passes to the assertion function (GC_TEXT names of video.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x2B, global_id::hsd_video_p_xfb_idx_status_hsd_vi_xfb_waitdone> video_assert_waitdone{};
constexpr text<0x8, global_id::hsd_video_file_video_c> video_file{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define VIDEO_GUEST(result, name, id)                                                                                 \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
VIDEO_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
VIDEO_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
#undef VIDEO_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "video.c"

#undef hsd_vi

} // namespace hsd_video

GC_DECOMP_EXPORT(hsd_vi_set_user_post_retrace_callback, hsd_video::HSD_VISetUserPostRetraceCallback,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_set_user_gx_draw_done_callback, hsd_video::HSD_VISetUserGXDrawDoneCallback, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_get_draw_done_waiting_flag, hsd_video::HSD_VIGetDrawDoneWaitingFlag, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_draw_done_xfb, hsd_video::HSD_VIDrawDoneXFB, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_vi_set_configure, hsd_video::HSD_VISetConfigure, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_vi_set_black, hsd_video::HSD_VISetBlack, gc::abi::flag_none);
