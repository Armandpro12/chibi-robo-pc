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
                  offsetof(CamGroup, centre) == 0xC && offsetof(CamInfoSet, records) == 0x2C &&
                  offsetof(CamInfoSet, group_count) == 0x2030 &&
                  offsetof(CamInfoSet, groups) == 0x2034,
              "guest layout of the cameras' places");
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
#undef CAMINFO_GUEST

// Zero-initialised data of the unit (the game's, in its memory).
constexpr gc::global<Vec, global_id::caminfo_vec_zero_cam_target> vec_zero_cam_target_global{};
constexpr gc::global<Vec, global_id::caminfo_vec_zero_cam_position> vec_zero_cam_position_global{};
#define vec_zero_cam_target (*vec_zero_cam_target_global)
#define vec_zero_cam_position (*vec_zero_cam_position_global)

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

#include "caminfo.cpp"

#undef vec_zero_cam_target
#undef vec_zero_cam_position

} // namespace game_caminfo

using gcsrc::constructor_entry;

GC_DECOMP_EXPORT(cam_info_set_build, game_caminfo::CamInfoSet_Build, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_8_cam_point_fv,
                 constructor_entry<&game_caminfo::CamPoint::gc_construct_CamPoint>::call, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_8_cam_group_fv,
                 constructor_entry<&game_caminfo::CamGroup::gc_construct_CamGroup>::call, gc::abi::flag_none);
