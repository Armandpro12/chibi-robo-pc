/* HSD video (sysdolphin/baselib/video.c): the start of the library, the display mode, the external frame buffers and
 * the copy into them, and the callbacks of the retrace and of the end of drawing.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * video_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the project's symbol supplement
 * (games/chibi-robo/symbols/supplement.tsv); HSD_VISetConfigure and HSD_VISetBlack are [hypothesis]. The inline
 * HSD_VISearchXFBByStatus has doldecomp/melee's name (names only, project rules) [hypothesis]. The code was written
 * from the disassembly of both versions (identical in US and PAL, the addresses aside). The assertion line is the
 * original's, read in its code; its text says that the original reaches the state through a pointer _p. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "video.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the state of the library. */
extern HSD_VIInfo hsd_vi;
/* Where the second half of a screen drawn in two passes copies the lines the two halves share: never read
 * [hypothesis]. */
extern u8 vi_data[VI_DATA_SIZE];

/* Callbacks of the unit that are not written yet: only their addresses are used here. */
void HSD_VIPreRetraceCB(u32 retrace_count);
void HSD_VIPostRetraceCB(u32 retrace_count);
void HSD_VIGXDrawDoneCB(void);

/* Functions of other units and libraries this unit calls. */
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
void VIInit(void);
void* VISetPreRetraceCallback(void (*callback)(u32 retrace_count));
void* VISetPostRetraceCallback(void (*callback)(u32 retrace_count));
void VIConfigure(GXRenderModeObj* rmode);
void VIFlush(void);
void VISetBlack(s32 black);
u32 VIGetTvFormat(void);
void* GXSetDrawDoneCallback(void (*callback)(void));
void GXSetCopyFilter(u8 aa, BE(u8) (*sample_pattern)[2], u8 vertical_filter, BE(u8)* vfilter);
void GXSetDispCopyGamma(s32 gamma);
void GXSetCopyClear(GXColor color, u32 z);
void GXSetCopyClamp(s32 clamp);
void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height);
u32 GXSetDispCopyYScale(f32 scale);
void GXSetDispCopyDst(u16 width, u16 height);
void GXCopyDisp(void* destination, u8 clear);
void GXPixModeSync(void);
void HSD_StateSetColorUpdate(s32 enable);
void HSD_StateSetAlphaUpdate(s32 enable);
void HSD_StateSetZMode(s32 enable, s32 func, s32 update_enable);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);

/* The single quotient (fdivs). */
#define VIDEO_FDIVS(a, b) ((a) / (b))
/* The byte `offset` bytes after the start of a buffer. */
#define BUFFER_AT(buffer, offset) ((void*)((u8*)(buffer) + (offset)))
/* Marks the branches of a copy of a record, two words at a time in the original (clang companion). */
#define COPY_LOOP_PATH(turns) ((void)0)
/* Marks the only test of a counted loop in the original, at its bottom: whether another turn follows. */
#define LOOP_END_PATH(another_turn) ((void)0)
#endif

/* Lines the two halves of a screen drawn in two passes share. */
#define SHARED_LINES 4

/* Bytes of a line of `width` pixels in an external frame buffer: rounded up to 16 pixels, 2 bytes per pixel (the
 * factor 2 is applied last). */
#define XFB_LINE_PIXELS(width) (((width) + 15) & 0xFFF0)

/* Sets the game's function called after a retrace; returns the previous one. */
PTR(void) HSD_VISetUserPostRetraceCallback(PTR(void) callback)
{
    PTR(void) previous = hsd_vi.post_retrace_callback;
    s32 enabled = OSDisableInterrupts();

    hsd_vi.post_retrace_callback = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

/* Sets the game's function called when the GPU has finished drawing; returns the previous one. */
PTR(void) HSD_VISetUserGXDrawDoneCallback(PTR(void) callback)
{
    PTR(void) previous = hsd_vi.draw_done_callback;
    s32 enabled = OSDisableInterrupts();

    hsd_vi.draw_done_callback = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

/* Whether the library waits for the end of a drawing. */
s32 HSD_VIGetDrawDoneWaitingFlag(void)
{
    return hsd_vi.draw_done_waiting;
}

/* Copies the embedded frame buffer to the external one at `buffer`, with the settings `*vi`, and clears it. A screen
 * with antialiasing is drawn in two halves that share SHARED_LINES lines: `pass` says whether the whole screen was
 * drawn, or which half. */
void HSD_VICopyEFB2XFBPtr(PTR(HSD_VIStatus) vi, PTR(void) buffer, HSD_RenderPass pass)
{
    u32 lines;
    u16 half_height;

    GXSetCopyFilter(vi->rmode.aa, vi->rmode.sample_pattern, vi->vertical_filter, vi->rmode.vfilter);
    GXSetDispCopyGamma(vi->gamma);
    HSD_StateSetColorUpdate(vi->color_update);
    HSD_StateSetAlphaUpdate(vi->alpha_update);
    HSD_StateSetZMode(vi->z_update, GX_LEQUAL, 1);
    GXSetCopyClear(vi->clear_color, vi->clear_z);

    switch (GC_PATH_SWITCH(pass, copy_pass_path)) {
    case HSD_RP_SCREEN:
        GXSetCopyClamp(GX_CLAMP_TOP | GX_CLAMP_BOTTOM);
        GXSetDispCopySrc(0, 0, vi->rmode.fbWidth, vi->rmode.efbHeight);
        lines = GXSetDispCopyYScale(VIDEO_FDIVS((f32)vi->rmode.xfbHeight, (f32)vi->rmode.efbHeight));
        GXSetDispCopyDst(vi->rmode.fbWidth, lines);
        GXCopyDisp(buffer, 1);
        break;
    case HSD_RP_TOPHALF:
        GXSetDispCopySrc(0, 0, vi->rmode.fbWidth, vi->rmode.efbHeight - SHARED_LINES);
        lines = GXSetDispCopyYScale(1.0f);
        GXSetDispCopyDst(vi->rmode.fbWidth, lines);
        GXSetCopyClamp(GX_CLAMP_TOP);
        GXSetDispCopySrc(0, 0, vi->rmode.fbWidth, vi->rmode.efbHeight - SHARED_LINES);
        GXCopyDisp(buffer, 1);
        GXPixModeSync();
        return;
    case HSD_RP_BOTTOMHALF:
        GXSetDispCopySrc(0, 0, vi->rmode.fbWidth, vi->rmode.efbHeight - SHARED_LINES);
        lines = GXSetDispCopyYScale(1.0f);
        GXSetDispCopyDst(vi->rmode.fbWidth, lines);
        GXSetCopyClamp(GX_CLAMP_BOTTOM);
        half_height = vi->rmode.efbHeight - SHARED_LINES;
        GXSetDispCopySrc(0, SHARED_LINES, vi->rmode.fbWidth, half_height);
        GXCopyDisp(BUFFER_AT(buffer, XFB_LINE_PIXELS(vi->rmode.fbWidth) * half_height * 2), 1);
        /* The shared lines are cleared too: their copy goes to a buffer of the unit. */
        GXSetDispCopySrc(0, 0, vi->rmode.fbWidth, SHARED_LINES);
        GXSetCopyClamp(GX_CLAMP_TOP | GX_CLAMP_BOTTOM);
        GXCopyDisp(GC_ADDRESS_OF(vi_data[0]), 1);
        break;
    default:
        HSD_Panic(GC_TEXT(video_file, "video.c"), 519,
                  GC_TEXT(video_panic_pass, "unexpected type of render pass.\n"));
        break;
    }
    GXPixModeSync();
}

/* The first external frame buffer whose status is `status`, -1 if none. Only inlined here, its loop unrolled: no loop
 * branch [hypothesis on the name]. */
static inline s32 HSD_VISearchXFBByStatus(s32 status)
{
    s32 idx;

    for (idx = 0; idx < HSD_VI_XFB_MAX; idx++) {
        if (GC_FALLS_THROUGH(hsd_vi.xfb[idx].status == status))
            return idx;
    }
    return -1;
}

/* The image of the external frame buffer `idx` is drawn: it is the next to be shown, unless another one already is. */
void HSD_VIDrawDoneXFB(s32 idx)
{
    PTR(BE(s32)) status;
    s32 enabled;

    enabled = OSDisableInterrupts();
    status = GC_ADDRESS_OF(hsd_vi.xfb[idx].status);
    if (GC_FALLS_THROUGH(hsd_vi.xfb[idx].status != HSD_VI_XFB_WAITDONE))
        __assert(GC_TEXT(video_file, "video.c"), 722,
                 GC_TEXT(video_assert_waitdone, "_p->xfb[idx].status == HSD_VI_XFB_WAITDONE"));
    *status = GC_FALLS_THROUGH(HSD_VISearchXFBByStatus(HSD_VI_XFB_NEXT) != -1) ? HSD_VI_XFB_DRAWDONE : HSD_VI_XFB_NEXT;
    OSRestoreInterrupts(enabled);
}

/* Asks for the display mode `*rmode` (copied). */
void HSD_VISetConfigure(PTR(GXRenderModeObj) rmode)
{
    hsd_vi.current.status.rmode = *rmode;
    hsd_vi.current.changed = 1;
}

/* Asks for a black screen (`black` not zero) or for the image. */
void HSD_VISetBlack(s32 black)
{
    hsd_vi.current.status.black = black;
    hsd_vi.current.changed = 1;
}

/* Start of the video library: the settings `*vi`, the external frame buffers `xfb0` to `xfb2` (null for one the game
 * does not use), the callbacks of the retrace and of the end of drawing; then the display mode is set, and the first
 * free buffer gets the content of the embedded one. */
void HSD_VIInit(PTR(HSD_VIStatus) vi, PTR(void) xfb0, PTR(void) xfb1, PTR(void) xfb2)
{
    s32 i;
    s32 count;

    VIInit();
    hsd_vi.current.status = *vi;
    COPY_LOOP_PATH(sizeof(HSD_VIStatus) / 8);
    hsd_vi.current.changed = 0;
    hsd_vi.xfb[0].buffer = xfb0;
    hsd_vi.xfb[1].buffer = xfb1;
    hsd_vi.xfb[2].buffer = xfb2;
    for (i = 0, count = 0; i < HSD_VI_XFB_MAX; i++) {
        hsd_vi.xfb[i].data = hsd_vi.current;
        COPY_LOOP_PATH(sizeof(HSD_VIData) / 8);
        if (GC_FALLS_THROUGH(hsd_vi.xfb[i].buffer != NULL)) {
            hsd_vi.xfb[i].status = HSD_VI_XFB_FREE;
            count++;
        } else {
            hsd_vi.xfb[i].status = HSD_VI_XFB_NONE;
        }
        LOOP_END_PATH(i + 1 < HSD_VI_XFB_MAX);
    }
    hsd_vi.xfb_count = count;
    hsd_vi.efb.status = 0;
    hsd_vi.efb.data = hsd_vi.current;
    COPY_LOOP_PATH(sizeof(HSD_VIData) / 8);

    VISetPreRetraceCallback(GC_GUEST_FUNCTION(hsd_vi_pre_retrace_cb_function, HSD_VIPreRetraceCB));
    VISetPostRetraceCallback(GC_GUEST_FUNCTION(hsd_vi_post_retrace_cb_function, HSD_VIPostRetraceCB));
    hsd_vi.pre_retrace_callback = NULL;
    hsd_vi.post_retrace_callback = NULL;
    hsd_vi.draw_done_waiting = 0;
    hsd_vi.draw_done_argument = 0;
    GXSetDrawDoneCallback(GC_GUEST_FUNCTION(hsd_vi_gx_draw_done_cb_function, HSD_VIGXDrawDoneCB));
    hsd_vi.draw_done_callback = NULL;
    hsd_vi.retraces_per_second = GC_FALLS_THROUGH(VIGetTvFormat() == VI_NTSC) ? 60 : 50;
    hsd_vi.counter = 0;
    VIConfigure(GC_ADDRESS_OF(hsd_vi.current.status.rmode));
    VISetBlack(hsd_vi.current.status.black);
    VIFlush();
    GC_CALL(HSD_VICopyEFB2XFBPtr)(GC_ADDRESS_OF(hsd_vi.current.status),
                                  hsd_vi.xfb[HSD_VISearchXFBByStatus(HSD_VI_XFB_FREE)].buffer, HSD_RP_SCREEN);
}
