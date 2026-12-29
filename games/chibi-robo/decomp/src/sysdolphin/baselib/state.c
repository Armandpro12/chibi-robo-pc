/* HSD render state (sysdolphin/baselib/state.c): the pixel engine, primitive and material settings last given to the GX
 * library, each given again only when it changes, and the colour channels of a render mode.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * state_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols
 * (CC0 1.0) and doldecomp/melee's sysdolphin (names only, project rules) [hypothesis: same size and order, or same
 * role]; the names of the data are this project's. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). */

#include "decomp/gcsrc.h"
#include "state.h"

#if GC_ORIGINAL_COMPILER
/* The unit's channel settings, completed by HSD_SetupChannelMode. Separate objects, as in the original: the compiler
 * addresses them from one base. Fields: next, channel, flags, ambient and material colours, lighting enabled, sources
 * of the two colours, light mask, diffuse and attenuation functions, reserved. */
/* The specular lights. */
static HSD_Chan specular_channel = {
    NULL, GX_COLOR1, 0, { { 0, 0, 0, 0 } }, { { 0xFF, 0xFF, 0xFF, 0xFF } }, 1, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_NONE,
    GX_AF_SPEC, 0
};
/* The lit colour. */
static HSD_Chan diffuse_channel = {
    NULL, GX_COLOR0, 0, { { 0, 0, 0, 0 } }, { { 0xFF, 0xFF, 0xFF, 0xFF } }, 1, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_CLAMP,
    GX_AF_SPOT, 0
};
/* The lit alpha. */
static HSD_Chan alpha_channel = {
    NULL, GX_ALPHA0, 0, { { 0, 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 1, GX_SRC_REG, GX_SRC_REG, 0, GX_DF_CLAMP, GX_AF_SPOT, 0
};
/* The alpha of the vertices, when the lit alpha goes on the second channel. */
static HSD_Chan vertex_alpha_channel = {
    NULL, GX_ALPHA0, 0, { { 0, 0, 0, 0 } }, { { 0, 0, 0, 0 } }, 0, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_CLAMP, GX_AF_SPOT, 0
};
/* The colour and the alpha without lighting. */
static HSD_Chan unlit_channel = {
    NULL, GX_COLOR0, 0, { { 0, 0, 0, 0 } }, { { 0xFF, 0xFF, 0xFF, 0xFF } }, 0, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE,
    GX_AF_NONE, 0
};
static HSD_Chan unlit_alpha_channel = {
    NULL, GX_ALPHA0, 0, { { 0, 0, 0, 0 } }, { { 0, 0, 0, 0xFF } }, 0, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE,
    GX_AF_NONE, 0
};

/* Functions of tev.c that forget the state it keeps. */
void HSD_StateInvalidateColorChannel(void);
void HSD_StateInvalidateTevStage(void);
void HSD_StateInvalidateTevRegister(void);
void HSD_StateInvalidateTexCoordGen(void);

/* What HSD_StateInvalidate calls for each kind of state. */
static StateInvalidator state_invalidators[STATE_INVALIDATOR_COUNT] = {
    { HSD_STATE_PRIMITIVE, _HSD_StateInvalidatePrimitive },
    { HSD_STATE_VTX_ATTR, _HSD_StateInvalidateVtxAttr },
    { HSD_STATE_COLOR_CHANNEL, HSD_StateInvalidateColorChannel },
    { HSD_STATE_TEV_STAGE, HSD_StateInvalidateTevStage },
    { HSD_STATE_TEV_REGISTER, HSD_StateInvalidateTevRegister },
    { HSD_STATE_TEX_COORD_GEN, HSD_StateInvalidateTexCoordGen },
    { HSD_STATE_RENDER_MODE, _HSD_StateInvalidateRenderMode },
    { 0, NULL }
};

/* The ambient colour used without an ambient light: opaque black. */
GXColor state_default_ambient = { 0, 0, 0, 0xFF };

/* Zero-initialised data of the unit: the settings last given to the GX library. */
extern StateMaterial state_material;
extern u8 state_dither;
extern u8 state_z_comp_loc;
extern u8 state_dst_alpha;
extern u8 state_dst_alpha_enable;
extern u8 state_alpha_update;
extern u8 state_color_update;
extern u8 state_alpha_ref1;
extern s32 state_alpha_comp1;
extern s32 state_alpha_op;
extern u8 state_alpha_ref0;
extern s32 state_alpha_comp0;
extern u8 state_z_update;
extern s32 state_z_func;
extern u8 state_z_enable;
extern s32 state_blend_logic_op;
extern s32 state_blend_dst;
extern s32 state_blend_src;
extern s32 state_blend_type;
extern s32 state_cull_mode;
extern s32 state_point_tex_offset;
extern u8 state_point_size;
extern s32 state_line_tex_offset;
extern u8 state_line_width;

/* Functions of other units and of the GX library this unit calls. */
void GXSetLineWidth(u8 width, s32 tex_offset);
void GXSetPointSize(u8 size, s32 tex_offset);
void GXSetCullMode(s32 mode);
void GXSetAlphaCompare(s32 comp0, u8 ref0, s32 op, s32 comp1, u8 ref1);
void GXSetBlendMode(s32 type, s32 src_factor, s32 dst_factor, s32 logic_op);
void GXSetColorUpdate(u8 enable);
void GXSetAlphaUpdate(u8 enable);
void GXSetZMode(u8 compare_enable, s32 func, u8 update_enable);
void GXSetZCompLoc(u8 before_texture);
void GXSetDither(u8 dither);
void GXSetDstAlpha(u8 enable, u8 alpha);
void HSD_ClearVtxDesc(void);
void HSD_SetupChannel(HSD_Chan* ch);
void HSD_StateDisableChannelLighting(s32 chan);
void HSD_StateSetNumChans(s32 count);
void HSD_StateSetNumTexGens(void);
s32 HSD_StateGetNumTevStages(void);
u32 HSD_StateAssignTev(void);
void HSD_StateSetNumTevStages(void);
void HSD_SetupTevStage(HSD_TevDesc* desc);
void HSD_SetTevRegAll(void);
s32 HSD_LObjGetLightMaskDiffuse(void);
s32 HSD_LObjGetLightMaskAlpha(void);
s32 HSD_LObjGetLightMaskSpecular(void);
s32 HSD_LObjGetNbActive(void);
HSD_LObj* HSD_LObjGetActiveByID(s32 id);
HSD_LObj* HSD_LObjGetActiveByIndex(s32 index);
void HSD_LObjSetup(HSD_LObj* lobj, GXColor color, f32 shininess);
void HSD_MulColor(GXColor* a, GXColor* b, GXColor* result);
#endif

/* Forgets the state of each kind in `kinds` (HSD_STATE_*), so that it is given again to the GX library. */
void HSD_StateInvalidate(s32 kinds)
{
    s32 index;

    for (index = 0; GC_TAKEN(state_invalidators[index].kind != 0); index++) {
        if (GC_FALLS_THROUGH((kinds & state_invalidators[index].kind) != 0))
            state_invalidators[index].invalidate();
    }
}

/* Forgets the pixel engine settings: values no setting takes, zero for the references and the destination alpha. */
void _HSD_StateInvalidateRenderMode(void)
{
    state_blend_type = -1;
    state_blend_src = -1;
    state_blend_dst = -1;
    state_blend_logic_op = -1;
    state_z_enable = 0xFF;
    state_z_func = -1;
    state_z_update = 0xFF;
    state_alpha_comp0 = -1;
    state_alpha_ref0 = 0;
    state_alpha_op = -1;
    state_alpha_comp1 = -1;
    state_alpha_ref1 = 0;
    state_color_update = 0xFF;
    state_alpha_update = 0xFF;
    state_dst_alpha_enable = 0xFF;
    state_dst_alpha = 0;
    state_z_comp_loc = 0xFF;
    state_dither = 0xFF;
}

/* Forgets the vertex descriptions (pobj.c). */
void _HSD_StateInvalidateVtxAttr(void)
{
    HSD_ClearVtxDesc();
}

/* Forgets the point size, the line width and the culling mode. */
void _HSD_StateInvalidatePrimitive(void)
{
    state_point_size = 0;
    state_cull_mode = -1;
    state_line_width = 0xFF;
}

/* Turns the writing of alpha into the frame buffer on or off. */
void HSD_StateSetAlphaUpdate(s32 enable)
{
    u8 update = enable ? GX_TRUE : GX_FALSE;

    if (GC_FALLS_THROUGH(state_alpha_update != update)) {
        GXSetAlphaUpdate(update);
        state_alpha_update = update;
    }
}

/* Turns the writing of colour into the frame buffer on or off. */
void HSD_StateSetColorUpdate(s32 enable)
{
    u8 update = enable ? GX_TRUE : GX_FALSE;

    if (GC_FALLS_THROUGH(state_color_update != update)) {
        GXSetColorUpdate(update);
        state_color_update = update;
    }
}

/* Sets the size of the points and the texture coordinate offset at their edges. */
void HSD_StateSetPointSize(u8 size, s32 tex_offset)
{
    if (GC_TAKEN(state_point_size != size) || GC_FALLS_THROUGH(state_point_tex_offset != tex_offset)) {
        GXSetPointSize(size, tex_offset);
        state_point_size = size;
        state_point_tex_offset = tex_offset;
    }
}

/* Gives the depth test and depth writing settings if one of them changed. A macro: `function` is computed again at each
 * use, its branches included, as in the original (HSD_SetupPEMode). */
#define SET_Z_MODE(enable, function, update_enable)                                                                    \
    {                                                                                                                  \
        u8 compare = (enable) ? GX_TRUE : GX_FALSE;                                                                    \
        u8 update = (update_enable) ? GX_TRUE : GX_FALSE;                                                              \
                                                                                                                       \
        if (GC_TAKEN(state_z_enable != compare) || GC_TAKEN(state_z_func != (function)) ||                             \
            GC_FALLS_THROUGH(state_z_update != update)) {                                                              \
            GXSetZMode(compare, (function), update);                                                                   \
            state_z_enable = compare;                                                                                  \
            state_z_func = (function);                                                                                 \
            state_z_update = update;                                                                                   \
        }                                                                                                              \
    }

/* Sets the depth test (off, or on with the comparison `func`) and whether depth is written. */
void HSD_StateSetZMode(s32 enable, s32 func, s32 update_enable)
{
    SET_Z_MODE(enable, func, update_enable)
}

/* Sets which faces are not drawn. */
void HSD_StateSetCullMode(s32 mode)
{
    if (GC_FALLS_THROUGH(state_cull_mode != mode)) {
        GXSetCullMode(mode);
        state_cull_mode = mode;
    }
}

/* Sets the width of the lines and the texture coordinate offset at their edges. */
void HSD_StateSetLineWidth(u8 width, s32 tex_offset)
{
    if (GC_TAKEN(state_line_width != width) || GC_FALLS_THROUGH(state_line_tex_offset != tex_offset)) {
        GXSetLineWidth(width, tex_offset);
        state_line_width = width;
        state_line_tex_offset = tex_offset;
    }
}

/* Records the shininess of the material, used by the specular lights. */
void HSD_SetMaterialShininess(f32 shininess)
{
    state_material.shininess = shininess;
}

/* An opacity, clamped to [0, 1]. */
static inline f32 HSD_ClampUnit(f32 value)
{
    if (GC_FALLS_THROUGH(value <= 0.0F))
        return 0.0F;
    if (GC_FALLS_THROUGH(value >= 1.0F))
        return 1.0F;
    return value;
}

/* Records the colours of the material, and its opacity (0 to 1, clamped) as a byte.
 * NonMatching (CodeWarrior): the original has three instructions of the start in another order. */
void HSD_SetMaterialColor(GXColor ambient, GXColor diffuse, GXColor specular, f32 alpha)
{
    state_material.ambient = ambient;
    state_material.diffuse = diffuse;
    state_material.specular = specular;
    state_material.alpha = (u8)GC_FMULS(255.0F, HSD_ClampUnit(alpha));
}

/* Sets up everything a render mode decides before drawing: a TEV stage that passes the rasterized colour if none is
 * assigned yet, the pixel engine (`pe`, or the settings of the render mode if null), the TEV registers and counts, and
 * the colour channels. */
void HSD_SetupRenderModeWithCustomPE(u32 rendermode, PTR(HSD_PEDesc) pe)
{
    GC_GUEST_LOCAL(HSD_TevDesc, pass_color);

    if (GC_FALLS_THROUGH(HSD_StateGetNumTevStages() == 0)) {
        pass_color.flags = 0;
        pass_color.stage = HSD_StateAssignTev();
        pass_color.coord = GX_TEXCOORD_NULL;
        pass_color.map = GX_TEXMAP_NULL;
        pass_color.color = GX_COLOR0A0;
        pass_color.u.tevmode = GX_PASSCLR;
        HSD_SetupTevStage(GC_ADDRESS_OF(pass_color));
    }
    GC_CALL(HSD_SetupPEMode)(rendermode, pe);
    HSD_SetTevRegAll();
    HSD_StateSetNumTevStages();
    HSD_StateSetNumTexGens();
    GC_CALL(HSD_SetupChannelMode)(rendermode);
}

/* Gives the constant alpha written to the frame buffer, and whether it is used. Only inlined in the original, as the
 * four functions below [hypothesis on the names]. */
static inline void HSD_StateSetDstAlpha(s32 enable, u8 alpha)
{
    u8 use = enable ? GX_TRUE : GX_FALSE;

    if (GC_TAKEN(state_dst_alpha_enable != use) || GC_FALLS_THROUGH(state_dst_alpha != alpha)) {
        GXSetDstAlpha(use, alpha);
        state_dst_alpha_enable = use;
        state_dst_alpha = alpha;
    }
}

/* Sets how a pixel is blended with the frame buffer. */
static inline void HSD_StateSetBlendMode(s32 type, s32 src_factor, s32 dst_factor, s32 logic_op)
{
    if (GC_TAKEN(state_blend_type != type) || GC_TAKEN(state_blend_src != src_factor) ||
        GC_TAKEN(state_blend_dst != dst_factor) || GC_FALLS_THROUGH(state_blend_logic_op != logic_op)) {
        GXSetBlendMode(type, src_factor, dst_factor, logic_op);
        state_blend_type = type;
        state_blend_src = src_factor;
        state_blend_dst = dst_factor;
        state_blend_logic_op = logic_op;
    }
}

/* Sets whether the depth test comes before the texture (and so before the alpha test) or after. */
static inline void HSD_StateSetZCompLoc(s32 before_texture)
{
    u8 before = before_texture ? GX_TRUE : GX_FALSE;

    if (GC_FALLS_THROUGH(state_z_comp_loc != before)) {
        GXSetZCompLoc(before);
        state_z_comp_loc = before;
    }
}

/* Sets the two alpha comparisons and how they combine. */
static inline void HSD_StateSetAlphaCompare(s32 comp0, u8 ref0, s32 op, s32 comp1, u8 ref1)
{
    if (GC_TAKEN(state_alpha_comp0 != comp0) || GC_TAKEN(state_alpha_ref0 != ref0) ||
        GC_TAKEN(state_alpha_op != op) || GC_TAKEN(state_alpha_comp1 != comp1) ||
        GC_FALLS_THROUGH(state_alpha_ref1 != ref1)) {
        GXSetAlphaCompare(comp0, ref0, op, comp1, ref1);
        state_alpha_comp0 = comp0;
        state_alpha_ref0 = ref0;
        state_alpha_op = op;
        state_alpha_comp1 = comp1;
        state_alpha_ref1 = ref1;
    }
}

/* Turns dithering on or off. */
static inline void HSD_StateSetDither(s32 enable)
{
    u8 dither = enable ? GX_TRUE : GX_FALSE;

    if (GC_FALLS_THROUGH(state_dither != dither)) {
        GXSetDither(dither);
        state_dither = dither;
    }
}

/* The depth comparison of a render mode: always drawn, or drawn at the same depth or in front. */
#define RENDER_MODE_Z_FUNC(rendermode)                                                                                 \
    (GC_FALLS_THROUGH(((rendermode) & RENDER_Z_ALWAYS) != 0) ? GX_ALWAYS : GX_LEQUAL)

/* Gives the pixel engine settings of `pe`, or without one those of the render mode: transparent or opaque, its depth
 * test, and, for a transparent render mode that writes depth, an alpha test that skips the fully transparent pixels
 * (the depth test then comes after the texture). */
void HSD_SetupPEMode(u32 rendermode, PTR(HSD_PEDesc) pe)
{
    if (GC_FALLS_THROUGH(pe != NULL)) {
        HSD_StateSetColorUpdate(pe->flags & PE_COLOR_UPDATE);
        HSD_StateSetAlphaUpdate(pe->flags & PE_ALPHA_UPDATE);
        HSD_StateSetDstAlpha(pe->flags & PE_DST_ALPHA, pe->dst_alpha);
        HSD_StateSetBlendMode(pe->type, pe->src_factor, pe->dst_factor, pe->logic_op);
        HSD_StateSetZMode(pe->flags & PE_Z_COMPARE, pe->z_comp, pe->flags & PE_Z_UPDATE);
        HSD_StateSetZCompLoc(pe->flags & PE_Z_BEFORE_TEXTURE);
        HSD_StateSetAlphaCompare(pe->alpha_comp0, pe->ref0, pe->alpha_op, pe->alpha_comp1, pe->ref1);
        HSD_StateSetDither(pe->flags & PE_DITHER);
    } else {
        HSD_StateSetColorUpdate(GX_TRUE);
        HSD_StateSetAlphaUpdate(GX_FALSE);
        HSD_StateSetDstAlpha(GX_FALSE, 0);
        HSD_StateSetBlendMode((rendermode & RENDER_XLU) ? GX_BM_BLEND : GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA,
                              GX_LO_SET);
        SET_Z_MODE(GX_TRUE, RENDER_MODE_Z_FUNC(rendermode), (rendermode & RENDER_NO_ZUPDATE) ? GX_FALSE : GX_TRUE)
        if (GC_FALLS_THROUGH((rendermode & RENDER_NO_ZUPDATE) == 0) &&
            GC_FALLS_THROUGH((rendermode & RENDER_XLU) != 0)) {
            HSD_StateSetZCompLoc(GX_FALSE);
            HSD_StateSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_GREATER, 0);
        } else {
            HSD_StateSetZCompLoc(GX_TRUE);
            HSD_StateSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
        }
        HSD_StateSetDither(GX_TRUE);
    }
}

/* Where a channel takes a colour from: the vertices, or the channel's register. */
#define CHANNEL_SOURCE(from_vertices) ((from_vertices) ? (s32)GX_SRC_VTX : (s32)GX_SRC_REG)

/* Sets up the colour channels of a render mode: the specular lights on the second channel, and on the first one the
 * lit colour and alpha (with the ambient light) or the material's or vertices' own. The alpha comes from where the
 * colour does unless the render mode says otherwise; when only the vertices' alpha is wanted, it goes on the second
 * channel. */
void HSD_SetupChannelMode(u32 rendermode)
{
    PTR(HSD_LObj) lobj;
    u32 color_source;
    u32 alpha_source;
    s32 specular;
    s32 vertex_alpha;

    specular = 0;
    vertex_alpha = 0;
    color_source = rendermode & RENDER_DIFFUSE_BITS;
    if (GC_FALLS_THROUGH(color_source == 0))
        color_source = RENDER_DIFFUSE_MAT;
    alpha_source = rendermode & RENDER_ALPHA_BITS;
    if (GC_FALLS_THROUGH(alpha_source == 0))
        alpha_source = color_source << RENDER_ALPHA_SHIFT;

    if (GC_FALLS_THROUGH((rendermode & RENDER_SPECULAR) != 0)) {
        s32 count;
        s32 index;

        specular_channel.light_mask = HSD_LObjGetLightMaskSpecular();
        HSD_SetupChannel(GC_ADDRESS_OF(specular_channel));
        specular = 1;
        count = HSD_LObjGetNbActive();
        for (index = 0; GC_TAKEN(index < count); index++) {
            lobj = HSD_LObjGetActiveByIndex(index);
            if (GC_FALLS_THROUGH(lobj != NULL))
                HSD_LObjSetup(lobj, lobj->color, state_material.shininess);
        }
    }

    if (GC_FALLS_THROUGH((rendermode & RENDER_DIFFUSE) != 0)) {
        u8 alpha;

        lobj = HSD_LObjGetActiveByID(GX_LIGHT_AMBIENT);
        if (GC_FALLS_THROUGH(lobj != NULL) && GC_FALLS_THROUGH((lobj->flags & LOBJ_DIFFUSE) != 0)) {
            HSD_MulColor(GC_ADDRESS_OF(state_material.ambient), GC_ADDRESS_OF(lobj->color),
                         GC_ADDRESS_OF(diffuse_channel.amb_color.color));
        } else {
            diffuse_channel.amb_color.color = state_default_ambient;
        }
        diffuse_channel.mat_src = CHANNEL_SOURCE(color_source & RENDER_DIFFUSE_VTX);
        diffuse_channel.light_mask = HSD_LObjGetLightMaskDiffuse();
        HSD_SetupChannel(GC_ADDRESS_OF(diffuse_channel));

        if (GC_FALLS_THROUGH((alpha_source & RENDER_ALPHA_VTX) != 0)) {
            alpha_channel.chan = GX_ALPHA1;
            vertex_alpha = 1;
            HSD_SetupChannel(GC_ADDRESS_OF(vertex_alpha_channel));
        } else {
            alpha_channel.chan = GX_ALPHA0;
        }
        alpha_channel.light_mask = HSD_LObjGetLightMaskAlpha();
        if (GC_FALLS_THROUGH(lobj != NULL) && GC_FALLS_THROUGH((lobj->flags & LOBJ_ALPHA) != 0))
            alpha = lobj->color.a;
        else
            alpha = 0;
        if (GC_FALLS_THROUGH(alpha_channel.light_mask != 0)) {
            alpha_channel.enable = 1;
            alpha_channel.mat_color.color.a = 0xFF;
            alpha_channel.amb_color.color.a = alpha;
        } else {
            alpha_channel.enable = 0;
            alpha_channel.mat_color.color.a = alpha;
        }
        HSD_SetupChannel(GC_ADDRESS_OF(alpha_channel));
    } else {
        unlit_channel.mat_src = CHANNEL_SOURCE(color_source & RENDER_DIFFUSE_VTX);
        HSD_SetupChannel(GC_ADDRESS_OF(unlit_channel));
        unlit_alpha_channel.mat_src = CHANNEL_SOURCE(alpha_source & RENDER_ALPHA_VTX);
        HSD_SetupChannel(GC_ADDRESS_OF(unlit_alpha_channel));
    }

    if (GC_FALLS_THROUGH(specular != 0)) {
        if (GC_FALLS_THROUGH(vertex_alpha == 0))
            HSD_StateDisableChannelLighting(GX_ALPHA1);
        HSD_StateSetNumChans(2);
    } else if (GC_FALLS_THROUGH(vertex_alpha != 0)) {
        HSD_StateDisableChannelLighting(GX_COLOR1);
        HSD_StateSetNumChans(2);
    } else {
        HSD_StateDisableChannelLighting(GX_COLOR1A1);
        HSD_StateSetNumChans(1);
    }
}
