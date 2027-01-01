// Clang companion of ccameraactionscroll2.cpp (a camera action that slides): binds what the unit
// uses to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_ccameraactionscroll2 {

#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x19>, global_id::xobjleticker_vt_22_c_interface_camera_action>
    CInterfaceCameraAction_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_17_c_camera_action_ladr>
    CCameraActionLadr_vtable{};
constexpr gc::global<gc::array<BE(u32), 0x1A>, global_id::xobjleticker_vt_21_c_camera_action_leticker>
    CCameraActionLeticker_vtable{};
#include "ccameraactionscroll2.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CCameraActionScroll2, record) == 0x8C && sizeof(Scroll2Record) == 0x20,
              "guest layout of CCameraActionScroll2");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<gc::array<BE(s32), SCROLL2_TABLE_COUNT>, global_id::ccameraactionscroll2_scroll2_table_a>
    scroll2_table_a_global{};
#define scroll2_table_a (*scroll2_table_a_global)
constexpr gc::global<gc::array<BE(s32), SCROLL2_TABLE_COUNT>, global_id::ccameraactionscroll2_scroll2_table_b>
    scroll2_table_b_global{};
#define scroll2_table_b (*scroll2_table_b_global)
constexpr gc::global<PTR(Scroll2Record), global_id::ccameraactionscroll2_scroll2_record> scroll2_record_global{};
#define scroll2_record (*scroll2_record_global)

// Functions of other units and libraries (guest code).
XOBJ_GUEST(void, memmove, global_id::memmove)

#include "ccameraactionscroll2.cpp"

#undef scroll2_table_a
#undef scroll2_table_b
#undef scroll2_record

} // namespace game_ccameraactionscroll2

GC_DECOMP_EXPORT(c_camera_action_scroll2_set_record,
                 game_ccameraactionscroll2::CCameraActionScroll2_SetRecord, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_camera_action_scroll2_clear_tables,
                 game_ccameraactionscroll2::CCameraActionScroll2_ClearTables, gc::abi::flag_path_marked);
