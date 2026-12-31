// Clang companion of msg2.cpp (the saves on the memory card): binds the unit's data to guest memory,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_msg2 {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MSG2_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MSG2_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MSG2_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MSG2_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MSG2_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
MSG2_VTABLE(CThread_vtable, global_id::xobjs_vt_7_c_thread, 0x4)
#undef MSG2_VTABLE

#include "msg2.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CThread, cleared_word) == 0x318 && offsetof(CThread, gc_vtable) == 0x320 &&
                  sizeof(CThread) == 0x328,
              "guest layout of CThread");
static_assert(sizeof(CARDStat) == 0x6C && offsetof(CARDStat, length) == 0x20 &&
                  offsetof(CARDStat, bannerFormat) == 0x2E && offsetof(CARDStat, iconAddr) == 0x30 &&
                  offsetof(CARDStat, iconFormat) == 0x34 && offsetof(CARDStat, iconSpeed) == 0x36 &&
                  offsetof(CARDStat, commentAddr) == 0x38 && offsetof(CARDStat, offsetBanner) == 0x3C &&
                  offsetof(CARDStat, offsetIcon) == 0x44 && offsetof(CARDStat, offsetData) == 0x68,
              "guest layout of CARDStat");
static_assert(sizeof(SaveHeader) == 0x58 && offsetof(SaveHeader, version) == 4 && offsetof(SaveHeader, stage) == 8 &&
                  offsetof(SaveHeader, first_word) == 0x18 && offsetof(SaveHeader, second_word) == 0x1C &&
                  offsetof(SaveHeader, rank) == 0x20 && offsetof(SaveHeader, energy) == 0x24 &&
                  offsetof(SaveHeader, full_energy) == 0x28 && offsetof(SaveHeader, words) == 0x2C,
              "guest layout of SaveHeader");
static_assert(sizeof(SaveCopy) == 0x6000 && offsetof(SaveCopy, checksum) == 0x2040 &&
                  offsetof(SaveCopy, data) == 0x2200,
              "guest layout of SaveCopy");
static_assert(sizeof(SaveSlot) == 0xCC && offsetof(SaveSlot, status) == 8 && offsetof(SaveSlot, header) == 0x74,
              "guest layout of SaveSlot");
static_assert(offsetof(SaveManager, card) == 0x20 && offsetof(SaveManager, status) == 0xA068 &&
                  offsetof(SaveManager, copies) == 0xA200 && offsetof(SaveManager, slots) == 0x16200 &&
                  offsetof(SaveManager, cleared_word) == 0x169F8 &&
                  offsetof(SaveManager, thread_is_running) == 0x16A08 &&
                  offsetof(SaveManager, cleared_word_b) == 0x16A0C &&
                  offsetof(SaveManager, reports_results) == 0x16A1C,
              "guest layout of SaveManager");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
// What __register_global_object keeps for each object: the next one in the list, its destructor, its address.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
constexpr gc::global<CThread, global_id::msg2_card_thread> card_thread_global{};
#define card_thread (*card_thread_global)
constexpr gc::global<DestructorLink, global_id::msg2_card_thread_link> card_thread_link_global{};
#define card_thread_link (*card_thread_link_global)

// The destructor of the class (another unit's, not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_7_c_thread_fv_function> destroy_thread{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define MSG2_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
MSG2_GUEST(s32, Globals_CountNamedEntries, global_id::globals_count_named_entries)
MSG2_GUEST(s32, OSIsThreadTerminated, global_id::os_is_thread_terminated)
MSG2_GUEST(s32, CARDSetFastMode, global_id::card_set_fast_mode)
MSG2_GUEST(PTR(const char), CMemCard_GetResultName, global_id::c_mem_card_get_result_name)
MSG2_GUEST(s32, CMemCard_GetStatus, global_id::c_mem_card_get_status)
MSG2_GUEST(s32, CMemCard_Read, global_id::c_mem_card_read)
MSG2_GUEST(s32, CMemCard_CloseOnce, global_id::c_mem_card_close_once)
MSG2_GUEST(s32, CMemCard_Open, global_id::c_mem_card_open)
MSG2_GUEST(s32, CMemCard_Create, global_id::c_mem_card_create)
MSG2_GUEST(s32, CMemCard_UnmountOnce, global_id::c_mem_card_unmount_once)
MSG2_GUEST(s32, CMemCard_ProbeOnce, global_id::c_mem_card_probe_once)
MSG2_GUEST(void, CMemCard_Init, global_id::c_mem_card_init)
#undef MSG2_GUEST
constexpr gc::guest_function<global_id::msl_memset> msl_memset{};
template <class D> static void memset(D destination, s32 value, u32 size) {
    gcsrc::call_guest<void>(msl_memset.address(), destination, value, size);
}

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void unrolled_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define UNROLLED_LOOP_PATH(turns) unrolled_loop_path(turns)

// The branch of the switch on the error of a file's creation.
static s32 create_error_path(s32 result) {
    (void)GC_TAKEN(result == CARD_RESULT_EXIST);
    return result;
}

#include "msg2.cpp"

#undef card_thread
#undef card_thread_link
#undef UNROLLED_LOOP_PATH

} // namespace game_msg2

GC_DECOMP_EXPORT(save_slot_is_valid, game_msg2::SaveSlot_IsValid, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(save_manager_read_save_to, game_msg2::SaveManager_ReadSaveTo, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(save_manager_read_save, game_msg2::SaveManager_ReadSave, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(save_manager_open_save, game_msg2::SaveManager_OpenSave, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(save_manager_probe_card, game_msg2::SaveManager_ProbeCard, gc::abi::flag_none);
GC_DECOMP_EXPORT(save_manager_get_saved_stage, game_msg2::SaveManager_GetSavedStage, gc::abi::flag_none);
GC_DECOMP_EXPORT(save_manager_poll_thread, game_msg2::SaveManager_PollThread, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(card_thread_return_one, game_msg2::CardThread_ReturnOne, gc::abi::flag_none);
GC_DECOMP_EXPORT(save_manager_init, game_msg2::SaveManager_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_msg2_cpp, game_msg2::construct_card_thread, gc::abi::flag_none);
