/* HSD audio driver (sysdolphin/baselib/axdriver.c): the sound effects the game asks for, each a record taken from a
 * free list and played by a sequence; the tables of the sound file they come from; and the program streams, which the
 * synthesizer (synth.c) plays.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * axdriver_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (stream identifiers, strings) are program data, defined for the original compiler only; clang reads the game's, in
 * its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: doldecomp/melee's
 * symbols (names only, project rules) for AXDriverUnlink, by role; the project's symbol supplement for
 * HSD_AudioSFXStartParam, HSD_AudioSFXSetVolumeEx and HSD_AudioSFXCountPlaying (this last one contradicts what the
 * function does: it counts sounds); this project, by effect, for the others and for the inline functions. The code was
 * written from the disassembly of both versions (identical in US and PAL, the addresses aside). Assertion lines are the
 * original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "axdriver.h"

#if GC_ORIGINAL_COMPILER
/* The first texts of the unit, in the original's order: HSD_AudioSFXStartParam reaches them by their distance. The
 * second, fourth and fifth are those of functions not written yet; each goes away with its function. */
static char file_text[] = "axdriver.c";
static char effect_memory_text[] = "axfxallocsize < axfxmaxsize";
static char not_first_text[] = "*head != v";
static char active_or_asleep_text[] =
    "(v->flags&SMSTATE_MASK) == SMSTATE_ACTIVE || (v->flags&SMSTATE_MASK) == SMSTATE_SLEEP";
static char no_linked_voice_text[] = "pvoices[v->pid&AXDRIVER_PIDMASK] == NULL";

/* Zero-initialised data of the unit. */
extern HSD_AudioVoice* ax_driver_tables[AUDIO_PID_COUNT];
extern HSD_AudioTrackParams ax_default_params;
extern s32 ax_max_priority;
extern s32 ax_playing_count;
extern u32 ax_disabled_track_mask;
extern s32 ax_active_count;
extern void** sound_bank_table3;
extern s32 sound_bank_table3_count;
extern void** sound_sfx_table;
extern s32 sound_sfx_count;
extern u32* sound_group_offsets;
extern s32 sound_group_count;
extern void** sound_seq_table;
extern s32 sound_seq_count;
extern void* sound_header_table;
extern s32 sound_header_count;
extern HSD_AudioVoice* ax_used_list;
extern HSD_AudioVoice* ax_free_list;
extern HSD_AudioVoice* ax_voices;
extern u32 ax_voice_serial;
extern s32 ax_voice_mask;
extern s32 ax_voice_shift;
extern s32 ax_voice_max;

/* Functions of other units and libraries this unit calls. */
void OSReport(const char* format, ...);
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
f64 pow(f64 x, f64 y);
s32 HSD_SynthSFXCheckPlaying(s32 id);
void HSD_SynthSFXFadeVolume(s32 id, s32 volume, s32 frames, s32 flag, s32 curve);
void HSD_SynthSFXSetPitchRatio(s32 id, s32 flag, f32 ratio);
s32 HSD_SynthIsStreamStarted(void);
void HSD_SynthStreamSetParams(s32 id, u32 loop_start, u32 loop_end);
void __assert(const char* file, s32 line, const char* expression);

/* The call of HSD_AudioSFXStartParam, whose ninth argument goes on the stack (see the companion). */
#define START_PARAM GC_CALL(HSD_AudioSFXStartParam)
/* Shift to the left as the console does it: 0 from 32 bits on. Single-precision division (fdivs). */
#define SHIFT_LEFT(value, count) ((value) << (count))
#define AXDRIVER_FDIVS(a, b) ((a) / (b))
/* The index of a sound effect in the table. */
#define VOICE_INDEX(voice) (((u32)(voice) - (u32)ax_voices) / sizeof(HSD_AudioVoice))
/* An offset of the sound file made into a pointer, from the file's address rounded down to a word. */
#define RELOCATE(entry, file) ((entry) = (void*)((u8*)(entry) + ((u32)(file) & ~3)))
#endif

#define AXDRIVER_ASSERT_FAILED(line, expression)                                                                       \
    __assert(GC_TEXT(axdriver_file_axdriver_c, file_text), line, expression)

/* Changes the state of a sound effect. */
#define SET_STATE(v, state) ((v)->flags = ((v)->flags & ~SMSTATE_MASK) | (state))

/* Takes a sound effect out of a list (nothing for a null pointer). */
static inline void remove_voice(PTR(PTR(HSD_AudioVoice)) head, PTR(HSD_AudioVoice) v)
{
    if (GC_FALLS_THROUGH(v != NULL)) {
        PTR(HSD_AudioVoice) prev = v->prev;
        PTR(HSD_AudioVoice) next = v->next;

        v->next = NULL;
        v->prev = NULL;
        if (GC_FALLS_THROUGH(prev != NULL))
            prev->next = next;
        if (GC_FALLS_THROUGH(next != NULL))
            next->prev = prev;
        if (GC_FALLS_THROUGH(*head == v))
            *head = next;
        if (GC_FALLS_THROUGH(*head == v))
            AXDRIVER_ASSERT_FAILED(109, GC_TEXT(axdriver_head_v, not_first_text));
    }
}

/* Puts a sound effect at the end of a list (nothing for a null pointer). */
static inline void append_voice(PTR(PTR(HSD_AudioVoice)) head, PTR(HSD_AudioVoice) v)
{
    PTR(HSD_AudioVoice) last;

    if (GC_FALLS_THROUGH(v != NULL)) {
        if (GC_FALLS_THROUGH(*head == v))
            AXDRIVER_ASSERT_FAILED(118, GC_TEXT(axdriver_head_v, not_first_text));
        v->next = NULL;
        last = *head;
        if (GC_FALLS_THROUGH(last == NULL)) {
            v->prev = NULL;
            *head = v;
            return;
        }
        while (GC_TAKEN(last->next != NULL))
            last = last->next;
        last->next = v;
        v->prev = last;
    }
}

/* Forgets the link between the synthesizer's sound `pid` and its sound effect, which becomes free. */
void AXDriverUnlink(s32 pid)
{
    s32 index = AUDIO_PID_INDEX(pid);
    PTR(HSD_AudioVoice) v;
    s32 valid;

    if (GC_FALLS_THROUGH(pid <= 0))
        AXDRIVER_ASSERT_FAILED(890, GC_TEXT(axdriver_pid_0, "pid > 0"));
    v = ax_driver_tables[index];
    valid = GC_FALLS_THROUGH(v != NULL) && GC_FALLS_THROUGH(v->pid == pid);
    if (GC_FALLS_THROUGH(!valid))
        AXDRIVER_ASSERT_FAILED(892, GC_TEXT(axdriver_v_v_pid_pid, "v && v->pid == pid"));
    ax_driver_tables[index] = NULL;
    v->flags &= ~AUDIO_VOICE_LINKED;
    SET_STATE(v, SMSTATE_FREE);
    ax_active_count--;
}

/* A sound effect taken from the free list, null when there is none left. */
static inline PTR(HSD_AudioVoice) take_free_voice(void)
{
    PTR(HSD_AudioVoice) v;
    s32 enabled;

    if (GC_FALLS_THROUGH(ax_free_list == NULL))
        return NULL;
    enabled = OSDisableInterrupts();
    v = ax_free_list;
    remove_voice(GC_ADDRESS_OF(ax_free_list), v);
    OSRestoreInterrupts(enabled);
    v->pid = AUDIO_NO_PID;
    v->second_pid = AUDIO_NO_PID;
    v->flags = 0;
    SET_STATE(v, SMSTATE_FREE);
    return v;
}

/* Gives a sound effect a new identifier: the next serial number, then its index in the table. */
static inline void set_new_vid(PTR(HSD_AudioVoice) v)
{
    if (GC_FALLS_THROUGH((ax_voice_serial & ~(SHIFT_LEFT(1, 32 - ax_voice_shift) - 1)) != 0)) {
        OSReport(GC_TEXT(axdriver_vidhigh_exceeds_the_max_value, "vidhigh exceeds the max value\n"));
        AXDRIVER_ASSERT_FAILED(1067, GC_TEXT(axdriver_0, "0"));
    }
    v->vid = VOICE_INDEX(v) | SHIFT_LEFT(ax_voice_serial, ax_voice_shift);
    ax_voice_serial++;
}

/* Starts the sound effect `sfx_id` (its group in the upper half, its number in the group in the lower one) on a track,
 * with the parameters the game sets. Returns its identifier, -1 when the effect does not exist, a parameter is out of
 * range, the track is disabled or no record is left. */
s32 HSD_AudioSFXStartParam(u32 sfx_id, u8 volume, u8 pan, u8 rear_pan, s16 pitch, u8 first_level, u8 second_level,
                           s32 priority, s32 track)
{
    s32 group = sfx_id >> 16;
    s32 number = sfx_id & 0xFFFF;
    s32 index;
    PTR(HSD_AudioVoice) v;
    s32 raised_priority;
    s32 enabled;

    if (GC_FALLS_THROUGH(sound_group_count <= group))
        return AUDIO_NO_VOICE;
    index = number + sound_group_offsets[group];
    if (GC_FALLS_THROUGH(sound_sfx_count <= index))
        return AUDIO_NO_VOICE;
    if (GC_FALLS_THROUGH(group < sound_group_count - 1) &&
        GC_FALLS_THROUGH(sound_group_offsets[group + 1] <= (u32)index))
        return AUDIO_NO_VOICE;
    if (GC_TAKEN(priority < 0) || GC_FALLS_THROUGH(ax_max_priority < priority))
        return AUDIO_NO_VOICE;
    if (GC_TAKEN(track < 0) || GC_FALLS_THROUGH(track > AUDIO_TRACK_COUNT - 1))
        return AUDIO_NO_VOICE;
    if (GC_FALLS_THROUGH((ax_disabled_track_mask & SHIFT_LEFT(1, track)) != 0))
        return AUDIO_NO_VOICE;
    v = take_free_voice();
    if (GC_FALLS_THROUGH(v == NULL))
        return AUDIO_NO_VOICE;

    v->sfx_id = sfx_id;
    v->sequence = sound_sfx_table[index];
    if (GC_FALLS_THROUGH(volume > AUDIO_VOLUME_MAX))
        volume = AUDIO_VOLUME_MAX;
    v->volume[0] = AUDIO_VOLUME_MAX;
    v->volume[1] = volume;
    v->volume_curve[0] = 0;
    v->volume_curve[1] = 0;
    v->volume_frames = 1;
    v->pan[0] = 0x7F;
    v->pan[1] = pan;
    v->rear_pan[0] = 0;
    v->rear_pan[1] = rear_pan;
    v->pitch[0] = 0;
    v->pitch[1] = pitch;
    v->pan_frames = 0;
    v->first_one = 1;
    v->second_one = 1;
    v->track_levels[0] = first_level;
    v->track_levels[1] = second_level;
    v->levels[0] = 0xFF;
    v->levels[1] = 0xFF;
    v->hardware_priority_base = 0;
    v->hardware_priority_offset = 0;
    raised_priority = v->hardware_priority_offset;
    raised_priority += 2;
    v->hardware_priority = v->hardware_priority_base + raised_priority;
    if (GC_FALLS_THROUGH(v->hardware_priority < 2))
        v->hardware_priority = 2;
    else if (GC_FALLS_THROUGH(v->hardware_priority > 29))
        v->hardware_priority = 29;
    v->priority = priority;
    v->track = track;
    v->wait_frames = 0;
    v->flags |= AUDIO_VOICE_ALL_CHANGED;
    set_new_vid(v);

    enabled = OSDisableInterrupts();
    SET_STATE(v, SMSTATE_ACTIVE);
    append_voice(GC_ADDRESS_OF(ax_used_list), v);
    ax_playing_count++;
    OSRestoreInterrupts(enabled);
    return v->vid;
}

/* Starts a sound effect with the levels of its track and no change of pitch. */
s32 HSD_AudioSFXStartDefault(u32 sfx_id, u8 volume, u8 pan, s32 priority, s32 track)
{
    return START_PARAM(sfx_id, volume, pan, 0, 0, ax_default_params.first_level[track],
                       ax_default_params.second_level[track], priority, track);
}

/* Fades the volume of the sound effect `vid` to `volume` in `frames` frames: by the synthesizer once it plays, else by
 * its parameters. Nothing if it no longer plays. */
static inline void fade_voice_volume(s32 vid, u8 volume, u16 frames)
{
    s32 index;
    s32 enabled;
    PTR(HSD_AudioVoice) v;
    u8 level = volume;

    if (GC_FALLS_THROUGH(volume > AUDIO_VOLUME_MAX))
        level = AUDIO_VOLUME_MAX;
    index = vid & ax_voice_mask;
    if (GC_TAKEN(vid < 0) || GC_TAKEN(index > ax_voice_max))
        return;
    enabled = OSDisableInterrupts();
    v = GC_ADDRESS_OF(ax_voices[index]);
    if (GC_TAKEN(v->vid != vid) || GC_FALLS_THROUGH((v->flags & SMSTATE_MASK) == 0)) {
        OSRestoreInterrupts(enabled);
        return;
    }
    if (GC_FALLS_THROUGH(v->pid != AUDIO_NO_PID)) {
        HSD_SynthSFXFadeVolume(v->pid, level, frames, 1, 0);
    } else {
        if (GC_FALLS_THROUGH((v->flags & SMSTATE_MASK) != SMSTATE_ACTIVE))
            AXDRIVER_ASSERT_FAILED(1474, GC_TEXT(axdriver_v_flags_smstate_mask_smstate_active,
                                                 "(v->flags&SMSTATE_MASK) == SMSTATE_ACTIVE"));
        v->volume[1] = level;
        v->volume_curve[1] = 0;
        v->volume_frames = frames;
        v->flags |= AUDIO_VOICE_VOLUME_CHANGED;
    }
    OSRestoreInterrupts(enabled);
}

/* Fades the volume of every playing copy of the sound effect `sfx_id`. Returns 1, or 0 for a negative number. */
s32 HSD_AudioSFXSetVolumeEx(s32 sfx_id, u8 volume, u16 frames)
{
    s32 enabled;
    PTR(HSD_AudioVoice) v;

    if (GC_FALLS_THROUGH(sfx_id >= 0)) {
        enabled = OSDisableInterrupts();
        for (v = ax_used_list; GC_TAKEN(v != NULL); v = v->next) {
            if (GC_FALLS_THROUGH((v->flags & SMSTATE_MASK) != 0) && GC_FALLS_THROUGH(v->sfx_id == sfx_id))
                fade_voice_volume(v->vid, volume, frames);
        }
        OSRestoreInterrupts(enabled);
        return 1;
    }
    return 0;
}

/* Whether the sound effect `vid` still plays, by its sound in the synthesizer. */
static inline s32 is_voice_playing(s32 vid)
{
    s32 playing;
    s32 index = vid & ax_voice_mask;
    s32 enabled;
    PTR(HSD_AudioVoice) v;

    if (GC_TAKEN(vid < 0) || GC_FALLS_THROUGH(index > ax_voice_max)) {
        playing = 0;
    } else {
        enabled = OSDisableInterrupts();
        v = GC_ADDRESS_OF(ax_voices[index]);
        if (GC_TAKEN(v->vid != vid) || GC_FALLS_THROUGH((v->flags & SMSTATE_MASK) == 0)) {
            OSRestoreInterrupts(enabled);
            playing = 0;
        } else {
            playing = HSD_SynthSFXCheckPlaying(v->pid) != -1;
            OSRestoreInterrupts(enabled);
        }
    }
    return playing;
}

/* The number of copies of the sound effect `sfx_id` that play, -1 for a negative number. */
s32 HSD_AudioSFXCountPlaying(s32 sfx_id)
{
    s32 count = 0;
    s32 enabled;
    PTR(HSD_AudioVoice) v;
    s32 playing;

    if (GC_FALLS_THROUGH(sfx_id >= 0)) {
        enabled = OSDisableInterrupts();
        for (v = ax_used_list; GC_TAKEN(v != NULL); v = v->next) {
            if (GC_FALLS_THROUGH((v->flags & SMSTATE_MASK) != 0) && GC_FALLS_THROUGH(v->sfx_id == sfx_id)) {
                playing = is_voice_playing(v->vid);
                count += playing;
            }
        }
        OSRestoreInterrupts(enabled);
        return count;
    }
    return -1;
}

/* What the sound file holds at `offset` bytes from its start. */
#define FILE_AT(type, file, offset) GC_PTR_CAST(type, (file) + (offset))

/* Finds the five tables of a sound file, one after another, each a count then its words: the headers, the sequences,
 * the first sound effect of each group, the sound effects and a fifth table. The offsets that the second, fourth and
 * fifth tables hold become pointers. A table without entries is null. Returns 1. */
s32 HSD_AudioSetupSoundTables(PTR(BE(u8)) file)
{
    s32 offset = 0;
    s32 i;

    sound_header_count = *FILE_AT(BE(s32), file, offset);
    offset += 4;
    sound_header_table = GC_FALLS_THROUGH(sound_header_count != 0) ? FILE_AT(void, file, offset) : NULL;
    offset += sound_header_count * 4;

    sound_seq_count = *FILE_AT(BE(s32), file, offset);
    offset += 4;
    sound_seq_table = GC_FALLS_THROUGH(sound_seq_count != 0) ? FILE_AT(PTR(void), file, offset) : NULL;
    for (i = 0; GC_TAKEN(i < sound_seq_count); i++)
        RELOCATE(sound_seq_table[i], file);
    offset += sound_seq_count * 4;

    sound_group_count = *FILE_AT(BE(s32), file, offset);
    offset += 4;
    sound_group_offsets = GC_FALLS_THROUGH(sound_group_count != 0) ? FILE_AT(BE(u32), file, offset) : NULL;
    offset += sound_group_count * 4;

    sound_sfx_count = *FILE_AT(BE(s32), file, offset);
    offset += 4;
    sound_sfx_table = GC_FALLS_THROUGH(sound_sfx_count != 0) ? FILE_AT(PTR(void), file, offset) : NULL;
    for (i = 0; GC_TAKEN(i < sound_sfx_count); i++)
        RELOCATE(sound_sfx_table[i], file);
    offset += sound_sfx_count * 4;

    sound_bank_table3_count = *FILE_AT(BE(s32), file, offset);
    offset += 4;
    sound_bank_table3 = GC_FALLS_THROUGH(sound_bank_table3_count != 0) ? FILE_AT(PTR(void), file, offset) : NULL;
    for (i = 0; GC_TAKEN(i < sound_bank_table3_count); i++)
        RELOCATE(sound_bank_table3[i], file);
    return 1;
}

#if GC_ORIGINAL_COMPILER
/* The program streams: how many there are, and the synthesizer's sound of each (-1: none). Stream numbers start at
 * 1. */
s32 pstream_count = 1;
s32 pstream_ids[AUDIO_PSTREAM_MAX + 1] = { 0, -1, -1, -1, -1 };
#endif

/* Fades the volume of the program stream `number` (nothing for a wrong number). */
static inline void fade_stream_volume(s32 number, u8 volume, u16 frames)
{
    if (GC_TAKEN(number < 1) || GC_TAKEN(number > pstream_count))
        return;
    if (GC_FALLS_THROUGH(volume > AUDIO_VOLUME_MAX))
        volume = AUDIO_VOLUME_MAX;
    HSD_SynthSFXFadeVolume(pstream_ids[number], volume, frames, 1, 0);
}

/* Fades the volume of every program stream to `volume` in `frames` frames. Returns 1. */
s32 HSD_AudioPStreamFadeVolumeAll(u8 volume, u16 frames)
{
    s32 number;

    for (number = 1; GC_TAKEN(number <= pstream_count); number++)
        fade_stream_volume(number, volume, frames);
    return 1;
}

/* A change of pitch kept between nine octaves down and two up, in cents. */
#define PITCH_MIN (-10800)
#define PITCH_MAX 2400
#define PITCH_UNDER_MAX(cents) (GC_TAKEN((cents) >= PITCH_MAX) ? PITCH_MAX : (cents))
#define PITCH_IN_RANGE(cents)                                                                                          \
    (GC_FALLS_THROUGH(PITCH_UNDER_MAX(cents) < PITCH_MIN) ? PITCH_MIN : PITCH_UNDER_MAX(cents))

/* Changes the pitch of the program stream `number` by `cents` (nothing for a wrong number). */
static inline void set_stream_pitch(s32 number, s16 cents)
{
    if (GC_TAKEN(number < 1) || GC_TAKEN(number > pstream_count))
        return;
    HSD_SynthSFXSetPitchRatio(pstream_ids[number], 1,
                              GC_FRSP(pow(2.0, AXDRIVER_FDIVS((f32)PITCH_IN_RANGE(cents), 1200.0f))));
}

/* Changes the pitch of every program stream by `cents`. Returns 1. */
s32 HSD_AudioPStreamSetPitchAll(s16 cents)
{
    s32 number;

    for (number = 1; GC_TAKEN(number <= pstream_count); number++)
        set_stream_pitch(number, cents);
    return 1;
}

/* Whether a program stream is started. */
s32 HSD_AudioPStreamIsStarted(void)
{
    return HSD_SynthIsStreamStarted();
}

/* Sets the loop of the program stream `number` (nothing for a wrong number). */
static inline void set_stream_loop_range(s32 number, u32 loop_start, u32 loop_end)
{
    if (GC_TAKEN(number < 1) || GC_TAKEN(number > pstream_count))
        return;
    HSD_SynthStreamSetParams(pstream_ids[number], loop_start, loop_end);
}

/* Sets the loop of every program stream. Returns 1. */
s32 HSD_AudioPStreamSetLoopRangeAll(u32 loop_start, u32 loop_end)
{
    s32 number;

    for (number = 1; GC_TAKEN(number <= pstream_count); number++)
        set_stream_loop_range(number, loop_start, loop_end);
    return 1;
}
