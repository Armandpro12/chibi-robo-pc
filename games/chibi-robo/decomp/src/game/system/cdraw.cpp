// Drawing (game/system/cdraw.cpp): the constructor of the pairs of a sprite and a tile, and the settings the game draws
// with: pixel engine, combiner stages, colour channels, places of the primitives.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cdraw_exports.cpp, which binds the vtables, the
// data and the functions the unit calls to guest memory.
//
// The unit holds other functions around these, not decompiled yet. Names of the vtables: the game's type descriptors
// (RTTI); SpriteAndTile and DrawContext are [hypothesis]. Written from the disassembly of both
// versions (the same code in US and PAL, but for the place of the fields of DrawContext).
#include "decomp/gcsrc.h"
#include "cdraw.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
extern const u32 __vt__7CTexObj[3];
extern const u32 __vt__10CPrimitive[4];
extern const u32 __vt__7CSprite[4];
extern const u32 __vt__5CTile[4];

void DrawContext_InitPixel(DrawContext* self, CGXPixel* pixel, u8 color_update, u8 alpha_update,
                           const PixelBlend* blend, const PixelAlphaCompare* alpha_compare,
                           const PixelDstAlpha* dst_alpha, const PixelZMode* z_mode, u8 z_before_texture, u8 dither,
                           s32 cull_mode, const PixelSize* line, const PixelSize* point);

void DrawContext_SetScale(DrawContext* self, f32 scale);
void DrawContext_DrawVertexArrays(DrawContext* self, u32 primitive, Mtx34* view, const Vec* positions,
                                  const GXColor* colors, s32 count);
void DrawContext_InitChannel(DrawContext* self, CGXChannels* channels, s32 which, ChannelControl control,
                             GXColor ambient, GXColor material);
void DrawContext_InitTev(DrawContext* self, CGXTev* tev, u32 stage, const TevOrder* order,
                         const TevOperation* color_operation, const TevInputs* color_inputs,
                         const TevOperation* alpha_operation, const TevInputs* alpha_inputs);
void DrawContext_Init(DrawContext* self, s32 uses_first_scale);

// Functions of other units, of the SDK and of the HSD library this unit calls.
void CGXPixel_Init(CGXPixel* self, u8 color_update, u8 alpha_update, PixelBlend blend, PixelAlphaCompare alpha_compare,
                   PixelDstAlpha dst_alpha, PixelZMode z_mode, u8 z_before_texture, u8 dither, s32 cull_mode,
                   PixelSize line, PixelSize point);
void CGXTev_Init(CGXTev* self, u32 stage, TevOrder order, TevOperation color_operation, TevInputs color_inputs,
                 TevOperation alpha_operation, TevInputs alpha_inputs);
void PrimitiveTransform_Init(PrimitiveTransform* transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z,
                             f32 angle_x, f32 angle_y, f32 angle_z);
void Draw_SetVertexFormat(DrawContext* self, s32 has_color, s32 has_texture);
void Primitive_DrawLitVertexArrays(PlacedPrimitive* self, Mtx34* view, const Vec* positions, const GXColor* colors,
                                   s32 count, u32 primitive);
void Primitive_DrawVertexArrays(PlacedPrimitive* self, Mtx34* view, const Vec* positions, const GXColor* colors,
                                s32 count, u32 primitive);
void HSD_StateInvalidate(s32 kinds);
void HSD_StateSetPointSize(u8 size, s32 tex_offset);
void HSD_StateSetCullMode(s32 mode);
void HSD_StateSetLineWidth(u8 width, s32 tex_offset);
void HSD_SetupPEMode(u32 rendermode, HSD_PEDesc* pe);
void HSD_SetupChannelAll(HSD_Chan* channels);
void HSD_SetupTevStageAll(HSD_TevDesc* stages);
void HSD_SetRenderPixelFormat(s32 pix_fmt, s32 z_format);
void HSD_ZListSetSortModes(s32 listing, s32 sorting);
void GXSetNumTexGens(u8 count);
void GXSetTexCoordGen2(u32 coord, u32 function, u32 source, u32 matrix, u8 normalize, u32 post_matrix);
void GXSetPixelFmt(s32 pixel_format, s32 z_format);
void GXSetClipMode(s32 mode);

extern VideoState hsd_vi;

// Constants of the unit: the first settings.
extern const DrawDefaults draw_default_settings;
extern const GXColor draw_background_color;
extern const u8 draw_default_color_update;
extern const u8 draw_default_alpha_update;
extern const PixelDstAlpha draw_default_dst_alpha;
extern const u8 draw_default_z_before_texture;
extern const u8 draw_default_dither;
extern const s32 draw_default_cull_mode;
extern const PixelSize draw_default_line;
extern const PixelSize draw_default_point;
extern const u32 draw_first_tev_stage;
extern const u32 draw_second_tev_stage;
extern const s32 draw_color0_channel;
extern const GXColor draw_color0_ambient;
extern const GXColor draw_color0_material;
extern const s32 draw_alpha0_channel;
extern const GXColor draw_alpha0_ambient;
extern const GXColor draw_alpha0_material;
extern const s32 draw_color1_channel;
extern const GXColor draw_color1_ambient;
extern const GXColor draw_color1_material;
extern const s32 draw_alpha1_channel;
extern const GXColor draw_alpha1_ambient;
extern const GXColor draw_alpha1_material;
}

// A structure given by value: the original compiler gives the address of a copy. The companion receives that address in
// an exported function; a function the original inlines takes a reference there.
#define BY_VALUE(type) type
#define ADDRESS_OF_VALUE(value) (&(value))
#define INLINED_VALUE(type) type
// The call of DrawContext_InitChannel, which makes these copies.
#define CALL_INIT_CHANNEL DrawContext_InitChannel
// DrawContext_DrawVertexArrays is compiled (see cdraw_exports.cpp).
#define CDRAW_DRAWS_VERTEX_ARRAYS 1
#endif

// Values of the graphics library.
enum { GX_CLIP_ENABLE = 0 };
enum { GX_PF_RGBA6_Z24 = 1, GX_ZC_LINEAR = 0 };
enum { GX_PTIDENTITY = 125 };
enum { GX_COLOR0, GX_COLOR1, GX_ALPHA0, GX_ALPHA1, GX_COLOR0A0, GX_COLOR1A1 };

// The kinds of state HSD_StateInvalidate forgets (sysdolphin/baselib/state.h).
enum {
    HSD_STATE_TEV_STAGE = 0x8,
    HSD_STATE_TEV_REGISTER = 0x10,
    HSD_STATE_TEX_COORD_GEN = 0x20,
    HSD_STATE_RENDER_MODE = 0x40
};

// Marks settings as changed, unless they already are.
#define MARK_CHANGED(changed)                                                                                          \
    if (GC_FALLS_THROUGH((changed) == 0))                                                                              \
    (changed) = 1

inline GC_CONSTRUCTOR_OF(TextureBase)
{
    vtable = __vt__7CTexObj;
}

inline GC_CONSTRUCTOR_OF(PrimitiveBase)
{
    vtable = __vt__10CPrimitive;
}

inline GC_CONSTRUCTOR_OF(SpriteObject)
{
    GC_CONSTRUCT(TextureBase, texture);
    GC_CONSTRUCT(PrimitiveBase, primitive);
    primitive.vtable = __vt__7CSprite;
}

inline GC_CONSTRUCTOR_OF(TileObject)
{
    GC_CONSTRUCT(PrimitiveBase, primitive);
    primitive.vtable = __vt__5CTile;
}

// Called by address only, for each element of an array. The other fields are left as they are.
GC_CONSTRUCTOR_OF(SpriteAndTile)
{
    GC_CONSTRUCT(SpriteObject, sprite);
    GC_CONSTRUCT(TileObject, tile);
}

// Sets one of the two scales, by the choice made when the settings were made.
void DrawContext_SetScale(PTR(DrawContext) self, f32 scale)
{
    if (GC_FALLS_THROUGH(self->uses_first_scale != 0))
        self->first_scale = scale;
    else
        self->second_scale = scale;
}

#if CDRAW_DRAWS_VERTEX_ARRAYS
// Gives the library the settings of the pixel engine that have changed.
static inline void ApplyPixel(PTR(CGXPixel) pixel)
{
    if (GC_FALLS_THROUGH(pixel->description_changed != 0)) {
        pixel->description_changed = 0;
        HSD_StateInvalidate(HSD_STATE_RENDER_MODE);
        HSD_SetupPEMode(0, GC_ADDRESS_OF(pixel->description));
    }
    if (GC_FALLS_THROUGH(pixel->cull_mode_changed != 0)) {
        pixel->cull_mode_changed = 0;
        HSD_StateSetCullMode(pixel->cull_mode);
    }
    if (GC_FALLS_THROUGH(pixel->line_width_changed != 0)) {
        pixel->line_width_changed = 0;
        HSD_StateSetLineWidth(pixel->line_width, pixel->line_texture_offset);
    }
    if (GC_FALLS_THROUGH(pixel->point_size_changed != 0)) {
        pixel->point_size_changed = 0;
        HSD_StateSetPointSize(pixel->point_size, pixel->point_texture_offset);
    }
}

// The same for the combiner. The last two marks are not cleared.
static inline void ApplyTev(PTR(CGXTev) tev)
{
    if (GC_FALLS_THROUGH(tev->stage_changed != 0)) {
        tev->stage_changed = 0;
        HSD_StateInvalidate(HSD_STATE_TEV_STAGE);
        HSD_StateInvalidate(HSD_STATE_TEV_REGISTER);
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        HSD_SetupTevStageAll(GC_ADDRESS_OF(tev->description));
    }
    if (GC_FALLS_THROUGH(tev->coord_count_changed != 0)) {
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        GXSetNumTexGens(tev->coord_count);
    }
    if (GC_FALLS_THROUGH(tev->coord_changed != 0)) {
        HSD_StateInvalidate(HSD_STATE_TEV_REGISTER);
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        GXSetTexCoordGen2(tev->coord, tev->coord_function, tev->coord_source, tev->coord_matrix, 0, GX_PTIDENTITY);
    }
}

// The same for the colour channels.
static inline void ApplyChannels(PTR(CGXChannels) channels)
{
    if (GC_FALLS_THROUGH(channels->changed != 0)) {
        channels->changed = 0;
        HSD_SetupChannelAll(GC_ADDRESS_OF(channels->description));
    }
}

// Applies the settings in use, then draws `count` vertices, whose positions and colours are in two arrays, with the
// view's matrix alone. The names of the parameters come from a caller [hypothesis].
void DrawContext_DrawVertexArrays(PTR(DrawContext) self, u32 primitive, PTR(Mtx34) view, PTR(const Vec) positions,
                                  PTR(const GXColor) colors, s32 count)
{
    Draw_SetVertexFormat(self, 1, 0);
    PTR(CGXPixel) pixel = self->pixel;
    if (GC_FALLS_THROUGH(pixel != NULL))
        ApplyPixel(pixel);
    PTR(CGXTev) tev = self->tev;
    if (GC_FALLS_THROUGH(tev != NULL))
        ApplyTev(tev);
    PTR(CGXChannels) channels = self->channels_in_use;
    if (GC_FALLS_THROUGH(channels != NULL))
        ApplyChannels(channels);
    PrimitiveTransform_Init(GC_ADDRESS_OF(self->vertex_arrays.transform), 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
                            0.0f, 0.0f);
    if (GC_FALLS_THROUGH(self->channels_in_use == GC_ADDRESS_OF(self->channels[GX_COLOR0].settings)) &&
        GC_FALLS_THROUGH(self->channels[GX_COLOR0].settings.description.enable != 0))
        Primitive_DrawLitVertexArrays(GC_ADDRESS_OF(self->vertex_arrays), view, positions, colors, count, primitive);
    else
        Primitive_DrawVertexArrays(GC_ADDRESS_OF(self->vertex_arrays), view, positions, colors, count, primitive);
}
#endif

// A colour read as one word, from its address.
#define COLOR_WORD(address) (*GC_PTR_CAST(const BE(u32), address))

// Sets a colour of a channel, byte by byte, and marks the channel, if it is another one.
static inline void SetAmbient(PTR(CGXChannels) channel, BY_VALUE(GXColor) color)
{
    if (GC_FALLS_THROUGH(COLOR_WORD(GC_ADDRESS_OF(channel->description.amb_color)) !=
                         COLOR_WORD(ADDRESS_OF_VALUE(color)))) {
        channel->description.amb_color.r = ADDRESS_OF_VALUE(color)->r;
        channel->description.amb_color.g = ADDRESS_OF_VALUE(color)->g;
        channel->description.amb_color.b = ADDRESS_OF_VALUE(color)->b;
        channel->description.amb_color.a = ADDRESS_OF_VALUE(color)->a;
        MARK_CHANGED(channel->changed);
    }
}
static inline void SetMaterial(PTR(CGXChannels) channel, BY_VALUE(GXColor) color)
{
    if (GC_FALLS_THROUGH(COLOR_WORD(GC_ADDRESS_OF(channel->description.mat_color)) !=
                         COLOR_WORD(ADDRESS_OF_VALUE(color)))) {
        channel->description.mat_color.r = ADDRESS_OF_VALUE(color)->r;
        channel->description.mat_color.g = ADDRESS_OF_VALUE(color)->g;
        channel->description.mat_color.b = ADDRESS_OF_VALUE(color)->b;
        channel->description.mat_color.a = ADDRESS_OF_VALUE(color)->a;
        MARK_CHANGED(channel->changed);
    }
}

// Sets everything about a channel, alone in its list.
static inline void SetChannel(PTR(CGXChannels) channel, s32 which, BY_VALUE(ChannelControl) control,
                              BY_VALUE(GXColor) ambient, BY_VALUE(GXColor) material)
{
    channel->description.next = NULL;
    channel->description.chan = which;
    channel->description.flags = 0;
    channel->description.enable = ADDRESS_OF_VALUE(control)->enable;
    channel->description.amb_src = ADDRESS_OF_VALUE(control)->ambient_source;
    channel->description.mat_src = ADDRESS_OF_VALUE(control)->material_source;
    channel->description.light_mask = ADDRESS_OF_VALUE(control)->light_mask;
    channel->description.diff_fn = ADDRESS_OF_VALUE(control)->diffuse_function;
    channel->description.attn_fn = ADDRESS_OF_VALUE(control)->attenuation_function;
    channel->description.last_word = 0;
    MARK_CHANGED(channel->changed);
    SetAmbient(channel, ambient);
    SetMaterial(channel, material);
}

// Sets which channel follows another one in its list.
static inline void SetNextChannel(PTR(CGXChannels) channel, PTR(HSD_Chan) next)
{
    if (GC_FALLS_THROUGH(channel->description.next != next)) {
        channel->description.next = next;
        MARK_CHANGED(channel->changed);
    }
}

// Sets a colour channel: `channels`, then put in use, or if it is null the object's own ones that `which` designates (a
// colour and its alpha together for the last two values); the first colour and its alpha are then put in use.
void DrawContext_InitChannel(PTR(DrawContext) self, PTR(CGXChannels) channels, s32 which,
                             BY_VALUE(ChannelControl) control, BY_VALUE(GXColor) ambient, BY_VALUE(GXColor) material)
{
    if (GC_FALLS_THROUGH(channels != NULL)) {
        self->channels_in_use = channels;
        SetChannel(self->channels_in_use, which, control, ambient, material);
    } else {
        switch (GC_PATH_SWITCH(which, channel_path)) {
        case GX_COLOR0:
        case GX_COLOR1:
        case GX_ALPHA0:
        case GX_ALPHA1:
            SetChannel(GC_ADDRESS_OF(self->channels[which].settings), which, control, ambient, material);
            break;
        case GX_COLOR0A0:
            SetChannel(GC_ADDRESS_OF(self->channels[GX_COLOR0].settings), GX_COLOR0, control, ambient, material);
            SetChannel(GC_ADDRESS_OF(self->channels[GX_ALPHA0].settings), GX_ALPHA0, control, ambient, material);
            break;
        case GX_COLOR1A1:
            SetChannel(GC_ADDRESS_OF(self->channels[GX_COLOR1].settings), GX_COLOR1, control, ambient, material);
            SetChannel(GC_ADDRESS_OF(self->channels[GX_ALPHA1].settings), GX_ALPHA1, control, ambient, material);
            break;
        }
        self->channels_in_use = GC_ADDRESS_OF(self->channels[GX_COLOR0].settings);
        SetNextChannel(self->channels_in_use, GC_ADDRESS_OF(self->channels[GX_ALPHA0].settings.description));
    }
}

// Selects the settings of a combiner stage (`tev`, or the object's own first ones if it is null) and sets all of them.
// The structures: as DrawContext_InitPixel.
void DrawContext_InitTev(PTR(DrawContext) self, PTR(CGXTev) tev, u32 stage, PTR(const TevOrder) order,
                         PTR(const TevOperation) color_operation, PTR(const TevInputs) color_inputs,
                         PTR(const TevOperation) alpha_operation, PTR(const TevInputs) alpha_inputs)
{
    if (GC_FALLS_THROUGH(tev != NULL))
        self->tev = tev;
    else
        self->tev = GC_ADDRESS_OF(self->tev_stages[0].settings);
    CGXTev_Init(self->tev, stage, *order, *color_operation, *color_inputs, *alpha_operation, *alpha_inputs);
}

// Selects a description of the pixel engine (`pixel`, or the object's own one if it is null) and sets all of it. The
// original receives the structures by value, and gives a copy of each one in its turn.
void DrawContext_InitPixel(PTR(DrawContext) self, PTR(CGXPixel) pixel, u8 color_update, u8 alpha_update,
                           PTR(const PixelBlend) blend, PTR(const PixelAlphaCompare) alpha_compare,
                           PTR(const PixelDstAlpha) dst_alpha, PTR(const PixelZMode) z_mode, u8 z_before_texture,
                           u8 dither, s32 cull_mode, PTR(const PixelSize) line, PTR(const PixelSize) point)
{
    if (GC_FALLS_THROUGH(pixel != NULL))
        self->pixel = pixel;
    else
        self->pixel = GC_ADDRESS_OF(self->default_pixel);
    CGXPixel_Init(self->pixel, color_update, alpha_update, *blend, *alpha_compare, *dst_alpha, *z_mode,
                  z_before_texture, dither, cull_mode, *line, *point);
}

// The three functions below are DrawContext_InitPixel and DrawContext_InitTev where the original inlines them: with
// the object's own settings, no test is left; with a stage given, the test is there although it is never null.
static inline void InitDefaultPixel(PTR(DrawContext) self, u8 color_update, u8 alpha_update,
                                    INLINED_VALUE(PixelBlend) blend, INLINED_VALUE(PixelAlphaCompare) alpha_compare,
                                    INLINED_VALUE(PixelDstAlpha) dst_alpha, INLINED_VALUE(PixelZMode) z_mode,
                                    u8 z_before_texture, u8 dither, s32 cull_mode, INLINED_VALUE(PixelSize) line,
                                    INLINED_VALUE(PixelSize) point)
{
    self->pixel = GC_ADDRESS_OF(self->default_pixel);
    CGXPixel_Init(self->pixel, color_update, alpha_update, blend, alpha_compare, dst_alpha, z_mode, z_before_texture,
                  dither, cull_mode, line, point);
}
static inline void InitDefaultTev(PTR(DrawContext) self, u32 stage, INLINED_VALUE(TevOrder) order,
                                  INLINED_VALUE(TevOperation) color_operation, INLINED_VALUE(TevInputs) color_inputs,
                                  INLINED_VALUE(TevOperation) alpha_operation, INLINED_VALUE(TevInputs) alpha_inputs)
{
    self->tev = GC_ADDRESS_OF(self->tev_stages[0].settings);
    CGXTev_Init(self->tev, stage, order, color_operation, color_inputs, alpha_operation, alpha_inputs);
}
static inline void InitGivenTev(PTR(DrawContext) self, PTR(CGXTev) tev, u32 stage, INLINED_VALUE(TevOrder) order,
                                INLINED_VALUE(TevOperation) color_operation, INLINED_VALUE(TevInputs) color_inputs,
                                INLINED_VALUE(TevOperation) alpha_operation, INLINED_VALUE(TevInputs) alpha_inputs)
{
    if (GC_FALLS_THROUGH(tev != NULL))
        self->tev = tev;
    else
        self->tev = GC_ADDRESS_OF(self->tev_stages[0].settings);
    CGXTev_Init(self->tev, stage, order, color_operation, color_inputs, alpha_operation, alpha_inputs);
}

// Sets what a copy of the image leaves in the frame buffer: a colour and the furthest depth.
static inline void SetBackground(INLINED_VALUE(GXColor) color)
{
    hsd_vi.clear_z = 0xFFFFFF;
    hsd_vi.clear_color.r = color.r;
    hsd_vi.clear_color.g = color.g;
    hsd_vi.clear_color.b = color.b;
    hsd_vi.clear_color.a = color.a;
    hsd_vi.gamma = 0;
}

// Puts a primitive at the origin, at its own size, not turned.
static inline void ResetPlace(PTR(PlacedPrimitive) primitive)
{
    GC_VIRTUAL_CALL(primitive, SetPlace)(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
}

// Gives every setting its first value. The second combiner stage is the one left in use.
void DrawContext_Init(PTR(DrawContext) self, s32 uses_first_scale)
{
    PTR(const DrawDefaults) defaults = GC_ADDRESS_OF(draw_default_settings);

    HSD_SetRenderPixelFormat(GX_PF_RGBA6_Z24, GX_ZC_LINEAR);
    GXSetPixelFmt(GX_PF_RGBA6_Z24, GX_ZC_LINEAR);
    SetBackground(draw_background_color);
    GXSetClipMode(GX_CLIP_ENABLE);
    HSD_ZListSetSortModes(1, 1);
    self->current_camera = NULL;
    self->word_48 = 0;
    InitDefaultPixel(self, draw_default_color_update, draw_default_alpha_update, defaults->blend,
                     defaults->alpha_compare, draw_default_dst_alpha, defaults->z_mode,
                     draw_default_z_before_texture, draw_default_dither, draw_default_cull_mode, draw_default_line,
                     draw_default_point);
    InitDefaultTev(self, draw_first_tev_stage, defaults->first_stage.order,
                   defaults->first_stage.color_operation, defaults->first_stage.color_inputs,
                   defaults->first_stage.alpha_operation, defaults->first_stage.alpha_inputs);
    InitGivenTev(self, GC_ADDRESS_OF(self->tev_stages[1].settings), draw_second_tev_stage,
                 defaults->second_stage.order, defaults->second_stage.color_operation,
                 defaults->second_stage.color_inputs, defaults->second_stage.alpha_operation,
                 defaults->second_stage.alpha_inputs);
    CALL_INIT_CHANNEL(self, NULL, draw_color0_channel, defaults->color0, draw_color0_ambient,
                      draw_color0_material);
    CALL_INIT_CHANNEL(self, NULL, draw_alpha0_channel, defaults->alpha0, draw_alpha0_ambient,
                      draw_alpha0_material);
    CALL_INIT_CHANNEL(self, NULL, draw_color1_channel, defaults->color1, draw_color1_ambient,
                      draw_color1_material);
    CALL_INIT_CHANNEL(self, NULL, draw_alpha1_channel, defaults->alpha1, draw_alpha1_ambient,
                      draw_alpha1_material);
    self->drawing_shapes = 0;
    ResetPlace(GC_ADDRESS_OF(self->sprite));
    self->sprite_texture = GC_ADDRESS_OF(self->texture);
    ResetPlace(GC_ADDRESS_OF(self->second_primitive));
    ResetPlace(GC_ADDRESS_OF(self->vertex_arrays));
    ResetPlace(GC_ADDRESS_OF(self->fourth_primitive));
    ResetPlace(GC_ADDRESS_OF(self->fifth_primitive));
    ResetPlace(GC_ADDRESS_OF(self->sixth_primitive));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[0]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[1]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[2]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[3]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[4]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[5]));
    ResetPlace(GC_ADDRESS_OF(self->last_primitives[6]));
    self->word_17a0 = 5;
    self->uses_first_scale = uses_first_scale;
    self->first_scale = 1.0f;
    self->second_scale = 1.0f;
}
