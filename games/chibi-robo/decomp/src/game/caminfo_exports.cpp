// Clang companion of caminfo.cpp (the places of the cameras): binds the functions the unit calls to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_caminfo {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "caminfo.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(sizeof(CamInfoRecord) == 0x20 && offsetof(CamInfoRecord, position_x) == 0x10 &&
                  sizeof(CamPoint) == 0x38 && offsetof(CamPoint, distance) == 0x30 && sizeof(CamGroup) == 0x1C &&
                  offsetof(CamGroup, centre) == 0xC && offsetof(CamInfoSet, current_area) == 4 &&
                  offsetof(CamInfoSet, distance) == 0x10 && offsetof(CamInfoSet, areas) == 0x1C &&
                  offsetof(CamInfoSet, followed_area_count) == 0x28 && offsetof(CamInfoSet, records) == 0x2C &&
                  offsetof(CamInfoSet, group_count) == 0x2030 &&
                  offsetof(CamInfoSet, groups) == 0x2034,
              "guest layout of the cameras' places");
static_assert(sizeof(CamAreaRecord) == 0x34 && offsetof(CamAreaRecord, corners) == 4 &&
                  offsetof(CamAreaRecord, top) == 0x24 && offsetof(CamAreaRecord, kind) == 0x2C &&
                  offsetof(CamAreaRecord, flags) == 0x2E && offsetof(CGame, object_bc) == 0x96BC &&
                  offsetof(CXObj, group1_object_vec) == 0xC8,
              "guest layout of the areas");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CAMINFO_GUEST(result, name, id)                                                                                \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CAMINFO_GUEST(f64, atan2, global_id::msl_atan2)
CAMINFO_GUEST(PTR(CamAreaRecord), Stage_GetWord1A0, global_id::stage_get_word1_a0)
#undef CAMINFO_GUEST

// Zero-initialised data of the unit (the game's, in its memory).
constexpr gc::global<Vec, global_id::caminfo_vec_zero_cam_target> vec_zero_cam_target_global{};
struct ZeroVectors {
    Vec position;
    Vec corners[4];
};
constexpr gc::global<ZeroVectors, global_id::caminfo_vec_zero_cam_position> zero_vectors_global{};
#define vec_zero_cam_target (*vec_zero_cam_target_global)
#define vec_zero_cam_position (zero_vectors_global->position)
#define vec_zero_corner_a (zero_vectors_global->corners[0])
#define vec_zero_corner_b (zero_vectors_global->corners[1])
#define vec_zero_corner_c (zero_vectors_global->corners[2])
#define vec_zero_corner_d (zero_vectors_global->corners[3])
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// The four corners are passed by value.
constexpr gc::guest_function<global_id::quad_contains_xz> Quad_ContainsXZ_function{};
static s32 Quad_ContainsXZ(PTR(const Vec) point, const Vec& a, const Vec& b, const Vec& c, const Vec& d) {
    return gcsrc::call_guest<s32>(Quad_ContainsXZ_function.address(), point, a, b, c, d);
}

// The original's branch of the destructor of the object it copied.
#define COPIED_OBJECT_DESTROYED() ((void)GC_FALLS_THROUGH(true))
#define READ_DISTANCE(info_record) FromHundredths((info_record)->distance)

// The three functions of CVec that return one, through a hidden pointer; the second vector is passed by value.
template <auto Id, class B> static CVec call_vec_function(const CVec& vec, const B& other) {
    constexpr gc::guest_function<Id> function{};
    GC_GUEST_LOCAL(CVec, result);
    gcsrc::call_guest<void>(function.address(), GC_ADDRESS_OF(result), &vec, other);
    return result;
}
static CVec CVec_Add(const CVec& vec, const Vec& other) {
    return call_vec_function<global_id::c_vec_add>(vec, other);
}
static CVec CVec_Subtract(const CVec& vec, const Vec& other) {
    return call_vec_function<global_id::c_vec_subtract>(vec, other);
}
static CVec CVec_Divide(const CVec& vec, f32 divisor) {
    return call_vec_function<global_id::c_vec_divide>(vec, divisor);
}

// The original's branches of CamInfoSet_Build's switch (GC_PATH_SWITCH), in its order (signed compares).
static s32 point_count_path(s32 count) {
    if (GC_TAKEN(count == 2))
        return count;
    if (GC_TAKEN(count >= 2)) {
        if (!GC_TAKEN(count == 4))
            GC_TAKEN(count >= 4);
        return count;
    }
    if (!GC_TAKEN(count == 0))
        GC_TAKEN(count >= 0);
    return count;
}

// The same for the switch of CamAreaInfo::GetKind.
static s32 area_kind_path(s32 kind) {
    if (GC_TAKEN(kind == 1))
        return kind;
    if (GC_TAKEN(kind >= 1)) {
        GC_TAKEN(kind == 7);
        return kind;
    }
    GC_TAKEN(kind == -1);
    return kind;
}

#include "caminfo.cpp"

#undef COPIED_OBJECT_DESTROYED
#undef MainGame
#undef READ_DISTANCE
#undef vec_zero_corner_a
#undef vec_zero_corner_b
#undef vec_zero_corner_c
#undef vec_zero_corner_d
#undef vec_zero_cam_target
#undef vec_zero_cam_position

} // namespace game_caminfo

using gcsrc::constructor_entry;

GC_DECOMP_EXPORT(cam_info_set_build, game_caminfo::CamInfoSet_Build, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_8_cam_point_fv,
                 constructor_entry<&game_caminfo::CamPoint::gc_construct_CamPoint>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_cam_group_fv,
                 constructor_entry<&game_caminfo::CamGroup::gc_construct_CamGroup>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(cam_info_set_update_area, game_caminfo::CamInfoSet_UpdateArea, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cam_info_set_find_areas, game_caminfo::CamInfoSet_FindAreas, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cam_info_set_find_flagged_area, game_caminfo::CamInfoSet_FindFlaggedArea, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(cam_info_set_update_distance, game_caminfo::CamInfoSet_UpdateDistance, gc::abi::flag_path_marked);
