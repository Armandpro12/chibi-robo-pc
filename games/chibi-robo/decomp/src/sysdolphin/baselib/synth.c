/* HSD sound synthesis (sysdolphin/baselib/synth.c): the sounds that play, each an entry of a table with its hardware
 * voices: their volumes and fades, their frequency ratio, and the volumes of the outputs of their voices (the mix),
 * which move toward their target a step at a time. Also the memory of the synthesizer, its banks of sounds, and the
 * functions the game gives it.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * synth_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (smallest attenuation, strings) are program data, defined for the original compiler only; clang reads the game's, in
 * its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: doldecomp/melee's
 * symbols (names only, project rules) for HSD_SynthSFXAllocateBank, HSD_SynthSFXUpdatePitch, HSD_SynthSFXSetPitchRatio
 * and HSD_SynthSFXUpdateMix, by role; the project's symbol supplement for HSD_SynthSFXGetPendingLoadCount,
 * HSD_SynthSFXUpdateVolume and the three HSD_SynthSFXSetDriver functions; this project, by effect, for the others
 * (HSD_SynthSFXCheckPlaying, HSD_SynthSFXClearMixes and
 * HSD_SynthSFXComputeMix among them) and for the inline functions. The code was written
 * from the disassembly of both versions (identical in US and PAL, the addresses aside). Assertion lines are the
 * original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "mtx.h"
#include "synth.h"

#if GC_ORIGINAL_COMPILER
/* The smallest attenuation, below which a sound is silent: -90.4 dB, in tenths of a decibel, 16.16 fixed point. */
s32 synth_volume_const = -904 * 65536;

/* Zero-initialised data of the unit. */
extern u32 synth_bank_first[SYNTH_BANK_MAX];
extern u32 synth_bank_starts[SYNTH_BANK_MAX + 1];
extern HSD_SynthNode synth_nodes[SYNTH_NODE_COUNT];
extern HSD_SynthAllocCallback synth_alloc_callback;
extern void* synth_free_callback;
extern s32 synth_bank_count;
extern s32 synth_load_requested;
extern s32 synth_load_done;
extern void* synth_inactivated_callback;
extern void* synth_master_clock_callback;
extern void* synth_pause_callback;
extern HSD_SynthNode* synth_volume_dirty_list;
extern HSD_SynthNode* synth_active_list;
extern HSD_SynthNode* synth_pitch_dirty_list;
extern HSD_SynthStream* synth_stream_list;
extern u32 synth_aram_limit;
extern s32 synth_output_mode;
extern f32 synth_pan_levels[SYNTH_LEVEL_COUNT];

/* Two tables of the unit's initialised data, too long to be written here: the original reaches them from the start of
 * that data. */
extern f32 synth_depth_levels[SYNTH_LEVEL_COUNT];
extern u8 synth_pan_delays[SYNTH_DELAY_COUNT];

/* Functions of other libraries this unit calls. */
void OSReport(const char* format, ...);
s32 OSDisableInterrupts(void);
s32 OSRestoreInterrupts(s32 enabled);
void AXSetVoiceState(AXVPB* voice, u16 state);
void AXSetVoiceMix(AXVPB* voice, AXVoiceMix* mix);
void AXSetVoiceSrcRatio(AXVPB* voice, f32 ratio);
void AXSetVoiceItdTarget(AXVPB* voice, u16 left_delay, u16 right_delay);
f64 log(f64 x);
f64 exp(f64 x);
void __assert(const char* file, s32 line, const char* expression);

/* A function given as a plain pointer, to store into a callback. */
#define FUNCTION_ARGUMENT(type, function) ((type)(function))
/* The conditions of two loops the original counts down with the CPU's counter: one it tests before the first turn, one
 * it always enters (the clang companion marks their branches). */
#define COUNTED_LOOP(index, count) ((index) < (count))
#define ENTERED_LOOP(index, count) ((index) < (count))
#endif

#define SYNTH_ASSERT_FAILED(line, expression) __assert(GC_TEXT(synth_file_synth_c, "synth.c"), line, expression)

/* Sets the functions that give and take back the memory of the synthesizer. */
void HSD_SynthSetHeapCallbacks(PTR(void) alloc, PTR(void) free)
{
    synth_alloc_callback = FUNCTION_ARGUMENT(HSD_SynthAllocCallback, alloc);
    synth_free_callback = free;
}

/* A block of `size` bytes of the game's audio memory; stops the game when there is none left. */
PTR(void) HSD_SynthAlloc(u32 size)
{
    PTR(void) p = synth_alloc_callback(size);

    if (GC_FALLS_THROUGH(p == NULL)) {
        OSReport(GC_TEXT(synth_audio_heap_overflow_size_u, "audio heap overflow. size = %u\n"), size);
        SYNTH_ASSERT_FAILED(174, GC_TEXT(synth_p, "p"));
    }
    return p;
}

/* The number of loads of sounds asked for and not finished. */
s32 HSD_SynthSFXGetPendingLoadCount(void)
{
    return synth_load_requested - synth_load_done;
}

/* Reserves `size` bytes of the audio memory after the last bank for a new one. Returns its number, -1 when there is no
 * bank or no memory left. */
s32 HSD_SynthSFXAllocateBank(u32 size)
{
    s32 bank = synth_bank_count;
    u32 end;

    if (GC_TAKEN(bank >= SYNTH_BANK_MAX) ||
        GC_FALLS_THROUGH((end = size + synth_bank_starts[bank]) > synth_aram_limit))
        return -1;
    synth_bank_first[bank] = synth_bank_starts[bank];
    synth_bank_starts[bank + 1] = end;
    synth_bank_count = bank + 1;
    return bank;
}

/* The entry of the sound `id`, null if that sound no longer has one. */
static inline PTR(HSD_SynthNode) find_node(s32 id)
{
    PTR(HSD_SynthNode) node = GC_ADDRESS_OF(synth_nodes[SYNTH_NODE_INDEX(id)]);

    if (GC_FALLS_THROUGH(id > 0) && GC_FALLS_THROUGH(node->id == id))
        return node;
    return NULL;
}

/* Whether the sound `id` still plays: returns `id`, or -1 once it ended or one of its voices stopped. */
s32 HSD_SynthSFXCheckPlaying(s32 id)
{
    s32 enabled = OSDisableInterrupts();
    PTR(HSD_SynthNode) node = find_node(id);
    s32 i;

    if (GC_FALLS_THROUGH(node != NULL)) {
        if (GC_FALLS_THROUGH((node->flags & SYNTH_NODE_ENDED) != 0)) {
            id = -1;
        } else if (GC_FALLS_THROUGH((node->flags & SYNTH_NODE_WAITS) == 0)) {
            for (i = 0; COUNTED_LOOP(i, node->voice_count); i++) {
                if (GC_FALLS_THROUGH(node->voices[i]->state == 0))
                    id = -1;
            }
        }
    } else {
        id = -1;
    }
    OSRestoreInterrupts(enabled);
    return id;
}

/* A volume (0 to 1) as an attenuation in tenths of a decibel, 16.16 fixed point: 200 * log10(level). */
static inline s32 level_to_attenuation(f32 level)
{
    s32 attenuation;

    if (GC_FALLS_THROUGH(level < 3.01995169e-05f))
        return synth_volume_const;
    if (GC_FALLS_THROUGH(level >= 1.0f))
        return 0;
    attenuation = GC_FCTIWZ(GC_FMUL(5692384.633202305, log(level)));
    if (GC_FALLS_THROUGH(attenuation < synth_volume_const))
        attenuation = synth_volume_const;
    return attenuation;
}

/* The volume (0 to 1) of an attenuation in tenths of a decibel, 16.16 fixed point. */
static inline f32 attenuation_to_level(s32 attenuation)
{
    if (GC_FALLS_THROUGH(attenuation <= synth_volume_const))
        return 0.0f;
    if (GC_FALLS_THROUGH(attenuation >= 0))
        return 1.0f;
    return GC_FRSP(exp(GC_FMUL(1.75673301162265e-07, attenuation)));
}

/* Fades one of the volumes of the sound `id` to `volume` in `frames` frames (at least 1). `flag` says which volume;
 * `curve` how `volume` is given and the shape of the fade: 0 to 255 and linear for SYNTH_FADE_LINEAR, otherwise tenths
 * of a decibel and linear in decibels. */
void HSD_SynthSFXFadeVolume(s32 id, s32 volume, s32 frames, s32 flag, s32 curve)
{
    s32 enabled = OSDisableInterrupts();
    PTR(HSD_SynthNode) node = find_node(id);
    s32 valid;
    s32 length;
    s32 changes;

    if (GC_FALLS_THROUGH(node != NULL)) {
        valid = GC_FALLS_THROUGH(flag >= 0) && GC_FALLS_THROUGH(flag < USERVOL_NUM);
        if (GC_FALLS_THROUGH(!valid))
            SYNTH_ASSERT_FAILED(2027, GC_TEXT(synth_flag_0_flag_uservol_num, "flag >= 0 && flag < USERVOL_NUM"));

        length = frames;
        changes = 0;
        if (GC_FALLS_THROUGH(length < 1))
            length = 1;
        if (GC_FALLS_THROUGH(curve == SYNTH_FADE_LINEAR)) {
            node->u.fader[flag].u.target_level = GC_FRSP(GC_FMUL(1.0 / 255.0, volume));
            if (GC_FALLS_THROUGH(node->u.fader[flag].level != node->u.fader[flag].u.target_level)) {
                node->u.fader[flag].frames = length;
                changes = 1;
            }
        } else {
            node->u.fader[flag].u.start_attenuation = level_to_attenuation(node->u.fader[flag].level);
            node->u.fader[flag].target_attenuation = volume << 16;
            if (GC_FALLS_THROUGH(node->u.fader[flag].level !=
                                 attenuation_to_level(node->u.fader[flag].target_attenuation))) {
                node->u.fader[flag].frames = length;
                changes = 1;
            }
        }
        node->u.fader[flag].curve = curve;
        if (GC_FALLS_THROUGH(changes != 0))
            GC_CALL(HSD_SynthSFXUpdateVolume)(node);
    }
    OSRestoreInterrupts(enabled);
}

/* Puts a rear entry in the list of those whose frequency ratio changed, unless it is there already. Only inlined in the
 * original. */
static inline void add_pitch_change(PTR(HSD_SynthNode) rear)
{
    PTR(HSD_SynthNode) listed;

    if (GC_FALLS_THROUGH(rear->id != SYNTH_REAR_ID))
        SYNTH_ASSERT_FAILED(2117, GC_TEXT(synth_rearentry_sfxid_2, "rearEntry->sfxID == -2"));
    for (listed = synth_pitch_dirty_list; GC_TAKEN(listed != NULL); listed = listed->link.next_pitch_change) {
        if (GC_TAKEN(listed == rear))
            return;
    }
    rear->link.next_pitch_change = synth_pitch_dirty_list;
    synth_pitch_dirty_list = rear;
}

/* Gives the voices of an entry its frequency ratio: the product of its three ratios, 0 when it is paused; for a rear
 * entry, the ratio stored in it, its voices then started if they are stopped. A sound with a rear entry stores its
 * ratio there. */
void HSD_SynthSFXUpdatePitch(PTR(HSD_SynthNode) node)
{
    f32 ratio;
    s32 i;

    if (GC_FALLS_THROUGH(node->id != SYNTH_REAR_ID)) {
        if (GC_FALLS_THROUGH((node->flags & SYNTH_NODE_PAUSED) != 0))
            ratio = 0.0f;
        else
            ratio = GC_FMULS(node->pitch_ratio[1], GC_FMULS(node->pitch, node->pitch_ratio[0]));
    } else {
        ratio = node->u.rear.pitch;
        if (GC_FALLS_THROUGH(node->voices[0]->state == 0)) {
            for (i = 0; GC_TAKEN(i < node->voice_count); i++)
                AXSetVoiceState(node->voices[i], AX_VOICE_RUN);
        }
    }

    if (GC_FALLS_THROUGH((node->flags & SYNTH_NODE_WAITS) == 0)) {
        for (i = 0; GC_TAKEN(i < node->voice_count); i++) {
            s32 sends_all = 0;

            /* AXSetVoiceSrcRatio asks for the rate only: keep a request for all the parameters. */
            if (GC_FALLS_THROUGH((node->voices[i]->sync & AX_SYNC_ALL_RATE_PARAMETERS) != 0))
                sends_all = 1;
            AXSetVoiceSrcRatio(node->voices[i], ratio);
            if (GC_FALLS_THROUGH(sends_all != 0)) {
                node->voices[i]->sync &= ~AX_SYNC_RATE;
                node->voices[i]->sync |= AX_SYNC_ALL_RATE_PARAMETERS;
            }
        }
    }

    if (GC_FALLS_THROUGH(node->id != SYNTH_REAR_ID) && GC_FALLS_THROUGH(node->rear_index != SYNTH_NO_REAR)) {
        PTR(HSD_SynthNode) rear = GC_ADDRESS_OF(synth_nodes[node->rear_index]);

        if (GC_FALLS_THROUGH(rear->id != SYNTH_REAR_ID))
            SYNTH_ASSERT_FAILED(2159, GC_TEXT(synth_rearentry_sfxid_2, "rearEntry->sfxID == -2"));
        rear->u.rear.pitch = ratio;
        add_pitch_change(rear);
    }
}

/* Sets one of the two frequency ratios (`flag`: 0 or 1) of the sound `id`, and gives the result to its voices. */
void HSD_SynthSFXSetPitchRatio(s32 id, s32 flag, f32 ratio)
{
    s32 enabled = OSDisableInterrupts();
    PTR(HSD_SynthNode) node = find_node(id);
    s32 valid;

    if (GC_FALLS_THROUGH(node != NULL) && GC_FALLS_THROUGH((node->flags & SYNTH_NODE_ENDED) == 0)) {
        /* one unsigned comparison in the original */
        valid = GC_TAKEN(flag == 0 || flag == 1) ? 1 : 0;
        if (GC_FALLS_THROUGH(!valid))
            SYNTH_ASSERT_FAILED(2186, GC_TEXT(synth_flag_0_flag_1, "flag == 0 || flag == 1"));
        node->pitch_ratio[flag] = ratio;
        GC_CALL(HSD_SynthSFXUpdatePitch)(node);
    }
    OSRestoreInterrupts(enabled);
}

/* Puts an entry in the list of those whose volume has to be computed again, unless it is there already or waits for its
 * data. */
void HSD_SynthSFXUpdateVolume(PTR(HSD_SynthNode) node)
{
    s32 enabled = OSDisableInterrupts();

    if (GC_FALLS_THROUGH(node->volume_changes == 0) && GC_FALLS_THROUGH((node->flags & SYNTH_NODE_WAITS) == 0)) {
        node->volume_changes = 1;
        node->next_volume_change = synth_volume_dirty_list;
        synth_volume_dirty_list = node;
    }
    OSRestoreInterrupts(enabled);
}

/* The entries that hold a mix of a sound: its own, and its rear entry if it has one. */
#define MIX_COUNT(node) (((node)->rear_index != SYNTH_NO_REAR) + 1)

/* A mix moves by at most MIX_STEP_MAX per sample, for the samples of one frame of the audio library. */
#define MIX_FRAME_SAMPLES 160
#define MIX_STEP_MAX 20

/* Moves the volume of one output toward its target, and gives the audio library the volume it starts from and the step
 * per sample. Returns 1 while it moves, 0 once it is less than one step away (it then takes the target's value). */
static inline s32 step_output(PTR(BE(u16)) volume, PTR(BE(u16)) target, PTR(AXVoiceOutput) voice)
{
    s16 step = (*target - *volume) / MIX_FRAME_SAMPLES;

    if (GC_FALLS_THROUGH(step > MIX_STEP_MAX))
        step = MIX_STEP_MAX;
    else if (GC_FALLS_THROUGH(step < -MIX_STEP_MAX))
        step = -MIX_STEP_MAX;
    voice->delta = step;
    if (GC_FALLS_THROUGH(step != 0)) {
        voice->volume = *volume;
        *volume = *volume + step * MIX_FRAME_SAMPLES;
        return 1;
    }
    *volume = voice->volume = *target;
    return 0;
}

/* One step of the mix of every entry that has one to change, given to its voices; an entry whose mixes all reached
 * their target leaves the list. The rear entry of a sound with one voice then takes the next mix asked for, if any. */
void HSD_SynthSFXUpdateAllMix(void)
{
    GC_GUEST_LOCAL(AXVoiceMix, voice_mix);
    PTR(HSD_SynthNode) node;
    s32 i;
    s32 part;
    s32 changes;
    s32 moves;
    s32 enabled;
    PTR(PTR(HSD_SynthNode)) link;
    PTR(HSD_SynthNode) source;
    PTR(BE(u16)) volume;
    PTR(BE(u16)) target;
    PTR(AXVoiceOutput) voice_output;
    s32 output;

    enabled = OSDisableInterrupts();
    link = GC_ADDRESS_OF(synth_active_list);
    while (GC_TAKEN((node = *link) != NULL)) {
        changes = 0;
        for (part = 0; GC_TAKEN(part < MIX_COUNT(node)); part++) {
            if (GC_FALLS_THROUGH(part == 0))
                source = node;
            else
                source = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
            for (i = 0; GC_TAKEN(i < node->voice_count); i++) {
                PTR(AXVPB) voice = source->voices[i];

                if (GC_FALLS_THROUGH(i == 1))
                    source = GC_ADDRESS_OF(synth_nodes[voice->user_context]);
                volume = GC_ADDRESS_OF(source->mix.left);
                target = GC_ADDRESS_OF(source->target_mix.left);
                voice_output = GC_ADDRESS_OF(voice_mix.left);
                moves = 0;
                for (output = 0; ENTERED_LOOP(output, SYNTH_MIX_OUTPUTS); output++) {
                    moves |= step_output(volume, target, voice_output);
                    volume++;
                    target++;
                    voice_output++;
                }
                changes |= moves;
                AXSetVoiceMix(voice, GC_ADDRESS_OF(voice_mix));
                if (GC_FALLS_THROUGH(part == 1) && GC_FALLS_THROUGH(node->voice_count == 1) &&
                    GC_FALLS_THROUGH(source->u.rear.mix_id != source->u.rear.next_mix_id) &&
                    GC_FALLS_THROUGH(moves == 0)) {
                    source->target_mix = source->u.rear.next_mix;
                    source->u.rear.mix_id = source->u.rear.next_mix_id;
                    HSD_SynthSFXUpdateVolume(*link);
                    changes = 1;
                    i--; /* the same voice again, toward its new target */
                }
            }
        }
        if (GC_FALLS_THROUGH(changes == 0)) {
            *link = node->next_mix_change;
            node->mix_changes = 0;
        } else {
            link = GC_ADDRESS_OF(node->next_mix_change);
        }
    }
    OSRestoreInterrupts(enabled);
}

/* Gives the voices of an entry its target mix at once, and takes the entry out of the list of those whose mix changes
 * (nothing if it is not there). */
void HSD_SynthSFXUpdateMix(PTR(HSD_SynthNode) node)
{
    GC_GUEST_LOCAL(AXVoiceMix, voice_mix);
    PTR(PTR(HSD_SynthNode)) link = GC_ADDRESS_OF(synth_active_list);
    PTR(HSD_SynthNode) source;
    s32 i;
    s32 part;
    PTR(HSD_SynthNode) listed;
    PTR(BE(u16)) target;
    PTR(AXVoiceOutput) voice_output;
    s32 output;

    while (GC_TAKEN((listed = *link) != NULL)) {
        if (GC_FALLS_THROUGH(node == listed)) {
            for (part = 0; GC_TAKEN(part < MIX_COUNT(node)); part++) {
                if (GC_FALLS_THROUGH(part == 0))
                    source = node;
                else
                    source = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
                for (i = 0; GC_TAKEN(i < node->voice_count); i++) {
                    PTR(AXVPB) voice = source->voices[i];

                    if (GC_FALLS_THROUGH(i == 1))
                        source = GC_ADDRESS_OF(synth_nodes[voice->user_context]);
                    target = GC_ADDRESS_OF(source->target_mix.left);
                    voice_output = GC_ADDRESS_OF(voice_mix.left);
                    for (output = 0; output < SYNTH_MIX_OUTPUTS; output++) {
                        voice_output->volume = *target;
                        voice_output->delta = 0;
                        target++;
                        voice_output++;
                    }
                    source->mix = source->target_mix;
                    AXSetVoiceMix(voice, GC_ADDRESS_OF(voice_mix));
                }
            }
            *link = node->next_mix_change;
            node->mix_changes = 0;
            break;
        }
        link = GC_ADDRESS_OF(listed->next_mix_change);
    }
}

/* Silences every output of a mix. */
#define CLEAR_MIX(mix)                                                                                                 \
    ((mix).left = 0, (mix).right = 0, (mix).aux_a_left = 0, (mix).aux_a_right = 0, (mix).aux_b_left = 0,               \
     (mix).aux_b_right = 0, (mix).aux_b_surround = 0, (mix).surround = 0, (mix).aux_a_surround = 0)

/* Silences the mixes of an entry and of its rear entry: the volumes given to the voices, their targets and, for the
 * rear entry, the next mix. The voices are not told. */
void HSD_SynthSFXClearMixes(PTR(HSD_SynthNode) node)
{
    PTR(HSD_SynthNode) source;
    s32 part;

    for (part = 0; GC_TAKEN(part < MIX_COUNT(node)); part++) {
        if (GC_FALLS_THROUGH(part == 0))
            source = node;
        else
            source = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
        CLEAR_MIX(source->mix);
        CLEAR_MIX(source->target_mix);
        if (GC_FALLS_THROUGH(part != 0)) {
            source->u.rear.mix_id = 0;
            CLEAR_MIX(source->u.rear.next_mix);
        }
    }
}

/* The volume of an output, in the sound processor's unit, from its two factors; the second one is for the factors in
 * double precision. */
#define OUTPUT_VOLUME(level, factor) GC_FCTIWZ(GC_FMULS(32767.0f, GC_FMULS(level, factor)))
#define OUTPUT_VOLUME_D(level, factor) GC_FCTIWZ(GC_FMUL(32767.0, GC_FMUL(level, factor)))

/* Silences the outputs of the two sides, direct and of the effect buses. */
#define CLEAR_SIDES(mix)                                                                                               \
    ((mix)->left = 0, (mix)->right = 0, (mix)->aux_a_left = 0, (mix)->aux_a_right = 0, (mix)->aux_b_left = 0,          \
     (mix)->aux_b_right = 0)

/* The entry that holds the mix of the second voice of `node`. */
#define SECOND_VOICE_NODE(node) GC_ADDRESS_OF(synth_nodes[(node)->voices[1]->user_context])

/* Whether the output mode tells the front from the back. One unsigned comparison, then one, in the original. */
#define MODE_HAS_DEPTH()                                                                                               \
    (GC_TAKEN(synth_output_mode == SYNTH_OUTPUT_SURROUND || synth_output_mode == SYNTH_OUTPUT_FOUR_SPEAKERS) ||        \
     GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_REAR_ENTRY))

/* Sets the variable `pan` to the place of a sound between the two sides, 0 to SYNTH_PAN_MAX. */
#define COMPUTE_PAN(pan, node)                                                                                         \
    pan = (node)->pan_offset - SYNTH_PAN_CENTER;                                                                       \
    pan = (node)->pan + pan;                                                                                           \
    if (GC_FALLS_THROUGH(pan < 0))                                                                                     \
        pan = 0;                                                                                                       \
    if (GC_FALLS_THROUGH(pan > SYNTH_PAN_MAX))                                                                         \
        pan = SYNTH_PAN_MAX

/* The place of a sound between the back and the front, 0 to SYNTH_DEPTH_FRONT. The inline functions that follow are
 * named by their effect [hypothesis]. */
static inline s32 depth_of(PTR(HSD_SynthNode) node)
{
    s32 depth = node->depth + node->depth_offset;

    if (GC_FALLS_THROUGH(depth > SYNTH_DEPTH_FRONT))
        depth = SYNTH_DEPTH_FRONT;
    return depth;
}

/* Gives an entry, and the one of its second voice, their target mix at once. The rear entry of a sound also takes the
 * mix it was asked for. */
static inline void reach_target_mix(PTR(HSD_SynthNode) node)
{
    PTR(HSD_SynthNode) second;
    PTR(HSD_SynthNode) rear;

    node->mix = node->target_mix;
    if (GC_FALLS_THROUGH(node->voice_count == 2)) {
        second = SECOND_VOICE_NODE(node);
        second->mix = second->target_mix;
    }
    if (GC_FALLS_THROUGH(node->rear_index != SYNTH_NO_REAR)) {
        rear = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
        if (GC_FALLS_THROUGH(rear->id != SYNTH_REAR_ID))
            SYNTH_ASSERT_FAILED(3061, GC_TEXT(synth_rearentry_sfxid_2, "rearEntry->sfxID == -2"));
        if (GC_FALLS_THROUGH(rear->u.rear.mix_id != rear->u.rear.next_mix_id)) {
            rear->u.rear.mix_id = rear->u.rear.next_mix_id;
            rear->target_mix = rear->u.rear.next_mix;
        }
        rear->mix = rear->target_mix;
        if (GC_FALLS_THROUGH(rear->voice_count == 2)) {
            rear = SECOND_VOICE_NODE(rear);
            if (GC_FALLS_THROUGH(rear->id != SYNTH_SECOND_REAR_ID))
                SYNTH_ASSERT_FAILED(3069, GC_TEXT(synth_rearentry_sfxid_3, "rearEntry->sfxID == -3"));
            rear->mix = rear->target_mix;
        }
    }
}

/* Puts an entry in the list of those whose mix moves toward its target, unless it is there already or waits for its
 * data. */
static inline void add_mix_change(PTR(HSD_SynthNode) node)
{
    s32 enabled = OSDisableInterrupts();

    if (GC_FALLS_THROUGH(node->mix_changes == 0) && GC_FALLS_THROUGH((node->flags & SYNTH_NODE_WAITS) == 0)) {
        node->mix_changes = 1;
        node->next_mix_change = synth_active_list;
        synth_active_list = node;
    }
    OSRestoreInterrupts(enabled);
}

/* Computes the target mix of a sound from its place and its levels, for the output mode in use, and starts its move:
 * gradual when `gradual` is not 0, otherwise the mix takes the target's value at once. In the mode with delays, the
 * side away from the sound is also delayed.
 *
 * NonMatching (CodeWarrior): the original reaches two tables and the texts from the start of the unit's initialised
 * data, which this source does not define; a few values are in other registers, and some products have their factors
 * swapped. */
void HSD_SynthSFXComputeMix(PTR(HSD_SynthNode) node, s32 gradual)
{
    s32 right_delay;
    s32 left_delay;
    s32 pan;
    s32 i;

    if (GC_FALLS_THROUGH(node->voice_count == 1)) {
        PTR(HSD_SynthNode) rear;
        PTR(HSD_SynthMix) mix;
        f32 back;
        f32 front;
        f32 right;
        f32 left;
        f32 back_left;
        f32 back_right;
        s32 depth;
        s32 place;

        COMPUTE_PAN(pan, node);
        if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_MONO))
            pan = SYNTH_PAN_CENTER;
        left = synth_pan_levels[SYNTH_PAN_MAX - pan];
        right = synth_pan_levels[pan];

        if (MODE_HAS_DEPTH()) {
            depth = depth_of(node);
            front = synth_depth_levels[depth];
            back = synth_depth_levels[SYNTH_DEPTH_FRONT - depth];
            if (GC_FALLS_THROUGH(depth > 0)) {
                /* at the back, the sound stays nearer to the center: 60 to 194 */
                place = GC_FCTIWZ(MTX_FMADDS(0.52755904f, (f32)pan, 60.0f));
                back_right = synth_pan_levels[place];
                back_left = synth_pan_levels[SYNTH_PAN_MAX - place];
            } else {
                back_left = back_right = 0.0f;
            }
        } else {
            front = 1.0f;
            back = 0.0f;
        }

        if (GC_FALLS_THROUGH(node->rear_index != SYNTH_NO_REAR)) {
            rear = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
            if (GC_FALLS_THROUGH(rear->id != SYNTH_REAR_ID))
                SYNTH_ASSERT_FAILED(2656, GC_TEXT(synth_rearentry_sfxid_2, "rearEntry->sfxID == -2"));
            if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_REAR_ENTRY)) {
                /* The rear entry has one voice, for one side: the louder one, by as much as it is louder; what the
                 * sides have in common goes to the surround output. When the side changes, its mix is first brought to
                 * silence, and the new one waits (HSD_SynthSFXUpdateAllMix). */
                f32 difference;

                mix = GC_ADDRESS_OF(rear->target_mix);
                if (GC_FALLS_THROUGH(back_left >= back_right)) {
                    rear->u.rear.next_mix_id = 0;
                    if (GC_FALLS_THROUGH(rear->u.rear.mix_id == 1)) {
                        CLEAR_SIDES(mix);
                        mix = GC_ADDRESS_OF(rear->u.rear.next_mix);
                    }
                    difference = GC_FMULS(back, GC_FSUBS(back_left, back_right));
                    back = GC_FMULS(back, back_right);
                    mix->left = OUTPUT_VOLUME(node->direct_level, difference);
                    mix->right = 0;
                    mix->aux_a_left = OUTPUT_VOLUME(node->aux_a_level, difference);
                    mix->aux_a_right = 0;
                    mix->aux_b_left = OUTPUT_VOLUME(node->aux_b_level, difference);
                    mix->aux_b_right = 0;
                } else {
                    rear->u.rear.next_mix_id = 1;
                    if (GC_FALLS_THROUGH(rear->u.rear.mix_id == 0)) {
                        CLEAR_SIDES(mix);
                        mix = GC_ADDRESS_OF(rear->u.rear.next_mix);
                    }
                    difference = GC_FMULS(back, GC_FSUBS(back_right, back_left));
                    back = GC_FMULS(back, back_left);
                    mix->left = 0;
                    mix->right = OUTPUT_VOLUME(node->direct_level, difference);
                    mix->aux_a_left = 0;
                    mix->aux_a_right = OUTPUT_VOLUME(node->aux_a_level, difference);
                    mix->aux_b_left = 0;
                    mix->aux_b_right = OUTPUT_VOLUME(node->aux_b_level, difference);
                }
            } else {
                CLEAR_SIDES(GC_ADDRESS_OF(rear->target_mix));
                if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_SURROUND))
                    back = GC_FMULS(back, 0.7071678f);
            }
        } else if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_SURROUND)) {
            back = GC_FMULS(back, 0.7071678f);
        }

        if (GC_FALLS_THROUGH(synth_output_mode != SYNTH_OUTPUT_FOUR_SPEAKERS)) {
            f32 front_left = GC_FMULS(left, front);
            f32 front_right = GC_FMULS(right, front);

            node->target_mix.left = OUTPUT_VOLUME(node->direct_level, front_left);
            node->target_mix.right = OUTPUT_VOLUME(node->direct_level, front_right);
            node->target_mix.surround = OUTPUT_VOLUME(back, node->direct_level);
            node->target_mix.aux_a_left = OUTPUT_VOLUME(node->aux_a_level, front_left);
            node->target_mix.aux_a_right = OUTPUT_VOLUME(node->aux_a_level, front_right);
            node->target_mix.aux_a_surround = OUTPUT_VOLUME(back, node->aux_a_level);
            node->target_mix.aux_b_left = OUTPUT_VOLUME(node->aux_b_level, front_left);
            node->target_mix.aux_b_right = OUTPUT_VOLUME(node->aux_b_level, front_right);
            node->target_mix.aux_b_surround = OUTPUT_VOLUME(back, node->aux_b_level);
        } else {
            /* The effect bus B carries the two speakers at the back; the surround outputs of the two buses carry the
             * effect bus A of these speakers. */
            f32 front_left = GC_FMULS(left, front);
            f32 front_right = GC_FMULS(right, front);
            f32 rear_left = GC_FMULS(back_left, back);
            f32 rear_right = GC_FMULS(back_right, back);

            node->target_mix.left = OUTPUT_VOLUME(node->direct_level, front_left);
            node->target_mix.right = OUTPUT_VOLUME(node->direct_level, front_right);
            node->target_mix.aux_b_left = OUTPUT_VOLUME(node->direct_level, rear_left);
            node->target_mix.aux_b_right = OUTPUT_VOLUME(node->direct_level, rear_right);
            node->target_mix.aux_a_left = OUTPUT_VOLUME(node->aux_a_level, front_left);
            node->target_mix.aux_a_right = OUTPUT_VOLUME(node->aux_a_level, front_right);
            node->target_mix.aux_a_surround = OUTPUT_VOLUME(node->aux_a_level, rear_left);
            node->target_mix.aux_b_surround = OUTPUT_VOLUME(node->aux_a_level, rear_right);
            node->target_mix.surround = 0;
        }
    } else {
        /* two voices, the left side of the sound and its right side, and the two voices of its rear entry */
        PTR(HSD_SynthNode) rear;
        PTR(HSD_SynthMix) mix;
        f32 back;
        f32 front;
        f32 right;
        f32 left;
        s32 depth;

        COMPUTE_PAN(pan, node);
        if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_MONO))
            pan = SYNTH_PAN_CENTER;
        /* each voice keeps its whole level until the sound goes to the other side */
        if (GC_FALLS_THROUGH(pan <= SYNTH_PAN_CENTER))
            left = 1.0f;
        else
            left = synth_pan_levels[SYNTH_PAN_MAX - (pan - SYNTH_PAN_CENTER) * 2];
        if (GC_FALLS_THROUGH(pan >= SYNTH_PAN_CENTER))
            right = 1.0f;
        else
            right = synth_pan_levels[pan * 2];

        if (MODE_HAS_DEPTH()) {
            depth = depth_of(node);
            front = synth_depth_levels[depth];
            back = synth_depth_levels[SYNTH_DEPTH_FRONT - depth];
        } else {
            front = 1.0f;
            back = 0.0f;
        }

        if (GC_FALLS_THROUGH(node->rear_index != SYNTH_NO_REAR)) {
            rear = GC_ADDRESS_OF(synth_nodes[node->rear_index]);
            if (GC_FALLS_THROUGH(rear->id != SYNTH_REAR_ID))
                SYNTH_ASSERT_FAILED(2835, GC_TEXT(synth_rearentry_sfxid_2, "rearEntry->sfxID == -2"));
            if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_REAR_ENTRY)) {
                f64 rear_left = GC_FMUL(GC_FMUL(0.38, left), back);
                f64 rear_right = GC_FMUL(GC_FMUL(0.38, right), back);

                rear->target_mix.left = OUTPUT_VOLUME_D(node->direct_level, rear_left);
                rear->target_mix.right = 0;
                rear->target_mix.aux_a_left = OUTPUT_VOLUME_D(node->aux_a_level, rear_left);
                rear->target_mix.aux_a_right = 0;
                rear->target_mix.aux_b_left = OUTPUT_VOLUME_D(node->aux_b_level, rear_left);
                rear->target_mix.aux_b_right = 0;
                mix = GC_ADDRESS_OF(SECOND_VOICE_NODE(rear)->target_mix);
                mix->left = 0;
                mix->right = OUTPUT_VOLUME_D(node->direct_level, rear_right);
                mix->aux_a_left = 0;
                mix->aux_a_right = OUTPUT_VOLUME_D(node->aux_a_level, rear_right);
                mix->aux_b_left = 0;
                mix->aux_b_right = OUTPUT_VOLUME_D(node->aux_b_level, rear_right);
                back = GC_FRSP(GC_FMUL(back, 0.49));
            } else {
                CLEAR_SIDES(GC_ADDRESS_OF(rear->target_mix));
                mix = GC_ADDRESS_OF(SECOND_VOICE_NODE(rear)->target_mix);
                CLEAR_SIDES(mix);
                if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_SURROUND))
                    back = GC_FMULS(back, 0.5f);
            }
        } else if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_SURROUND)) {
            back = GC_FMULS(back, 0.5f);
        }

        mix = GC_ADDRESS_OF(SECOND_VOICE_NODE(node)->target_mix);
        if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_MONO)) {
            f32 half_left = GC_FMULS(left, 0.5f);
            f32 half_right = GC_FMULS(right, 0.5f);

            node->target_mix.left = OUTPUT_VOLUME(half_left, node->direct_level);
            node->target_mix.right = OUTPUT_VOLUME(half_left, node->direct_level);
            node->target_mix.aux_a_left = OUTPUT_VOLUME(half_left, node->aux_a_level);
            node->target_mix.aux_a_right = OUTPUT_VOLUME(half_left, node->aux_a_level);
            node->target_mix.aux_b_left = OUTPUT_VOLUME(half_left, node->aux_b_level);
            node->target_mix.aux_b_right = OUTPUT_VOLUME(half_left, node->aux_b_level);
            node->target_mix.surround = 0;
            node->target_mix.aux_a_surround = 0;
            node->target_mix.aux_b_surround = 0;
            mix->left = OUTPUT_VOLUME(half_right, node->direct_level);
            mix->right = OUTPUT_VOLUME(half_right, node->direct_level);
            mix->aux_a_left = OUTPUT_VOLUME(half_right, node->aux_a_level);
            mix->aux_a_right = OUTPUT_VOLUME(half_right, node->aux_a_level);
            mix->aux_b_left = OUTPUT_VOLUME(half_right, node->aux_b_level);
            mix->aux_b_right = OUTPUT_VOLUME(half_right, node->aux_b_level);
            mix->surround = 0;
            mix->aux_a_surround = 0;
            mix->aux_b_surround = 0;
        } else if (GC_FALLS_THROUGH(synth_output_mode != SYNTH_OUTPUT_FOUR_SPEAKERS)) {
            f32 front_left = GC_FMULS(left, front);
            f32 back_left = GC_FMULS(left, back);
            f32 front_right = GC_FMULS(right, front);
            f32 back_right = GC_FMULS(right, back);

            node->target_mix.left = OUTPUT_VOLUME(node->direct_level, front_left);
            node->target_mix.aux_a_left = OUTPUT_VOLUME(node->aux_a_level, front_left);
            node->target_mix.aux_b_left = OUTPUT_VOLUME(node->aux_b_level, front_left);
            node->target_mix.right = 0;
            node->target_mix.aux_a_right = 0;
            node->target_mix.aux_b_right = 0;
            node->target_mix.surround = OUTPUT_VOLUME(node->direct_level, back_left);
            node->target_mix.aux_a_surround = OUTPUT_VOLUME(node->aux_a_level, back_left);
            node->target_mix.aux_b_surround = OUTPUT_VOLUME(node->aux_b_level, back_left);
            mix->left = 0;
            mix->aux_a_left = 0;
            mix->aux_b_left = 0;
            mix->right = OUTPUT_VOLUME(node->direct_level, front_right);
            mix->aux_a_right = OUTPUT_VOLUME(node->aux_a_level, front_right);
            mix->aux_b_right = OUTPUT_VOLUME(node->aux_b_level, front_right);
            mix->surround = OUTPUT_VOLUME(node->direct_level, back_right);
            mix->aux_a_surround = OUTPUT_VOLUME(node->aux_a_level, back_right);
            mix->aux_b_surround = OUTPUT_VOLUME(node->aux_b_level, back_right);
        } else {
            /* the outputs of the speakers at the back: see above; each voice goes to both, more to its own */
            f32 front_left = GC_FMULS(left, front);
            f64 left_to_left = GC_FMUL(GC_FMUL(0.87, left), back);
            f64 left_to_right = GC_FMUL(GC_FMUL(0.49, left), back);
            f32 front_right = GC_FMULS(right, front);
            f64 right_to_left = GC_FMUL(GC_FMUL(0.49, right), back);
            f64 right_to_right = GC_FMUL(GC_FMUL(0.87, right), back);

            node->target_mix.left = OUTPUT_VOLUME(node->direct_level, front_left);
            node->target_mix.right = 0;
            node->target_mix.aux_b_left = OUTPUT_VOLUME_D(node->direct_level, left_to_left);
            node->target_mix.aux_b_right = OUTPUT_VOLUME_D(node->direct_level, left_to_right);
            node->target_mix.aux_a_left = OUTPUT_VOLUME(node->aux_a_level, front_left);
            node->target_mix.aux_a_right = 0;
            node->target_mix.aux_a_surround = OUTPUT_VOLUME_D(node->aux_a_level, left_to_left);
            node->target_mix.aux_b_surround = OUTPUT_VOLUME_D(node->aux_a_level, left_to_right);
            node->target_mix.surround = 0;
            mix->left = 0;
            mix->right = OUTPUT_VOLUME(node->direct_level, front_right);
            mix->aux_b_left = OUTPUT_VOLUME_D(node->direct_level, right_to_left);
            mix->aux_b_right = OUTPUT_VOLUME_D(node->direct_level, right_to_right);
            mix->aux_a_left = 0;
            mix->aux_a_right = OUTPUT_VOLUME(node->aux_a_level, front_right);
            mix->aux_a_surround = OUTPUT_VOLUME_D(node->aux_a_level, right_to_left);
            mix->aux_b_surround = OUTPUT_VOLUME_D(node->aux_a_level, right_to_right);
            mix->surround = 0;
        }
    }

    if (GC_FALLS_THROUGH(gradual == 0))
        reach_target_mix(node);
    add_mix_change(node);

    right_delay = 0;
    left_delay = 0;
    if (GC_FALLS_THROUGH(synth_output_mode == SYNTH_OUTPUT_DELAY) && GC_FALLS_THROUGH(node->voice_count == 1) &&
        GC_FALLS_THROUGH(node->delays_sides != 0)) {
        PTR(BE(u8)) delays = GC_ADDRESS_OF(synth_pan_delays[0]);

        COMPUTE_PAN(pan, node);
        if (GC_FALLS_THROUGH(pan < SYNTH_PAN_CENTER))
            left_delay = delays[SYNTH_PAN_CENTER - 1 - pan];
        else
            /* in the center, this reads the byte before the table, as the original does */
            right_delay = delays[pan - (SYNTH_PAN_CENTER + 1)];
    }
    for (i = 0; GC_TAKEN(i < node->voice_count); i++) {
        if (GC_FALLS_THROUGH(node->voices[i]->delays_sides == 1)) {
            if (GC_TAKEN((node->voices[i]->sync & AX_SYNC_ALL_DELAY_PARAMETERS) != 0) ||
                GC_FALLS_THROUGH(gradual == 0)) {
                AXSetVoiceItdTarget(node->voices[i], left_delay, right_delay);
                node->voices[i]->right_delay = right_delay;
                node->voices[i]->left_delay = left_delay;
                node->voices[i]->sync &= ~AX_SYNC_DELAY_TARGET;
                node->voices[i]->sync |= AX_SYNC_ALL_DELAY_PARAMETERS;
            } else {
                AXSetVoiceItdTarget(node->voices[i], left_delay, right_delay);
            }
        }
    }
}

/* Sets the function called when a sound ends [hypothesis on when: from its name; not called here]. */
void HSD_SynthSFXSetDriverInactivatedCallback(PTR(void) callback)
{
    synth_inactivated_callback = callback;
}

/* Sets the function called at each tick of the synthesizer [hypothesis on when: from its name; not called here]. */
void HSD_SynthSFXSetDriverMasterClockCallback(PTR(void) callback)
{
    synth_master_clock_callback = callback;
}

/* Sets the function called when the sounds pause [hypothesis on when: from its name; not called here]. */
void HSD_SynthSFXSetDriverPauseCallback(PTR(void) callback)
{
    synth_pause_callback = callback;
}

/* Whether at least one stream is started. */
s32 HSD_SynthIsStreamStarted(void)
{
    return synth_stream_list != NULL;
}

/* Sets the two ends of the loop of the stream that the sound `id` plays (nothing if it plays none). */
void HSD_SynthStreamSetParams(s32 id, u32 loop_start, u32 loop_end)
{
    s32 enabled = OSDisableInterrupts();
    PTR(HSD_SynthNode) node = find_node(id);

    if (GC_FALLS_THROUGH(node != NULL) && GC_FALLS_THROUGH(node->link.stream != NULL)) {
        node->link.stream->loop_start = loop_start;
        node->link.stream->loop_end = loop_end;
    }
    OSRestoreInterrupts(enabled);
}
