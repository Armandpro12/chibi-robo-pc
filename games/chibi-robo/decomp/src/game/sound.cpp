// Sounds of the game (game/sound.cpp): the volume of a sound from its distance to the camera, the volume of a sound
// that is played, and whether one is played.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through sound_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names say what each
// function was seen to do [hypothesis]; HSD and SDK names are the libraries'. A sound whose number has its high half
// set to 0xFFFF is a stream (music), the others are effects [hypothesis]. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "sound.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 Sound_GetVolumeAtDistance(GameSound* sound, const Vec* position, s32 kind);
void Sound_SetVolume(GameSound* sound, s32 id, s32 volume, s32 frames);
s32 Sound_IsSfxPlaying(GameSound* sound, s32 id);

// Functions of the SDK and of the HSD library this unit calls.
f32 PSVECDistance(const Vec* a, const Vec* b);
void HSD_AudioPStreamFadeVolumeAll(s32 volume, s32 frames);
void HSD_AudioSFXSetVolumeEx(s32 id, s32 volume, s32 frames);
s32 HSD_AudioSFXCountPlaying(u32 id);
}

extern CGame MainGame;
extern SoundDistances sound_distance_ranges[5]; // at the start of a larger table of the unit
#endif

// The single quotient (fdivs), which gcsrc.h has no name for.
#if GC_ORIGINAL_COMPILER
#define SOUND_FDIVS(a, b) ((a) / (b))
#else
#define SOUND_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

#define NO_SOUND (-1)
#define ANY_STREAM 0xFFFF0000u // stands for the current stream, whatever its number is

// The volume between two distances: `loudest` at the nearest one, 64 less at the farthest one.
static inline s32 VolumeBetween(f32 loudest, f32 distance, f32 nearest, f32 farthest)
{
    return GC_FCTIWZ(GC_FSUBS(
        loudest, SOUND_FDIVS(GC_FMULS(64.0f, GC_FSUBS(distance, nearest)), GC_FSUBS(farthest, nearest))));
}

// The volume, from 0 to 255, of a sound of the given kind played at `position`, seen from the game's camera.
s32 Sound_GetVolumeAtDistance(PTR(GameSound) sound, PTR(const Vec) position, s32 kind)
{
    f32 distance = PSVECDistance(GC_ADDRESS_OF(MainGame.motion_camera.vec_b), position);
    PTR(SoundDistances) range = GC_ADDRESS_OF(sound_distance_ranges[kind]);
    if (GC_FALLS_THROUGH(range->silent < distance))
        return 0;
    if (GC_FALLS_THROUGH(range->far_away < distance))
        return VolumeBetween(127.0f, distance, range->far_away, range->silent);
    if (GC_FALLS_THROUGH(range->middle < distance))
        return VolumeBetween(171.0f, distance, range->middle, range->far_away);
    if (GC_FALLS_THROUGH(range->full_volume < distance))
        return VolumeBetween(255.0f, distance, range->full_volume, range->middle);
    return 255;
}

static inline bool IsStream(s32 id)
{
    if (GC_FALLS_THROUGH(id == NO_SOUND))
        return false;
    return (s32)(id & 0xFFFF0000u) == (s32)ANY_STREAM;
}

// Changes the volume of a sound that is played, in `frames` frames.
void Sound_SetVolume(PTR(GameSound) sound, s32 id, s32 volume, s32 frames)
{
    if (GC_FALLS_THROUGH(IsStream(id))) {
        sound->stream_volume = volume;
        HSD_AudioPStreamFadeVolumeAll(volume, frames);
    } else {
        HSD_AudioSFXSetVolumeEx(id, volume, frames);
    }
}

// Whether a sound waits to be played or is played: not zero if so. Two numbers stand for a group of effects that follow
// each other, any of which counts.
s32 Sound_IsSfxPlaying(PTR(GameSound) sound, s32 id)
{
    for (u32 i = 0; GC_FALLS_THROUGH(i < 0x20) && GC_TAKEN(sound->waiting_sounds[i] != 0); i += 2) {
        if (GC_FALLS_THROUGH(sound->waiting_sounds[i] == id))
            return 1;
    }
    u32 effect = id;
    if (GC_FALLS_THROUGH(IsStream(id))) {
        s32 current_stream = sound->current_stream;
        if (GC_FALLS_THROUGH(current_stream == id))
            return 1;
        if (GC_FALLS_THROUGH((u32)id == ANY_STREAM) && GC_FALLS_THROUGH(current_stream != 0))
            return 1;
        return 0;
    }
    switch (GC_PATH_SWITCH(id, sound_group_path)) {
    case 0x1B:
        if (GC_TAKEN(HSD_AudioSFXCountPlaying(effect) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(id + 1) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(id + 2) != 0) ||
            GC_FALLS_THROUGH(HSD_AudioSFXCountPlaying(id + 3) != 0))
            return 1;
        return 0;
    case 0xFD:
        if (GC_TAKEN(HSD_AudioSFXCountPlaying(0xFD) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0xFE) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0xFF) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x100) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0x101) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x102) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0x103) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x104) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0x105) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x106) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0x107) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x108) != 0) ||
            GC_TAKEN(HSD_AudioSFXCountPlaying(0x109) != 0) || GC_TAKEN(HSD_AudioSFXCountPlaying(0x10A) != 0) ||
            GC_FALLS_THROUGH(HSD_AudioSFXCountPlaying(0x10B) != 0))
            return 1;
        return 0;
    default:
        return HSD_AudioSFXCountPlaying(effect);
    }
}
