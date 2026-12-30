// Clang companion of pobj.c (HSD polygon objects): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles pobj.c inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

// The game runs with FPSCR[NI] = 1 (as in mobj_exports.cpp).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace hsd_pobj {

#include "pobj.h"

static_assert(sizeof(HSD_ClassInfo) == 0x3C && sizeof(HSD_PObjInfo) == 0x4C && sizeof(HSD_PObj) == 0x1C,
              "guest layout of the class record and of HSD_PObj (sizes given to hsdInitClassInfo)");
static_assert(sizeof(HSD_ShapeSet) == 0x20 && sizeof(HSD_Envelope) == 0xC,
              "guest layout of HSD_ShapeSet and HSD_Envelope (sizes given to hsdFreeMemPiece)");
static_assert(offsetof(HSD_PObj, next) == 4 && offsetof(HSD_PObj, verts) == 8 && offsetof(HSD_PObj, flags) == 0xC &&
                  offsetof(HSD_PObj, n_display) == 0xE && offsetof(HSD_PObj, display) == 0x10 &&
                  offsetof(HSD_PObj, u) == 0x14 && offsetof(HSD_PObj, aobj) == 0x18,
              "field offsets of HSD_PObj read in the original code");
static_assert(offsetof(HSD_PObjInfo, disp) == 0x3C && offsetof(HSD_PObjInfo, setup_mtx) == 0x40 &&
                  offsetof(HSD_PObjInfo, load) == 0x44 && offsetof(HSD_PObjInfo, update) == 0x48,
              "offsets of the polygon object class's functions (PObjInfoInit)");
static_assert(offsetof(HSD_ClassInfo, release) == 0x30 && offsetof(HSD_ClassInfo, destroy) == 0x34 &&
                  offsetof(HSD_ClassInfo, amnesia) == 0x38 && offsetof(HSD_ClassInfoHead, parent) == 0x14,
              "offsets of the class functions and of the parent class read in the original code");
static_assert(offsetof(HSD_ShapeSet, vertex_desc) == 8 && offsetof(HSD_ShapeSet, vertex_idx_list) == 0xC &&
                  offsetof(HSD_ShapeSet, blend) == 0x1C,
              "field offsets of HSD_ShapeSet read in the original code");
static_assert(offsetof(HSD_ShapeSet, nb_shape) == 2 && offsetof(HSD_ShapeSet, nb_vertex_index) == 4 &&
                  offsetof(HSD_ShapeSet, nb_normal_index) == 0x10 && offsetof(HSD_ShapeSet, normal_desc) == 0x14,
              "field offsets of HSD_ShapeSet read by drawShapeAnim");
static_assert(sizeof(Vec3) == 0xC && sizeof(ShapeVectors) == 0x24, "sizes read in drawShapeAnim");
static_assert(sizeof(HSD_VtxDescList) == 0x18 && offsetof(HSD_VtxDescList, attr_type) == 4 &&
                  offsetof(HSD_VtxDescList, comp_cnt) == 8 && offsetof(HSD_VtxDescList, comp_type) == 0xC &&
                  offsetof(HSD_VtxDescList, frac) == 0x10 && offsetof(HSD_VtxDescList, stride) == 0x12 &&
                  offsetof(HSD_VtxDescList, vertex) == 0x14,
              "guest layout of a vertex attribute's description read in the original code");
static_assert(offsetof(HSD_Envelope, jobj) == 4 && sizeof(HSD_EnvelopeDesc) == 8 && offsetof(HSD_SList, data) == 4 &&
                  offsetof(HSD_PObjDesc, next) == 4 && offsetof(HSD_PObjDesc, u) == 0x14 &&
                  offsetof(HSD_JObj, object.ref_count_individual) == 6 && sizeof(HSD_MtxMark) == 8 &&
                  sizeof(Vec3) == 0xC,
              "offsets of the influence, description, joint and mark fields read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<HSD_PObjInfo, global_id::hsd_pobj_info> hsdPObj_global{};
constexpr gc::global<HSD_ClassInfo, global_id::hsd_class_info> hsdClass_global{};
constexpr gc::global<gc::array<HSD_MtxMark, 2>, global_id::hsd_pobj_mtx_mark> mtx_mark_global{};
constexpr gc::global<PTR(HSD_VtxDescList), global_id::hsd_pobj_previous_vertex_desc> previous_vertex_desc_global{};
constexpr gc::global<PTR(HSD_VtxDescList), global_id::hsd_pobj_previous_vertex_desc_array>
    previous_vertex_desc_array_global{};
constexpr gc::global<PTR(Vec3), global_id::hsd_pobj_vertex_buffer> vertex_buffer_global{};
constexpr gc::global<PTR(Vec3), global_id::hsd_pobj_normal_buffer> normal_buffer_global{};
constexpr gc::global<BE(u32), global_id::hsd_pobj_vertex_buffer_size> vertex_buffer_size_global{};
constexpr gc::global<BE(u32), global_id::hsd_pobj_normal_buffer_size> normal_buffer_size_global{};
#define vertex_buffer (*vertex_buffer_global)
#define normal_buffer (*normal_buffer_global)
#define vertex_buffer_size (*vertex_buffer_size_global)
#define normal_buffer_size (*normal_buffer_size_global)
#define hsdPObj (*hsdPObj_global)
#define hsdClass (*hsdClass_global)
#define mtx_mark (*mtx_mark_global)
#define previous_vertex_desc (*previous_vertex_desc_global)
#define previous_vertex_desc_array (*previous_vertex_desc_array_global)

// Texts the unit passes to the report, assertion, panic and class functions (GC_TEXT names of pobj.c).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x18, global_id::hsd_pobj_library_name> pobj_library_name{};
constexpr text<0x9, global_id::hsd_pobj_class_name> pobj_class_name{};
constexpr text<0x31, global_id::hsd_pobj_vertex_buffer_size_shape_set_nb> pobj_vertex_buffer_size_shape_set_nb{};
constexpr text<0x31, global_id::hsd_pobj_normal_buffer_size_shape_set_nb> pobj_normal_buffer_size_shape_set_nb{};
constexpr text<0x35, global_id::hsd_pobj_normal_buffer_size_shape_set_nb_2> pobj_normal_buffer_size_shape_set_nb_2{};
constexpr text<0x29, global_id::hsd_pobj_attr_d_is_not_supported_by_sysdolphin>
    pobj_attr_d_is_not_supported_by_sysdolphin{};
constexpr text<0x2f, global_id::hsd_pobj_shape_set_vertex_desc_comp_cnt_gx_pos>
    pobj_shape_set_vertex_desc_comp_cnt_gx_pos{};
constexpr text<0x19, global_id::hsd_pobj_unexpected_vertex_type> pobj_unexpected_vertex_type{};
constexpr text<0xa, global_id::hsd_pobj_env_jobj> pobj_env_jobj{};
constexpr text<0x9, global_id::hsd_pobj_file_object_h> pobj_file_object_h{};
constexpr text<0x26, global_id::hsd_pobj_hsd_obj_o_ref_count_individual_0> pobj_hsd_obj_o_ref_count_individual_0{};
constexpr text<0xd, global_id::hsd_pobj_pobj_u_jobj> pobj_pobj_u_jobj{};
constexpr text<0x7, global_id::hsd_pobj_file_pobj_c> pobj_file_pobj_c{};

// The polygon object class's functions, stored in hsdPObj by PObjInfoInit (their guest addresses).
constexpr gc::guest_function<global_id::pobj_amnesia_function> pobj_amnesia_function{};
constexpr gc::guest_function<global_id::pobj_release_function> pobj_release_function{};
constexpr gc::guest_function<global_id::pobj_disp_function> pobj_disp_function{};
constexpr gc::guest_function<global_id::pobj_setup_mtx_function> pobj_setup_mtx_function{};
constexpr gc::guest_function<global_id::pobj_load_function> pobj_load_function{};
constexpr gc::guest_function<global_id::pobj_update_func_function> pobj_update_func_function{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define POBJ_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                               \
    template <class... A> static result name(A... args) {                                                             \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                         \
    }
POBJ_GUEST(void, OSReport, global_id::os_report)
// Of this unit, but its recompiled original (see write_command_queue below).
POBJ_GUEST(void, interpret_shape_anim_display_list, global_id::pobj_interpret_shape_anim_display_list_function)
POBJ_GUEST(void, GXClearVtxDesc, global_id::gx_clear_vtx_desc)
POBJ_GUEST(void, HSD_AObjReqAnim, global_id::hsd_aobj_req_anim)
POBJ_GUEST(void, HSD_AObjRemove, global_id::hsd_aobj_remove)
POBJ_GUEST(void, HSD_JObjUnrefThis, global_id::hsd_jobj_unref_this)
POBJ_GUEST(PTR(void), HSD_IDGetDataFromTable, global_id::hsd_id_get_data_from_table)
POBJ_GUEST(PTR(HSD_SList), HSD_SListRemove, global_id::hsd_slist_remove)
POBJ_GUEST(void, HSD_Free, global_id::hsd_free)
POBJ_GUEST(void, get_shape_nbt_xyz, global_id::get_shape_nbt_xyz)
POBJ_GUEST(void, get_shape_normal_xyz, global_id::get_shape_normal_xyz)
#undef POBJ_GUEST

// GXBegin takes the number of vertices as a halfword.
constexpr gc::guest_function<global_id::gx_begin> gx_begin{};
static void GXBegin(s32 primitive, s32 vertex_format, u16 vertex_count) {
    gcsrc::call_guest<void>(gx_begin.address(), primitive, vertex_format, vertex_count);
}

// These functions are given sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the
// original passes a word.
constexpr gc::guest_function<global_id::hsd_alloc> hsd_alloc{};
static PTR(void) HSD_Alloc(u32 size) { return gcsrc::call_guest<PTR(void)>(hsd_alloc.address(), size); }
constexpr gc::guest_function<global_id::msl_memcpy> msl_memcpy{};
constexpr gc::guest_function<global_id::hsd_init_class_info> hsd_init_class_info{};
constexpr gc::guest_function<global_id::hsd_free_mem_piece> hsd_free_mem_piece{};
template <class D, class S> static void memcpy(D destination, S source, u32 size) {
    gcsrc::call_guest<void>(msl_memcpy.address(), destination, source, size);
}
template <class L, class C>
static void hsdInitClassInfo(PTR(HSD_ClassInfo) info, PTR(HSD_ClassInfo) parent, const L& library_name,
                             const C& class_name, s32 info_size, s32 object_size) {
    gcsrc::call_guest<void>(hsd_init_class_info.address(), info, parent, library_name, class_name, info_size,
                            object_size);
}
template <class P> static void hsdFreeMemPiece(P piece, s32 size) {
    gcsrc::call_guest<void>(hsd_free_mem_piece.address(), piece, size);
}

// Assertions and panics stop the game [hypothesis for HSD_Panic: it ends in the SDK's OSPanic, which halts].
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
constexpr gc::guest_function<global_id::hsd_panic> hsd_panic{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}
template <class F, class M> [[noreturn]] static void HSD_Panic(const F& file, s32 line, const M& message) {
    gcsrc::call_guest_no_return(hsd_panic.address(), file, line, message);
}

// A value given to the GPU's command queue (interpretShapeAnimDisplayList). The queue is not in guest RAM and the guest
// memory layer has no access to it yet: the store stops the game with the layer's message. So
// interpretShapeAnimDisplayList must stay disabled (its recompiled original runs) until the layer has such a store.
// drawShapeAnim calls it by its guest address (interpret_shape_anim_display_list), which runs the original.
template <class T> static void write_command_queue(T value) {
    gc::store(*gc::ptr_from_guest_address<BE(T)>(0xCC008000u), value);
}
#define GX_WRITE_U8(value) write_command_queue<u8>(value)
#define GX_WRITE_U16(value) write_command_queue<u16>(value)
#define GX_WRITE_F32(value) write_command_queue<f32>(value)

#define POBJ_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define POBJ_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define UNSET(type, name) type name = 0
#define UNROLLED_BY_3_PATH(i, count) \
    if ((i) % 3 == 2)                \
    (void)GC_TAKEN((i) + 1 < (count))

// --- the original's branches of each switch (GC_PATH_SWITCH), in its order (signed compares) ------------------------
// PObjRelease: the kind of the polygon object.
static s32 released_kind_path(s32 kind) {
    if (GC_TAKEN(kind == POBJ_SHAPEANIM))
        return kind;
    if (GC_TAKEN(kind >= POBJ_SHAPEANIM)) {
        GC_TAKEN(kind == POBJ_ENVELOPE);
        return kind;
    }
    GC_TAKEN(kind == POBJ_SKIN);
    return kind;
}

// HSD_PObjResolveRefsAll: the kind of the polygon object.
static s32 resolved_kind_path(s32 kind) {
    if (GC_TAKEN(kind == POBJ_ENVELOPE))
        return kind;
    if (GC_TAKEN(kind >= POBJ_ENVELOPE))
        return kind;
    GC_TAKEN(kind == POBJ_SKIN);
    return kind;
}

// interpretShapeAnimDisplayList and HSD_PObjCountVertices: the format of a colour given directly.
static s32 color_format_path(s32 format) {
    if (GC_TAKEN(format == GX_RGBA4))
        return format;
    if (GC_TAKEN(format >= GX_RGBA4)) {
        if (!GC_TAKEN(format == GX_RGBA8))
            GC_TAKEN(format >= GX_RGBA8);
        return format;
    }
    if (GC_TAKEN(format == GX_RGB8))
        return format;
    if (GC_TAKEN(format >= GX_RGB8))
        return format;
    GC_TAKEN(format >= GX_RGB565);
    return format;
}

// get_shape_vertex_xyz: the integer format of the positions.
static s32 position_format_path(s32 format) {
    if (GC_TAKEN(format == GX_U16))
        return format;
    if (GC_TAKEN(format >= GX_U16)) {
        GC_TAKEN(format >= GX_S16 + 1);
        return format;
    }
    if (GC_TAKEN(format == GX_U8))
        return format;
    GC_TAKEN(format >= GX_U8);
    return format;
}

// HSD_PObjCountVertices: how an attribute is given.
static s32 attribute_type_path(s32 type) {
    if (GC_TAKEN(type == GX_INDEX8))
        return type;
    if (GC_TAKEN(type >= GX_INDEX8)) {
        GC_TAKEN(type >= GX_INDEX16 + 1);
        return type;
    }
    GC_TAKEN(type >= GX_DIRECT);
    return type;
}

// HSD_PObjCountVertices: the format of the components of an attribute given directly, colours aside.
static s32 component_format_path(s32 format) {
    if (GC_TAKEN(format == GX_F32))
        return format;
    if (GC_TAKEN(format >= GX_F32))
        return format;
    if (GC_TAKEN(format >= GX_U16))
        return format;
    GC_TAKEN(format >= GX_U8);
    return format;
}

// HSD_PObjCountVertices: which attribute is given directly.
static s32 direct_attribute_path(s32 attribute) {
    if (GC_TAKEN(attribute == GX_VA_NRM))
        return attribute;
    if (GC_TAKEN(attribute >= GX_VA_NRM)) {
        if (!GC_TAKEN(attribute >= GX_VA_TEX7 + 1))
            GC_TAKEN(attribute >= GX_VA_TEX0);
        return attribute;
    }
    if (GC_TAKEN(attribute == GX_VA_PNMTXIDX))
        return attribute;
    if (!GC_TAKEN(attribute < GX_VA_PNMTXIDX))
        GC_TAKEN(attribute >= GX_VA_POS);
    return attribute;
}

// HSD_PObjCountVertices: the primitive of a drawing command.
static s32 primitive_path(s32 primitive) {
    if (GC_TAKEN(primitive == GX_TRIANGLESTRIP))
        return primitive;
    if (GC_TAKEN(primitive >= GX_TRIANGLESTRIP)) {
        GC_TAKEN(primitive == GX_TRIANGLEFAN);
        return primitive;
    }
    if (GC_TAKEN(primitive == GX_TRIANGLES))
        return primitive;
    if (!GC_TAKEN(primitive >= GX_TRIANGLES))
        GC_TAKEN(primitive == GX_QUADS);
    return primitive;
}

#include "pobj.c"

#undef GX_WRITE_U8
#undef GX_WRITE_U16
#undef GX_WRITE_F32
#undef POBJ_FDIVS
#undef POBJ_FMADDS
#undef UNSET
#undef UNROLLED_BY_3_PATH
#undef tangent_buffer

#undef vertex_buffer
#undef normal_buffer
#undef vertex_buffer_size
#undef normal_buffer_size
#undef hsdPObj
#undef hsdClass
#undef mtx_mark
#undef previous_vertex_desc
#undef previous_vertex_desc_array

} // namespace hsd_pobj

GC_DECOMP_EXPORT(pobj_info_init, hsd_pobj::PObjInfoInit, gc::abi::flag_none);
GC_DECOMP_EXPORT(pobj_release, hsd_pobj::PObjRelease, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_clear_mtx_mark, hsd_pobj::HSD_PObjClearMtxMark, gc::abi::flag_none);
GC_DECOMP_EXPORT(draw_shape_anim, hsd_pobj::drawShapeAnim, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(interpret_shape_anim_display_list, hsd_pobj::interpretShapeAnimDisplayList, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(get_shape_vertex_xyz, hsd_pobj::get_shape_vertex_xyz, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_clear_vtx_desc, hsd_pobj::HSD_ClearVtxDesc, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_pobj_count_vertices, hsd_pobj::HSD_PObjCountVertices, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_resolve_refs_all, hsd_pobj::HSD_PObjResolveRefsAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_remove_all, hsd_pobj::HSD_PObjRemoveAll, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_set_shape_blend, hsd_pobj::PObjUpdateFunc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_req_anim_all_by_flags, hsd_pobj::HSD_PObjReqAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_remove_anim_all_by_flags, hsd_pobj::HSD_PObjRemoveAnimAllByFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_clear_flags, hsd_pobj::HSD_PObjClearFlags, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_pobj_set_flags, hsd_pobj::HSD_PObjSetFlags, gc::abi::flag_path_marked);
