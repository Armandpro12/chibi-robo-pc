// Clang companion of dvdsche.c (HSD disc reading scheduler): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_dvdsche {

#include "dvdsche.h"

static_assert(sizeof(HSD_DVDScheSlot) == 0xC && offsetof(HSD_DVDScheSlot, callback) == 4,
              "layout of a streaming slot read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<HSD_DVDScheSlot, DVDSCHE_SLOT_MAX>, global_id::hsd_dvdsche_dvdsche_slots>
    dvdsche_slots_global{};
#define dvdsche_slots (*dvdsche_slots_global)
constexpr gc::global<BE(s32), global_id::hsd_dvdsche_dvdsche_slot_count> dvdsche_slot_count_global{};
#define dvdsche_slot_count (*dvdsche_slot_count_global)
constexpr gc::global<BE(s32), global_id::hsd_dvdsche_dvdsche_slot_param> dvdsche_slot_param_global{};
#define dvdsche_slot_param (*dvdsche_slot_param_global)
constexpr gc::global<BE(u32), global_id::hsd_dvdsche_dvdsche_used_mask> dvdsche_used_mask_global{};
#define dvdsche_used_mask (*dvdsche_used_mask_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x16, global_id::hsd_dvdsche_assertion_s_failed> dvdsche_assertion_s_failed{};
constexpr text<0xa, global_id::hsd_dvdsche_file_dvdsche_c> dvdsche_file_dvdsche_c{};
constexpr text<0x25, global_id::hsd_dvdsche_hsd_dvdschestreamingflag_1_id> dvdsche_hsd_dvdschestreamingflag_1_id{};
constexpr text<0x29, global_id::hsd_dvdsche_id_0_id_hsd_dvdschenstreamingmax>
    dvdsche_id_0_id_hsd_dvdschenstreamingmax{};
constexpr text<1, global_id::hsd_dvdsche_dvdsche_empty_text> dvdsche_empty_text{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define DVDSCHE_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
DVDSCHE_GUEST(void, OSReport, global_id::os_report)
DVDSCHE_GUEST(void, OSPanic, global_id::os_panic)
DVDSCHE_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
DVDSCHE_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
#undef DVDSCHE_GUEST

// slw: the low 6 bits of the count, 0 from 32 bits on (a shift of 32 bits or more is undefined in C++).
static u32 shift_left(u32 value, u32 count) {
    count &= 0x3F;
    return count < 32 ? value << count : 0;
}
#define SHIFT_LEFT(value, count) shift_left((value), static_cast<u32>(count))

#include "dvdsche.c"

#undef SHIFT_LEFT

#undef dvdsche_slots
#undef dvdsche_slot_count
#undef dvdsche_slot_param
#undef dvdsche_used_mask

} // namespace hsd_dvdsche

GC_DECOMP_EXPORT(hsd_dvd_sche_set_slots, hsd_dvdsche::HSD_DVDScheSetSlots, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_dvd_sche_set_slot_callback, hsd_dvdsche::HSD_DVDScheSetSlotCallback, gc::abi::flag_path_marked);
