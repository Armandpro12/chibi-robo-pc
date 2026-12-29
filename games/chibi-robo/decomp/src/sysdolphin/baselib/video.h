/* HSD video (sysdolphin, video.c): types of the unit, shared by video.c, its clang companion video_exports.cpp and
 * initialize.c, which reads the display mode.
 *
 * GXRenderModeObj and its fields: the names of the SDK's public interface. The status name HSD_VI_XFB_WAITDONE and the
 * fields xfb and status come from the assertion text of HSD_VIDrawDoneXFB; the other names are this project's, from
 * what the code does with each field [hypothesis]. Layouts read in this game's code (both versions): offsets checked by
 * static asserts in video_exports.cpp. */
#ifndef HSD_VIDEO_H
#define HSD_VIDEO_H

#include "decomp/gcsrc.h"

/* A display mode of the SDK (0x3C bytes). */
typedef struct GXRenderModeObj {
    BE(u32) viTVmode;
    BE(u16) fbWidth;
    BE(u16) efbHeight;
    BE(u16) xfbHeight;
    BE(u16) viXOrigin;
    BE(u16) viYOrigin;
    BE(u16) viWidth;
    BE(u16) viHeight;
    BE(u16) alignment_padding; /* named so that a copy in the clang companion takes it too, as the original does */
    BE(u32) xFBmode;
    BE(u8) field_rendering;
    BE(u8) aa;
    BE(u8) sample_pattern[12][2];
    BE(u8) vfilter[7];
    BE(u8) end_padding[3]; /* as alignment_padding */
} GXRenderModeObj;

/* External frame buffers of the console's memory that the library manages. */
#define HSD_VI_XFB_MAX 3

/* States of an external frame buffer used here [hypothesis on the last two names, from HSD_VIDrawDoneXFB]. */
enum {
    HSD_VI_XFB_WAITDONE = 4, /* its image is being drawn */
    HSD_VI_XFB_DRAWDONE = 5, /* drawn, while another one is already the next to be shown */
    HSD_VI_XFB_NEXT = 6      /* drawn, the next to be shown */
};

/* One external frame buffer (0x60 bytes) [hypothesis on where the record starts: only its status is used here]. */
typedef struct HSD_VIXFB {
    BE(s32) status;
    BE(u32) fields_not_used_here[23];
} HSD_VIXFB;

/* The state of the video library (hsd_vi, 0x200 bytes). The not_described fields are not read by the functions written
 * so far [hypothesis: their content and their split]. */
typedef struct HSD_VIInfo {
    GXRenderModeObj rmode; /* the display mode asked for */
    BE(s32) black;         /* whether the screen is asked to be black */
    BE(u32) not_described_after_black[5];
    BE(u8) changed; /* rmode or black was set (to be applied by the retrace) [hypothesis] */
    BE(u8) not_described_before_xfb[7];
    HSD_VIXFB xfb[HSD_VI_XFB_MAX];
    BE(u32) not_described_after_xfb[24];
    PTR(void) post_retrace_callback; /* a function [hypothesis on its parameters: not called here] */
    BE(s32) draw_done_waiting;
    BE(u32) not_described_after_waiting;
    PTR(void) draw_done_callback; /* a function [hypothesis on its parameters: not called here] */
    BE(u32) not_described_at_end[5];
} HSD_VIInfo;

#endif /* HSD_VIDEO_H */
