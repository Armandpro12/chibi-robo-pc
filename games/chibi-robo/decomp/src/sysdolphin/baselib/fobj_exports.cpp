// Clang companion of fobj.c (HSD animation curves): binds the unit's data and the function it calls to guest memory and
// guest code, compiles fobj.c inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_fobj {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "fobj.h"

static_assert(sizeof(HSD_FObj) == 0x30 && offsetof(HSD_FObj, ad) == 4 && offsetof(HSD_FObj, ad_head) == 8 &&
                  offsetof(HSD_FObj, length) == 0xC && offsetof(HSD_FObj, flags) == 0x10 &&
                  offsetof(HSD_FObj, op) == 0x11 && offsetof(HSD_FObj, op_intrp) == 0x12 &&
                  offsetof(HSD_FObj, obj_type) == 0x13 && offsetof(HSD_FObj, frac_value) == 0x14 &&
                  offsetof(HSD_FObj, frac_slope) == 0x15 && offsetof(HSD_FObj, key_count) == 0x16 &&
                  offsetof(HSD_FObj, startframe) == 0x18 && offsetof(HSD_FObj, key_length) == 0x1A &&
                  offsetof(HSD_FObj, time) == 0x1C && offsetof(HSD_FObj, key_values) == 0x20,
              "size and field offsets of HSD_FObj read in the original code");
static_assert(sizeof(HSD_FObjDesc) == 0x14 && offsetof(HSD_FObjDesc, length) == 4 &&
                  offsetof(HSD_FObjDesc, startframe) == 8 && offsetof(HSD_FObjDesc, type) == 0xC &&
                  offsetof(HSD_FObjDesc, frac_value) == 0xD && offsetof(HSD_FObjDesc, frac_slope) == 0xE &&
                  offsetof(HSD_FObjDesc, ad) == 0x10,
              "field offsets of HSD_FObjDesc read in the original code");
static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of a pool of objects (objalloc.c)");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_fobj_fobj_alloc_data> fobj_alloc_data_global{};
#define fobj_alloc_data (*fobj_alloc_data_global)

// Texts the unit passes to the assertion function (GC_TEXT names of fobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x7, global_id::hsd_fobj_file_fobj_c> fobj_file_fobj_c{};
constexpr text<0x4, global_id::hsd_fobj_new> fobj_new{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define FOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
FOBJ_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
FOBJ_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef FOBJ_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// HSD_FObjLoadDesc (fobj.c, FOBJ_LOAD_NEXT): the original inlines four levels of its own recursion. load_depth is the
// depth of the copy that runs in the current call from the gateway: the copies at depth 0 to 3 run the next level
// inline (a plain C++ call, its branches on this call's walk); the copy at depth 4 calls the function as the original
// does (through the gateway, which starts a new walk at depth 0).
static thread_local s32 load_depth = 0;
constexpr s32 load_inlined_depth = 4;
PTR(HSD_FObj) HSD_FObjLoadDesc(PTR(HSD_FObjDesc) desc);
static PTR(HSD_FObj) load_next(PTR(HSD_FObjDesc) desc) {
    const s32 depth = load_depth;
    PTR(HSD_FObj) fobj{};
    if (depth == load_inlined_depth) {
        load_depth = 0;
        fobj = GC_CALL(HSD_FObjLoadDesc)(desc);
    } else {
        load_depth = depth + 1;
        fobj = HSD_FObjLoadDesc(desc);
    }
    load_depth = depth;
    return fobj;
}
#define FOBJ_LOAD_NEXT(desc) load_next(desc)

#include "fobj.c"

#undef FOBJ_LOAD_NEXT

#undef fobj_alloc_data

} // namespace hsd_fobj

GC_DECOMP_EXPORT(hsd_fobj_init_alloc_data, hsd_fobj::HSD_FObjInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_fobj_remove, hsd_fobj::HSD_FObjRemove, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_fobj_free, hsd_fobj::HSD_FObjFree, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_fobj_req_anim_all, hsd_fobj::HSD_FObjReqAnimAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_fobj_load_desc, hsd_fobj::HSD_FObjLoadDesc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_fobj_alloc, hsd_fobj::HSD_FObjAlloc, gc::abi::flag_path_marked);
