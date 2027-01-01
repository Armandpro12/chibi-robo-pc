// Settings of the graphics library kept by the game (game/system/cgxstate.cpp): colour channels, a combiner stage and
// the pixel engine. Each setter marks what has changed; the Apply functions give the library only that.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through cgxstate_exports.cpp. The names
// of the classes and of the functions say what they were seen to do [hypothesis]; HSD names: see cgxstate.h. Function
// order: the original's. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cgxstate.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CGXChannels_Apply(CGXChannels* self, s32 everything);
void CGXTev_Apply(CGXTev* self, s32 everything);
void CGXTev_SetPreset(CGXTev* self, s32 preset);
void CGXTev_SetOrder(CGXTev* self, s32 coord, s32 map, s32 color);
void CGXTev_Init(CGXTev* self, u32 stage, const TevOrder* order, const TevOperation* color_operation,
                 const TevInputs* color_inputs, const TevOperation* alpha_operation, const TevInputs* alpha_inputs);
void CGXPixel_Apply(CGXPixel* self, s32 everything);
void CGXPixel_SetLineWidth(CGXPixel* self, u8 width, s32 texture_offset);
void CGXPixel_SetCullMode(CGXPixel* self, s32 mode);
void CGXPixel_SetDstAlpha(CGXPixel* self, u8 enable, u8 alpha);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetAlphaCompare(CGXPixel* self, u8 comparison0, u8 reference0, u8 operation, u8 comparison1,
                              u8 reference1);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void CGXPixel_SetAlphaUpdate(CGXPixel* self, u8 enable);
void CGXPixel_SetColorUpdate(CGXPixel* self, u8 enable);
void CGXPixel_Init(CGXPixel* self, u8 color_update, u8 alpha_update, const PixelBlend* blend,
                   const PixelAlphaCompare* alpha_compare, const PixelDstAlpha* dst_alpha, const PixelZMode* z_mode,
                   u8 z_before_texture, u8 dither, s32 cull_mode, const PixelSize* line, const PixelSize* point);
void PrimitiveTransform_DrawCylinder(PrimitiveTransform* transform, Mtx34* view, u8 slice_count);
void CSprite_DrawTexture(TexturedSprite* self, Mtx34* view, u32 texture_map, u32 matrix, u32 matrix_type,
                         u32 top_left_color, u32 top_right_color, u32 bottom_left_color, u32 bottom_right_color);

Mtx34* PrimitiveTransform_Load(PrimitiveTransform* transform, Mtx34* view);
void CTexObj_DrawQuad(CTexObj* self, u32 texture_map, u32 matrix, u32 matrix_type, const Vec* centre,
                      u32 top_left_color, u32 top_right_color, u32 bottom_left_color, u32 bottom_right_color);
void HSD_StateInvalidate(s32 kinds);
void HSD_StateSetPointSize(u8 size, s32 tex_offset);
void HSD_StateSetCullMode(s32 mode);
void HSD_StateSetLineWidth(u8 width, s32 tex_offset);
void HSD_SetupPEMode(u32 rendermode, HSD_PEDesc* pe);
void HSD_SetupChannelAll(HSD_Chan* channels);
void HSD_SetupTevStageAll(HSD_TevDesc* stages);
u32 PSMTXInverse(const Mtx34* source, Mtx34* inverse);
void PSMTXTranspose(const Mtx34* source, Mtx34* transposed);
void GXSetNumTexGens(u8 count);
void GXSetTexCoordGen2(u32 coord, u32 function, u32 source, u32 matrix, u8 normalize, u32 post_matrix);
void GXLoadNrmMtxImm(const Mtx34* matrix, u32 id);
void GXDrawCylinder(u8 slice_count);
}
#endif

// The kinds of state HSD_StateInvalidate forgets (sysdolphin/baselib/state.h).
enum {
    HSD_STATE_TEV_STAGE = 0x8,
    HSD_STATE_TEV_REGISTER = 0x10,
    HSD_STATE_TEX_COORD_GEN = 0x20,
    HSD_STATE_RENDER_MODE = 0x40
};

// Values of the graphics library.
enum {
    GX_TG_MTX2x4 = 1,
    GX_TG_TEX0 = 4,
    GX_TEV_KCSEL_K0 = 0xC,
    GX_TEV_KASEL_K0_A = 0x1C,
    GX_IDENTITY = 60,
    GX_PTIDENTITY = 125
};
#define GX_PNMTX0 0 // the GPU's first normal matrix

// Whether a part has to be given to the library: all of them are asked for, or this one has changed.
#define HAS_TO_APPLY(everything, changed) (GC_TAKEN((everything) != 0) || GC_FALLS_THROUGH((changed) != 0))

// Marks a part as changed, unless it already is.
#define MARK_CHANGED(changed)                                                                                          \
    if (GC_FALLS_THROUGH((changed) == 0))                                                                              \
    (changed) = 1

// Gives the colour channels to the library, if they have changed or if `everything` is not zero.
void CGXChannels_Apply(PTR(CGXChannels) self, s32 everything)
{
    if (HAS_TO_APPLY(everything, self->changed)) {
        self->changed = 0;
        HSD_SetupChannelAll(GC_ADDRESS_OF(self->description));
    }
}

// The same for the combiner stage, the number of texture coordinates and the coordinate. The last two marks are not
// cleared.
void CGXTev_Apply(PTR(CGXTev) self, s32 everything)
{
    if (HAS_TO_APPLY(everything, self->stage_changed)) {
        self->stage_changed = 0;
        HSD_StateInvalidate(HSD_STATE_TEV_STAGE);
        HSD_StateInvalidate(HSD_STATE_TEV_REGISTER);
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        HSD_SetupTevStageAll(GC_ADDRESS_OF(self->description));
    }
    if (HAS_TO_APPLY(everything, self->coord_count_changed)) {
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        GXSetNumTexGens(self->coord_count);
    }
    if (HAS_TO_APPLY(everything, self->coord_changed)) {
        HSD_StateInvalidate(HSD_STATE_TEV_REGISTER);
        HSD_StateInvalidate(HSD_STATE_TEX_COORD_GEN);
        GXSetTexCoordGen2(self->coord, self->coord_function, self->coord_source, self->coord_matrix, 0, GX_PTIDENTITY);
    }
}

// Marks the three parts of a combiner stage as changed.
static inline void mark_stage(PTR(CGXTev) self)
{
    MARK_CHANGED(self->stage_changed);
    MARK_CHANGED(self->coord_count_changed);
    MARK_CHANGED(self->coord_changed);
}

// Uses a preset of the graphics library instead of detailed settings.
void CGXTev_SetPreset(PTR(CGXTev) self, s32 preset)
{
    if (GC_FALLS_THROUGH(self->description.flags != 0)) {
        self->description.flags = 0;
        mark_stage(self);
    }
    if (GC_FALLS_THROUGH((s32)self->description.u.tevmode != preset)) {
        self->description.u.tevmode = preset;
        mark_stage(self);
    }
}

// Sets the texture coordinate, the texture and the colour the stage reads.
void CGXTev_SetOrder(PTR(CGXTev) self, s32 coord, s32 map, s32 color)
{
    if (GC_FALLS_THROUGH((s32)self->description.coord != coord)) {
        self->description.coord = coord;
        mark_stage(self);
    }
    if (GC_FALLS_THROUGH((s32)self->description.map != map)) {
        self->description.map = map;
        mark_stage(self);
    }
    if (GC_FALLS_THROUGH((s32)self->description.color != color)) {
        self->description.color = color;
        mark_stage(self);
    }
}

// Sets everything about a stage: what it reads, what it computes, and a texture coordinate taken from the first one of
// the vertices without a matrix (its count stays 0).
void CGXTev_Init(PTR(CGXTev) self, u32 stage, PTR(const TevOrder) order, PTR(const TevOperation) color_operation,
                 PTR(const TevInputs) color_inputs, PTR(const TevOperation) alpha_operation,
                 PTR(const TevInputs) alpha_inputs)
{
    self->description.next = NULL;
    self->description.flags = 1;
    self->description.stage = stage;
    self->description.coord = order->coord;
    self->description.map = order->map;
    self->description.color = order->color;
    self->description.u.tevconf.clr_op = color_operation->op;
    self->description.u.tevconf.clr_a = color_inputs->a;
    self->description.u.tevconf.clr_b = color_inputs->b;
    self->description.u.tevconf.clr_c = color_inputs->c;
    self->description.u.tevconf.clr_d = color_inputs->d;
    self->description.u.tevconf.clr_scale = color_operation->scale;
    self->description.u.tevconf.clr_bias = color_operation->bias;
    self->description.u.tevconf.clr_clamp = color_operation->clamp;
    self->description.u.tevconf.clr_out_reg = color_operation->out_reg;
    self->description.u.tevconf.alpha_op = alpha_operation->op;
    self->description.u.tevconf.alpha_a = alpha_inputs->a;
    self->description.u.tevconf.alpha_b = alpha_inputs->b;
    self->description.u.tevconf.alpha_c = alpha_inputs->c;
    self->description.u.tevconf.alpha_d = alpha_inputs->d;
    self->description.u.tevconf.alpha_scale = alpha_operation->scale;
    self->description.u.tevconf.alpha_bias = alpha_operation->bias;
    self->description.u.tevconf.alpha_clamp = alpha_operation->clamp;
    self->description.u.tevconf.alpha_out_reg = alpha_operation->out_reg;
    self->description.u.tevconf.mode = 0;
    self->description.u.tevconf.ras_swap = 0;
    self->description.u.tevconf.tex_swap = 0;
    self->description.u.tevconf.kcsel = GX_TEV_KCSEL_K0;
    self->description.u.tevconf.kasel = GX_TEV_KASEL_K0_A;
    self->coord_count = 0;
    self->coord = 0;
    self->coord_function = GX_TG_MTX2x4;
    self->coord_source = GX_TG_TEX0;
    self->coord_matrix = GX_IDENTITY;
    mark_stage(self);
}

// Gives the pixel engine's settings, the faces to skip and the sizes of the lines and of the points to the library,
// each one if it has changed or if `everything` is not zero.
void CGXPixel_Apply(PTR(CGXPixel) self, s32 everything)
{
    if (HAS_TO_APPLY(everything, self->description_changed)) {
        self->description_changed = 0;
        HSD_StateInvalidate(HSD_STATE_RENDER_MODE);
        HSD_SetupPEMode(0, GC_ADDRESS_OF(self->description));
    }
    if (HAS_TO_APPLY(everything, self->cull_mode_changed)) {
        self->cull_mode_changed = 0;
        HSD_StateSetCullMode(self->cull_mode);
    }
    if (HAS_TO_APPLY(everything, self->line_width_changed)) {
        self->line_width_changed = 0;
        HSD_StateSetLineWidth(self->line_width, self->line_texture_offset);
    }
    if (HAS_TO_APPLY(everything, self->point_size_changed)) {
        self->point_size_changed = 0;
        HSD_StateSetPointSize(self->point_size, self->point_texture_offset);
    }
}

// Sets the width of the lines.
void CGXPixel_SetLineWidth(PTR(CGXPixel) self, u8 width, s32 texture_offset)
{
    self->line_width = width;
    self->line_texture_offset = texture_offset;
    self->line_width_changed = 1;
}

// Sets which faces are not drawn.
void CGXPixel_SetCullMode(PTR(CGXPixel) self, s32 mode)
{
    self->cull_mode = mode;
    self->cull_mode_changed = 1;
}

// Marks the four parts of the pixel engine's settings as changed.
static inline void mark_pixel(PTR(CGXPixel) self)
{
    MARK_CHANGED(self->description_changed);
    MARK_CHANGED(self->cull_mode_changed);
    MARK_CHANGED(self->line_width_changed);
    MARK_CHANGED(self->point_size_changed);
}

// Sets or clears one flag of the pixel engine's settings.
static inline void set_pixel_flag(PTR(CGXPixel) self, u8 enable, s32 flag)
{
    if (GC_FALLS_THROUGH(enable != 0))
        self->description.flags |= flag;
    else
        self->description.flags &= ~flag;
}

// Sets the alpha written instead of the computed one, and whether it is.
void CGXPixel_SetDstAlpha(PTR(CGXPixel) self, u8 enable, u8 alpha)
{
    set_pixel_flag(self, enable, PE_DST_ALPHA);
    self->description.dst_alpha = alpha;
    mark_pixel(self);
}

// Sets the depth test, and whether the depth is written.
void CGXPixel_SetZMode(PTR(CGXPixel) self, u8 compare, u8 comparison, u8 update)
{
    set_pixel_flag(self, compare, PE_Z_COMPARE);
    set_pixel_flag(self, update, PE_Z_UPDATE);
    self->description.z_comp = comparison;
    mark_pixel(self);
}

// Sets the two tests of the alpha and how their results are combined.
void CGXPixel_SetAlphaCompare(PTR(CGXPixel) self, u8 comparison0, u8 reference0, u8 operation, u8 comparison1,
                              u8 reference1)
{
    self->description.ref0 = reference0;
    self->description.ref1 = reference1;
    self->description.alpha_comp0 = comparison0;
    self->description.alpha_op = operation;
    self->description.alpha_comp1 = comparison1;
    mark_pixel(self);
}

// Sets how a pixel is mixed with the one already there.
void CGXPixel_SetBlendMode(PTR(CGXPixel) self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation)
{
    self->description.type = type;
    self->description.src_factor = source_factor;
    self->description.dst_factor = destination_factor;
    self->description.logic_op = logic_operation;
    mark_pixel(self);
}

// Sets whether the alpha is written.
void CGXPixel_SetAlphaUpdate(PTR(CGXPixel) self, u8 enable)
{
    set_pixel_flag(self, enable, PE_ALPHA_UPDATE);
    mark_pixel(self);
}

// Sets whether the colour is written.
void CGXPixel_SetColorUpdate(PTR(CGXPixel) self, u8 enable)
{
    set_pixel_flag(self, enable, PE_COLOR_UPDATE);
    mark_pixel(self);
}

// Sets one flag of the pixel engine's settings; the flag is already clear.
static inline void add_pixel_flag(PTR(CGXPixel) self, u8 enable, s32 flag)
{
    if (GC_FALLS_THROUGH(enable != 0))
        self->description.flags |= flag;
}

// Sets everything about the pixel engine and the primitives. The original receives the structures by value: the
// address of a copy of each one.
void CGXPixel_Init(PTR(CGXPixel) self, u8 color_update, u8 alpha_update, PTR(const PixelBlend) blend,
                   PTR(const PixelAlphaCompare) alpha_compare, PTR(const PixelDstAlpha) dst_alpha,
                   PTR(const PixelZMode) z_mode, u8 z_before_texture, u8 dither, s32 cull_mode,
                   PTR(const PixelSize) line, PTR(const PixelSize) point)
{
    self->description.flags = 0;
    add_pixel_flag(self, color_update, PE_COLOR_UPDATE);
    add_pixel_flag(self, alpha_update, PE_ALPHA_UPDATE);
    add_pixel_flag(self, dst_alpha->enable, PE_DST_ALPHA);
    add_pixel_flag(self, z_before_texture, PE_Z_BEFORE_TEXTURE);
    add_pixel_flag(self, z_mode->compare, PE_Z_COMPARE);
    add_pixel_flag(self, z_mode->update, PE_Z_UPDATE);
    add_pixel_flag(self, dither, PE_DITHER);
    self->description.ref0 = alpha_compare->reference0;
    self->description.ref1 = alpha_compare->reference1;
    self->description.dst_alpha = dst_alpha->alpha;
    self->description.type = blend->type;
    self->description.src_factor = blend->source_factor;
    self->description.dst_factor = blend->destination_factor;
    self->description.logic_op = blend->logic_operation;
    self->description.z_comp = z_mode->comparison;
    self->description.alpha_comp0 = alpha_compare->comparison0;
    self->description.alpha_op = alpha_compare->operation;
    self->description.alpha_comp1 = alpha_compare->comparison1;
    self->cull_mode = cull_mode;
    self->line_width = line->size;
    self->line_texture_offset = line->texture_offset;
    self->point_size = point->size;
    self->point_texture_offset = point->texture_offset;
    mark_pixel(self);
}

// Draws a cylinder where the primitive is; its normals are turned by the transpose of the inverse matrix.
void PrimitiveTransform_DrawCylinder(PTR(PrimitiveTransform) transform, PTR(Mtx34) view, u8 slice_count)
{
    GC_GUEST_LOCAL(Mtx34, normal_matrix);
    GC_GUEST_LOCAL(Mtx34, inverse);

    PSMTXInverse(PrimitiveTransform_Load(transform, view), GC_ADDRESS_OF(inverse));
    PSMTXTranspose(GC_ADDRESS_OF(inverse), GC_ADDRESS_OF(normal_matrix));
    GXLoadNrmMtxImm(GC_ADDRESS_OF(normal_matrix), GX_PNMTX0);
    GXDrawCylinder(slice_count);
}

// Draws the sprite's texture, if it has one, with a colour for each corner.
void CSprite_DrawTexture(PTR(TexturedSprite) self, PTR(Mtx34) view, u32 texture_map, u32 matrix, u32 matrix_type,
                         u32 top_left_color, u32 top_right_color, u32 bottom_left_color, u32 bottom_right_color)
{
    if (GC_FALLS_THROUGH(self->texture != NULL)) {
        PrimitiveTransform_Load(GC_ADDRESS_OF(self->transform), view);
        CTexObj_DrawQuad(self->texture, texture_map, matrix, matrix_type, GC_ADDRESS_OF(self->centre), top_left_color,
                         top_right_color, bottom_left_color, bottom_right_color);
    }
}
