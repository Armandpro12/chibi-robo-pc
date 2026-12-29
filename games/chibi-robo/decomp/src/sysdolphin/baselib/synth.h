/* HSD sound synthesis (sysdolphin, synth.c): types of the unit, shared by synth.c and its clang companion
 * synth_exports.cpp.
 *
 * AXVPB is the audio library's name of its voice record; the other names are this project's, from what the unit does
 * with each field [hypothesis], except where the unit's assertions give them (USERVOL_NUM, "rear entry"). Layouts read
 * in this game's code (both versions): offsets checked by static asserts in synth_exports.cpp. */
#ifndef HSD_SYNTH_H
#define HSD_SYNTH_H

#include "decomp/gcsrc.h"

/* A hardware voice of the audio library (AXVPB), up to the fields used here. */
typedef struct AXVPB {
    BE(u32) fields_not_used_here[6];
    BE(u32) user_context; /* set by the synthesizer: index of the node that holds the mix of this voice */
    BE(u32) sync;         /* parameters to send to the sound processor */
    BE(u8) fields_not_used_here_b[0x126];
    BE(u16) state; /* 0: stopped */
    BE(u8) fields_not_used_here_c[0x26];
    BE(u16) delays_sides; /* 1: one side of the voice can be delayed from the other [hypothesis on the four] */
    BE(u16) fields_not_used_here_d[2];
    BE(u16) left_delay; /* the delay of each side now; AXSetVoiceItdTarget sets those they move toward */
    BE(u16) right_delay;
} AXVPB;

/* `sync` of a voice [hypothesis on the meaning]: all its sampling-rate parameters are to be sent; its rate only. */
enum { AX_SYNC_ALL_RATE_PARAMETERS = 0x40000, AX_SYNC_RATE = 0x80000 };

/* The same for the delays of the sides: all the parameters; the delays to move toward only [hypothesis]. */
enum { AX_SYNC_ALL_DELAY_PARAMETERS = 0x20, AX_SYNC_DELAY_TARGET = 0x40 };

/* State of a voice that plays (AXSetVoiceState). */
enum { AX_VOICE_RUN = 1 };

/* Outputs of a voice: left, right and surround, each also for the two effect buses [hypothesis on the order: the audio
 * library's]. A mix gives the volume of each; the step of a mix walks its fields as SYNTH_MIX_OUTPUTS volumes. */
#define SYNTH_MIX_OUTPUTS 9

/* One output of a voice, for the audio library: its volume, and what is added to it at each sample. */
typedef struct AXVoiceOutput {
    BE(u16) volume;
    BE(s16) delta;
} AXVoiceOutput;

/* The mix of a voice as the audio library takes it. */
typedef struct AXVoiceMix {
    AXVoiceOutput left;
    AXVoiceOutput right;
    AXVoiceOutput aux_a_left;
    AXVoiceOutput aux_a_right;
    AXVoiceOutput aux_b_left;
    AXVoiceOutput aux_b_right;
    AXVoiceOutput aux_b_surround;
    AXVoiceOutput surround;
    AXVoiceOutput aux_a_surround;
} AXVoiceMix;

/* The volume of each output of a voice. */
typedef struct HSD_SynthMix {
    BE(u16) left;
    BE(u16) right;
    BE(u16) aux_a_left;
    BE(u16) aux_a_right;
    BE(u16) aux_b_left;
    BE(u16) aux_b_right;
    BE(u16) aux_b_surround;
    BE(u16) surround;
    BE(u16) aux_a_surround;
} HSD_SynthMix;

/* A volume that fades. Attenuations are in tenths of a decibel, 16.16 fixed point. */
typedef struct HSD_SynthFader {
    BE(f32) level; /* the volume now, 0 to 1 */
    BE(s32) curve; /* SYNTH_FADE_LINEAR, otherwise the fade is linear in decibels */
    union {
        BE(f32) target_level;      /* linear fade: the volume at its end */
        BE(s32) start_attenuation; /* fade in decibels: the volume at its start */
    } u;
    BE(s32) target_attenuation; /* fade in decibels: the volume at its end */
    BE(s32) frames;             /* length of the fade, at least 1 */
    BE(u32) field_not_used_here;
} HSD_SynthFader;

enum { SYNTH_FADE_LINEAR = 0 };

/* The volumes of a sound the game can fade, multiplied together [hypothesis]. */
#define USERVOL_NUM 2

/* A stream of the program or of the disc (only the fields used here). */
typedef struct HSD_SynthStream {
    PTR(struct HSD_SynthStream) next; /* the stream started before it */
    BE(u32) fields_not_used_here[7];
    BE(u32) loop_start; /* [hypothesis on both: from the axdriver.c function that sets them] */
    BE(u32) loop_end;
} HSD_SynthStream;

/* An entry of the synthesizer (0x98 bytes): a sound that plays, on one or two voices, or the "rear entry" another
 * entry points to, which holds a second mix of the same sound. */
typedef struct HSD_SynthNode {
    BE(s32) id; /* the sound's identifier, whose low 6 bits are the entry's index; SYNTH_REAR_ID for a rear entry */
    BE(u32) field_not_used_here;
    BE(u8) byte_not_used_here;
    BE(u8) flags;
    BE(u8) voice_count;
    BE(u8) second_byte_not_used_here;
    PTR(AXVPB) voices[2];
    BE(s16) rear_index; /* index of its rear entry, SYNTH_NO_REAR without one */
    BE(s8) delays_sides; /* not 0: the side away from the sound is delayed (SYNTH_OUTPUT_DELAY) [hypothesis] */
    BE(u8) third_byte_not_used_here;
    BE(f32) pitch;          /* frequency ratio of the sound itself */
    BE(f32) pitch_ratio[2]; /* the two ratios the game sets, multiplied with it */
    PTR(struct HSD_SynthNode) next_volume_change;
    PTR(struct HSD_SynthNode) next_mix_change;
    BE(u16) second_half_not_used_here;
    BE(u8) volume_changes; /* 1: in the list of the entries whose volume has to be computed again */
    BE(u8) mix_changes;    /* 1: in the list of the entries whose mix moves toward its target */
    union {
        PTR(HSD_SynthStream) stream;                 /* the stream a sound plays, if any */
        PTR(struct HSD_SynthNode) next_pitch_change; /* rear entry */
    } link;
    union {
        HSD_SynthFader fader[USERVOL_NUM];
        struct { /* rear entry */
            BE(s16) mix_id;      /* the mix in use, and the one asked for, whose volumes are in next_mix */
            BE(s16) next_mix_id; /* [hypothesis on both] */
            HSD_SynthMix next_mix;
            BE(u16) fields_not_used_here[3];
            BE(f32) pitch; /* the frequency ratio computed for the entry it belongs to */
        } rear;
    } u;
    /* Where the sound is: the sum of its own place and of an offset, from one side to the other (SYNTH_PAN_*), and from
     * the back to the front (SYNTH_DEPTH_FRONT) [hypothesis on which of the two is the offset]. */
    BE(u8) pan;
    BE(u8) pan_offset; /* SYNTH_PAN_CENTER for none */
    BE(u8) depth;
    BE(u8) depth_offset;
    BE(f32) direct_level; /* its volume in the direct outputs, and in each of the effect buses */
    BE(f32) aux_a_level;
    BE(f32) aux_b_level;
    HSD_SynthMix mix; /* the mix given to the voice, then the one it moves toward */
    HSD_SynthMix target_mix;
} HSD_SynthNode;

/* The entries, and the part of an identifier that is an entry's index. */
#define SYNTH_NODE_COUNT 64
#define SYNTH_NODE_INDEX(id) ((id) & (SYNTH_NODE_COUNT - 1))

enum { SYNTH_REAR_ID = -2, SYNTH_NO_REAR = -1 };

/* `id` of the entry that holds the mix of the second voice of a rear entry. */
enum { SYNTH_SECOND_REAR_ID = -3 };

/* The places of a sound: between the two sides, and in front. */
enum { SYNTH_PAN_CENTER = 0x7F, SYNTH_PAN_MAX = 0xFE, SYNTH_DEPTH_FRONT = 0xFF };

/* How a sound is shared between the outputs [hypothesis on the names, from what each mode does]. */
enum {
    SYNTH_OUTPUT_MONO = 0,          /* as if in the center */
    SYNTH_OUTPUT_DELAY = 1,         /* two sides, one of them delayed */
    SYNTH_OUTPUT_SURROUND = 2,      /* two sides and the surround output */
    SYNTH_OUTPUT_FOUR_SPEAKERS = 3, /* two sides in front, two at the back, on the outputs of the effect bus B */
    SYNTH_OUTPUT_REAR_ENTRY = 4     /* two sides, the surround output and the voices of the rear entry */
};

/* The levels and delays by place are tables of the unit's data. Those of the sides cover 0 to SYNTH_PAN_MAX. */
#define SYNTH_LEVEL_COUNT 256
#define SYNTH_DELAY_COUNT 128

/* `flags` of an entry [hypothesis on the names]: its sound ended, or never started; it is paused, its frequency ratio
 * is 0; it waits for its data, and has no voice to set yet. */
enum { SYNTH_NODE_ENDED = 1, SYNTH_NODE_PAUSED = 4, SYNTH_NODE_WAITS = 8 };

/* The banks of sounds in the audio memory. */
#define SYNTH_BANK_MAX 32

/* The game's function that gives the memory of the synthesizer. */
typedef GC_FUNCTION_POINTER(PTR(void), HSD_SynthAllocCallback, (u32 size));

/* Functions of the unit called before their definition. */
void HSD_SynthSFXUpdateVolume(PTR(HSD_SynthNode) node);

#endif /* HSD_SYNTH_H */
