// Clang companion of axdriver.c (HSD audio driver): binds the unit's data and the functions it calls to guest memory
// and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstdio>
#include <cstdlib>

// The game runs with FPSCR[NI] = 1, as for the other units with floating-point code (mtx_exports.cpp).
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace hsd_axdriver {

#include "axdriver.h"

static_assert(sizeof(HSD_AudioVoice) == 0x44 && offsetof(HSD_AudioTrackParams, second_level) == 0x40,
              "size of a sound effect and offset of the second levels read in the original code");
static_assert(offsetof(HSD_AudioVoice, next) == 4 && offsetof(HSD_AudioVoice, flags) == 8 &&
                  offsetof(HSD_AudioVoice, vid) == 0xC && offsetof(HSD_AudioVoice, pid) == 0x10 &&
                  offsetof(HSD_AudioVoice, sfx_id) == 0x14 && offsetof(HSD_AudioVoice, priority) == 0x1A &&
                  offsetof(HSD_AudioVoice, hardware_priority) == 0x1B &&
                  offsetof(HSD_AudioVoice, hardware_priority_base) == 0x1C &&
                  offsetof(HSD_AudioVoice, hardware_priority_offset) == 0x1D &&
                  offsetof(HSD_AudioVoice, volume_curve) == 0x1E && offsetof(HSD_AudioVoice, volume) == 0x20 &&
                  offsetof(HSD_AudioVoice, volume_frames) == 0x24 && offsetof(HSD_AudioVoice, pan) == 0x26 &&
                  offsetof(HSD_AudioVoice, pan_frames) == 0x28 && offsetof(HSD_AudioVoice, first_one) == 0x2A &&
                  offsetof(HSD_AudioVoice, rear_pan) == 0x2C && offsetof(HSD_AudioVoice, wait_frames) == 0x2E &&
                  offsetof(HSD_AudioVoice, pitch) == 0x30 && offsetof(HSD_AudioVoice, track_levels) == 0x34 &&
                  offsetof(HSD_AudioVoice, levels) == 0x36 && offsetof(HSD_AudioVoice, track) == 0x39 &&
                  offsetof(HSD_AudioVoice, sequence) == 0x3C && offsetof(HSD_AudioVoice, second_pid) == 0x40,
              "field offsets of HSD_AudioVoice read in the original code");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<BE(s32), AUDIO_PSTREAM_MAX + 1>, global_id::hsd_axdriver_pstream_ids>
    pstream_ids_global{};
#define pstream_ids (*pstream_ids_global)
constexpr gc::global<gc::array<PTR(HSD_AudioVoice), AUDIO_PID_COUNT>, global_id::hsd_axdriver_ax_driver_tables>
    ax_driver_tables_global{};
#define ax_driver_tables (*ax_driver_tables_global)
constexpr gc::global<HSD_AudioTrackParams, global_id::hsd_axdriver_ax_default_params> ax_default_params_global{};
#define ax_default_params (*ax_default_params_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_pstream_count> pstream_count_global{};
#define pstream_count (*pstream_count_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_max_priority> ax_max_priority_global{};
#define ax_max_priority (*ax_max_priority_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_playing_count> ax_playing_count_global{};
#define ax_playing_count (*ax_playing_count_global)
constexpr gc::global<BE(u32), global_id::hsd_axdriver_ax_disabled_track_mask> ax_disabled_track_mask_global{};
#define ax_disabled_track_mask (*ax_disabled_track_mask_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_active_count> ax_active_count_global{};
#define ax_active_count (*ax_active_count_global)
constexpr gc::global<PTR(PTR(void)), global_id::hsd_axdriver_sound_bank_table3> sound_bank_table3_global{};
#define sound_bank_table3 (*sound_bank_table3_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_sound_bank_table3_count> sound_bank_table3_count_global{};
#define sound_bank_table3_count (*sound_bank_table3_count_global)
constexpr gc::global<PTR(PTR(void)), global_id::hsd_axdriver_sound_sfx_table> sound_sfx_table_global{};
#define sound_sfx_table (*sound_sfx_table_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_sound_sfx_count> sound_sfx_count_global{};
#define sound_sfx_count (*sound_sfx_count_global)
constexpr gc::global<PTR(BE(u32)), global_id::hsd_axdriver_sound_group_offsets> sound_group_offsets_global{};
#define sound_group_offsets (*sound_group_offsets_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_sound_group_count> sound_group_count_global{};
#define sound_group_count (*sound_group_count_global)
constexpr gc::global<PTR(PTR(void)), global_id::hsd_axdriver_sound_seq_table> sound_seq_table_global{};
#define sound_seq_table (*sound_seq_table_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_sound_seq_count> sound_seq_count_global{};
#define sound_seq_count (*sound_seq_count_global)
constexpr gc::global<PTR(void), global_id::hsd_axdriver_sound_header_table> sound_header_table_global{};
#define sound_header_table (*sound_header_table_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_sound_header_count> sound_header_count_global{};
#define sound_header_count (*sound_header_count_global)
constexpr gc::global<PTR(HSD_AudioVoice), global_id::hsd_axdriver_ax_used_list> ax_used_list_global{};
#define ax_used_list (*ax_used_list_global)
constexpr gc::global<PTR(HSD_AudioVoice), global_id::hsd_axdriver_ax_free_list> ax_free_list_global{};
#define ax_free_list (*ax_free_list_global)
constexpr gc::global<PTR(HSD_AudioVoice), global_id::hsd_axdriver_ax_voices> ax_voices_global{};
#define ax_voices (*ax_voices_global)
constexpr gc::global<BE(u32), global_id::hsd_axdriver_ax_voice_serial> ax_voice_serial_global{};
#define ax_voice_serial (*ax_voice_serial_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_voice_mask> ax_voice_mask_global{};
#define ax_voice_mask (*ax_voice_mask_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_voice_shift> ax_voice_shift_global{};
#define ax_voice_shift (*ax_voice_shift_global)
constexpr gc::global<BE(s32), global_id::hsd_axdriver_ax_voice_max> ax_voice_max_global{};
#define ax_voice_max (*ax_voice_max_global)

// Texts of the unit (GC_TEXT names).
template <std::size_t N, auto Id> using text = gc::global<gc::array<BE(u8), N>, Id>;
constexpr text<0xb, global_id::hsd_axdriver_file_axdriver_c> axdriver_file_axdriver_c{};
constexpr text<0xb, global_id::hsd_axdriver_head_v> axdriver_head_v{};
constexpr text<0x13, global_id::hsd_axdriver_v_v_pid_pid> axdriver_v_v_pid_pid{};
constexpr text<0x1f, global_id::hsd_axdriver_vidhigh_exceeds_the_max_value> axdriver_vidhigh_exceeds_the_max_value{};
constexpr text<0x2a, global_id::hsd_axdriver_v_flags_smstate_mask_smstate_active>
    axdriver_v_flags_smstate_mask_smstate_active{};
constexpr text<0x2, global_id::hsd_axdriver_0> axdriver_0{};
constexpr text<0x8, global_id::hsd_axdriver_pid_0> axdriver_pid_0{};

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define AXDRIVER_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
AXDRIVER_GUEST(void, OSReport, global_id::os_report)
AXDRIVER_GUEST(f64, pow, global_id::msl_pow)
AXDRIVER_GUEST(s32, OSDisableInterrupts, global_id::os_disable_interrupts)
AXDRIVER_GUEST(s32, OSRestoreInterrupts, global_id::os_restore_interrupts)
AXDRIVER_GUEST(s32, HSD_SynthSFXCheckPlaying, global_id::hsd_synth_sfx_check_playing)
AXDRIVER_GUEST(void, HSD_SynthSFXFadeVolume, global_id::hsd_synth_sfx_fade_volume)
AXDRIVER_GUEST(void, HSD_SynthSFXSetPitchRatio, global_id::hsd_synth_sfx_set_pitch_ratio)
AXDRIVER_GUEST(s32, HSD_SynthIsStreamStarted, global_id::hsd_synth_is_stream_started)
AXDRIVER_GUEST(void, HSD_SynthStreamSetParams, global_id::hsd_synth_stream_set_params)
#undef AXDRIVER_GUEST

// Assertions stop the game.
constexpr gc::guest_function<global_id::msl_assert> msl_assert{};
template <class F, class E> [[noreturn]] static void __assert(const F& file, s32 line, const E& expression) {
    gcsrc::call_guest_no_return(msl_assert.address(), file, line, expression);
}

// slw: the low 6 bits of the count, 0 from 32 bits on (a shift of 32 bits or more is undefined in C++).
static u32 shift_left(u32 value, u32 count) {
    count &= 0x3F;
    return count < 32 ? value << count : 0;
}
#define SHIFT_LEFT(value, count) shift_left((value), static_cast<u32>(count))
#define AXDRIVER_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))

#define VOICE_INDEX(voice) ((gc::guest_address(voice) - gc::guest_address(ax_voices)) / u32{sizeof(HSD_AudioVoice)})
#define RELOCATE(entry, file)                                                                                          \
    ((entry) = gc::ptr_from_guest_address<void>(gc::guest_address(entry) + (gc::guest_address(file) & ~3u)))

// HSD_AudioSFXStartParam takes nine words: the ninth goes on the caller's stack, which the gateway neither reads nor
// passes (gc_abi.h: "more than 8 integer argument registers").
// shortcut: never reached; HSD_AudioSFXStartParam and its caller HSD_AudioSFXStartDefault are not exported, so the
// game keeps the recompiled ones, until the gateway handles stack arguments.
[[noreturn]] static s32 ninth_argument_not_supported() {
    std::fprintf(stderr, "axdriver.c: HSD_AudioSFXStartParam has a stack argument, not supported by the gateway\n");
    std::abort();
}
template <class... A> static s32 START_PARAM(A...) { return ninth_argument_not_supported(); }

#include "axdriver.c"

#undef SHIFT_LEFT
#undef AXDRIVER_FDIVS
#undef VOICE_INDEX
#undef RELOCATE

#undef pstream_ids
#undef ax_driver_tables
#undef ax_default_params
#undef pstream_count
#undef ax_max_priority
#undef ax_playing_count
#undef ax_disabled_track_mask
#undef ax_active_count
#undef sound_bank_table3
#undef sound_bank_table3_count
#undef sound_sfx_table
#undef sound_sfx_count
#undef sound_group_offsets
#undef sound_group_count
#undef sound_seq_table
#undef sound_seq_count
#undef sound_header_table
#undef sound_header_count
#undef ax_used_list
#undef ax_free_list
#undef ax_voices
#undef ax_voice_serial
#undef ax_voice_mask
#undef ax_voice_shift
#undef ax_voice_max

} // namespace hsd_axdriver

#undef GC_FP_MODE

GC_DECOMP_EXPORT(ax_driver_unlink, hsd_axdriver::AXDriverUnlink, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_sfx_set_volume_ex, hsd_axdriver::HSD_AudioSFXSetVolumeEx, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_sfx_count_playing, hsd_axdriver::HSD_AudioSFXCountPlaying, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_setup_sound_tables, hsd_axdriver::HSD_AudioSetupSoundTables, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_p_stream_fade_volume_all, hsd_axdriver::HSD_AudioPStreamFadeVolumeAll,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_p_stream_set_pitch_all, hsd_axdriver::HSD_AudioPStreamSetPitchAll,
                 gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hsd_audio_p_stream_is_started, hsd_axdriver::HSD_AudioPStreamIsStarted, gc::abi::flag_none);
GC_DECOMP_EXPORT(hsd_audio_p_stream_set_loop_range_all, hsd_axdriver::HSD_AudioPStreamSetLoopRangeAll,
                 gc::abi::flag_path_marked);
