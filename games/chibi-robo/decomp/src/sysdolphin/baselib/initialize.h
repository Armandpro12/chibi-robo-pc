/* HSD library start-up (sysdolphin, initialize.c): types of the unit, shared by initialize.c and its clang companion
 * initialize_exports.cpp. The display mode and the video state are video.c's (video.h), the memory functions memory.c's
 * (memory.h).
 *
 * HSD_RenderPass and its values: names of cbr_decomp's video.h (https://github.com/eavpsp/cbr_decomp, folder
 * decomp_dtk_main/src/sysdolphin/baselib, CC0 1.0) [hypothesis: this game's code only stores and returns the word].
 * GX_PF_RGB565_Z16, HSD_INIT_MEMORY_CALLBACKS, HSD_INIT_HEAP_MAX_NUM and HSD_INIT_AUDIO_HEAP_SIZE are in the texts of
 * the unit; the other names are this project's, from what the code does [hypothesis], or the SDK's public ones
 * (GX_ZC_LINEAR, GX_ZC_MID). Layouts read in this game's code (both versions): offsets checked by static asserts in
 * initialize_exports.cpp. */
#ifndef HSD_INITIALIZE_H
#define HSD_INITIALIZE_H

#include "decomp/gcsrc.h"
#include "memory.h"
#include "video.h"

/* Rendering pass, stored as a word. */
typedef enum HSD_RenderPass {
    HSD_RP_SCREEN = 0,
    HSD_RP_TOPHALF = 1,
    HSD_RP_BOTTOMHALF = 2,
    HSD_RP_OFFSCREEN = 3
} HSD_RenderPass;

/* GX caches to invalidate at the start of the next pass (HSD_RequestGXInvalidate). The polygon code asks for the
 * first, the texture code for the second [hypothesis on why]. */
enum { HSD_GX_INVALIDATE_VERTEX_CACHE = 1 << 0, HSD_GX_INVALIDATE_TEXTURES = 1 << 1 };

/* Pixel and depth formats of the SDK used here. */
enum { GX_PF_RGB565_Z16 = 2 };
enum { GX_ZC_LINEAR = 0, GX_ZC_MID = 2 };

/* The start-up parameters HSD_SetInitParameter sets, and the arguments that follow each. */
typedef enum HSD_InitParam {
    HSD_INIT_FIFO_SIZE = 0,       /* u32: bytes of the GX command queue */
    HSD_INIT_XFB_MAX_NUM = 1,     /* u32: number of external frame buffers */
    HSD_INIT_HEAP_MAX_NUM = 2,    /* obsolete */
    HSD_INIT_AUDIO_HEAP_SIZE = 3, /* obsolete */
    HSD_INIT_RENDER_MODE = 4,     /* GXRenderModeObj*: the display mode */
    HSD_INIT_MEMORY_LIMIT = 5,    /* u32: bytes of main memory used, less than the console has */
    HSD_INIT_HEAP = 6,            /* two pointers: start and end of the heap */
    HSD_INIT_MEMORY_CALLBACKS = 7 /* the five functions of HSD_MemCallbacks, then a null pointer */
} HSD_InitParam;
#define HSD_INIT_PARAM_COUNT 8

/* What the start-up gives of the main memory (0x14 bytes), of which only the frame buffers are written here. */
typedef struct HSD_MemReport {
    BE(u32) fields_not_used_here[2];
    BE(u32) xfb; /* bytes of the external frame buffers */
    BE(u32) last_fields_not_used_here[2];
} HSD_MemReport;

/* Function of the unit called with GC_CALL. */
s32 HSD_GetHeap(void);

#endif /* HSD_INITIALIZE_H */
