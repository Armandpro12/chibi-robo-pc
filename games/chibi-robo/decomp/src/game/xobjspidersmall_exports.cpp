// Clang companion of xobjspidersmall.cpp (the small spider): binds what the unit uses to guest memory and guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_xobjspidersmall {

#include "xobj_guest.h"
#include "xobjspidersmall.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(sizeof(CStatus) == 8 && offsetof(CStatus, gc_vtable) == 4, "guest layout of CStatus");
static_assert(offsetof(XObjSpiderSmall, status) == 0x9B4 && offsetof(XObjSpiderSmall, vec_9cc) == 0x9CC &&
                  offsetof(XObjSpiderSmall, word_9e8) == 0x9E8 && offsetof(XObjSpiderSmall, vec_a1c) == 0xA1C &&
                  offsetof(XObjSpiderSmall, vecs) == 0xA4C && offsetof(XObjSpiderSmall, vec_a9c) == 0xA9C &&
                  offsetof(XObjSpiderSmall, word_ac4) == 0xAC4 && offsetof(XObj, rank_in_kind) == 0x258,
              "guest layout of XObjSpiderSmall");
static_assert(sizeof(SpiderSmallConstants) == 0x9C && offsetof(SpiderSmallConstants, vec_a1c) == 0x90 &&
                  sizeof(SpiderSmallEntry) == 8 && offsetof(CGame, word_e5d28) == 0xE5D28,
              "guest layout of the unit's data");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)
constexpr gc::global<SpiderSmallConstants, global_id::xobjspidersmall_spider_small_constants>
    spider_small_constants_global{};
#define spider_small_constants (*spider_small_constants_global)
constexpr gc::global<gc::array<gc::array<SpiderSmallEntry, SPIDER_SMALL_GROUP_SIZE>, SPIDER_SMALL_GROUP_COUNT>,
                     global_id::xobjspidersmall_spider_small_entries>
    spider_small_entries_global{};
#define spider_small_entries (*spider_small_entries_global)
constexpr gc::global<gc::array<BE(u8), 4>, global_id::xobjspidersmall_spider_small_records_owner>
    spider_small_records_owner_global{};
#define spider_small_records_owner (*spider_small_records_owner_global)
constexpr gc::global<gc::array<BE(s32), 2>, global_id::xobjspidersmall_spider_small_words>
    spider_small_words_global{};
#define spider_small_words (*spider_small_words_global)
constexpr gc::global<BE(u8), global_id::xobjspidersmall_spider_small_flag> spider_small_flag_global{};
#define spider_small_flag (*spider_small_flag_global)
constexpr gc::global<BE(s32), global_id::xobjspidersmall_spider_small_word> spider_small_word_global{};
#define spider_small_word (*spider_small_word_global)

// Function of another unit (guest code).
XOBJ_GUEST(void, XObjSpider_ClearSharedRecords, global_id::x_obj_spider_clear_shared_records)

// The two halves of a 64-bit set of flags, to write one without the other (SET_LOW_FLAGS of the source).
struct FlagHalves {
    BE(u32) high;
    BE(u32) low;
};
static_assert(sizeof(FlagHalves) == sizeof(BE(u64)), "halves of a 64-bit set");
#define SET_LOW_FLAGS(flags, mask) (reinterpret_cast<FlagHalves&>(flags).low |= (mask))

#include "xobjspidersmall.cpp"

#undef MainGame
#undef spider_small_constants
#undef spider_small_entries
#undef spider_small_records_owner
#undef spider_small_words
#undef spider_small_flag
#undef spider_small_word

} // namespace game_xobjspidersmall

GC_DECOMP_EXPORT(x_obj_spider_small_reset_fields,
                 game_xobjspidersmall::XObjSpiderSmall_ResetFields, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(x_obj_spider_small_reset_state,
                 game_xobjspidersmall::XObjSpiderSmall_ResetState, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(ct_7_c_status_fv,
                 gcsrc::constructor_entry<&game_xobjspidersmall::CStatus::gc_construct_CStatus>::call,
                 gc::abi::flag_none);
