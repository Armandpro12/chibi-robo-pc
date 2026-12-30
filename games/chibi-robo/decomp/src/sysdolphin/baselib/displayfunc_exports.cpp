// Clang companion of displayfunc.c (HSD joint drawing): binds the unit's data and the functions it calls to
// guest memory and guest code, compiles displayfunc.c inside a namespace, then exports its functions to the gateway
// (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
//
// The vectors and the matrix the unit gives to the matrix library are locals of guest memory (GC_GUEST_LOCAL).
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_displayfunc {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "displayfunc.h"

static_assert(sizeof(HSD_ZList) == 0x48 && offsetof(HSD_ZList, vmtx) == 0x30 &&
                  offsetof(HSD_ZList, next_texedge) == 0x3C && offsetof(HSD_ZList, next_xlu) == 0x40 &&
                  offsetof(HSD_ZList, next) == 0x44 && sizeof(HSD_ObjAllocData) == 0x2C,
              "size given to HSD_ObjAllocInit, field offsets of HSD_ZList read in the original code");
static_assert(offsetof(HSD_JObj, flags) == 0x14 && offsetof(HSD_JObj, mtx) == 0x44 && sizeof(Mtx34) == 0x30 &&
                  sizeof(Vec3) == 0xC,
              "joint fields and records read by mkHBillBoardMtx and HSD_JObjMakePositionMtx");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<PTR(void), global_id::hsd_displayfunc_sptcl_callback> sptcl_callback_global{};
#define sptcl_callback (*sptcl_callback_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zsort_listing> zsort_listing_global{};
#define zsort_listing (*zsort_listing_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zsort_sorting> zsort_sorting_global{};
#define zsort_sorting (*zsort_sorting_global)

constexpr gc::global<Vec3, global_id::hsd_displayfunc_billboard_view_axis> billboard_view_axis_global{};
#define billboard_view_axis (*billboard_view_axis_global)
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_displayfunc_zlist_alloc_data> zlist_alloc_data_global{};
#define zlist_alloc_data (*zlist_alloc_data_global)
constexpr gc::global<PTR(PTR(HSD_ZList)), global_id::hsd_displayfunc_zlist_top_tail> zlist_top_tail_global{};
#define zlist_top_tail (*zlist_top_tail_global)
constexpr gc::global<PTR(PTR(HSD_ZList)), global_id::hsd_displayfunc_zlist_texedge_tail> zlist_texedge_tail_global{};
#define zlist_texedge_tail (*zlist_texedge_tail_global)
constexpr gc::global<PTR(PTR(HSD_ZList)), global_id::hsd_displayfunc_zlist_xlu_tail> zlist_xlu_tail_global{};
#define zlist_xlu_tail (*zlist_xlu_tail_global)
constexpr gc::global<PTR(HSD_ZList), global_id::hsd_displayfunc_zlist_top> zlist_top_global{};
#define zlist_top (*zlist_top_global)
constexpr gc::global<PTR(HSD_ZList), global_id::hsd_displayfunc_zlist_texedge> zlist_texedge_global{};
#define zlist_texedge (*zlist_texedge_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zlist_texedge_count> zlist_texedge_count_global{};
#define zlist_texedge_count (*zlist_texedge_count_global)
constexpr gc::global<PTR(HSD_ZList), global_id::hsd_displayfunc_zlist_xlu> zlist_xlu_global{};
#define zlist_xlu (*zlist_xlu_global)
constexpr gc::global<BE(s32), global_id::hsd_displayfunc_zlist_xlu_count> zlist_xlu_count_global{};
#define zlist_xlu_count (*zlist_xlu_count_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xe, global_id::hsd_displayfunc_file_displayfunc_c> displayfunc_file_displayfunc_c{};
constexpr text<0x1b, global_id::hsd_displayfunc_unkown_type_of_billboard> displayfunc_unkown_type_of_billboard{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define DISPLAYFUNC_GUEST(result, name, id)                                                                           \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
DISPLAYFUNC_GUEST(void, PSMTXCopy, global_id::ps_mtx_copy)
DISPLAYFUNC_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
DISPLAYFUNC_GUEST(void, mkBillBoardMtxType1, global_id::mk_bill_board_mtx_type1)
DISPLAYFUNC_GUEST(void, mkBillBoardMtx, global_id::mk_bill_board_mtx)
DISPLAYFUNC_GUEST(void, mkBillBoardMtxType4, global_id::mk_bill_board_mtx_type4)
DISPLAYFUNC_GUEST(void, PSVECScale, global_id::ps_vec_scale)
DISPLAYFUNC_GUEST(f32, PSVECMag, global_id::ps_vec_mag)
DISPLAYFUNC_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product)
DISPLAYFUNC_GUEST(void, HSD_MtxFree, global_id::hsd_mtx_free)
DISPLAYFUNC_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef DISPLAYFUNC_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}

// Panics stop the game [hypothesis: HSD_Panic ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// The switch on the type of billboard of HSD_JObjMakePositionMtx: type 3, then above it type 4, then below it the one
// that turns around the vertical axis, then between the two (none), then type 1.
static u32 billboard_type_path(u32 type) {
    if (GC_TAKEN(type == JOBJ_BILLBOARD_TYPE3))
        return type;
    if (GC_TAKEN(type >= JOBJ_BILLBOARD_TYPE3)) {
        GC_TAKEN(type == JOBJ_BILLBOARD_TYPE4);
        return type;
    }
    if (GC_TAKEN(type == JOBJ_BILLBOARD_VERTICAL_AXIS))
        return type;
    if (GC_TAKEN(type >= JOBJ_BILLBOARD_VERTICAL_AXIS))
        return type;
    GC_TAKEN(type == JOBJ_BILLBOARD_TYPE1);
    return type;
}

#define ZLIST_LINK_OFFSET(field) static_cast<s32>(offsetof(HSD_ZList, field))

// The branches of zlist_sort's walk to the middle of the list, unrolled by 8 in the original: nothing to walk, eight
// steps or fewer, each turn of eight while more than eight steps are left, then the remaining steps (1 to 8).
static void list_middle_path(s32 half) {
    if (GC_TAKEN(half <= 0))
        return;
    s32 left = half;
    if (!GC_TAKEN(half <= 8)) {
        GC_FALLS_THROUGH(half - 8 > 0);
        for (s32 turns = (half - 1) / 8; turns > 0; turns--) {
            GC_TAKEN(turns > 1);
            left -= 8;
        }
    }
    GC_FALLS_THROUGH(left > 0);
    for (; left > 0; left--)
        GC_TAKEN(left > 1);
}
#define LIST_MIDDLE_PATH(half) list_middle_path(half)

#include "displayfunc.c"

#undef ZLIST_LINK_OFFSET
#undef LIST_MIDDLE_PATH
#undef billboard_view_axis
#undef zlist_alloc_data
#undef zlist_top_tail
#undef zlist_texedge_tail
#undef zlist_xlu_tail
#undef zlist_top
#undef zlist_texedge
#undef zlist_texedge_count
#undef zlist_xlu
#undef zlist_xlu_count
#undef sptcl_callback
#undef zsort_listing
#undef zsort_sorting

} // namespace hsd_displayfunc

GC_DECOMP_EXPORT(hsd_zlist_init_alloc_data, hsd_displayfunc::HSD_ZListInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(mk_h_bill_board_mtx, hsd_displayfunc::mkHBillBoardMtx, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_make_position_mtx, hsd_displayfunc::HSD_JObjMakePositionMtx, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(zlist_sort, hsd_displayfunc::zlist_sort, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_zlist_sort, hsd_displayfunc::_HSD_ZListSort, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_zlist_clear, hsd_displayfunc::_HSD_ZListClear, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_zlist_set_sort_modes, hsd_displayfunc::HSD_ZListSetSortModes, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_jobj_set_sptcl_callback, hsd_displayfunc::HSD_JObjSetSPtclCallback, gc::abi::flag_none);
