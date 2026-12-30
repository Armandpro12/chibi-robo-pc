/* HSD video (sysdolphin, video.c): types of the unit, shared by video.c, its clang companion video_exports.cpp and
 * initialize.c, which reads the display mode.
 *
 * GXRenderModeObj and its fields: the names of the SDK's public interface. The status name HSD_VI_XFB_WAITDONE and the
 * fields xfb and status come from the assertion text of HSD_VIDrawDoneXFB. HSD_VIStatus, HSD_VIData, HSD_VIInfo, the
 * other HSD_VI_XFB_* states, HSD_RenderPass and its values: names of doldecomp/melee's sysdolphin, also in cbr_decomp's
 * baselib (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src/sysdolphin/baselib), names only, project
 * rules [hypothesis but for the first three passes, from HSD_VICopyEFB2XFBPtr]. The other names are this project's,
 * from what the code does with each field [hypothesis]. Layouts read in this game's code (both versions): offsets
 * checked by static asserts in video_exports.cpp. */
#ifndef HSD_VIDEO_H
#define HSD_VIDEO_H

#include "decomp/gcsrc.h"
#include "lobj.h" /* GXColor */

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

/* States of an external frame buffer used here [hypothesis on the names but HSD_VI_XFB_WAITDONE, from HSD_VIInit and
 * HSD_VIDrawDoneXFB]. */
enum {
    HSD_VI_XFB_NONE = 0,     /* no memory was given for it */
    HSD_VI_XFB_FREE = 2,     /* can be drawn into */
    HSD_VI_XFB_WAITDONE = 4, /* its image is being drawn */
    HSD_VI_XFB_DRAWDONE = 5, /* drawn, while another one is already the next to be shown */
    HSD_VI_XFB_NEXT = 6      /* drawn, the next to be shown */
};

/* How an image is copied to an external frame buffer and shown (0x54 bytes: HSD_VIInit copies it whole). Except the
 * display mode and `black`, each field is named after the GX or state function HSD_VICopyEFB2XFBPtr gives it to. */
typedef struct HSD_VIStatus {
    GXRenderModeObj rmode;
    BE(s32) black;           /* whether the screen is asked to be black (VISetBlack) */
    BE(u8) vertical_filter;  /* whether the copy uses the display mode's vertical filter (GXSetCopyFilter) */
    BE(u8) alignment_padding[3]; /* as GXRenderModeObj's */
    BE(s32) gamma;           /* GXSetDispCopyGamma */
    GXColor clear_color;     /* what the copy leaves in the embedded frame buffer (GXSetCopyClear) */
    BE(u32) clear_z;
    BE(u8) color_update;     /* what the copy clears: HSD_StateSetColorUpdate, ...AlphaUpdate, ...ZMode */
    BE(u8) alpha_update;
    BE(u8) z_update;
    BE(u8) end_padding;
} HSD_VIStatus;

/* These settings, and whether they were set (0x58 bytes: HSD_VIInit copies it whole into each frame buffer). */
typedef struct HSD_VIData {
    HSD_VIStatus status;
    BE(u8) changed; /* set, to be applied by the retrace [hypothesis on the second half] */
    BE(u8) end_padding[3];
} HSD_VIData;

/* One external frame buffer (0x60 bytes). */
typedef struct HSD_VIXFB {
    PTR(void) buffer; /* its memory, null if none was given */
    BE(s32) status;   /* HSD_VI_XFB_* */
    HSD_VIData data;  /* the settings its image is shown with [hypothesis on the use: only set here] */
} HSD_VIXFB;

/* The embedded frame buffer, the one the GPU draws into (0x5C bytes) [hypothesis: only set here]. */
typedef struct HSD_VIEFB {
    BE(s32) status;
    HSD_VIData data;
} HSD_VIEFB;

/* Size of the buffer that gets the shared lines of a screen drawn in two halves: 4 lines of 640 pixels. */
#define VI_DATA_SIZE 0x1400

/* The state of the video library (hsd_vi, 0x200 bytes). */
typedef struct HSD_VIInfo {
    HSD_VIData current; /* the settings asked for */
    HSD_VIXFB xfb[HSD_VI_XFB_MAX];
    HSD_VIEFB efb;
    BE(s32) xfb_count;               /* frame buffers that have memory */
    PTR(void) pre_retrace_callback;  /* a function [hypothesis on the name: only cleared here] */
    PTR(void) post_retrace_callback; /* a function [hypothesis on its parameters: not called here] */
    BE(s32) draw_done_waiting;
    BE(u32) draw_done_argument;      /* [hypothesis on the name: only cleared here] */
    PTR(void) draw_done_callback;    /* a function [hypothesis on its parameters: not called here] */
    BE(s32) retraces_per_second;     /* 60 or 50, by the television's format [hypothesis on the name] */
    BE(u32) counter;                 /* [hypothesis on the name: only cleared here] */
    BE(u32) not_described_at_end[3];
} HSD_VIInfo;

/* Rendering pass, stored as a word. */
typedef enum HSD_RenderPass {
    HSD_RP_SCREEN = 0,
    HSD_RP_TOPHALF = 1,
    HSD_RP_BOTTOMHALF = 2,
    HSD_RP_OFFSCREEN = 3
} HSD_RenderPass;

/* GX values (Dolphin SDK GXEnum.h names): the borders a copy clamps to, a depth comparison. */
enum { GX_CLAMP_TOP = 1, GX_CLAMP_BOTTOM = 2 };
enum { GX_LEQUAL = 3 };

/* Television format of the SDK (VIGetTvFormat). */
enum { VI_NTSC = 0 };

/* Function of the unit called with GC_CALL. */
void HSD_VICopyEFB2XFBPtr(PTR(HSD_VIStatus) vi, PTR(void) buffer, HSD_RenderPass pass);

#endif /* HSD_VIDEO_H */
