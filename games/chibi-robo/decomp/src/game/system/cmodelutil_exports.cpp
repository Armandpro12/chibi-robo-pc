// Clang companion of cmodelutil.cpp (helpers for the models): binds the functions the unit calls to guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cmodelutil {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "cmodelutil.h"

static_assert(offsetof(HSD_JObj, next) == 8 && offsetof(HSD_JObj, child) == 0x10 && offsetof(HSD_JObj, flags) == 0x14 &&
                  offsetof(HSD_JObj, dobj) == 0x18,
              "guest layout of HSD_JObj");
static_assert(offsetof(SortedRecord, key) == 0x10 && offsetof(ToonTexture, image) == 0x800 &&
                  offsetof(HSD_ImageDesc, format) == 8 && sizeof(HSD_ImageDesc) == 0x18,
              "guest layout of the unit's records");

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CMODELUTIL_GUEST(result, name, id)                                                                             \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CMODELUTIL_GUEST(void, GXInvalidateTexAll, global_id::gx_invalidate_tex_all)
CMODELUTIL_GUEST(void, HSD_DObjCountVertices, global_id::hsd_dobj_count_vertices)
#undef CMODELUTIL_GUEST

// The source passes sizeof (64 bits here); the original passes a word.
constexpr gc::guest_function<global_id::dc_flush_range> dc_flush_range{};
template <class T> static void DCFlushRange(T address, u32 size) {
    gcsrc::call_guest<void>(dc_flush_range.address(), address, size);
}

// HSD_JObjCountVertices (COUNT_INSTANCE, COUNT_CHILD): the original inlines two levels of its own recursion.
// count_depth is the depth of the copy that runs in the current call from the gateway: the copies at depth 0 and 1 run
// the next level as a plain C++ call, whose branches go on this call's walk; the copy at depth 2 calls the function
// (through the gateway, which starts a new walk at depth 0). A copy made for an instance has no test of its last
// argument, the address of a local.
static thread_local s32 count_depth = 0;
static thread_local bool copy_is_for_instance = false;
constexpr s32 count_inlined_depth = 2;
void HSD_JObjCountVertices(PTR(HSD_JObj) jobj, PTR(BE(s32)) vertex_count, PTR(BE(s32)) triangle_count);
static void count_next_level(PTR(HSD_JObj) jobj, PTR(BE(s32)) vertices, PTR(BE(s32)) triangles, bool for_instance) {
    const s32 depth = count_depth;
    const bool was_for_instance = copy_is_for_instance;
    if (depth == count_inlined_depth) {
        count_depth = 0;
        copy_is_for_instance = false;
        GC_CALL(HSD_JObjCountVertices)(jobj, vertices, triangles);
    } else {
        count_depth = depth + 1;
        copy_is_for_instance = for_instance;
        HSD_JObjCountVertices(jobj, vertices, triangles);
    }
    count_depth = depth;
    copy_is_for_instance = was_for_instance;
}
#define COUNT_INSTANCE(jobj, vertices, triangles) count_next_level((jobj), (vertices), (triangles), true)
#define COUNT_CHILD(jobj, vertices, triangles) count_next_level((jobj), (vertices), (triangles), false)
#define TRIANGLES_ARE_WANTED(triangle_count)                                                                           \
    (copy_is_for_instance ? (triangle_count) != NULL : GC_FALLS_THROUGH((triangle_count) != NULL))

#include "cmodelutil.cpp"

#undef COUNT_INSTANCE
#undef COUNT_CHILD
#undef TRIANGLES_ARE_WANTED

} // namespace game_cmodelutil

GC_DECOMP_EXPORT(sorted_record_compare_key, game_cmodelutil::SortedRecord_CompareKey, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_jobj_count_vertices, game_cmodelutil::HSD_JObjCountVertices, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(toon_texture_make, game_cmodelutil::ToonTexture_Make, gc::abi::flag_path_marked);
