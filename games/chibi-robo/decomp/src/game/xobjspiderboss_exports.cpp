// Clang companion of xobjspiderboss.cpp (the queen of the spiders): binds what the unit uses to guest memory and guest
// code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjspiderboss {

#include "xobj_guest.h"
#include "xobjspiderboss.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObjSpiderBoss, anim_sfx_lines) == 0xA98, "guest layout of XObjSpiderBoss");
static_assert(offsetof(SpiderBossTable, values) == 0x168 && offsetof(SpiderBossTable, methods) == 0x1A4,
              "guest layout of SpiderBossTable");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<SpiderBossTable, global_id::xobjspiderboss_spider_boss_table> spider_boss_table_global{};
#define spider_boss_table (*spider_boss_table_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

#include "xobjspiderboss.cpp"

#undef spider_boss_table

} // namespace game_xobjspiderboss

GC_DECOMP_EXPORT(x_obj_spider_boss_reset, game_xobjspiderboss::XObjSpiderBoss_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_xobjspiderboss_cpp, game_xobjspiderboss::__sinit_xobjspiderboss_cpp, gc::abi::flag_none);
