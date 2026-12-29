// Clang companion of initialize.c (HSD library start-up): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
//
// HSD_SetInitParameter reads its variable arguments as HSD_ForeachAnim does (aobj_exports.cpp); the memory functions it
// gathers, whose address _HSD_MemSetCallbacks gets, are a local of guest memory (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_initialize {

#include "initialize.h"

static_assert(sizeof(HSD_MemCallbacks) == 0x14, "size of the record given to _HSD_MemSetCallbacks");
static_assert(sizeof(HSD_MemReport) == 0x14 && offsetof(HSD_MemReport, system) == 4 &&
                  offsetof(HSD_MemReport, xfb) == 8 && offsetof(HSD_MemReport, fifo) == 0xC &&
                  offsetof(HSD_MemReport, heap) == 0x10,
              "memory report: offsets read or written by HSD_AllocateXFB and HSD_OSInit");
static_assert(sizeof(GXLightObj) == 0x40 && sizeof(GXColor) == 4, "records given to the GX functions of the lights");
static_assert(offsetof(HSD_MemCallbacks, free) == 4 && offsetof(HSD_MemCallbacks, uncalled_function) == 8 &&
                  offsetof(HSD_MemCallbacks, get_remain) == 0xC &&
                  offsetof(HSD_MemCallbacks, last_uncalled_function) == 0x10,
              "offsets of the default memory functions written by HSD_OSInit");
static_assert(offsetof(GXRenderModeObj, fbWidth) == 4 && offsetof(GXRenderModeObj, xfbHeight) == 8,
              "offsets of the display mode read by HSD_AllocateXFB");
static_assert(offsetof(HSD_VIInfo, current) == 0 && offsetof(HSD_VIData, status) == 0 &&
                  offsetof(HSD_VIStatus, rmode) == 0 && offsetof(GXRenderModeObj, viHeight) == 0x10 &&
                  offsetof(GXRenderModeObj, field_rendering) == 0x18 && offsetof(GXRenderModeObj, aa) == 0x19,
              "offsets of the video state read by HSD_StartRender");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
using xfb_list = gc::array<PTR(void), HSD_VI_XFB_MAX>;
constexpr gc::global<xfb_list, global_id::hsd_initialize_xfb_pointers> xfb_pointers_global{};
#define xfb_pointers (*xfb_pointers_global)
constexpr gc::global<HSD_MemReport, global_id::hsd_initialize_memory_report> memory_report_global{};
#define memory_report (*memory_report_global)
constexpr gc::global<HSD_VIInfo, global_id::hsd_video_hsd_vi> hsd_vi_global{};
#define hsd_vi (*hsd_vi_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_current_heap> current_heap_global{};
#define current_heap (*current_heap_global)
constexpr gc::global<PTR(GXRenderModeObj), global_id::hsd_initialize_iparam_render_mode> iparam_render_mode_global{};
#define iparam_render_mode (*iparam_render_mode_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_current_z_format> current_z_format_global{};
#define current_z_format (*current_z_format_global)
constexpr gc::global<BE(u32), global_id::hsd_initialize_iparam_fifo_size> iparam_fifo_size_global{};
#define iparam_fifo_size (*iparam_fifo_size_global)
constexpr gc::global<BE(u32), global_id::hsd_initialize_iparam_xfb_max_num> iparam_xfb_max_num_global{};
#define iparam_xfb_max_num (*iparam_xfb_max_num_global)
constexpr gc::global<PTR(void), global_id::hsd_initialize_iparam_heap_lo> iparam_heap_lo_global{};
#define iparam_heap_lo (*iparam_heap_lo_global)
constexpr gc::global<PTR(void), global_id::hsd_initialize_iparam_heap_hi> iparam_heap_hi_global{};
#define iparam_heap_hi (*iparam_heap_hi_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_current_pixel_format> current_pixel_format_global{};
#define current_pixel_format (*current_pixel_format_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_init_done> init_done_global{};
#define init_done (*init_done_global)
constexpr gc::global<GXColor, global_id::hsd_initialize_gx_init_light_color> gx_init_light_color_global{};
constexpr gc::global<PTR(void), global_id::hsd_initialize_os_heap_lo> os_heap_lo_global{};
#define os_heap_lo (*os_heap_lo_global)
constexpr gc::global<PTR(void), global_id::hsd_initialize_os_heap_hi> os_heap_hi_global{};
#define os_heap_hi (*os_heap_hi_global)
constexpr gc::global<BE(u32), global_id::hsd_initialize_iparam_memory_limit> iparam_memory_limit_global{};
#define iparam_memory_limit (*iparam_memory_limit_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_iparam_memory_callbacks_given> iparam_memory_callbacks_global{};
#define iparam_memory_callbacks (*iparam_memory_callbacks_global)
constexpr gc::global<BE(s32), global_id::hsd_initialize_init_done_reported> init_done_reported_global{};
#define init_done_reported (*init_done_reported_global)
constexpr gc::global<BE(s32), global_id::hsd_pending_gx_invalidation> pending_gx_invalidate_global{};
#define pending_gx_invalidate (*pending_gx_invalidate_global)
constexpr gc::global<BE(HSD_RenderPass), global_id::hsd_current_render_pass> current_render_pass_global{};
#define current_render_pass (*current_render_pass_global)

// Texts the unit reports or passes to the assertion and panic functions (GC_TEXT names of initialize.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xd, global_id::hsd_initialize_file_initialize_c> initialize_file{};
constexpr text<0x22, global_id::hsd_initialize_no_memory_space_remains_for_xfb> initialize_panic_xfb{};
constexpr text<0x1f, global_id::hsd_initialize_no_space_remains_for_gx_fifo> initialize_panic_fifo{};
constexpr text<0x19, global_id::hsd_initialize_iparam_memory_callbacks> initialize_assert_no_callbacks{};
constexpr text<0x1c, global_id::hsd_initialize_pix_fmt_gx_pf_rgb565_z16> initialize_assert_pix_fmt{};
constexpr text<0x3a, global_id::hsd_initialize_init_parameter_should_be_set_before> initialize_report_too_late{};
constexpr text<0x5, global_id::hsd_initialize_addr> initialize_assert_addr{};

// Texts the original reaches as the file name's address + an offset only (no row of their own in globals.tsv).
static PTR(BE(u8)) text_after_file_name(u32 offset) {
    return gc::ptr_from_guest_address<BE(u8)>(gc::guest_address(initialize_file.address()) + offset);
}
#define initialize_report_error text_after_file_name(0x128)
#define initialize_report_callbacks text_after_file_name(0x14c)
#define initialize_report_heap_max_num text_after_file_name(0x188)
#define initialize_report_audio_heap text_after_file_name(0x1c0)

// The default memory functions, stored in the record HSD_OSInit gives to _HSD_MemSetCallbacks (their guest addresses).
constexpr gc::guest_function<global_id::hsd_mem_alloc_default_cb_function> hsd_mem_alloc_default_cb_function{};
constexpr gc::guest_function<global_id::hsd_mem_free_default_cb_function> hsd_mem_free_default_cb_function{};
constexpr gc::guest_function<global_id::hsd_mem_get_remain_default_cb_function>
    hsd_mem_get_remain_default_cb_function{};
constexpr gc::guest_function<global_id::hsd_mem_realloc_default_cb_function> hsd_mem_realloc_default_cb_function{};
constexpr gc::guest_function<global_id::hsd_mem_copy_default_cb_function> hsd_mem_copy_default_cb_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define INITIALIZE_GUEST(result, name, id)                                                                            \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
INITIALIZE_GUEST(void, OSReport, global_id::os_report)
INITIALIZE_GUEST(PTR(void), __va_arg, global_id::msl_va_arg)
INITIALIZE_GUEST(PTR(void), OSAllocFromHeap, global_id::os_alloc_from_heap)
INITIALIZE_GUEST(void, OSFreeToHeap, global_id::os_free_to_heap)
INITIALIZE_GUEST(s32, OSCheckHeap, global_id::os_check_heap)
INITIALIZE_GUEST(PTR(void), OSAllocFromArenaLo, global_id::os_alloc_from_arena_lo)
INITIALIZE_GUEST(u32, OSGetPhysicalMemSize, global_id::os_get_physical_mem_size)
INITIALIZE_GUEST(void, GXInvalidateVtxCache, global_id::gx_invalidate_vtx_cache)
INITIALIZE_GUEST(void, GXInvalidateTexAll, global_id::gx_invalidate_tex_all)
INITIALIZE_GUEST(void, GXSetPixelFmt, global_id::gx_set_pixel_fmt)
INITIALIZE_GUEST(s32, OSCreateHeap, global_id::os_create_heap)
INITIALIZE_GUEST(s32, OSSetCurrentHeap, global_id::os_set_current_heap)
INITIALIZE_GUEST(PTR(void), OSGetArenaLo, global_id::os_get_arena_lo)
INITIALIZE_GUEST(PTR(void), OSGetArenaHi, global_id::os_get_arena_hi)
INITIALIZE_GUEST(void, OSSetArenaLo, global_id::os_set_arena_lo)
INITIALIZE_GUEST(void, GXInitLightPos, global_id::gx_init_light_pos)
INITIALIZE_GUEST(void, GXInitLightDir, global_id::gx_init_light_dir)
INITIALIZE_GUEST(void, GXInitLightAttn, global_id::gx_init_light_attn)
INITIALIZE_GUEST(void, GXInitLightColor, global_id::gx_init_light_color)
INITIALIZE_GUEST(void, GXLoadLightObjImm, global_id::gx_load_light_obj_imm)
INITIALIZE_GUEST(s32, HSD_Index2LightID, global_id::hsd_index2_light_id)
INITIALIZE_GUEST(void, HSD_StateInvalidate, global_id::hsd_state_invalidate)
INITIALIZE_GUEST(void, HSD_ListInitAllocData, global_id::hsd_list_init_alloc_data)
INITIALIZE_GUEST(void, HSD_AObjInitAllocData, global_id::hsd_aobj_init_alloc_data)
INITIALIZE_GUEST(void, HSD_FObjInitAllocData, global_id::hsd_fobj_init_alloc_data)
INITIALIZE_GUEST(void, HSD_IDInitAllocData, global_id::hsd_id_init_alloc_data)
INITIALIZE_GUEST(void, HSD_VecInitAllocData, global_id::hsd_vec_init_alloc_data)
INITIALIZE_GUEST(void, HSD_MtxInitAllocData, global_id::hsd_mtx_init_alloc_data)
INITIALIZE_GUEST(void, HSD_RObjInitAllocData, global_id::hsd_robj_init_alloc_data)
INITIALIZE_GUEST(void, HSD_RenderInitAllocData, global_id::hsd_render_init_alloc_data)
INITIALIZE_GUEST(void, HSD_ShadowInitAllocData, global_id::hsd_shadow_init_alloc_data)
INITIALIZE_GUEST(void, HSD_ZListInitAllocData, global_id::hsd_zlist_init_alloc_data)
#undef INITIALIZE_GUEST

// The size is a word read in guest memory, the start a null pointer.
constexpr gc::guest_function<global_id::hsd_obj_set_heap> hsd_obj_set_heap{};
static void HSD_ObjSetHeap(u32 size, PTR(void) start) {
    gcsrc::call_guest<void>(hsd_obj_set_heap.address(), size, start);
}

#define POINTER_ADDRESS(pointer) gc::guest_address(pointer)
#define ADDRESS_POINTER(address) gc::ptr_from_guest_address<BE(u8)>(address)
#define UNTYPED_FUNCTION(name, function) ADDRESS_POINTER((name).address())

// The two calls in the original's order: the start of the free memory, then its end.
static u32 memory_outside_arena(u32 total) {
    const u32 arena_lo = POINTER_ADDRESS(OSGetArenaLo());
    const u32 arena_hi = POINTER_ADDRESS(OSGetArenaHi());
    return total - arena_hi + arena_lo;
}
#define MEMORY_OUTSIDE_ARENA(total) memory_outside_arena(total)

// The two flags of GXSetFieldMode, a comparison for the second, passed as bytes.
constexpr gc::guest_function<global_id::gx_set_field_mode> gx_set_field_mode{};
static void GXSetFieldMode(u8 field_mode, u8 half_aspect_ratio) {
    gcsrc::call_guest<void>(gx_set_field_mode.address(), field_mode, half_aspect_ratio);
}

// _HSD_MemSetCallbacks is given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_mem_set_callbacks> hsd_mem_set_callbacks{};
static void _HSD_MemSetCallbacks(PTR(HSD_MemCallbacks) callbacks, u32 size) {
    gcsrc::call_guest<void>(hsd_mem_set_callbacks.address(), callbacks, size);
}

// Assertions and panics stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// A function given as a variable argument: its guest address, to store into a field of HSD_MemCallbacks.
struct function_argument {
    PTR(void) function;
    u32 address() const { return gc::guest_address(function); }
};
#define VA_ARG_FUNCTION(arguments) (function_argument{GC_VA_ARG(arguments, void*)})

// The branches of the loop that clears the unused buffers of HSD_AllocateXFB, unrolled by 8 in the original: none to
// clear, no turn of 8, each turn of 8, nothing left after them, then the remaining buffers one by one.
static void unused_xfb_path(s32 count) {
    if (GC_TAKEN(count >= HSD_VI_XFB_MAX))
        return;
    u32 left = static_cast<u32>(HSD_VI_XFB_MAX - count);
    if (!GC_TAKEN(left / 8 == 0)) {
        for (u32 turns = left / 8; turns > 0; turns--)
            GC_TAKEN(turns > 1);
        left %= 8;
        if (GC_TAKEN(left == 0))
            return;
    }
    for (; left > 0; left--)
        GC_TAKEN(left > 1);
}
#define UNUSED_XFB_PATH(count) unused_xfb_path(count)

// Defined after the functions above: the identifier of GXInitLightColor has the same name.
#define gx_init_light_color (*gx_init_light_color_global)

#include "initialize.c"

#undef VA_ARG_FUNCTION
#undef MEMORY_OUTSIDE_ARENA
#undef POINTER_ADDRESS
#undef ADDRESS_POINTER
#undef UNTYPED_FUNCTION
#undef gx_init_light_color
#undef os_heap_lo
#undef os_heap_hi
#undef UNUSED_XFB_PATH
#undef initialize_report_error
#undef initialize_report_callbacks
#undef initialize_report_heap_max_num
#undef initialize_report_audio_heap

#undef xfb_pointers
#undef memory_report
#undef hsd_vi
#undef current_heap
#undef iparam_render_mode
#undef current_z_format
#undef iparam_fifo_size
#undef iparam_xfb_max_num
#undef iparam_heap_lo
#undef iparam_heap_hi
#undef current_pixel_format
#undef init_done
#undef iparam_memory_limit
#undef iparam_memory_callbacks
#undef init_done_reported
#undef pending_gx_invalidate
#undef current_render_pass

} // namespace hsd_initialize

GC_DECOMP_EXPORT(hsd_dvd_init, hsd_initialize::HSD_DVDInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_allocate_xfb, hsd_initialize::HSD_AllocateXFB, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_allocate_fifo, hsd_initialize::HSD_AllocateFifo, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_gx_init, hsd_initialize::HSD_GXInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_os_init, hsd_initialize::HSD_OSInit, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mem_alloc_default_cb, hsd_initialize::_HSD_MemAllocDefaultCB, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_mem_free_default_cb, hsd_initialize::_HSD_MemFreeDefaultCB, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_mem_get_remain_default_cb, hsd_initialize::_HSD_MemGetRemainDefaultCB, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_get_heap, hsd_initialize::HSD_GetHeap, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_get_current_render_pass, hsd_initialize::HSD_GetCurrentRenderPass, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_start_render, hsd_initialize::HSD_StartRender, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_end_render, hsd_initialize::HSD_EndRender, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_request_gx_invalidate, hsd_initialize::HSD_RequestGXInvalidate, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_set_render_pixel_format, hsd_initialize::HSD_SetRenderPixelFormat, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_obj_init, hsd_initialize::HSD_ObjInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_set_init_parameter, hsd_initialize::HSD_SetInitParameter, gc::abi::flag_path_marked);
