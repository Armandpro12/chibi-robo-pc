// Clang companion of robj.c (HSD reference objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_robj {

#include "robj.h"

static_assert(sizeof(HSD_RObj) == 0x1C && sizeof(HSD_Rvalue) == 0xC,
              "guest layout of the pooled records (sizes given to HSD_ObjAllocInit)");
static_assert(offsetof(HSD_RObj, next) == 0 && offsetof(HSD_RObj, flags) == 4 && offsetof(HSD_RObj, aobj) == 0x18,
              "field offsets of HSD_RObj read in the original code");
static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of a pool");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_robj_robj_alloc_data> robj_alloc_data_global{};
#define robj_alloc_data (*robj_alloc_data_global)
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_robj_rvalue_alloc_data> rvalue_alloc_data_global{};
#define rvalue_alloc_data (*rvalue_alloc_data_global)

// Texts the unit passes to the assertion function (GC_TEXT names of robj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x7, global_id::hsd_robj_file_robj_c> robj_file_robj_c{};
constexpr text<0x4, global_id::hsd_robj_new> robj_new{};

// The animation update function of the unit, given by its guest address.
constexpr gc::guest_function<global_id::robj_update_func_function> robj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define ROBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
ROBJ_GUEST(PTR(void), HSD_ObjAlloc, global_id::hsd_obj_alloc)
ROBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
ROBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
#undef ROBJ_GUEST

// The update function is passed as its guest address.
constexpr gc::guest_function<global_id::hsd_aobj_interpret_anim> hsd_aobj_interpret_anim{};
template <class F> static void HSD_AObjInterpretAnim(PTR(HSD_AObj) aobj, PTR(HSD_RObj) object, const F& update) {
    gcsrc::call_guest<void>(hsd_aobj_interpret_anim.address(), aobj, object, update.address());
}

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::hsd_obj_alloc_init> hsd_obj_alloc_init{};
static void HSD_ObjAllocInit(PTR(HSD_ObjAllocData) data, u32 size, u32 alignment) {
    gcsrc::call_guest<void>(hsd_obj_alloc_init.address(), data, size, alignment);
}
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

#include "robj.c"

#undef robj_alloc_data
#undef rvalue_alloc_data

} // namespace hsd_robj

GC_DECOMP_EXPORT(hsd_robj_init_alloc_data, hsd_robj::HSD_RObjInitAllocData, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_robj_get_by_type, hsd_robj::HSD_RObjGetByType, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_anim_all, hsd_robj::HSD_RObjAnimAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_remove_anim_all_by_flags, hsd_robj::HSD_RObjRemoveAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_req_anim_all_by_flags, hsd_robj::HSD_RObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_robj_alloc, hsd_robj::HSD_RObjAlloc, gc::abi::flag_path_marked);
