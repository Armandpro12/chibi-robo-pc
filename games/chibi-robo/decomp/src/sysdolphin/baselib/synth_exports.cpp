// Clang companion of synth.c (HSD sound synthesis): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

// The game runs with FPSCR[NI] = 1, as for the other units with floating-point code (mtx_exports.cpp).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace hsd_synth {

#include "mtx.h"
#include "synth.h"

static_assert(sizeof(HSD_SynthNode) == 0x98 && sizeof(HSD_SynthFader) == 0x18 && sizeof(HSD_SynthMix) == 0x12 &&
                  sizeof(AXVoiceMix) == 0x24,
              "sizes read in the original code (0x24: the local whose address AXSetVoiceMix gets)");
static_assert(offsetof(HSD_SynthNode, flags) == 9 && offsetof(HSD_SynthNode, voice_count) == 0xA &&
                  offsetof(HSD_SynthNode, voices) == 0xC && offsetof(HSD_SynthNode, rear_index) == 0x14 &&
                  offsetof(HSD_SynthNode, pitch) == 0x18 && offsetof(HSD_SynthNode, pitch_ratio) == 0x1C &&
                  offsetof(HSD_SynthNode, next_volume_change) == 0x24 &&
                  offsetof(HSD_SynthNode, next_mix_change) == 0x28 && offsetof(HSD_SynthNode, volume_changes) == 0x2E &&
                  offsetof(HSD_SynthNode, mix_changes) == 0x2F && offsetof(HSD_SynthNode, link) == 0x30 &&
                  offsetof(HSD_SynthNode, u) == 0x34 && offsetof(HSD_SynthNode, u.rear.next_mix_id) == 0x36 &&
                  offsetof(HSD_SynthNode, u.rear.next_mix) == 0x38 && offsetof(HSD_SynthNode, u.rear.pitch) == 0x50 &&
                  offsetof(HSD_SynthNode, mix) == 0x74 && offsetof(HSD_SynthNode, target_mix) == 0x86,
              "field offsets of HSD_SynthNode read in the original code");
static_assert(offsetof(HSD_SynthNode, delays_sides) == 0x16 && offsetof(HSD_SynthNode, pan) == 0x64 &&
                  offsetof(HSD_SynthNode, pan_offset) == 0x65 && offsetof(HSD_SynthNode, depth) == 0x66 &&
                  offsetof(HSD_SynthNode, depth_offset) == 0x67 && offsetof(HSD_SynthNode, direct_level) == 0x68 &&
                  offsetof(HSD_SynthNode, aux_a_level) == 0x6C && offsetof(HSD_SynthNode, aux_b_level) == 0x70 &&
                  offsetof(HSD_SynthMix, aux_b_surround) == 0xC && offsetof(HSD_SynthMix, surround) == 0xE &&
                  offsetof(HSD_SynthMix, aux_a_surround) == 0x10 && offsetof(AXVPB, delays_sides) == 0x16E &&
                  offsetof(AXVPB, left_delay) == 0x174 && offsetof(AXVPB, right_delay) == 0x176,
              "field offsets read in HSD_SynthSFXComputeMix");
static_assert(offsetof(HSD_SynthFader, curve) == 4 && offsetof(HSD_SynthFader, u) == 8 &&
                  offsetof(HSD_SynthFader, target_attenuation) == 0xC && offsetof(HSD_SynthFader, frames) == 0x10,
              "field offsets of HSD_SynthFader read in the original code");
static_assert(offsetof(AXVPB, user_context) == 0x18 && offsetof(AXVPB, sync) == 0x1C &&
                  offsetof(AXVPB, state) == 0x146 &&
                  offsetof(HSD_SynthStream, loop_start) == 0x20 && offsetof(HSD_SynthStream, loop_end) == 0x24,
              "field offsets of AXVPB and HSD_SynthStream read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<BE(u32), SYNTH_BANK_MAX>, global_id::hsd_synth_synth_bank_first>
    synth_bank_first_global{};
#define synth_bank_first (*synth_bank_first_global)
constexpr gc::global<gc::array<BE(u32), SYNTH_BANK_MAX + 1>, global_id::hsd_synth_synth_bank_starts>
    synth_bank_starts_global{};
#define synth_bank_starts (*synth_bank_starts_global)
constexpr gc::global<gc::array<HSD_SynthNode, SYNTH_NODE_COUNT>, global_id::hsd_synth_synth_nodes> synth_nodes_global{};
#define synth_nodes (*synth_nodes_global)
constexpr gc::global<BE(s32), global_id::hsd_synth_synth_volume_const> synth_volume_const_global{};
#define synth_volume_const (*synth_volume_const_global)
constexpr gc::global<HSD_SynthAllocCallback, global_id::hsd_synth_synth_alloc_callback> synth_alloc_callback_global{};
#define synth_alloc_callback (*synth_alloc_callback_global)
constexpr gc::global<PTR(void), global_id::hsd_synth_synth_free_callback> synth_free_callback_global{};
#define synth_free_callback (*synth_free_callback_global)
constexpr gc::global<BE(s32), global_id::hsd_synth_synth_bank_count>
    synth_bank_count_global{};
#define synth_bank_count (*synth_bank_count_global)
constexpr gc::global<BE(s32), global_id::hsd_synth_synth_load_requested> synth_load_requested_global{};
#define synth_load_requested (*synth_load_requested_global)
constexpr gc::global<BE(s32), global_id::hsd_synth_synth_load_done> synth_load_done_global{};
#define synth_load_done (*synth_load_done_global)
constexpr gc::global<PTR(void), global_id::hsd_synth_synth_inactivated_callback> synth_inactivated_callback_global{};
#define synth_inactivated_callback (*synth_inactivated_callback_global)
constexpr gc::global<PTR(void), global_id::hsd_synth_synth_master_clock_callback> synth_master_clock_callback_global{};
#define synth_master_clock_callback (*synth_master_clock_callback_global)
constexpr gc::global<PTR(void), global_id::hsd_synth_synth_pause_callback> synth_pause_callback_global{};
#define synth_pause_callback (*synth_pause_callback_global)
constexpr gc::global<PTR(HSD_SynthNode), global_id::hsd_synth_synth_volume_dirty_list> synth_volume_dirty_list_global{};
#define synth_volume_dirty_list (*synth_volume_dirty_list_global)
constexpr gc::global<PTR(HSD_SynthNode), global_id::hsd_synth_synth_active_list> synth_active_list_global{};
#define synth_active_list (*synth_active_list_global)
constexpr gc::global<PTR(HSD_SynthNode), global_id::hsd_synth_synth_pitch_dirty_list> synth_pitch_dirty_list_global{};
#define synth_pitch_dirty_list (*synth_pitch_dirty_list_global)
constexpr gc::global<BE(u32), global_id::hsd_synth_synth_aram_limit> synth_aram_limit_global{};
#define synth_aram_limit (*synth_aram_limit_global)
constexpr gc::global<PTR(HSD_SynthStream), global_id::hsd_synth_stream_list> synth_stream_list_global{};
#define synth_stream_list (*synth_stream_list_global)
constexpr gc::global<BE(s32), global_id::hsd_synth_synth_output_mode> synth_output_mode_global{};
#define synth_output_mode (*synth_output_mode_global)
constexpr gc::global<gc::array<BE(f32), SYNTH_LEVEL_COUNT>, global_id::hsd_synth_synth_pan_levels>
    synth_pan_levels_global{};
#define synth_pan_levels (*synth_pan_levels_global)
// Two tables have no row of their own in globals.tsv: the original reaches them from the start of the unit's
// initialised data, whose first text has one. Their places in that data are the same in both versions.
struct HSD_SynthInitialisedData {
    gc::array<BE(u8), 0x1A8> texts_and_data_not_used_here;
    gc::array<BE(f32), SYNTH_LEVEL_COUNT> depth_levels;
    gc::array<BE(u8), 0x158> texts_and_data_not_used_here_b;
    gc::array<BE(u8), SYNTH_DELAY_COUNT> pan_delays;
};
static_assert(offsetof(HSD_SynthInitialisedData, depth_levels) == 0x1A8 &&
                  offsetof(HSD_SynthInitialisedData, pan_delays) == 0x700,
              "distances read in HSD_SynthSFXComputeMix");
constexpr gc::global<HSD_SynthInitialisedData, global_id::hsd_synth_audio_heap_overflow_size_u>
    synth_initialised_data_global{};
#define synth_depth_levels (synth_initialised_data_global->depth_levels)
#define synth_pan_delays (synth_initialised_data_global->pan_delays)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0x20, global_id::hsd_synth_audio_heap_overflow_size_u> synth_audio_heap_overflow_size_u{};
constexpr text<0x20, global_id::hsd_synth_flag_0_flag_uservol_num> synth_flag_0_flag_uservol_num{};
constexpr text<0x17, global_id::hsd_synth_rearentry_sfxid_2> synth_rearentry_sfxid_2{};
constexpr text<0x17, global_id::hsd_synth_rearentry_sfxid_3> synth_rearentry_sfxid_3{};
constexpr text<0x17, global_id::hsd_synth_flag_0_flag_1> synth_flag_0_flag_1{};
constexpr text<0x8, global_id::hsd_synth_file_synth_c> synth_file_synth_c{};
constexpr text<0x2, global_id::hsd_synth_p> synth_p{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SYNTH_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
SYNTH_GUEST(void, OSReport, global_id::os_report)
SYNTH_GUEST(f64, exp, global_id::msl_exp)
SYNTH_GUEST(f64, log, global_id::msl_log)
SYNTH_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
SYNTH_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
SYNTH_GUEST(void, AXSetVoiceState, global_id::ax_set_voice_state)
SYNTH_GUEST(void, AXSetVoiceMix, global_id::ax_set_voice_mix)
SYNTH_GUEST(void, AXSetVoiceSrcRatio, global_id::ax_set_voice_src_ratio)
SYNTH_GUEST(void, AXSetVoiceItdTarget, global_id::ax_set_voice_itd_target)
#undef SYNTH_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// A function given as a plain pointer, to store into a callback: its guest address.
struct function_argument {
    PTR(void) function;
    u32 address() const { return gc::guest_address(function); }
};
#define FUNCTION_ARGUMENT(type, function) (function_argument{function})

// The loops the original counts down with the CPU's counter. COUNTED_LOOP: one branch over the loop when there is no
// turn, then one back after each turn. ENTERED_LOOP: only the branch back after each turn.
static bool counted_loop(s32 index, s32 count) {
    return index == 0 ? GC_FALLS_THROUGH(index < count) : GC_TAKEN(index < count);
}
static bool entered_loop(s32 index, s32 count) {
    return index == 0 || GC_TAKEN(index < count);
}
#define COUNTED_LOOP(index, count) counted_loop(index, count)
#define ENTERED_LOOP(index, count) entered_loop(index, count)

#include "synth.c"

#undef FUNCTION_ARGUMENT
#undef COUNTED_LOOP
#undef ENTERED_LOOP
#undef synth_stream_list

#undef synth_bank_first
#undef synth_bank_starts
#undef synth_nodes
#undef synth_volume_const
#undef synth_alloc_callback
#undef synth_free_callback
#undef synth_bank_count
#undef synth_load_requested
#undef synth_load_done
#undef synth_inactivated_callback
#undef synth_master_clock_callback
#undef synth_pause_callback
#undef synth_volume_dirty_list
#undef synth_active_list
#undef synth_pitch_dirty_list
#undef synth_aram_limit
#undef synth_output_mode
#undef synth_pan_levels
#undef synth_depth_levels
#undef synth_pan_delays

} // namespace hsd_synth

#undef GC_FP_MODE

GC_DECOMP_EXPORT(hsd_synth_set_heap_callbacks, hsd_synth::HSD_SynthSetHeapCallbacks, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_synth_alloc, hsd_synth::HSD_SynthAlloc, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_get_pending_load_count, hsd_synth::HSD_SynthSFXGetPendingLoadCount, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_synth_sfx_allocate_bank, hsd_synth::HSD_SynthSFXAllocateBank, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_check_playing, hsd_synth::HSD_SynthSFXCheckPlaying, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_fade_volume, hsd_synth::HSD_SynthSFXFadeVolume, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_update_pitch, hsd_synth::HSD_SynthSFXUpdatePitch, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_set_pitch_ratio, hsd_synth::HSD_SynthSFXSetPitchRatio, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_update_volume, hsd_synth::HSD_SynthSFXUpdateVolume, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_update_all_mix, hsd_synth::HSD_SynthSFXUpdateAllMix, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_update_mix, hsd_synth::HSD_SynthSFXUpdateMix, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_clear_mixes, hsd_synth::HSD_SynthSFXClearMixes, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_compute_mix, hsd_synth::HSD_SynthSFXComputeMix, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_synth_sfx_set_driver_inactivated_callback, hsd_synth::HSD_SynthSFXSetDriverInactivatedCallback,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_synth_sfx_set_driver_master_clock_callback, hsd_synth::HSD_SynthSFXSetDriverMasterClockCallback,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_synth_sfx_set_driver_pause_callback, hsd_synth::HSD_SynthSFXSetDriverPauseCallback,
                 gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_synth_is_stream_started, hsd_synth::HSD_SynthIsStreamStarted, gc::abi::flag_reads_only);
GC_DECOMP_EXPORT(hsd_synth_stream_set_params, hsd_synth::HSD_SynthStreamSetParams, gc::abi::flag_path_marked);
