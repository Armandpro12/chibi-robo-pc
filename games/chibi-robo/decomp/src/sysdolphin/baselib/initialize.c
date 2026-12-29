/* HSD library start-up (sysdolphin/baselib/initialize.c): the parameters the game sets before the start-up, the memory
 * taken for the external frame buffers and the GX command queue, the start-up of the GPU's lights, of the heap and of
 * the pools, the default memory functions (the OS's heap), and the start and end of a rendering pass.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * initialize_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (parameters, strings) are program data, defined for the original compiler only; clang reads the game's, in its
 * memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: doldecomp/melee's
 * sysdolphin (names only, project rules) for HSD_AllocateXFB, HSD_AllocateFifo, HSD_GetHeap, HSD_StartRender and
 * HSD_SetInitParameter; the project's symbol supplement for HSD_GXInit, HSD_OSInit and HSD_ObjInit;
 * TeamOrre/xd-decomp's symbols (CC0 1.0) for the three default memory functions, by role;
 * cbr_decomp (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0) for HSD_GetCurrentRenderPass;
 * the project's symbol supplement for HSD_DVDInit; this project, by effect, for HSD_EndRender, HSD_RequestGXInvalidate
 * and HSD_SetRenderPixelFormat. The code was written from the disassembly of both versions (identical in US and PAL,
 * the addresses aside). The lines given to the assertions and panics are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "initialize.h"

#if GC_ORIGINAL_COMPILER
/* A display mode of the SDK, the default one [hypothesis on which: named here by its role]. */
extern GXRenderModeObj default_render_mode;

/* The heap of the library (none until the start-up makes it), the start-up parameters and the depth format of a pass
 * with antialiasing, with their initial values. */
s32 current_heap = -1;
GXRenderModeObj* iparam_render_mode = &default_render_mode;
s32 current_z_format = GX_ZC_MID;
u32 iparam_fifo_size = 0x40000;
u32 iparam_xfb_max_num = 2;

/* The colour HSD_GXInit gives to every light: black, transparent. */
GXColor gx_init_light_color = { 0, 0, 0, 0 };

/* Zero-initialised data of the unit, and the video state (video.c). */
extern void* xfb_pointers[HSD_VI_XFB_MAX];
extern HSD_MemReport memory_report;
extern HSD_VIInfo hsd_vi;
extern void* iparam_heap_lo;
extern void* iparam_heap_hi;
extern s32 current_pixel_format;
extern s32 init_done;
extern void* os_heap_lo;
extern void* os_heap_hi;
extern u32 iparam_memory_limit;
extern s32 iparam_memory_callbacks;
extern s32 init_done_reported;
extern s32 pending_gx_invalidate;
extern HSD_RenderPass current_render_pass;

/* Default memory functions of the unit that are not written yet: only their addresses are used here. */
void* _HSD_MemReallocDefaultCB(void* block, u32 size);
void* _HSD_MemCopyDefaultCB(void* destination, void* source, u32 size);

/* Functions of other units and libraries this unit calls. */
s32 OSCreateHeap(void* start, void* end);
s32 OSSetCurrentHeap(s32 heap);
void* OSGetArenaLo(void);
void* OSGetArenaHi(void);
void OSSetArenaLo(void* start);
void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightAttn(GXLightObj* light, f32 angle_constant, f32 angle_linear, f32 angle_quadratic,
                     f32 distance_constant, f32 distance_linear, f32 distance_quadratic);
void GXInitLightColor(GXLightObj* light, GXColor color);
void GXLoadLightObjImm(GXLightObj* light, s32 id);
s32 HSD_Index2LightID(u32 index);
void HSD_StateInvalidate(s32 mask);
void HSD_ObjSetHeap(u32 size, void* start);
void HSD_ListInitAllocData(void);
void HSD_AObjInitAllocData(void);
void HSD_FObjInitAllocData(void);
void HSD_IDInitAllocData(void);
void HSD_VecInitAllocData(void);
void HSD_MtxInitAllocData(void);
void HSD_RObjInitAllocData(void);
void HSD_RenderInitAllocData(void);
void HSD_ShadowInitAllocData(void);
void HSD_ZListInitAllocData(void);
void OSReport(const char* format, ...);
void* OSAllocFromHeap(s32 heap, u32 size);
void OSFreeToHeap(s32 heap, void* block);
s32 OSCheckHeap(s32 heap);
void* OSAllocFromArenaLo(u32 size, u32 alignment);
u32 OSGetPhysicalMemSize(void);
void GXInvalidateVtxCache(void);
void GXInvalidateTexAll(void);
void GXSetPixelFmt(s32 pixel_format, s32 z_format);
void GXSetFieldMode(u8 field_mode, u8 half_aspect_ratio);
void _HSD_MemSetCallbacks(HSD_MemCallbacks* callbacks, u32 size);
void HSD_Panic(const char* file, s32 line, const char* message);
void __assert(const char* file, s32 line, const char* expression);

/* The address held by a pointer, as a number, and the pointer that holds an address. */
#define POINTER_ADDRESS(pointer) ((u32)(pointer))
#define ADDRESS_POINTER(address) ((void*)(address))
/* The part of `total` bytes of memory that is outside the OS's free memory. The original compiler asks for the start of
 * the free memory first, then for its end: the clang companion keeps that order. */
#define MEMORY_OUTSIDE_ARENA(total) ((total) - POINTER_ADDRESS(OSGetArenaHi()) + POINTER_ADDRESS(OSGetArenaLo()))
/* The address of a function, to store into a field of HSD_MemCallbacks that has no function type. */
#define UNTYPED_FUNCTION(name, function) ((void*)GC_GUEST_FUNCTION(name, function))
/* The next variable argument, a function to store into a field of HSD_MemCallbacks. */
#define VA_ARG_FUNCTION(arguments) GC_VA_ARG(arguments, void*)
/* Marks the branches of the loop that clears the unused buffers, which the original unrolls by 8 (clang companion). */
#define UNUSED_XFB_PATH(count) ((void)0)
#endif

#define INITIALIZE_FILE GC_TEXT(initialize_file, "initialize.c")

/* Alignment of the memory the GPU and the video interface use. */
#define GX_BUFFER_ALIGNMENT 32

/* Start-up of the disc reads: nothing to do in this game. */
void HSD_DVDInit(void)
{
}

/* Takes `count` external frame buffers for the display mode `rmode` (width rounded up to 16 pixels, 2 bytes per pixel)
 * from the start of the OS's free memory; the others are null. Returns the list, null without a display mode. */
PTR(PTR(void)) HSD_AllocateXFB(s32 count, PTR(GXRenderModeObj) rmode)
{
    s32 i;
    u32 size;

    if (GC_FALLS_THROUGH(rmode == NULL))
        return NULL;

    size = ((rmode->fbWidth + 15) & 0xFFF0) * rmode->xfbHeight * 2;
    memory_report.xfb = size * count;
    for (i = 0; GC_TAKEN(i < count); i++) {
        if (GC_FALLS_THROUGH((xfb_pointers[i] = OSAllocFromArenaLo(size, GX_BUFFER_ALIGNMENT)) == NULL))
            HSD_Panic(INITIALIZE_FILE, 240, GC_TEXT(initialize_panic_xfb, "No memory space remains for XFB.\n"));
    }
    UNUSED_XFB_PATH(count);
    for (i = count; i < HSD_VI_XFB_MAX; i++)
        xfb_pointers[i] = NULL;
    return GC_ADDRESS_OF(xfb_pointers[0]);
}

/* Takes `size` bytes for the GX command queue from the start of the OS's free memory. */
PTR(void) HSD_AllocateFifo(u32 size)
{
    PTR(void) fifo = OSAllocFromArenaLo(size, GX_BUFFER_ALIGNMENT);

    if (GC_FALLS_THROUGH(fifo == NULL))
        HSD_Panic(INITIALIZE_FILE, 259, GC_TEXT(initialize_panic_fifo, "no space remains for gx fifo.\n"));
    return fifo;
}

/* Gives the GPU's lights a known state: each points along x, without attenuation, black; then forgets the state the
 * library believes the GPU is in. */
void HSD_GXInit(void)
{
    GC_GUEST_LOCAL(GXLightObj, light);
    s32 i;

    GXInitLightPos(GC_ADDRESS_OF(light), 1.0f, 0.0f, 0.0f);
    GXInitLightDir(GC_ADDRESS_OF(light), 1.0f, 0.0f, 0.0f);
    GXInitLightAttn(GC_ADDRESS_OF(light), 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
    GXInitLightColor(GC_ADDRESS_OF(light), gx_init_light_color);
    i = 0;
    do {
        GXLoadLightObjImm(GC_ADDRESS_OF(light), HSD_Index2LightID(i));
        i++;
    } while (GC_TAKEN(i < GX_LIGHT_COUNT));
    HSD_StateInvalidate(HSD_STATE_ALL);
}

/* An address rounded down, or up, to the alignment of the GPU's buffers. */
#define ALIGN_DOWN(address) ((address) & ~(GX_BUFFER_ALIGNMENT - 1))
#define ALIGN_UP(address) ALIGN_DOWN((address) + (GX_BUFFER_ALIGNMENT - 1))

/* Makes the library's heap from os_heap_lo to os_heap_hi, the OS's current one; the pools of objects have no heap of
 * their own. Only inlined in the original. */
static inline void create_heap(void)
{
    current_heap = OSCreateHeap(os_heap_lo, os_heap_hi);
    OSSetCurrentHeap(current_heap);
    memory_report.heap = POINTER_ADDRESS(os_heap_hi) - POINTER_ADDRESS(os_heap_lo);
    HSD_ObjSetHeap(memory_report.heap, NULL);
}

/* Memory start-up: counts what the system takes, then, unless the game gave its own memory functions, sets the default
 * ones and makes their heap, either where the game asked for it (HSD_INIT_HEAP) or in all the OS's free memory, up to
 * the limit the game set (HSD_INIT_MEMORY_LIMIT). */
void HSD_OSInit(void)
{
    u32 arena_lo;
    u32 arena_hi;

    OSGetArenaLo(); /* the original does not use these two results */
    OSGetArenaHi();
    memory_report.total = OSGetPhysicalMemSize();
    memory_report.system =
        MEMORY_OUTSIDE_ARENA(memory_report.total) - memory_report.xfb - memory_report.fifo;

    if (GC_FALLS_THROUGH(iparam_memory_callbacks == 0)) {
        GC_GUEST_LOCAL(HSD_MemCallbacks, callbacks);

        callbacks.alloc = GC_GUEST_FUNCTION(hsd_mem_alloc_default_cb_function, _HSD_MemAllocDefaultCB);
        callbacks.free = GC_GUEST_FUNCTION(hsd_mem_free_default_cb_function, _HSD_MemFreeDefaultCB);
        callbacks.get_remain = GC_GUEST_FUNCTION(hsd_mem_get_remain_default_cb_function, _HSD_MemGetRemainDefaultCB);
        callbacks.uncalled_function = UNTYPED_FUNCTION(hsd_mem_realloc_default_cb_function, _HSD_MemReallocDefaultCB);
        callbacks.last_uncalled_function = UNTYPED_FUNCTION(hsd_mem_copy_default_cb_function, _HSD_MemCopyDefaultCB);
        _HSD_MemSetCallbacks(GC_ADDRESS_OF(callbacks), sizeof(HSD_MemCallbacks));

        if (GC_FALLS_THROUGH(iparam_heap_lo != NULL) && GC_FALLS_THROUGH(iparam_heap_hi != NULL)) {
            os_heap_lo = iparam_heap_lo;
            os_heap_hi = iparam_heap_hi;
            iparam_heap_lo = NULL;
            iparam_heap_hi = NULL;
            create_heap();
        } else {
            arena_lo = ALIGN_UP(POINTER_ADDRESS(OSGetArenaLo()));
            arena_hi = POINTER_ADDRESS(OSGetArenaHi());
            os_heap_lo = ADDRESS_POINTER(arena_lo);
            if (GC_FALLS_THROUGH((s32)iparam_memory_limit > 0)) {
                os_heap_hi = ADDRESS_POINTER(arena_lo + iparam_memory_limit);
                if (GC_FALLS_THROUGH(POINTER_ADDRESS(os_heap_hi) > arena_hi))
                    os_heap_hi = ADDRESS_POINTER(arena_hi);
                os_heap_hi = ADDRESS_POINTER(ALIGN_DOWN(POINTER_ADDRESS(os_heap_hi)));
            } else {
                os_heap_hi = ADDRESS_POINTER(ALIGN_DOWN(arena_hi));
            }
            create_heap();
            OSSetArenaLo(os_heap_hi);
        }
    }
}

/* Default `alloc` of the memory functions: a block of the library's heap, null for no byte. The alignment and the heap
 * asked for are ignored. */
PTR(void) _HSD_MemAllocDefaultCB(u32 size, u32 alignment, s32 heap)
{
    PTR(void) addr;

    if (GC_FALLS_THROUGH(size == 0))
        return NULL;
    addr = OSAllocFromHeap(GC_CALL(HSD_GetHeap)(), size);
    if (GC_FALLS_THROUGH(addr == NULL))
        __assert(INITIALIZE_FILE, 377, GC_TEXT(initialize_assert_addr, "addr"));
    return addr;
}

/* Default `free` of the memory functions: gives a block back to the library's heap. */
void _HSD_MemFreeDefaultCB(PTR(void) block)
{
    OSFreeToHeap(GC_CALL(HSD_GetHeap)(), block);
}

/* Default `get_remain` of the memory functions: bytes left in the library's heap (-1 if the OS finds it damaged). */
u32 _HSD_MemGetRemainDefaultCB(void)
{
    return OSCheckHeap(GC_CALL(HSD_GetHeap)());
}

/* The library's heap; not to be asked for when the game gave its own memory functions. */
s32 HSD_GetHeap(void)
{
    if (GC_FALLS_THROUGH(iparam_memory_callbacks != 0))
        __assert(INITIALIZE_FILE, 437, GC_TEXT(initialize_assert_no_callbacks, "!iparam_memory_callbacks"));
    return current_heap;
}

#if GC_ORIGINAL_COMPILER
/* Texts of functions of this unit that are not written yet, at their place among the unit's texts, which
 * HSD_SetInitParameter reaches by their distance. Each goes away with its function. */
static char missing_argument_text[] = "missing argument.\n";
static char library_name_text[] = "sysdolphin_base_library";
#endif

/* The rendering pass being drawn. */
HSD_RenderPass HSD_GetCurrentRenderPass(void)
{
    return current_render_pass;
}

/* Start of the rendering pass `pass`: the pixel format (the one of the antialiasing if the display mode has it), the
 * field mode, then the GX caches to invalidate. */
void HSD_StartRender(HSD_RenderPass pass)
{
    PTR(GXRenderModeObj) rmode = GC_ADDRESS_OF(hsd_vi.current.status.rmode);

    current_render_pass = pass;
    if (GC_FALLS_THROUGH(rmode->aa != 0))
        GXSetPixelFmt(GX_PF_RGB565_Z16, current_z_format);
    else
        GXSetPixelFmt(current_pixel_format, GX_ZC_LINEAR);
    GXSetFieldMode(rmode->field_rendering, rmode->xfbHeight < rmode->viHeight);
    if (GC_FALLS_THROUGH(pending_gx_invalidate != 0)) {
        if (GC_FALLS_THROUGH((pending_gx_invalidate & HSD_GX_INVALIDATE_VERTEX_CACHE) != 0))
            GXInvalidateVtxCache();
        if (GC_FALLS_THROUGH((pending_gx_invalidate & HSD_GX_INVALIDATE_TEXTURES) != 0))
            GXInvalidateTexAll();
        pending_gx_invalidate = 0;
    }
}

/* End of a rendering pass: nothing to do in this game. */
void HSD_EndRender(void)
{
}

/* Adds the caches of `mask` (HSD_GX_INVALIDATE_*) to those to invalidate at the start of the next pass. */
void HSD_RequestGXInvalidate(s32 mask)
{
    pending_gx_invalidate |= mask;
}

/* Sets the pixel format of the next passes (never the antialiasing one, which the display mode chooses) and the depth
 * format of the antialiasing. */
void HSD_SetRenderPixelFormat(s32 pix_fmt, s32 z_format)
{
    if (GC_FALLS_THROUGH(pix_fmt == GX_PF_RGB565_Z16))
        __assert(INITIALIZE_FILE, 749, GC_TEXT(initialize_assert_pix_fmt, "pix_fmt != GX_PF_RGB565_Z16"));
    current_pixel_format = pix_fmt;
    current_z_format = z_format;
}

/* Prepares the pools of the library's units. */
void HSD_ObjInit(void)
{
    HSD_ListInitAllocData();
    HSD_AObjInitAllocData();
    HSD_FObjInitAllocData();
    HSD_IDInitAllocData();
    HSD_VecInitAllocData();
    HSD_MtxInitAllocData();
    HSD_RObjInitAllocData();
    HSD_RenderInitAllocData();
    HSD_ShadowInitAllocData();
    HSD_ZListInitAllocData();
}

#if GC_ORIGINAL_COMPILER
/* As missing_argument_text above. */
static char objalloc_file_text[] = "objalloc.h";
static char objalloc_report_text[] = "objalloc: %s\tusing %d\tfreed %d\tpeak %d\n";
#endif

#define REPORT_PARAMETER_ERROR()                                                                                       \
    OSReport(GC_TEXT(initialize_report_error, "ERROR in HSD_SetInitParameter():\n"))

/* Sets a start-up parameter (HSD_InitParam), given by the variable arguments; refused once the library is started
 * (reported the first time only). Returns whether the parameter was accepted. */
s32 HSD_SetInitParameter(HSD_InitParam param, GC_VARIADIC)
{
    GC_VA_LIST(arguments);
    GC_GUEST_LOCAL(HSD_MemCallbacks, callbacks);
    s32 accepted = 0;

    if (GC_FALLS_THROUGH(init_done != 0)) {
        if (GC_FALLS_THROUGH(init_done_reported == 0)) {
            OSReport(GC_TEXT(initialize_report_too_late, "init parameter should be set before invoking HSD_Init().\n"));
            init_done_reported = 1;
        }
        return 0;
    }

    GC_VA_START(arguments, param);
    switch (GC_PATH_JUMP_TABLE(param, HSD_INIT_PARAM_COUNT)) {
    case HSD_INIT_FIFO_SIZE: {
        u32 size = GC_VA_ARG(arguments, u32);

        if (GC_FALLS_THROUGH(size != 0)) {
            iparam_fifo_size = size;
            accepted = 1;
        }
        break;
    }
    case HSD_INIT_XFB_MAX_NUM: {
        u32 count = GC_VA_ARG(arguments, u32);

        if (GC_FALLS_THROUGH(count != 0)) {
            iparam_xfb_max_num = count;
            accepted = 1;
        }
        break;
    }
    case HSD_INIT_MEMORY_LIMIT: {
        u32 limit = GC_VA_ARG(arguments, u32);

        if (GC_FALLS_THROUGH(limit < OSGetPhysicalMemSize())) {
            iparam_memory_limit = limit;
            accepted = 1;
        }
        break;
    }
    case HSD_INIT_HEAP: {
        PTR(void) lo = GC_VA_ARG(arguments, void*);
        PTR(void) hi = GC_VA_ARG(arguments, void*);

        iparam_heap_lo = lo;
        iparam_heap_hi = hi;
        accepted = 1;
        break;
    }
    case HSD_INIT_MEMORY_CALLBACKS:
        callbacks.alloc = VA_ARG_FUNCTION(arguments);
        callbacks.free = VA_ARG_FUNCTION(arguments);
        callbacks.uncalled_function = GC_VA_ARG(arguments, void*);
        callbacks.get_remain = VA_ARG_FUNCTION(arguments);
        callbacks.last_uncalled_function = GC_VA_ARG(arguments, void*);
        if (GC_FALLS_THROUGH(GC_VA_ARG(arguments, void*) != NULL)) {
            REPORT_PARAMETER_ERROR();
            OSReport(GC_TEXT(initialize_report_callbacks,
                             "  HSD_INIT_MEMORY_CALLBACKS was given invalid arguments.\n"));
        } else {
            _HSD_MemSetCallbacks(GC_ADDRESS_OF(callbacks), sizeof(HSD_MemCallbacks));
            iparam_memory_callbacks = 1;
            accepted = 1;
        }
        break;
    case HSD_INIT_RENDER_MODE: {
        PTR(GXRenderModeObj) rmode = GC_VA_ARG(arguments, GXRenderModeObj*);

        if (GC_FALLS_THROUGH(rmode != NULL)) {
            iparam_render_mode = rmode;
            accepted = 1;
        }
        break;
    }
    case HSD_INIT_HEAP_MAX_NUM:
        REPORT_PARAMETER_ERROR();
        OSReport(GC_TEXT(initialize_report_heap_max_num, "  HSD_INIT_HEAP_MAX_NUM is obsolete since 1.3.0.0. \n"));
        if (GC_FALLS_THROUGH(GC_VA_ARG(arguments, s32) == 0))
            accepted = 1;
        break;
    case HSD_INIT_AUDIO_HEAP_SIZE:
        REPORT_PARAMETER_ERROR();
        OSReport(GC_TEXT(initialize_report_audio_heap, "  HSD_INIT_AUDIO_HEAP_SIZE is obsolete since 1.3.0.0. \n"));
        break;
    }
    GC_VA_END(arguments);
    return accepted;
}
