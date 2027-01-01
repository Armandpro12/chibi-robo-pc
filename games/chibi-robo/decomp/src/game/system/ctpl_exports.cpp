// Clang companion of ctpl.cpp (files of textures): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ctpl {

// The vtables that the inline constructors of game.h store.
#define CTPL_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CTPL_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CTPL_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CTPL_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CTPL_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef CTPL_VTABLE

#include "ctpl.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(ColorTableHeader, relocated) == 2 && offsetof(ColorTableHeader, format) == 4 &&
                  offsetof(ColorTableHeader, data) == 8 &&
                  offsetof(TextureHeader, data) == 8 && offsetof(TextureHeader, wrap_s) == 0xC &&
                  offsetof(TextureHeader, lod_bias) == 0x1C && offsetof(TextureHeader, min_lod) == 0x21 &&
                  offsetof(TextureHeader, relocated) == 0x23 &&
                  sizeof(TextureEntry) == 8 && offsetof(TextureTable, count) == 4 &&
                  offsetof(TextureTable, entries) == 8,
              "guest layout of a texture file");
static_assert(offsetof(CTpl, buffer) == 0xCC && offsetof(CTpl, ready) == 0x1EC, "guest layout of CTpl");
static_assert(offsetof(CTexObj, image_header) == 0x20 && offsetof(CTexObj, gx_color_table) == 0x28 &&
                  offsetof(CTexObj, color_table_id) == 0x34 && offsetof(CTexObj, reset_word) == 0x38 &&
                  offsetof(CTexObj, matrices) == 0x3C &&
                  offsetof(CTexObj, gc_vtable) == 0xFC,
              "guest layout of CTexObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<BE(s32), global_id::file_heap> gFileHeap_global{};
#define gFileHeap (*gFileHeap_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CTPL_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CTPL_GUEST(PTR(void), OSAllocFromHeap, global_id::os_alloc_from_heap)
CTPL_GUEST(void, PSMTXIdentity, global_id::ps_mtx_identity)
CTPL_GUEST(void, GXInitTexObj, global_id::gx_init_tex_obj)
CTPL_GUEST(void, GXInitTexObjCI, global_id::gx_init_tex_obj_ci)
CTPL_GUEST(void, GXInitTlutObj, global_id::gx_init_tlut_obj)
CTPL_GUEST(void, GXInitTexObjLOD, global_id::gx_init_tex_obj_lod)
CTPL_GUEST(s32, CFile_ReadCheck, global_id::read_check_5_c_file_fv)
#undef CTPL_GUEST

#define FILE_ADDRESS(type, distance, start)                                                                            \
    (gc::ptr_from_guest_address<type>(gc::guest_address(distance) + gc::guest_address(start)))

#include "ctpl.cpp"

#undef FILE_ADDRESS
#undef gFileHeap

} // namespace game_ctpl

GC_DECOMP_EXPORT(c_tpl_read_check, game_ctpl::CTpl_ReadCheck, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_tex_obj_init, game_ctpl::CTexObj_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_tex_obj_init_from_entry, game_ctpl::CTexObj_InitFromEntry, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(tpl_alloc_from_file_heap, game_ctpl::Tpl_AllocFromFileHeap, gc::abi::flag_none);
