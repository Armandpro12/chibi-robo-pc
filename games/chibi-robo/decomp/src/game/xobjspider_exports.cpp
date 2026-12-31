// Clang companion of xobjspider.cpp (the spider): binds what the unit uses to guest memory and guest code, compiles the
// unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled
// by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjspider {

// XObjSpider_ResetState is not built here yet: the European address of XObjSpider_ResetFields, which it
// calls, is not proven. To build once it is (tools/decomp_callees.py).
#define SPIDER_RESETS_STATE 0

#include "xobj_guest.h"
#include "xobjspider.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(XObj, status) == 0x228 && offsetof(XObj, coord_info) == 0x238 &&
                  offsetof(XObj, attr_info) == 0x240 && offsetof(XObj, rank_in_kind) == 0x258,
              "guest layout of XObj");
static_assert(offsetof(XObjSpiderSmall, byte_9e8) == 0x9E8, "guest layout of XObjSpiderSmall");
static_assert(offsetof(XObjSpider, anim_sfx_lines) == (VERSION == 1 ? 0xBAC : 0xBA8),
              "guest layout of XObjSpider");
static_assert(sizeof(SpiderRecord) == 0x24 && offsetof(SpiderRecord, word_14) == 0x14 &&
                  offsetof(SpiderTable, values) == 0x48 && sizeof(SpiderTable) == 0x138,
              "guest layout of the unit's tables");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
constexpr gc::global<SpiderTable, global_id::xobjspider_spider_table> spider_table_global{};
#define spider_table (*spider_table_global)
constexpr gc::global<gc::array<SpiderRecord, SPIDER_RECORD_COUNT>, global_id::xobjspider_spider_records>
    spider_records_global{};
#define spider_records (*spider_records_global)
constexpr gc::global<BE(s32), global_id::xobjspider_spider_record_count> spider_record_count_global{};
#define spider_record_count (*spider_record_count_global)
constexpr gc::global<gc::array<PTR(XObj), 16>, global_id::xobjspider_spider_objects> spider_objects_global{};
#define spider_objects (*spider_objects_global)
constexpr gc::global<gc::array<BE(s32), 16>, global_id::xobjspider_spider_object_numbers>
    spider_object_numbers_global{};
#define spider_object_numbers (*spider_object_numbers_global)
constexpr gc::global<BE(u8), global_id::xobjspider_spider_flag> spider_flag_global{};
#define spider_flag (*spider_flag_global)
constexpr gc::global<BE(s32), global_id::xobjspider_spider_word> spider_word_global{};
#define spider_word (*spider_word_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, XObj_Reset, global_id::x_obj_reset)

// The loop over the records: the original unrolls ten turns without a branch, then loops for the last one.
#define CLEARED_RECORDS_PATH() cleared_records_path()
static void cleared_records_path() {
    GC_FALLS_THROUGH(10 < SPIDER_RECORD_COUNT);
    GC_TAKEN(false); // one turn: its bdnz is not taken
}
// The bdnz at the end of the turn `i` of a loop up to `count`, unrolled by 4.
#define UNROLLED_TURN_PATH(i, count) ((void)((i) % 4 == 3 && GC_TAKEN((i) + 1 < (count))))

#include "xobjspider.cpp"

#undef MainGame
#undef spider_table
#undef spider_records
#undef spider_record_count
#undef spider_objects
#undef spider_object_numbers
#undef spider_flag
#undef spider_word
#undef CLEARED_RECORDS_PATH
#undef UNROLLED_TURN_PATH

} // namespace game_xobjspider

GC_DECOMP_EXPORT(x_obj_spider_clear_shared_records,
                 game_xobjspider::XObjSpider_ClearSharedRecords, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_spider_reset, game_xobjspider::XObjSpider_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sinit_xobjspider_cpp, game_xobjspider::__sinit_xobjspider_cpp, gc::abi::flag_none);
