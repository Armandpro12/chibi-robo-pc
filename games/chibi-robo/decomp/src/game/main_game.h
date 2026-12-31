// The state of the whole game (class CGame of the game's type descriptors, one object: MainGame), shared by the units
// that read it. Only the fields the decompiled code reaches are named, fields_not_used_here holds the bytes between
// them; field names say what that code does with the field and are [hypothesis].
//
// The European version has 4 more bytes before `current_camera`, then 4 more before `flags` (which is aligned to 8
// bytes), and 8 bytes less somewhere between `state_word_c` and `word_472c`: from there on, both versions have the
// same layout. Read in the code of both versions.
#ifndef GAME_MAIN_GAME_H
#define GAME_MAIN_GAME_H

#include "game.h"
#include "system/ctpl.h"

#ifndef VERSION
#error "VERSION (0 US, 1 PAL) must be defined: the layout of CGame depends on it"
#endif

// Objects of the scene put together, by a rule not known yet: what CGame_GetGroupObject, CGame_GetGroupShort and
// CGame_GetGroupObjectCount read [hypothesis on the names].
struct ObjectGroup {
    PTR(XObj) objects[0x400];
    BE(s16) shorts[0x400]; // one for each object; role not known yet
    BE(s32) count;
};

// What the functions of the sounds receive; its size is [hypothesis].
struct GameSound {
    BE(u8) fields_not_used_here[0x108];
    // 16 pairs: the number of a sound, then a word not read here; 0 ends the list. Read again at each access.
    GC_VOLATILE BE(s32) waiting_sounds[0x20];
    BE(u8) fields_not_used_here_b[0x2B4 - 0x188];
    BE(s32) current_stream; // the number of the music played, 0: none [hypothesis]
    BE(u8) fields_not_used_here_c[0x2CC - 0x2B8];
    BE(u8) stream_volume;
    BE(u8) fields_not_used_here_d[(0xE8400 - 0xE7E24) - 0x2CD];
};

// One slot of the memory card's save file, in the game's memory [hypothesis]; roles not known for the numbered words.
struct SaveSlot {
    BE(s32) in_use;
    BE(s32) word_4; // not zero: the slot is shown as one that cannot be read [hypothesis]
    BE(u8) fields_not_used_here[0x2C - 8];
    BE(u32) time; // of the last save, in seconds since 2000
    BE(u8) fields_not_used_here_d[0x7C - 0x30];
    BE(u32) word_7c;
    BE(u32) word_80;
    BE(u8) fields_not_used_here_b[0x8C - 0x84];
    BE(u32) word_8c;
    BE(u32) word_90;
    BE(u32) word_94;
    BE(f32) float_98;
    BE(f32) float_9c;
    BE(u32) word_a0;
    BE(u32) word_a4;
    BE(s32) word_a8;
    BE(u8) fields_not_used_here_c[0xC8 - 0xAC];
    BE(s32) frames_played; // 60 a second in both versions
};

// The memory card: the operations on it and what was read from it [hypothesis on the names].
struct MemoryCard {
    BE(s32) state; // of the running operation, then its result
    BE(u8) fields_not_used_here[0x38 - 4];
    BE(s32) result;
    BE(u8) fields_not_used_here_b[0x16200 - 0x3C];
    SaveSlot slots[3]; // [hypothesis on the number]
};

// A movie of the disc (0xB8 bytes) [hypothesis on the names of its fields].
struct CMovie {
    BE(u32) state; // 0: there is nothing to draw
    BE(u8) fields_not_used_here[0x88 - 4];
    BE(s32) drawn_in_passes; // not zero: a frame is prepared, then drawn three times
    BE(u32) frame_width;
    BE(u32) frame_height;
    BE(u8) fields_not_used_here_b[0xB4 - 0x94];
    PTR(const BE(u32)) vtable;
};

struct CGame {
    BE(u8) fields_not_used_here[8]; // it starts with the render mode (GXRenderModeObj)
    BE(u16) xfb_height;
#if VERSION == 1
    BE(u8) fields_not_used_here_ah[0x48 - 0xA];
#else
    BE(u8) fields_not_used_here_ah[0x44 - 0xA];
#endif
    PTR(CCamera) current_camera; // its view_matrix is given to the drawing functions
    BE(u8) fields_not_used_here_x[0x290 - 0x48]; // offsets of the US version, up to `flags`
    PTR(struct CGXPixel) pixel_settings; // settings of the graphics processor (system/cgxstate.h); the two next ones
    PTR(struct CGXTev) tev_settings;     // are not applied when they are null
    PTR(struct CGXChannels) channel_settings;
    BE(s32) drawing_shapes; // 1 while shapes are drawn one by one, then 0
    BE(u8) fields_not_used_here_y[0x1B0C - 0x2A0];
    BE(s32) word_before_flags;
#if VERSION == 1
    BE(u32) padding_before_flags;
#endif
    BE(u64) flags;
    BE(u8) fields_not_used_here_b[0x1CB4 - 0x1B18];
    CCamera camera;     // CGame_GetCamera
    CLight lights[4];   // the lights used when neither the map nor object_a8 has any
    BE(u32) member_14;  // the start of what CGame_GetMember14 returns; role not known yet
    BE(u8) fields_not_used_here_t[0x3318 - 0x2BAC];
    BE(u8) language; // selects one table of texts among several [hypothesis]
    BE(u8) fields_not_used_here_c[3];
    BE(s32) state_word_a; // read together with the two next ones; roles not known yet
    BE(s32) state_word_b;
    BE(s32) state_word_c;
#if VERSION == 1
    BE(u8) fields_not_used_here_d[0x3C80 - 0x3330];
#else
    BE(u8) fields_not_used_here_d[0x3C80 - 0x3328];
#endif
    CTpl display_textures; // the textures of the display and of the windows
    BE(u8) fields_not_used_here_aa[0x4174 - 0x3E70];
    BE(f32) display_centre_y; // with display_height, where the bottom of the display is [hypothesis]
    BE(u8) fields_not_used_here_ab[0x417C - 0x4178];
    BE(f32) display_height;
    BE(u8) fields_not_used_here_ac[0x472C - 0x4180];
    BE(s32) word_472c; // two numbers CGame_GetMode8 compares with ranges; roles not known yet
    BE(u8) fields_not_used_here_u[0x4930 - 0x4730];
    BE(s32) word_4930;
    BE(u8) fields_not_used_here_v[0x8580 - 0x4934];
    BE(u32) word_8580; // role not known yet
    BE(u8) fields_not_used_here_p[0x8F38 - 0x8584];
    BE(u32) hud_state_start; // the first word of a HudState (menucursor.h), whose size is not known
    BE(u8) fields_not_used_here_ad[0x9694 - 0x8F3C];
    PTR(XObj) object_94;
    BE(u8) fields_not_used_here_w[0x96A8 - 0x9698];
    PTR(XObj) object_a8; // four of the game's objects, by what the code does with them; see their users
    BE(u8) fields_not_used_here_e[0x96BC - 0x96AC];
    PTR(XObj) object_bc;
    BE(u8) fields_not_used_here_f[0x96CC - 0x96C0];
    BE(s32) object_bc_stride; // object_bc is the first entry of a table (CGame_GetEntryBC) [hypothesis]
    PTR(XObj) object_d0;
    BE(u8) fields_not_used_here_q[0x96E0 - 0x96D4];
    BE(s32) object_d0_stride; // object_d0 is the first entry of a table (CGame_GetEntryD0) [hypothesis]
    BE(u8) fields_not_used_here_g[0x96F8 - 0x96E4];
    PTR(XObj) object_f8;
    BE(u8) fields_not_used_here_ae[0x9708 - 0x96FC];
    BE(s32) object_f8_stride; // object_f8 is the first entry of a table, by rank in its kind [hypothesis]
    BE(u8) fields_not_used_here_af[0x9720 - 0x970C];
    PTR(BE(u8)) grid_base; // with grid_stride, the address of an entry: base + index * stride [hypothesis]
    BE(u8) fields_not_used_here_h[0x9730 - 0x9724];
    BE(s32) grid_stride;
    BE(u8) fields_not_used_here_i[0x9860 - 0x9734];
    PTR(XObj) objects[0x400]; // every object of the scene, by number
    BE(s32) object_count;
    BE(u8) fields_not_used_here_j[0xA870 - 0xA864];
    ObjectGroup object_groups[54]; // as many as fit before the next known field: the real number is not known
    BE(u8) fields_not_used_here_r[0x5D080 - (0xA870 + 54 * 0x1804)];
    BE(u32) blocking_word; // the robot's actions wait for it to be zero [hypothesis]
    BE(u8) fields_not_used_here_k[0x5D08C - 0x5D084];
    BE(s32) item_count; // of the robot's items that have a flag, counted by an XObjActor3 [hypothesis]
    BE(u8) fields_not_used_here_ag[0xE5D28 - 0x5D090];
    BE(s32) word_e5d28; // copied into the small spiders when they are reset; role not known yet
    BE(u8) fields_not_used_here_z[0xE5D38 - 0xE5D2C];
    CCamera motion_camera; // GetMotionCamera
    BE(u8) fields_not_used_here_l[0xE7DEC - (0xE5D38 + 0x194)];
    // What the camera can do, by number; as many as fit before the next field: the real number is not known.
    PTR(CInterfaceCameraAction) camera_actions[13];
    PTR(CLight) lights_in_use; // the list of the lights in use (CGame_SelectLights)
    GameSound sound;
    MemoryCard card;
    BE(u8) fields_not_used_here_s[0xFEE00 - 0xFE864];
    BE(s32) card_free_blocks; // [hypothesis on both names]
    BE(s32) card_free_files;
    BE(u8) fields_not_used_here_ai[0xFF3A4 - 0xFEE08];
    CMovie movie;
    BE(u32) movie_flags; // role of each one not known yet
    BE(f32) movie_x; // of the movie on the screen; not a number: in the middle
    BE(f32) movie_y;
    BE(f32) movie_width; // not a number: the frame's own size
    BE(f32) movie_height;
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(CGame, current_camera) == (VERSION == 1 ? 0x48 : 0x44) &&
                  offsetof(CGame, pixel_settings) == (VERSION == 1 ? 0x294 : 0x290) &&
                  offsetof(CGame, tev_settings) == (VERSION == 1 ? 0x298 : 0x294) &&
                  offsetof(CGame, channel_settings) == (VERSION == 1 ? 0x29C : 0x298) &&
                  offsetof(CGame, drawing_shapes) == (VERSION == 1 ? 0x2A0 : 0x29C) &&
                  offsetof(CGame, display_textures) == 0x3C80 && offsetof(CGame, display_centre_y) == 0x4174 &&
                  offsetof(CGame, display_height) == 0x417C && offsetof(CGame, word_472c) == 0x472C &&
                  offsetof(CGame, word_before_flags) == (VERSION == 1 ? 0x1B10 : 0x1B0C) &&
                  offsetof(CGame, word_e5d28) == 0xE5D28 && offsetof(CGame, camera_actions) == 0xE7DEC,
              "guest layout of CGame");
static_assert(offsetof(CGame, flags) == (VERSION == 1 ? 0x1B18 : 0x1B10) &&
                  offsetof(CGame, language) == (VERSION == 1 ? 0x3320 : 0x3318) &&
                  offsetof(CGame, state_word_c) == (VERSION == 1 ? 0x332C : 0x3324) &&
                  offsetof(CGame, hud_state_start) == 0x8F38 &&
                  offsetof(CGame, object_f8) == 0x96F8 && offsetof(CGame, object_f8_stride) == 0x9708 &&
                  offsetof(CGame, item_count) == 0x5D08C && offsetof(CGame, object_a8) == 0x96A8 &&
                  offsetof(CGame, object_bc) == 0x96BC &&
                  offsetof(CGame, object_d0) == 0x96D0 && offsetof(CGame, grid_base) == 0x9720 &&
                  offsetof(CGame, grid_stride) == 0x9730 && offsetof(CGame, objects) == 0x9860 &&
                  offsetof(CGame, object_count) == 0xA860 && offsetof(CGame, blocking_word) == 0x5D080 &&
                  offsetof(CGame, motion_camera) == 0xE5D38 && offsetof(CGame, lights_in_use) == 0xE7E20 &&
                  offsetof(CGame, card) == 0xE8400 && offsetof(MemoryCard, result) == 0x38 &&
                  offsetof(MemoryCard, slots) == 0x16200 && offsetof(SaveSlot, word_4) == 4 &&
                  offsetof(SaveSlot, time) == 0x2C && offsetof(SaveSlot, word_7c) == 0x7C &&
                  offsetof(CGame, card_free_files) == 0xFEE04 && offsetof(CGame, movie) == 0xFF3A4 &&
                  offsetof(CMovie, drawn_in_passes) == 0x88 && sizeof(CMovie) == 0xB8 &&
                  offsetof(CGame, movie_x) == 0xFF460 && sizeof(CGame) == 0xFF470,
              "guest layout of CGame");
#pragma clang diagnostic pop
#endif

#endif // GAME_MAIN_GAME_H
