/* HSD video (sysdolphin/baselib/video.c): the display mode, the external frame buffers and the callbacks of the
 * retrace and of the end of drawing.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * video_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's strings are
 * program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the project's symbol supplement
 * (games/chibi-robo/symbols/supplement.tsv); HSD_VISetConfigure and HSD_VISetBlack are [hypothesis]. The code was
 * written from the disassembly of both versions (identical in US and PAL, the addresses aside). The assertion line is
 * the original's, read in its code; its text says that the original reaches the state through a pointer _p. */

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

/* Functions of other units and libraries this unit calls. */
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
void __assert(const char* file, s32 line, const char* expression);
#endif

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
    PTR(HSD_VIXFB) xfb;
    s32 enabled;

    enabled = OSDisableInterrupts();
    xfb = GC_ADDRESS_OF(hsd_vi.xfb[idx]);
    if (GC_FALLS_THROUGH(hsd_vi.xfb[idx].status != HSD_VI_XFB_WAITDONE))
        __assert(GC_TEXT(video_file, "video.c"), 722,
                 GC_TEXT(video_assert_waitdone, "_p->xfb[idx].status == HSD_VI_XFB_WAITDONE"));
    xfb->status = GC_FALLS_THROUGH(HSD_VISearchXFBByStatus(HSD_VI_XFB_NEXT) != -1) ? HSD_VI_XFB_DRAWDONE
                                                                                   : HSD_VI_XFB_NEXT;
    OSRestoreInterrupts(enabled);
}

/* Asks for the display mode `*rmode` (copied). */
void HSD_VISetConfigure(PTR(GXRenderModeObj) rmode)
{
    hsd_vi.rmode = *rmode;
    hsd_vi.changed = 1;
}

/* Asks for a black screen (`black` not zero) or for the image. */
void HSD_VISetBlack(s32 black)
{
    hsd_vi.black = black;
    hsd_vi.changed = 1;
}
