// Clang companion of xobjsound.cpp (the object that plays sounds, the robot's numbers): binds what the unit uses to
// guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjsound {

#include "xobj_guest.h"
#include "xobjsound.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObj, attr_info) == 0x240, "guest layout of XObj");
static_assert(offsetof(XObjSound, anim_sfx_lines) == 0x980 && offsetof(XObjSound, word_990) == 0x990 &&
                  offsetof(XObjSound, word_994) == 0x994,
              "guest layout of XObjSound");
static_assert(offsetof(RobotStats, rank) == 0x8 && offsetof(RobotStats, energy) == 0xC &&
                  offsetof(RobotStats, full_energy) == 0x10 && offsetof(RobotStats, words) == 0x14 &&
                  offsetof(RobotStats, items) == 0x3C,
              "guest layout of RobotStats");
static_assert(sizeof(ItemList) == 0x404 && sizeof(AnimSfxLine) == 0x18, "guest layout of the tables");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<gc::array<AnimSfxLine, 3>, global_id::xobjsound_sound_table_1d2> sound_table_1d2_global{};
#define sound_table_1d2 (*sound_table_1d2_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

// The branches of XObjSound_Reset's switch, in the original's order.
static s32 sound_model_path(s32 model) {
    gc::path::taken(model == 0x1D2);
    return model;
}

#include "xobjsound.cpp"

#undef sound_table_1d2

} // namespace game_xobjsound

GC_DECOMP_EXPORT(robot_stats_reset, game_xobjsound::RobotStats_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_sound_reset, game_xobjsound::XObjSound_Reset, gc::abi::flag_path_marked);
