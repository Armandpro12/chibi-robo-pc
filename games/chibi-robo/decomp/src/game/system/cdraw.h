// Types of game/system/cdraw.cpp: a sprite and a tile kept together, and the settings the game draws with.
//
// The classes are seen from their constructors only: the places of their vtable pointers. In the game's type
// descriptors (RTTI) they are CTexObj, CPrimitive, CSprite and CTile; they have other names here because game.h
// describes CPrimitive with the sprite's texture in front of it, and the tile has none. SpriteAndTile and
// DrawContext have no name in the type descriptors: [hypothesis]. Written from the disassembly of both versions; the
// layouts are the same in US and PAL, except DrawContext, whose first part has 4 more bytes in PAL.
#ifndef GAME_SYSTEM_CDRAW_H
#define GAME_SYSTEM_CDRAW_H

#include "decomp/gcsrc.h"
// A unit of game/ includes "system/cgxstate.h" before this header: see game.h.
#ifndef GAME_SYSTEM_CGXSTATE_H
#include "cgxstate.h"
#endif

#ifndef VERSION
#error "VERSION (0 US, 1 PAL) must be defined: the layout of DrawContext depends on it"
#endif

struct TextureBase {
    BE(u8) fields_not_used_here[0xFC];
    PTR(const BE(u32)) vtable;

    GC_CONSTRUCTOR(TextureBase);
};

struct PrimitiveBase {
    BE(u8) fields_not_used_here[0x164];
    PTR(const BE(u32)) vtable;

    GC_CONSTRUCTOR(PrimitiveBase);
};

struct SpriteObject {
    TextureBase texture;
    PrimitiveBase primitive;

    GC_CONSTRUCTOR(SpriteObject);
};

struct TileObject {
    PrimitiveBase primitive;

    GC_CONSTRUCTOR(TileObject);
};

struct SpriteAndTile {
    SpriteObject sprite;
    BE(u8) fields_not_used_here[0x20]; // where the tile starts is deduced from the size of a primitive [hypothesis]
    TileObject tile;

    GC_CONSTRUCTOR(SpriteAndTile);
};

// The settings of a colour channel, as GXSetChanCtrl gets them.
struct ChannelControl {
    BE(u8) enable;
    BE(s32) ambient_source;
    BE(s32) material_source;
    BE(s32) light_mask;
    BE(s32) diffuse_function;
    BE(s32) attenuation_function;
};

// The structures DrawContext_Init sets the settings with, in one block of the game's constants.
struct TevDefaults {
    TevOrder order;
    TevOperation color_operation;
    TevInputs color_inputs;
    TevOperation alpha_operation;
    TevInputs alpha_inputs;
};
struct DrawDefaults {
    BE(u8) fields_not_used_here[0x24];
    PixelBlend blend;
    PixelAlphaCompare alpha_compare;
    PixelZMode z_mode;
    TevDefaults first_stage;
    TevDefaults second_stage;
    ChannelControl color0;
    ChannelControl alpha0;
    ChannelControl color1;
    ChannelControl alpha1;
};

// The start of the video library's state (hsd_vi, sysdolphin/baselib/video.h), up to what a copy of the image leaves
// in the frame buffer.
struct VideoState {
    BE(u8) fields_not_used_here[0x44];
    BE(s32) gamma;
    GXColor clear_color;
    BE(u32) clear_z;
};

// The settings of a combiner stage and of a colour channel, as DrawContext holds them: one more word after each.
struct TevSlot {
    CGXTev settings;
    BE(u8) fields_not_used_here[4];
};
struct ChannelSlot {
    CGXChannels settings;
    BE(u8) fields_not_used_here[4];
};

// A primitive of the context, whose place is set through its vtable (0x168 bytes) [hypothesis on the names].
class PlacedPrimitive {
public:
    PrimitiveTransform transform;
    GC_VTABLE_POINTER

#if GC_ORIGINAL_COMPILER
    virtual ~PlacedPrimitive();
#endif
    GC_VIRTUAL(SetPlace, 1) void SetPlace(f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x,
                                          f32 angle_y, f32 angle_z);
};

// The settings the game draws with; the object MainGame (class CGame, main_game.h) starts with them. Only what the
// code reaches is described. The primitives are named by their order: their classes are not known yet.
struct DrawContext {
    BE(u8) fields_not_used_here[0x10]; // the render mode (GXRenderModeObj)
    BE(u16) vi_height;
    BE(u8) fields_not_used_here_j[0x3C - 0x12];
    BE(u32) render_mode; // its number
#if VERSION == 1
    BE(f32) vertical_scale; // lines of the render mode for one line of the game
#endif
    BE(u8) fields_not_used_here_k[4];
    PTR(CCamera) current_camera;
    BE(u32) word_48; // cleared by DrawContext_Init (offset of the US version); role not known yet
    CGXPixel default_pixel;
    BE(u8) fields_not_used_here_b[4];
    TevSlot tev_stages[2];
    ChannelSlot channels[4]; // by number of GX_COLOR0, GX_COLOR1, GX_ALPHA0 and GX_ALPHA1
    PTR(CGXPixel) pixel; // the settings of the pixel engine in use: default_pixel, or others given by a caller
    PTR(CGXTev) tev;     // the same for the combiner
    PTR(CGXChannels) channels_in_use; // the same for the colour channels: the first one of the list
    BE(s32) drawing_shapes;
    BE(u8) fields_not_used_here_c[0x140];
    CTexObj texture;
    PlacedPrimitive sprite;
    PTR(CTexObj) sprite_texture;
    BE(u8) fields_not_used_here_d[0x1C];
    PlacedPrimitive second_primitive;
    BE(u8) fields_not_used_here_e[4];
    PlacedPrimitive vertex_arrays; // the place of what DrawContext_DrawVertexArrays draws
    BE(u8) fields_not_used_here_f[4];
    PlacedPrimitive fourth_primitive;
    BE(u8) fields_not_used_here_g[0x14];
    PlacedPrimitive fifth_primitive;
    BE(u8) fields_not_used_here_h[0x1C];
    PlacedPrimitive sixth_primitive;
    BE(u8) fields_not_used_here_i[0x20];
    PlacedPrimitive last_primitives[7];
    BE(s32) word_17a0; // 5 at first (offset of the US version); role not known yet
    BE(s32) uses_first_scale; // which scale DrawContext_SetScale sets [hypothesis on the three names]
    BE(f32) first_scale;
    BE(f32) second_scale;
};

#endif
