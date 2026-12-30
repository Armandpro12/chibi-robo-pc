// Clang companion of cmemcard.cpp (the memory card): binds the texts and the functions the unit uses to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_cmemcard {

#include "cmemcard.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(sizeof(CARDFileInfo) == 0x14 && offsetof(CMemCard, file) == 4 && offsetof(CMemCard, result) == 0x18 &&
                  offsetof(CMemCard, work_area) == 0x20,
              "guest layout of CMemCard");
static_assert(offsetof(StartRecord, word_84) == 0x84 && offsetof(StartRecord, word_ac) == 0xAC,
              "guest layout of StartRecord");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x15, global_id::cmemcard_card_result_unlocked> cmemcard_card_result_unlocked{};
constexpr text<0x8, global_id::cmemcard_illegal> cmemcard_illegal{};

// The other names of results: the original reaches them from the first one (no row of their own in globals.tsv).
// divwu as the console's code gives it through DolRecomp: 0 for a zero divisor. The size of a sector is not set when the
// request for it fails, which the original does not check.
static u32 cmemcard_divwu(u32 dividend, u32 divisor) { return divisor == 0 ? 0 : dividend / divisor; }
#define CMEMCARD_DIVWU(a, b) cmemcard_divwu((a), (b))

#define RESULT_TEXT(offset)                                                                                            \
    (gc::ptr_from_guest_address<BE(u8)>(gc::guest_address(cmemcard_card_result_unlocked.address()) + (offset)))
#define cmemcard_card_result_ready RESULT_TEXT(0x18)
#define cmemcard_card_result_busy RESULT_TEXT(0x2c)
#define cmemcard_card_result_wrongdevice RESULT_TEXT(0x40)
#define cmemcard_card_result_nocard RESULT_TEXT(0x58)
#define cmemcard_card_result_nofile RESULT_TEXT(0x6c)
#define cmemcard_card_result_ioerror RESULT_TEXT(0x80)
#define cmemcard_card_result_broken RESULT_TEXT(0x94)
#define cmemcard_card_result_exist RESULT_TEXT(0xa8)
#define cmemcard_card_result_noent RESULT_TEXT(0xbc)
#define cmemcard_card_result_insspace RESULT_TEXT(0xd0)
#define cmemcard_card_result_noperm RESULT_TEXT(0xe8)
#define cmemcard_card_result_limit RESULT_TEXT(0xfc)
#define cmemcard_card_result_nametoolong RESULT_TEXT(0x110)
#define cmemcard_card_result_encoding RESULT_TEXT(0x128)
#define cmemcard_card_result_canceled RESULT_TEXT(0x140)
#define cmemcard_card_result_fatal_error RESULT_TEXT(0x158)

// The address of a text, as the functions of the source return it.
template <class T> static PTR(const char) result_name(gc::ptr<T> text) { return GC_PTR_CAST(const char, text); }
template <class T, auto Id> static PTR(const char) result_name(const gc::global<T, Id>& text) {
    return GC_PTR_CAST(const char, text.address());
}
#define RESULT_NAME(name, text) result_name(name)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CMEMCARD_GUEST(result, name, id)                                                                               \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CMEMCARD_GUEST(void, DCInvalidateRange, global_id::dc_invalidate_range)
CMEMCARD_GUEST(void, CARDInit, global_id::card_init)
CMEMCARD_GUEST(s32, CARDFreeBlocks, global_id::card_free_blocks)
CMEMCARD_GUEST(s32, CARDGetSectorSize, global_id::card_get_sector_size)
CMEMCARD_GUEST(s32, CARDCheck, global_id::card_check)
CMEMCARD_GUEST(s32, CARDProbeEx, global_id::card_probe_ex)
CMEMCARD_GUEST(s32, CARDMount, global_id::card_mount)
CMEMCARD_GUEST(s32, CARDUnmount, global_id::card_unmount)
CMEMCARD_GUEST(s32, CARDOpen, global_id::card_open)
CMEMCARD_GUEST(s32, CARDClose, global_id::card_close)
CMEMCARD_GUEST(s32, CARDCreate, global_id::card_create)
CMEMCARD_GUEST(s32, CARDRead, global_id::card_read)
CMEMCARD_GUEST(s32, CARDWrite, global_id::card_write)
CMEMCARD_GUEST(s32, CARDGetStatus, global_id::card_get_status)
CMEMCARD_GUEST(s32, CARDSetStatus, global_id::card_set_status)
CMEMCARD_GUEST(void, StartRecord_BeforeInit, global_id::start_record_before_init)
#undef CMEMCARD_GUEST

// The branches of the switch on the result of a request (a binary search, signed compares).
static s32 result_name_path(s32 result) {
    if (GC_TAKEN(result == -7))
        return result;
    if (GC_TAKEN(result >= -7)) {
        if (GC_TAKEN(result == -2))
            return result;
        if (GC_TAKEN(result >= -2)) {
            if (!GC_TAKEN(result == 1) && !GC_TAKEN(result >= 1))
                GC_TAKEN(result >= 0);
        } else if (!GC_TAKEN(result == -4) && !GC_TAKEN(result >= -4)) {
            GC_TAKEN(result >= -5);
        }
        return result;
    }
    if (GC_TAKEN(result == -12))
        return result;
    if (GC_TAKEN(result >= -12)) {
        if (!GC_TAKEN(result == -9) && !GC_TAKEN(result >= -9))
            GC_TAKEN(result >= -10);
    } else if (!GC_TAKEN(result == -14) && !GC_TAKEN(result >= -14)) {
        GC_TAKEN(result == -128);
    }
    return result;
}

#include "cmemcard.cpp"

#undef RESULT_NAME
#undef RESULT_TEXT
#undef cmemcard_card_result_ready
#undef cmemcard_card_result_busy
#undef cmemcard_card_result_wrongdevice
#undef cmemcard_card_result_nocard
#undef cmemcard_card_result_nofile
#undef cmemcard_card_result_ioerror
#undef cmemcard_card_result_broken
#undef cmemcard_card_result_exist
#undef cmemcard_card_result_noent
#undef cmemcard_card_result_insspace
#undef cmemcard_card_result_noperm
#undef cmemcard_card_result_limit
#undef cmemcard_card_result_nametoolong
#undef cmemcard_card_result_encoding
#undef cmemcard_card_result_canceled
#undef cmemcard_card_result_fatal_error

} // namespace game_cmemcard

GC_DECOMP_EXPORT(c_mem_card_get_result_name, game_cmemcard::CMemCard_GetResultName, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_set_status, game_cmemcard::CMemCard_SetStatus, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_get_status, game_cmemcard::CMemCard_GetStatus, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_get_free_blocks, game_cmemcard::CMemCard_GetFreeBlocks, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_write, game_cmemcard::CMemCard_Write, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_read, game_cmemcard::CMemCard_Read, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_close, game_cmemcard::CMemCard_Close, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_open, game_cmemcard::CMemCard_Open, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_create, game_cmemcard::CMemCard_Create, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_check, game_cmemcard::CMemCard_Check, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_unmount, game_cmemcard::CMemCard_Unmount, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_mount, game_cmemcard::CMemCard_Mount, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_probe_once, game_cmemcard::CMemCard_ProbeOnce, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_mem_card_probe, game_cmemcard::CMemCard_Probe, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_mem_card_init, game_cmemcard::CMemCard_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(start_record_init, game_cmemcard::StartRecord_Init, gc::abi::flag_none);
