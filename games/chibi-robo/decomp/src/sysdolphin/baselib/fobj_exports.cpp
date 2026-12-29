// Clang companion of fobj.c (HSD animation curves): binds the unit's data and the function it calls to guest memory and
// guest code, compiles fobj.c inside a namespace, then exports its functions to the gateway (option A, decisions.md
// 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_fobj {

#include "fobj.h"

static_assert(sizeof(HSD_ObjAllocData) == 0x2C, "guest layout of a pool of objects (objalloc.c)");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ObjAllocData, global_id::hsd_fobj_fobj_alloc_data> fobj_alloc_data_global{};
#define fobj_alloc_data (*fobj_alloc_data_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define FOBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
FOBJ_GUEST(void, HSD_ObjFree, global_id::hsd_obj_free)
#undef FOBJ_GUEST

#include "fobj.c"

#undef fobj_alloc_data

} // namespace hsd_fobj

GC_DECOMP_EXPORT(hsd_fobj_remove, hsd_fobj::HSD_FObjRemove, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_fobj_free, hsd_fobj::HSD_FObjFree, gc::abi::flag_none);
