// Clang companion of object.c (HSD reference-counted objects): binds the unit's data and the function it calls to guest
// memory and guest code, compiles object.c inside a namespace, then exports its function to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_object {

#include "object_c.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_Obj) == 8,
              "guest layout of the class record and of HSD_Obj (sizes given to hsdInitClassInfo)");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_ClassInfo, global_id::hsd_obj_info> hsdObj_global{};
#define hsdObj (*hsdObj_global)
constexpr gc::global<HSD_ClassInfo, global_id::hsd_class_info> hsdClass_global{};
#define hsdClass (*hsdClass_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x18, global_id::hsd_object_library_name> object_library_name{};
constexpr text<0x8, global_id::hsd_object_class_name> object_class_name{};

// --- functions of other units (guest code) --------------------------------------------------------------------------
// hsdInitClassInfo is given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}

#include "object.c"

#undef hsdObj
#undef hsdClass

} // namespace hsd_object

GC_DECOMP_EXPORT(obj_info_init, hsd_object::ObjInfoInit, gc::abi::flag_none);
