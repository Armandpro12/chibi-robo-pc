// Clang companion of xobjeffect.cpp (wires, the robot's numbers, the list of its items): binds what the unit uses to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_xobjeffect {

#include "xobj_guest.h"
#include "xobjeffect.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(Wire, points) == 0x4 && offsetof(Wire, ends) == 0xC && offsetof(Wire, end_sources) == 0x30 &&
                  offsetof(Wire, dst_alpha) == 0x64 && offsetof(Wire, flags) == 0x68 &&
                  offsetof(Wire, word_88) == 0x88 && offsetof(Wire, records) == 0x8C &&
                  offsetof(Wire, word_384) == 0x384 && offsetof(Wire, word_390) == 0x390,
              "guest layout of Wire");
static_assert(sizeof(WirePoint) == 0x30 && sizeof(WireRecord) == 0x4C, "guest layout of the parts of a wire");
static_assert(offsetof(WirePoint, previous_position) == 0x10 && offsetof(WirePoint, velocity) == 0x20,
              "guest layout of WirePoint");
static_assert(offsetof(RobotStats, rank) == 0x8, "guest layout of RobotStats");
static_assert(offsetof(ItemList, removes_empty) == 0x400, "guest layout of ItemList");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Functions of other units and libraries (guest code).
XOBJ_GUEST(f64, cos, global_id::msl_cos)
XOBJ_GUEST(f64, sin, global_id::msl_sin)
XOBJ_GUEST(void, PSVECAdd, global_id::ps_vec_add)

// A vector made of its components; the original stores the vtable pointers of the objects it makes on its stack only.
#define VECTOR(x, y, z) make_vector(x, y, z)
static Vec make_vector(f32 x, f32 y, f32 z) {
    Vec vec;
    vec.Set(x, y, z);
    return vec;
}

// The original compiler turns the division into a multiplication by the inverse.
#define EIGHTH(x) GC_FMULS(x, 0.125f)

// Adds a copy of a vector, which PSVECAdd receives by its address.
#define ADD_VECTOR(vec, other) add_vector(vec, other)
static void add_vector(gc::ptr<CVec> vec, const Vec& other) {
    GC_GUEST_LOCAL(Vec, copy);
    copy = other;
    PSVECAdd(vec, GC_ADDRESS_OF(copy), vec);
}

// The branches of the loop that moves `count` items (at least one), unrolled by 8 in the original: the turns of eight,
// then the turns left.
#define SHIFTED_ITEMS_PATH(count) shifted_items_path(count)
static void shifted_items_path(s32 count) {
    GC_FALLS_THROUGH(count > 0);
    s32 rest = count;
    if (GC_FALLS_THROUGH(count / 8 != 0)) {
        for (s32 turn = count / 8; GC_TAKEN(turn - 1 != 0); turn--) {
        }
        rest = count % 8;
        if (!GC_FALLS_THROUGH(rest != 0))
            return;
    }
    for (; GC_TAKEN(rest - 1 != 0); rest--) {
    }
}
// The bdnz at the end of the turn `i` of ItemList_Find's loop, unrolled by 8.
#define UNROLLED_TURN_PATH(i) ((void)((i) % 8 == 7 && GC_TAKEN((i) + 1 < ITEM_LIST_COUNT)))

#include "xobjeffect.cpp"

#undef VECTOR
#undef EIGHTH
#undef ADD_VECTOR
#undef SHIFTED_ITEMS_PATH
#undef UNROLLED_TURN_PATH

} // namespace game_xobjeffect

GC_DECOMP_EXPORT(wire_set_dst_alpha, game_xobjeffect::Wire_SetDstAlpha, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wire_set_end, game_xobjeffect::Wire_SetEnd, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(wire_place_in_circle, game_xobjeffect::Wire_PlaceInCircle, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_9_wire_point_fv,
                 gcsrc::constructor_entry<&game_xobjeffect::WirePoint::gc_construct_WirePoint>::call,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(item_list_remove_empty, game_xobjeffect::ItemList_RemoveEmpty, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(item_list_find, game_xobjeffect::ItemList_Find, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(robot_stats_add_rank, game_xobjeffect::RobotStats_AddRank, gc::abi::flag_path_marked);
