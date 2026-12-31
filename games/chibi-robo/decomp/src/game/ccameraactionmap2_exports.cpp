// Clang companion of ccameraactionmap2.cpp (the camera of a room): binds the unit's data and the functions it calls
// to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_ccameraactionmap2 {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "ccameraactionmap2.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionMap, word_40) == 0x40 && offsetof(CCameraActionMap, vec_48) == 0x48 &&
                  offsetof(CCameraActionMap, vec_70) == 0x70 && offsetof(CCameraActionMap, distance) == 0x84 &&
                  offsetof(CCameraActionMap, vec_d8) == 0xD8 && offsetof(CCameraActionMap, points) == 0x570 &&
                  offsetof(CCameraActionMap, point_count) == 0x970 && offsetof(CCameraActionMap, wall) == 0x97C &&
                  offsetof(CCameraActionMap, wall_ends) == 0x984 && offsetof(CCameraActionMap, wall_way) == 0x99C &&
                  offsetof(CCameraActionMap, followed_object) == 0x44 && offsetof(CCameraActionMap, hits) == 0x9A0 &&
                  offsetof(CCameraActionMap, hit_count) == 0xDA0 && offsetof(CCameraActionMap, area) == 0xDA8 &&
                  offsetof(CCameraActionMap, word_f28) == 0xF28 && offsetof(CCameraActionMap, vec_f68) == 0xF68 &&
                  offsetof(CCameraActionMap, vec_fb8) == 0xFB8 && sizeof(MapPoint) == 0x20,
              "guest layout of CCameraActionMap");
static_assert(sizeof(CamAreaRecord) == 0x34 && offsetof(CamAreaRecord, corners) == 4 &&
                  offsetof(CamAreaRecord, top) == 0x24 && offsetof(CamAreaRecord, kind) == 0x2C &&
                  offsetof(CamAreaRecord, flags) == 0x2E && offsetof(CamInfoSet, areas) == 0x1C &&
                  offsetof(CamInfoSet, followed_areas) == 0x24 && offsetof(CamInfoSet, followed_area_count) == 0x28,
              "guest layout of the camera's areas");
static_assert(sizeof(WallHit) == 0x20 && offsetof(WallHit, box) == 0xC && offsetof(WallHit, normal) == 0x14 &&
                  offsetof(WallBox, corners) == 4 && sizeof(WallBox) == 0x34 &&
                  offsetof(GameWork, wall_boxes) == 0x1C &&
                  offsetof(CXObj, group1_object_vec) == 0xC8 && offsetof(CGame, object_bc_stride) == 0x96CC,
              "guest layout of the walls and of the game's objects");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
// The unit's global vectors, each one after its record in the list of the objects to destroy.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
struct RegisteredVec {
    DestructorLink link;
    CVec vector;
};
struct Map2Vectors {
    BE(u8) fields_not_used_here[0x140];
    RegisteredVec vector_a, vector_b;
    BE(u8) fields_not_used_here_b[0x18];
    RegisteredVec vector_c, vector_d, vector_e;
    BE(u8) fields_not_used_here_c[0xC];
    RegisteredVec vector_f, vector_g;
};
static_assert(sizeof(RegisteredVec) == 0x1C && sizeof(Map2Vectors) == 0x228, "guest layout of the unit's vectors");
constexpr gc::global<Map2Vectors, global_id::ccameraactionmap2_map2_vectors> map2_vectors_global{};
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<GameWork, global_id::game_game_work> game_work_global{};
#define map2_vectors (*map2_vectors_global)
#define MainGame (*MainGame_global)
#define game_work (*game_work_global)
constexpr gc::global<Vec, global_id::ccameraactionmap2_map2_up_vector> map2_down_vector_global{};
#define DOWN_VECTOR(name) Vec name = *map2_down_vector_global

// The C library's __float_nan, read by the original, and the bits of a float.
#define C_LIBRARY_NAN ::std::bit_cast<f32>(u32{0x7FFFFFFF})
#define FLOAT_WORD(x) ::std::bit_cast<s32>(x)

// CVec's destructor: only its address.
constexpr gc::guest_function<global_id::dt_4_c_vec_fv_function> destroy_vector{};

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CCAMERAACTIONMAP2_GUEST(result, name, id)                                                                      \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CCAMERAACTIONMAP2_GUEST(void, register_global_object, global_id::register_global_object)
CCAMERAACTIONMAP2_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
CCAMERAACTIONMAP2_GUEST(void, PSVECNormalize, global_id::ps_vec_normalize)
CCAMERAACTIONMAP2_GUEST(void, PSVECCrossProduct, global_id::ps_vec_cross_product_2)
CCAMERAACTIONMAP2_GUEST(f32, PSVECDistance, global_id::ps_vec_distance)
CCAMERAACTIONMAP2_GUEST(f64, atan2, global_id::msl_atan2)
CCAMERAACTIONMAP2_GUEST(s32, CamInfoSet_FindFlaggedArea, global_id::cam_info_set_find_flagged_area)
CCAMERAACTIONMAP2_GUEST(s32, Lines_IntersectXZ, global_id::lines_intersect_xz)
#undef CCAMERAACTIONMAP2_GUEST

// The source passes sizeof (a 64-bit size_t here, which the gateway would pass as a register pair); the original passes
// a word.
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// The branches of the switch on the exponent of a float (all ones, zero, or another one; no sign).
static s32 exponent_path(s32 exponent) {
    if (!GC_TAKEN(exponent == 0x7F800000) && !GC_TAKEN(exponent >= 0x7F800000))
        GC_TAKEN(exponent == 0);
    return exponent;
}

// Defined after its first call.
s32 FindBoxHits(PTR(CCameraActionMap) action, PTR(const Vec) from, PTR(const Vec) to, PTR(WallHit) hits, s32 followed);

#include "ccameraactionmap2.cpp"

#undef map2_vectors
#undef MainGame
#undef game_work
#undef DOWN_VECTOR
#undef C_LIBRARY_NAN
#undef FLOAT_WORD

} // namespace game_ccameraactionmap2

GC_DECOMP_EXPORT(c_camera_action_map_return_eleven19,
                 game_ccameraactionmap2::CCameraActionMap_ReturnEleven19, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_map_get_word40,
                 game_ccameraactionmap2::CCameraActionMap_GetWord40, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_map_get_constant20,
                 game_ccameraactionmap2::CCameraActionMap_GetConstant20, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_map_set_angles_from_target,
                 game_ccameraactionmap2::CCameraActionMap_SetAnglesFromTarget, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_map_find_area,
                 game_ccameraactionmap2::CCameraActionMap_FindArea, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(find_box_hits, game_ccameraactionmap2::FindBoxHits, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_map_reset_view,
                 game_ccameraactionmap2::CCameraActionMap_ResetView, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_map_choose_wall_ends,
                 game_ccameraactionmap2::CCameraActionMap_ChooseWallEnds, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_map_find_nearest_point,
                 game_ccameraactionmap2::CCameraActionMap_FindNearestPoint, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_map_get_nearest_point,
                 game_ccameraactionmap2::CCameraActionMap_GetNearestPoint, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_map_set_vec48, game_ccameraactionmap2::CCameraActionMap_SetVec48, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_camera_action_map_set_vec_d8, game_ccameraactionmap2::CCameraActionMap_SetVecD8, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_game_get_entry_bc, game_ccameraactionmap2::CGame_GetEntryBC, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_ccameraactionmap2_cpp, game_ccameraactionmap2::construct_vectors, gc::abi::flag_none);
