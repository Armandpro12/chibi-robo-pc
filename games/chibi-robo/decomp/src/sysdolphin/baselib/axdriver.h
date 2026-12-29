/* HSD audio driver (sysdolphin, axdriver.c): types of the unit, shared by axdriver.c and its clang companion
 * axdriver_exports.cpp.
 *
 * SMSTATE_MASK, SMSTATE_ACTIVE, `vid`, `pid` and `flags` are the original's names, read in its assertions; the other
 * names are this project's, from what the unit does with each field [hypothesis]. Layouts read in this game's code
 * (both versions): offsets checked by static asserts in axdriver_exports.cpp. */
#ifndef HSD_AXDRIVER_H
#define HSD_AXDRIVER_H

#include "decomp/gcsrc.h"

/* A sound effect the driver plays (0x44 bytes): its place in the free or used list, its identifiers, then the
 * parameters of its sequence. A parameter with two values has the sequence's own, then the one the game sets. */
typedef struct HSD_AudioVoice {
    PTR(struct HSD_AudioVoice) prev;
    PTR(struct HSD_AudioVoice) next;
    BE(u32) flags;
    BE(s32) vid;    /* identifier given to the game: the serial number, then the index in the table */
    BE(s32) pid;    /* identifier of the synthesizer's sound (synth.c), AUDIO_NO_PID before it starts */
    BE(s32) sfx_id; /* the sound effect: its group, then its number in the group */
    BE(u8) bytes_not_used_here[2];
    BE(u8) priority;
    BE(u8) hardware_priority;      /* the priority for the audio library, from the two values below */
    BE(u8) hardware_priority_base; /* [hypothesis on both] */
    BE(u8) hardware_priority_offset;
    BE(u8) volume_curve[2]; /* shapes of the fades, as HSD_SynthSFXFadeVolume takes them */
    BE(u16) volume[2];
    BE(u16) volume_frames; /* length of the fade of the game's volume */
    BE(u8) pan[2];
    BE(u16) pan_frames;  /* [hypothesis: from its place] */
    BE(u8) first_one;    /* both 1 at the start [hypothesis on the names: role unknown] */
    BE(u8) second_one;
    BE(u8) rear_pan[2];  /* [hypothesis: from its place after pan] */
    BE(u16) wait_frames; /* [hypothesis: 0 at the start, role unknown] */
    BE(s16) pitch[2];    /* [hypothesis: in cents, as HSD_AudioPStreamSetPitchAll] */
    BE(u8) track_levels[2]; /* the two levels of the track (HSD_AudioTrackParams) */
    BE(u8) levels[2];
    BE(u8) byte_not_used_here;
    BE(u8) track;
    BE(u16) half_not_used_here;
    PTR(void) sequence;
    BE(s32) second_pid; /* AUDIO_NO_PID at the start [hypothesis on the name] */
} HSD_AudioVoice;

/* `flags` of a sound effect: its state; linked to a sound of the synthesizer [hypothesis on the name]; the parameters
 * to compute again, the volume first. */
#define SMSTATE_MASK 0xC0000000
#define SMSTATE_FREE 0x00000000
#define SMSTATE_ACTIVE 0x40000000
#define AUDIO_VOICE_LINKED 0x20000000
#define AUDIO_VOICE_VOLUME_CHANGED 0x00010000
#define AUDIO_VOICE_ALL_CHANGED 0x001F0000

enum { AUDIO_NO_PID = -1, AUDIO_NO_VOICE = -1 };

/* The tracks sound effects play on, and the part of a pid that is an index of the table of the linked sounds. */
#define AUDIO_TRACK_COUNT 64
#define AUDIO_PID_INDEX(pid) ((pid) & 0x3F)
#define AUDIO_PID_COUNT 64

/* The largest volume and the volume of a sequence at its start. */
#define AUDIO_VOLUME_MAX 0xFF

/* The two levels every sound effect started on a track takes [hypothesis: the levels sent to the effects]. */
typedef struct HSD_AudioTrackParams {
    BE(u8) first_level[AUDIO_TRACK_COUNT];
    BE(u8) second_level[AUDIO_TRACK_COUNT];
} HSD_AudioTrackParams;

/* The program streams: identifiers 1 to pstream_count. */
#define AUDIO_PSTREAM_MAX 4

/* Function of the unit called before its definition. */
s32 HSD_AudioSFXStartParam(u32 sfx_id, u8 volume, u8 pan, u8 rear_pan, s16 pitch, u8 first_level, u8 second_level,
                           s32 priority, s32 track);

#endif /* HSD_AXDRIVER_H */
