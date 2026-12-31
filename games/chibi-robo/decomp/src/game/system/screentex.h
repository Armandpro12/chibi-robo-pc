// Types of game/system/screentex.cpp, screentex8.cpp and screentex16.cpp: textures drawn over the whole screen.
//
// Names are [hypothesis]: the texts the original gives with the memory of two of them ("(outline)", "(blur)") and what
// was seen to happen to the fields. Written from the disassembly of both versions; the layouts are the same in US and
// PAL.
#ifndef GAME_SYSTEM_SCREENTEX_H
#define GAME_SYSTEM_SCREENTEX_H

#include "cfile.h"
#include "../game.h"

// The graphics library's texture object (GXTexObj).
struct TextureObject {
    BE(u8) opaque[0x20];
};

// A texture laid over the screen at a place and a scale that change every few frames.
struct ScreenNoise {
    BE(u16) width; // of the screen
    BE(u16) height;
    BE(u8) fields_not_used_here[0x44 - 4];
    PTR(TextureObject) texture; // or null: nothing to draw
    BE(f32) x;
    BE(f32) y;
    BE(f32) scale_x;
    BE(f32) scale_y;
    BE(s32) frame; // since the last change of place
};

// An 8-bit texture of the size of the screen, and four colours.
struct ScreenOutline {
    BE(u16) width;
    BE(u16) height;
    PTR(void) pixels;
    TextureObject texture;
    GXColor first_color;
    GXColor second_color;
    GXColor third_color;
    GXColor fourth_color;
    BE(u8) fields_not_used_here[4];
    BE(f32) float_3c; // roles not known yet
    BE(f32) float_40;
    BE(u32) word_44;
    BE(f32) float_48;
    BE(f32) float_4c;
    BE(f32) float_50;
    BE(f32) float_54;
    BE(u8) fields_not_used_here_b[4];
    BE(f32) float_5c;
};

// A 16-bit texture of the size of the screen, and how strong the blur is.
struct ScreenBlur {
    BE(u16) width;
    BE(u16) height;
    PTR(void) pixels;
    TextureObject texture;
    BE(f32) strength;
    BE(f32) target_strength;
    BE(f32) speed; // of the strength, a frame
    BE(f32) float_34; // roles not known yet
    BE(f32) float_38;
    BE(u8) is_active; // until the strength is back to zero
};

// Values of the graphics library.
enum { GX_TF_I8 = 1, GX_TF_RGB565 = 4 };
enum { GX_CLAMP = 0 };
enum { GX_NEAR = 0, GX_LINEAR = 1 };

#if GC_ORIGINAL_COMPILER
extern "C" {
void GXInitTexObj(TextureObject* texture, void* image, u16 width, u16 height, u32 format, u32 wrap_s, u32 wrap_t,
                  u8 mipmap);
void GXInitTexObjLOD(TextureObject* texture, u32 min_filter, u32 mag_filter, f32 min_lod, f32 max_lod, f32 lod_bias,
                     u8 bias_clamp, u8 edge_lod, u32 max_anisotropy);
void* HeapAllocNamed(u32 size, const char* name);
}
#endif

#endif
