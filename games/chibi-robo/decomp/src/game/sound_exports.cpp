// Clang companion of sound.cpp (the sounds of the game): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same
// pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_sound {

// The vtables (the game's, in its memory) come before the headers: their inline constructors store them.
#define GAME_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
GAME_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
GAME_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
GAME_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
GAME_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef GAME_VTABLE

#include "sound.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CGame, motion_camera) + offsetof(CCamera, vec_b) == 0xE5DDC && sizeof(SoundDistances) == 0x10 &&
                  offsetof(GameSound, waiting_sounds) == 0x108 && offsetof(GameSound, current_stream) == 0x2B4 &&
                  offsetof(GameSound, stream_volume) == 0x2CC,
              "guest layout of the sounds");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<gc::array<SoundDistances, 5>, global_id::sound_sound_distance_ranges>
    sound_distance_ranges_global{};
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define sound_distance_ranges (*sound_distance_ranges_global)
#define MainGame (*MainGame_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define SOUND_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
SOUND_GUEST(f32, PSVECDistance, global_id::ps_vec_distance)
SOUND_GUEST(void, HSD_AudioSFXSetVolumeEx, global_id::hsd_audio_sfx_set_volume_ex)
SOUND_GUEST(s32, HSD_AudioSFXCountPlaying, global_id::hsd_audio_sfx_count_playing)
SOUND_GUEST(void, HSD_AudioPStreamFadeVolumeAll, global_id::hsd_audio_p_stream_fade_volume_all)
#undef SOUND_GUEST

// The original's branches of Sound_IsSfxPlaying's switch (GC_PATH_SWITCH), in its order (signed compares).
static s32 sound_group_path(s32 id) {
    if (GC_TAKEN(id == 0xFD))
        return id;
    if (GC_TAKEN(id >= 0xFD))
        return id;
    GC_TAKEN(id == 0x1B);
    return id;
}

#include "sound.cpp"

#undef sound_distance_ranges
#undef MainGame

} // namespace game_sound

GC_DECOMP_EXPORT(sound_get_volume_at_distance, game_sound::Sound_GetVolumeAtDistance, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sound_set_volume, game_sound::Sound_SetVolume, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(sound_is_sfx_playing, game_sound::Sound_IsSfxPlaying, gc::abi::flag_path_marked);
