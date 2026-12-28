/* HSD material objects (sysdolphin/baselib/mobj.c): the current material, the render mode flags, material animations,
 * the TEV expression of a material and its compilation, the material set-up before drawing, the toon and shadow
 * textures shared by every material, and the material class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * mobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, toon texture description, strings) are program data, defined for the original compiler only; clang
 * reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's mobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols (CC0 1.0:
 * HSD_MObjGetFlags, HSD_MObjSetDefaultClass) and doldecomp/melee's sysdolphin (names only, project rules); two names
 * are this project's [hypothesis] (HSD_MObjGetDefaultClass, HSD_MObjSetAmbientColor). The code was written from the
 * disassembly of both versions (identical in US and PAL, the addresses aside). This game's mobj.c differs from
 * cbr_decomp's: animation values are clamped to [0, 1], the colour setters check the material, the TEV expression
 * follows the diffuse and alpha sources of the render mode, and the material class has an update function.
 * Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw: the
 * console compiler is told so here rather than in the zone's option set (CodeWarrior pragma, probe of lot 5 over
 * the HSD C units: no function lost, eight gained). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "mobj.h"

#if GC_ORIGINAL_COMPILER
/* The material class: its info_init, every other field zero until MObjInfoInit fills them. */
void MObjInfoInit(void);
HSD_MObjInfo hsdMObj = { { { MObjInfoInit } } };

/* Zero-initialised data of the unit, the parent class (class.c), and a constant. */
extern HSD_ClassInfo hsdClass;
extern PTR(HSD_ClassInfo) default_class;
extern PTR(HSD_MObj) current_mobj;
extern PTR(HSD_TObj) tobj_toon;
extern PTR(HSD_TObj) tobj_shadows;
/* An opaque alpha (0xFF), the constant of the vertex alpha source [hypothesis on the name]. */
extern u8 alpha_one;

/* Functions of other units and libraries this unit calls. */
void HSD_AObjInterpretAnim(HSD_AObj* aobj, void* object, void (*update)(void* object, s32 type, HSD_ObjData* value));
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjRemove(HSD_AObj* aobj);
HSD_AObj* HSD_AObjLoadDesc(HSD_AObjDesc* desc);
void HSD_TObjRemoveAnimAll(HSD_TObj* tobj);
void HSD_TObjAddAnimAll(HSD_TObj* tobj, HSD_TexAnim* texanim);
void HSD_TObjReqAnimAllByFlags(HSD_TObj* tobj, f32 frame, u32 flags);
void HSD_TObjAnimAll(HSD_TObj* tobj);
HSD_TObj* HSD_TObjLoadDesc(HSD_TObjDesc* desc);
void HSD_TObjRemoveAll(HSD_TObj* tobj);
void HSD_TObjAssignResources(HSD_TObj* tobj);
void HSD_TObjSetup(HSD_TObj* tobj);
void HSD_TObjSetupTextureCoordGen(HSD_TObj* tobj);
void HSD_TObjSetupVolatileTev(HSD_TObj* tobj, u32 rendermode);
s32 HSD_TExpGetType(HSD_TExp* texp);
HSD_TExp* HSD_TExpTev(HSD_TExp** list);
HSD_TExp* HSD_TExpCnst(void* value, s32 input, s32 type, HSD_TExp** list);
void HSD_TExpOrder(HSD_TExp* texp, HSD_TObj* tobj, s32 channel);
void HSD_TExpColorOp(HSD_TExp* texp, s32 op, s32 bias, s32 scale, u8 clamp);
void HSD_TExpAlphaOp(HSD_TExp* texp, s32 op, s32 bias, s32 scale, u8 clamp);
void HSD_TExpColorIn(HSD_TExp* texp, s32 sel_a, HSD_TExp* exp_a, s32 sel_b, HSD_TExp* exp_b, s32 sel_c,
                     HSD_TExp* exp_c, s32 sel_d, HSD_TExp* exp_d);
void HSD_TExpAlphaIn(HSD_TExp* texp, s32 sel_a, HSD_TExp* exp_a, s32 sel_b, HSD_TExp* exp_b, s32 sel_c,
                     HSD_TExp* exp_c, s32 sel_d, HSD_TExp* exp_d);
HSD_TExp* HSD_TExpFreeList(HSD_TExp* texp, s32 type, s32 all);
void HSD_TExpFreeTevDesc(HSD_TExpTevDesc* tevdesc);
s32 HSD_TExpCompile(HSD_TExp* texp, HSD_TExpTevDesc** tevdesc, HSD_TExp** list);
void HSD_TExpSetupTev(HSD_TExpTevDesc* tevdesc, HSD_TExp* texp);
void HSD_StateInitTev(void);
void HSD_SetMaterialColor(GXColor ambient, GXColor diffuse, GXColor specular, f32 alpha);
void HSD_SetMaterialShininess(f32 shininess);
void HSD_SetupRenderModeWithCustomPE(u32 rendermode, HSD_PEDesc* pe);
void* hsdAllocMemPiece(s32 size);
void hsdFreeMemPiece(void* piece, s32 size);
HSD_ClassInfo* hsdSearchClassInfo(char* name);
HSD_Class* hsdNew(HSD_ClassInfo* info);
s32 hsdIsDescendantOf(HSD_ClassInfo* info, HSD_ClassInfo* ancestor);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void* memcpy(void* destination, const void* source, u32 size);
void* memset(void* destination, s32 value, u32 size);
void OSReport(const char* format, ...);
void __assert(const char* file, s32 line, const char* expression);

/* Lets a texture add its stages to a material's TEV expression (its class's make_texp): `lightmap` the kind of
 * lightmap asked for, `done` those already added; the colour and alpha expressions are updated in place. */
static inline void tobj_make_texp(PTR(HSD_TObj) tobj, u32 lightmap, u32 done, PTR(HSD_TExp)* colour,
                                  PTR(HSD_TExp)* alpha, PTR(PTR(HSD_TExp)) list)
{
    GC_PTR_CAST(HSD_TObjInfo, tobj->parent.parent.class_info)->make_texp(tobj, lightmap, done, colour, alpha, list);
}
#endif

/* A failed assertion of this unit at `line` (the original's line), with the text of its condition. */
#define MOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(mobj_file, "mobj.c"), line, expression)

/* The material's class. */
static inline PTR(HSD_MObjInfo) HSD_MObjGetInfo(PTR(HSD_MObj) mobj)
{
    return GC_PTR_CAST(HSD_MObjInfo, mobj->parent.class_info);
}

/* An animation value of a colour component, clamped to [0, 1]. */
static inline f32 HSD_ClampUnit(f32 value)
{
    if (GC_FALLS_THROUGH(value <= 0.0F))
        return 0.0F;
    if (GC_FALLS_THROUGH(value >= 1.0F))
        return 1.0F;
    return value;
}

/* An animation value of a colour component as a byte: clamped to [0, 1], then scaled to [0, 255]. */
static inline u8 HSD_ColorByte(f32 value)
{
    return (u8)GC_FMULS(255.0F, HSD_ClampUnit(value));
}

/* Makes `mobj` the material being drawn (null: none) [hypothesis on the meaning: from the names and the callers of
 * cbr_decomp's dobj.c, which set it before drawing a display object and clear it after]. */
void HSD_MObjSetCurrent(PTR(HSD_MObj) mobj)
{
    current_mobj = mobj;
}

/* The material's render mode flags, 0 if there is no material. */
u32 HSD_MObjGetFlags(PTR(HSD_MObj) mobj)
{
    if (mobj != NULL)
        return mobj->rendermode;
    return 0;
}

/* Sets the flags of `flags` in the material's render mode; nothing if there is no material. */
void HSD_MObjSetFlags(PTR(HSD_MObj) mobj, u32 flags)
{
    if (GC_TAKEN(mobj == NULL))
        return;
    mobj->rendermode |= flags;
}

/* Clears the flags of `flags` in the material's render mode; nothing if there is no material. */
void HSD_MObjClearFlags(PTR(HSD_MObj) mobj, u32 flags)
{
    if (GC_TAKEN(mobj == NULL))
        return;
    mobj->rendermode &= ~flags;
}

/* Removes the material's animation (MOBJ_ANIM) and its textures' (TOBJ_ANIM). */
void HSD_MObjRemoveAnimByFlags(PTR(HSD_MObj) mobj, u32 flags)
{
    if (GC_TAKEN(mobj == NULL))
        return;
    if (GC_FALLS_THROUGH(flags & MOBJ_ANIM)) {
        HSD_AObjRemove(mobj->aobj);
        mobj->aobj = NULL;
    }
    if (GC_FALLS_THROUGH(flags & TOBJ_ANIM))
        HSD_TObjRemoveAnimAll(mobj->tobj);
}

/* Gives the material its animation (the previous one removed) and its textures theirs. */
void HSD_MObjAddAnim(PTR(HSD_MObj) mobj, PTR(HSD_MatAnim) matanim)
{
    if (mobj == NULL)
        return;
    if (matanim != NULL) {
        if (mobj->aobj != NULL)
            HSD_AObjRemove(mobj->aobj);
        mobj->aobj = HSD_AObjLoadDesc(matanim->aobjdesc);
        HSD_TObjAddAnimAll(mobj->tobj, matanim->texanim);
    }
}

/* Starts the material's animation (MOBJ_ANIM) and those of its textures the flags ask for, at `frame`. */
void HSD_MObjReqAnimByFlags(PTR(HSD_MObj) mobj, f32 frame, u32 flags)
{
    if (GC_TAKEN(mobj == NULL))
        return;
    if (GC_FALLS_THROUGH(flags & MOBJ_ANIM))
        HSD_AObjReqAnim(mobj->aobj, frame);
    HSD_TObjReqAnimAllByFlags(mobj->tobj, frame, flags);
}

/* Gives a material the value of one of its animation tracks: a colour component of its material colours (a byte),
 * its alpha (the track holds the transparency, 1 - alpha) or a reference value of its pixel engine settings; each
 * value clamped to [0, 1]. Nothing without the material colours or pixel engine settings the track changes. */
void MObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value)
{
    PTR(HSD_MObj) mobj = GC_PTR_CAST(HSD_MObj, object);

    if (GC_TAKEN(mobj == NULL))
        return;

    switch (GC_PATH_JUMP_TABLE(type, HSD_A_M_PE_DSTALPHA + 1)) {
    case HSD_A_M_AMBIENT_R:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->ambient.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_AMBIENT_G:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->ambient.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_AMBIENT_B:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->ambient.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_DIFFUSE_R:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->diffuse.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_DIFFUSE_G:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->diffuse.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_DIFFUSE_B:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->diffuse.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_ALPHA:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->alpha = HSD_ClampUnit(GC_FSUBS(1.0F, value->fv));
        break;
    case HSD_A_M_SPECULAR_R:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->specular.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_SPECULAR_G:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->specular.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_SPECULAR_B:
        if (GC_TAKEN(mobj->mat == NULL))
            break;
        mobj->mat->specular.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_PE_REF0:
        if (GC_TAKEN(mobj->pe == NULL))
            break;
        mobj->pe->ref0 = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_PE_REF1:
        if (GC_TAKEN(mobj->pe == NULL))
            break;
        mobj->pe->ref1 = HSD_ColorByte(value->fv);
        break;
    case HSD_A_M_PE_DSTALPHA:
        if (GC_TAKEN(mobj->pe == NULL))
            break;
        mobj->pe->dst_alpha = HSD_ColorByte(value->fv);
        break;
    }
}

/* Plays one frame of the material's animation (through its class's update function) and of its textures'. */
void HSD_MObjAnim(PTR(HSD_MObj) mobj)
{
    if (mobj == NULL)
        return;
    HSD_AObjInterpretAnim(mobj->aobj, mobj, HSD_MObjGetInfo(mobj)->update);
    HSD_TObjAnimAll(mobj->tobj);
}

/* Loads a material from its description (the material class's `load`): render mode (always toon), textures, a copy of
 * the colours and of the pixel engine settings, no animation. */
s32 MObjLoad(PTR(HSD_MObj) mobj, PTR(HSD_MObjDesc) desc)
{
    mobj->rendermode = desc->rendermode;
    mobj->tobj = HSD_TObjLoadDesc(desc->texdesc);
    mobj->mat = GC_CALL(HSD_MaterialAlloc)();
    memcpy(mobj->mat, desc->mat, sizeof(HSD_Material));
    mobj->rendermode |= RENDER_TOON;
    if (GC_FALLS_THROUGH(desc->pedesc != NULL)) {
        mobj->pe = GC_PTR_CAST(HSD_PEDesc, hsdAllocMemPiece(sizeof(HSD_PEDesc)));
        memcpy(mobj->pe, desc->pedesc, sizeof(HSD_PEDesc));
    }
    mobj->aobj = NULL;
    return 0;
}

/* Makes `info` the class of the materials HSD_MObjAlloc allocates (null: the material class); it must derive from
 * the material class. */
void HSD_MObjSetDefaultClass(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(info != NULL)) {
        if (GC_FALLS_THROUGH(!hsdIsDescendantOf(info, GC_ADDRESS_OF(hsdMObj.parent))))
            MOBJ_ASSERT_FAILED(334, GC_TEXT(mobj_assert_descendant, "hsdIsDescendantOf(info, &hsdMObj)"));
    }
    default_class = info;
}

/* The class of the materials HSD_MObjAlloc allocates: the default class if one is set, else the material class. */
PTR(HSD_ClassInfo) HSD_MObjGetDefaultClass(void)
{
    if (GC_TAKEN(default_class != NULL))
        return default_class;
    return GC_ADDRESS_OF(hsdMObj.parent);
}

/* Loads a material from its description, in the class it names if one is registered under that name (otherwise the
 * default class), and compiles its TEV expression. Null without a description. */
PTR(HSD_MObj) HSD_MObjLoadDesc(PTR(HSD_MObjDesc) desc)
{
    PTR(HSD_ClassInfo) info;
    PTR(HSD_MObj) mobj;

    if (desc != NULL) {
        if (desc->class_name == NULL || (info = hsdSearchClassInfo(desc->class_name)) == NULL) {
            mobj = GC_CALL(HSD_MObjAlloc)();
        } else {
            mobj = GC_PTR_CAST(HSD_MObj, hsdNew(info));
            if (mobj == NULL)
                MOBJ_ASSERT_FAILED(373, GC_TEXT(mobj_assert_mobj, "mobj"));
        }
        HSD_MObjGetInfo(mobj)->load(mobj, desc);
        GC_CALL(HSD_MObjCompileTev)(mobj);
        return mobj;
    }
    return NULL;
}

/* Builds the material's TEV expression (the material class's `make_texp`) into `list` and returns its result:
 * - the colour and alpha inputs, from the material colours, the vertex colours (rasterized colour) or the toon
 *   texture, as the diffuse source (RENDER_DIFFUSE_BITS) and the alpha source (RENDER_ALPHA_BITS, by default the
 *   diffuse source) say; with RENDER_DIFFUSE they are lit by the rasterized colour;
 * - the diffuse and ambient lightmaps, then with RENDER_SPECULAR the specular colour and lightmaps added to it, then
 *   the extension lightmaps, each added by its texture;
 * - a last stage that brings the colour and the alpha together when they are not already the same TEV stage. */
PTR(HSD_TExp) MObjMakeTExp(PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj_top, PTR(PTR(HSD_TExp)) list)
{
    PTR(HSD_TExp) colour;
    PTR(HSD_TExp) specular;
    PTR(HSD_TExp) extended;
    PTR(HSD_TExp) alpha;
    PTR(HSD_TExp) stage;
    PTR(HSD_TObj) tobj;
    PTR(HSD_TObj) toon = NULL;
    PTR(HSD_TExp) constant;
    u32 done = 0; /* the lightmaps already added */
    u32 diffuse_source;
    u32 alpha_source;

    if (GC_FALLS_THROUGH(list == NULL))
        MOBJ_ASSERT_FAILED(395, GC_TEXT(mobj_assert_list, "list"));
    *list = NULL;

    for (tobj = tobj_top; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH((tobj->flags & TOBJ_COORD_MASK) == TEX_COORD_TOON))
            toon = tobj;
    }

    diffuse_source = mobj->rendermode & RENDER_DIFFUSE_BITS;
    if (GC_FALLS_THROUGH(diffuse_source == 0))
        diffuse_source = RENDER_DIFFUSE_MAT;
    alpha_source = mobj->rendermode & RENDER_ALPHA_BITS;
    if (GC_FALLS_THROUGH(alpha_source == 0))
        alpha_source = diffuse_source << RENDER_ALPHA_SHIFT;

    /* First stage: the colour and alpha inputs. The branches of each switch are marked just before it. */
    stage = HSD_TExpTev(list);
    if (GC_FALLS_THROUGH(mobj->rendermode & RENDER_DIFFUSE)) {
        /* Lit: the vertex colours come with the lighting, below; until then they count as one. */
        GC_TAKEN(diffuse_source == RENDER_DIFFUSE_VTX);
        switch (diffuse_source) {
        case RENDER_DIFFUSE_VTX:
            HSD_TExpColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_1, HSD_TEXP_ZERO);
            break;
        default:
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->diffuse), HSD_TE_RGB, HSD_TE_U8, list);
            HSD_TExpColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_RGB, constant);
            break;
        }

        GC_TAKEN(alpha_source == RENDER_ALPHA_VTX);
        switch (alpha_source) {
        case RENDER_ALPHA_VTX:
            constant = HSD_TExpCnst(GC_ADDRESS_OF(alpha_one), HSD_TE_X, HSD_TE_U8, list);
            HSD_TExpAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_X, constant);
            break;
        default:
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->alpha), HSD_TE_X, HSD_TE_F32, list);
            HSD_TExpAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_X, constant);
            break;
        }
    } else {
        GC_TAKEN(diffuse_source == RENDER_DIFFUSE_VTX) || GC_TAKEN(diffuse_source > RENDER_DIFFUSE_VTX) ||
            GC_TAKEN(diffuse_source >= RENDER_DIFFUSE_MAT);
        switch (diffuse_source) {
        case RENDER_DIFFUSE_MAT:
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->diffuse), HSD_TE_RGB, HSD_TE_U8, list);
            HSD_TExpColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_RGB, constant);
            break;
        case RENDER_DIFFUSE_VTX:
            HSD_TExpOrder(stage, toon, GX_COLOR0A0);
            HSD_TExpColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_RGB, GC_FALLS_THROUGH(toon != NULL) ? HSD_TEXP_TEX : HSD_TEXP_RAS);
            break;
        default: /* both: the vertex colour (or the toon texture) plus the material's */
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->diffuse), HSD_TE_RGB, HSD_TE_U8, list);
            HSD_TExpOrder(stage, toon, GX_COLOR0A0);
            HSD_TExpColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(stage, HSD_TE_RGB, GC_FALLS_THROUGH(toon != NULL) ? HSD_TEXP_TEX : HSD_TEXP_RAS,
                            HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB, constant);
            break;
        }

        GC_TAKEN(alpha_source == RENDER_ALPHA_VTX) || GC_TAKEN(alpha_source > RENDER_ALPHA_VTX) ||
            GC_TAKEN(alpha_source == RENDER_ALPHA_MAT);
        switch (alpha_source) {
        case RENDER_ALPHA_MAT:
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->alpha), HSD_TE_X, HSD_TE_F32, list);
            HSD_TExpAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_X, constant);
            break;
        case RENDER_ALPHA_VTX:
            HSD_TExpOrder(stage, toon, GX_COLOR0A0);
            HSD_TExpAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_A, HSD_TEXP_RAS);
            break;
        default: /* both: the vertex alpha times the material's */
            constant = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->alpha), HSD_TE_X, HSD_TE_F32, list);
            HSD_TExpOrder(stage, toon, GX_COLOR0A0);
            HSD_TExpAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A, HSD_TEXP_RAS, HSD_TE_X, constant,
                            HSD_TE_0, HSD_TEXP_ZERO);
            break;
        }
    }
    colour = stage;
    alpha = stage;

    for (tobj = tobj_top; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(tobj->flags & (TEX_LIGHTMAP_DIFFUSE | TEX_LIGHTMAP_AMBIENT)) &&
            GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL))
            tobj_make_texp(tobj, TEX_LIGHTMAP_DIFFUSE | TEX_LIGHTMAP_AMBIENT, 0, &colour, &alpha, list);
    }
    done |= TEX_LIGHTMAP_DIFFUSE | TEX_LIGHTMAP_AMBIENT;

    if (GC_FALLS_THROUGH(mobj->rendermode & RENDER_DIFFUSE)) {
        PTR(HSD_TExp) lit;

        if (GC_FALLS_THROUGH(alpha_source & RENDER_ALPHA_VTX)) {
            /* alpha * (1 - the second channel's alpha) */
            lit = HSD_TExpTev(list);
            HSD_TExpOrder(lit, NULL, GX_COLOR1A1);
            HSD_TExpColorOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(lit, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_RGB, colour);
            HSD_TExpAlphaOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(lit, HSD_TE_A, alpha, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A, HSD_TEXP_RAS, HSD_TE_0,
                            HSD_TEXP_ZERO);
            colour = lit;
            alpha = lit;
        }

        /* The colour times the first channel's, or times the toon texture. */
        lit = HSD_TExpTev(list);
        if (GC_FALLS_THROUGH(toon != NULL)) {
            HSD_TExpOrder(lit, toon, GX_COLOR0A0);
            HSD_TExpColorOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(lit, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB, colour, HSD_TE_RGB, HSD_TEXP_TEX, HSD_TE_0,
                            HSD_TEXP_ZERO);
        } else {
            HSD_TExpOrder(lit, NULL, GX_COLOR0A0);
            HSD_TExpColorOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpColorIn(lit, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB, colour, HSD_TE_RGB, HSD_TEXP_RAS, HSD_TE_0,
                            HSD_TEXP_ZERO);
        }
        colour = lit;

        if (GC_FALLS_THROUGH(alpha_source & RENDER_ALPHA_VTX)) { /* alpha * the channel's */
            HSD_TExpAlphaOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(lit, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A, alpha, HSD_TE_A, HSD_TEXP_RAS, HSD_TE_0,
                            HSD_TEXP_ZERO);
        } else { /* alpha * (1 - the channel's) */
            HSD_TExpAlphaOp(lit, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
            HSD_TExpAlphaIn(lit, HSD_TE_A, alpha, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A, HSD_TEXP_RAS, HSD_TE_0,
                            HSD_TEXP_ZERO);
        }
        alpha = lit;
    }

    if (GC_FALLS_THROUGH(mobj->rendermode & RENDER_SPECULAR)) {
        PTR(HSD_TExp) specular_colour = HSD_TExpCnst(GC_ADDRESS_OF(mobj->mat->specular), HSD_TE_RGB, HSD_TE_U8, list);
        PTR(HSD_TExp) specular_stage = HSD_TExpTev(list);

        HSD_TExpColorOp(specular_stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
        HSD_TExpColorIn(specular_stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, specular_colour);
        specular = specular_stage;
        for (tobj = tobj_top; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
            if (GC_FALLS_THROUGH(tobj->flags & TEX_LIGHTMAP_SPECULAR) &&
                GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL))
                tobj_make_texp(tobj, TEX_LIGHTMAP_SPECULAR, done, &specular, &alpha, list);
        }
        done |= TEX_LIGHTMAP_SPECULAR;

        /* Times the second channel's colour, then added to the diffuse colour. */
        specular_stage = HSD_TExpTev(list);
        HSD_TExpOrder(specular_stage, NULL, GX_COLOR1A1);
        HSD_TExpColorOp(specular_stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
        HSD_TExpColorIn(specular_stage, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB, specular, HSD_TE_RGB, HSD_TEXP_RAS,
                        HSD_TE_0, HSD_TEXP_ZERO);
        specular = specular_stage;

        specular_stage = HSD_TExpTev(list);
        HSD_TExpColorOp(specular_stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
        HSD_TExpColorIn(specular_stage, HSD_TE_RGB, specular, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, colour);
        colour = specular_stage;
    }

    extended = colour;
    for (tobj = tobj_top; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(tobj->flags & TEX_LIGHTMAP_EXT) && GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL))
            tobj_make_texp(tobj, TEX_LIGHTMAP_EXT, done, &extended, &alpha, list);
    }

    if (GC_TAKEN(extended != alpha) || GC_TAKEN(HSD_TExpGetType(extended) != HSD_TE_TEV) ||
        GC_FALLS_THROUGH(HSD_TExpGetType(alpha) != HSD_TE_TEV)) {
        PTR(HSD_TExp) last = HSD_TExpTev(list);

        HSD_TExpColorOp(last, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
        HSD_TExpColorIn(last, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB,
                        extended);
        HSD_TExpAlphaOp(last, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_ENABLE);
        HSD_TExpAlphaIn(last, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A,
                        alpha);
        return last;
    }
    return extended;
}

/* Compiles the material's TEV expression into its TEV stages (the previous ones freed), with the shared shadow
 * textures after the material's own (RENDER_SHADOW) and the toon texture before them (RENDER_TOON, once it has an
 * image). The shared textures are unlinked again afterwards. */
void HSD_MObjCompileTev(PTR(HSD_MObj) mobj)
{
    PTR(HSD_TObj) tobj;
    PTR(HSD_TObj)* shadow_link = NULL; /* where the shadow textures are linked, null if they are not */

    if (GC_TAKEN(mobj == NULL))
        return;

    if (GC_FALLS_THROUGH(mobj->tevdesc != NULL)) {
        HSD_TExpFreeTevDesc(mobj->tevdesc);
        mobj->tevdesc = NULL;
    }
    if (GC_FALLS_THROUGH(mobj->texp != NULL)) {
        HSD_TExpFreeList(mobj->texp, HSD_TE_ALL, 1);
        mobj->texp = NULL;
    }

    tobj = mobj->tobj;
    if (GC_FALLS_THROUGH(mobj->rendermode & RENDER_SHADOW) && GC_FALLS_THROUGH(tobj_shadows != NULL)) {
        for (shadow_link = &tobj; GC_TAKEN(*shadow_link != NULL); shadow_link = &(*shadow_link)->next) {
        }
        *shadow_link = tobj_shadows;
    }
    if (GC_FALLS_THROUGH(mobj->rendermode & RENDER_TOON) && GC_FALLS_THROUGH(tobj_toon != NULL) &&
        GC_FALLS_THROUGH(tobj_toon->imagedesc != NULL)) {
        tobj_toon->next = tobj;
        tobj = tobj_toon;
    }

    HSD_TObjAssignResources(tobj);
    HSD_TExpCompile(HSD_MObjGetInfo(mobj)->make_texp(mobj, tobj, GC_ADDRESS_OF(mobj->texp)),
                    GC_ADDRESS_OF(mobj->tevdesc), GC_ADDRESS_OF(mobj->texp));
    if (GC_FALLS_THROUGH(shadow_link != NULL))
        *shadow_link = NULL;
}

/* Sets up the material's compiled TEV stages, then the textures' own stage settings (the material class's
 * `setup_tev`). */
void MObjSetupTev(PTR(HSD_MObj) mobj, PTR(HSD_TObj) tobj, u32 rendermode)
{
    if (GC_FALLS_THROUGH(mobj->tevdesc == NULL))
        MOBJ_ASSERT_FAILED(798, GC_TEXT(mobj_assert_tevdesc, "mobj->tevdesc"));
    HSD_TExpSetupTev(mobj->tevdesc, mobj->texp);
    HSD_TObjSetupVolatileTev(tobj, rendermode);
}

/* Sets the GX state up to draw with the material (the material class's `setup`): TEV, material colours, shininess
 * (RENDER_SPECULAR), textures with the shared shadow and toon textures as in HSD_MObjCompileTev, TEV stages and pixel
 * engine. The render mode used is the material's own; the argument is not read. */
void HSD_MObjSetup(PTR(HSD_MObj) mobj, u32 rendermode)
{
    PTR(HSD_TObj) tobj;
    PTR(HSD_TObj)* shadow_link; /* where the shadow textures are linked, null if they are not */

    HSD_StateInitTev();
    rendermode = mobj->rendermode;
    HSD_SetMaterialColor(mobj->mat->ambient, mobj->mat->diffuse, mobj->mat->specular, mobj->mat->alpha);
    if (GC_FALLS_THROUGH(rendermode & RENDER_SPECULAR))
        HSD_SetMaterialShininess(mobj->mat->shininess);

    tobj = mobj->tobj;
    shadow_link = NULL;
    if (GC_FALLS_THROUGH(rendermode & RENDER_SHADOW) && GC_FALLS_THROUGH(tobj_shadows != NULL)) {
        for (shadow_link = &tobj; GC_TAKEN(*shadow_link != NULL); shadow_link = &(*shadow_link)->next) {
        }
        *shadow_link = tobj_shadows;
    }
    if (GC_FALLS_THROUGH(rendermode & RENDER_TOON) && GC_FALLS_THROUGH(tobj_toon != NULL) &&
        GC_FALLS_THROUGH(tobj_toon->imagedesc != NULL)) {
        tobj_toon->next = tobj;
        tobj = tobj_toon;
    }

    HSD_TObjSetup(tobj);
    HSD_TObjSetupTextureCoordGen(tobj);
    HSD_MObjGetInfo(mobj)->setup_tev(mobj, tobj, rendermode);
    HSD_SetupRenderModeWithCustomPE(rendermode, mobj->pe);
    if (GC_FALLS_THROUGH(shadow_link != NULL))
        *shadow_link = NULL;
}

/* Undoes the texture set-up after drawing with the material (the material class's `unset`). */
void HSD_MObjUnset(PTR(HSD_MObj) mobj, u32 rendermode)
{
    HSD_TObjSetup(NULL);
}

#if GC_ORIGINAL_COMPILER
/* The toon texture: texture map 7, coordinates made from the first light channel's colour, blend flags 4 at full
 * strength, linear magnification; its image is given at run time by HSD_MObjSetToonTextureImage. */
HSD_TObjDesc tobj_toon_desc = { NULL, NULL, 7, 0x13, { 0 }, { 0 }, { 0 }, 0, 0, 0, 0, 4, 1.0F, 1 };
#endif

/* Gives the toon texture shared by every material its image, the texture loaded from its description the first
 * time. */
void HSD_MObjSetToonTextureImage(PTR(HSD_ImageDesc) imagedesc)
{
    if (GC_FALLS_THROUGH(tobj_toon == NULL)) {
        tobj_toon = HSD_TObjLoadDesc(GC_ADDRESS_OF(tobj_toon_desc));
        if (GC_FALLS_THROUGH(tobj_toon == NULL)) {
            OSReport(GC_TEXT(mobj_toon_report, "cannot allocate tobj for toon."));
            MOBJ_ASSERT_FAILED(918, GC_TEXT(mobj_assert_toon, "tobj_toon"));
        }
    }
    tobj_toon->imagedesc = imagedesc;
}

/* Sets the material's ambient colour (its alpha kept); nothing without a material or material colours. */
void HSD_MObjSetAmbientColor(PTR(HSD_MObj) mobj, u8 r, u8 g, u8 b)
{
    if (GC_TAKEN(mobj == NULL) || GC_FALLS_THROUGH(mobj->mat == NULL))
        return;
    mobj->mat->ambient.r = r;
    mobj->mat->ambient.g = g;
    mobj->mat->ambient.b = b;
}

/* Sets the material's diffuse colour (its alpha kept); nothing without a material or material colours. */
void HSD_MObjSetDiffuseColor(PTR(HSD_MObj) mobj, u8 r, u8 g, u8 b)
{
    if (GC_TAKEN(mobj == NULL) || GC_FALLS_THROUGH(mobj->mat == NULL))
        return;
    mobj->mat->diffuse.r = r;
    mobj->mat->diffuse.g = g;
    mobj->mat->diffuse.b = b;
}

/* Sets the material's alpha; nothing without a material or material colours. */
void HSD_MObjSetAlpha(PTR(HSD_MObj) mobj, f32 alpha)
{
    if (GC_TAKEN(mobj == NULL) || GC_FALLS_THROUGH(mobj->mat == NULL))
        return;
    mobj->mat->alpha = alpha;
}

/* The material's first texture, null if there is no material. */
PTR(HSD_TObj) HSD_MObjGetTObj(PTR(HSD_MObj) mobj)
{
    if (mobj == NULL)
        return NULL;
    return mobj->tobj;
}

/* Releases a material and gives its memory back, through its class. */
void HSD_MObjRemove(PTR(HSD_MObj) mobj)
{
    if (GC_FALLS_THROUGH(mobj != NULL)) {
        mobj->parent.class_info->release(GC_PTR_CAST(HSD_Class, mobj));
        mobj->parent.class_info->destroy(GC_PTR_CAST(HSD_Class, mobj));
    }
}

/* A new material of the default class (the material class if none is set). */
PTR(HSD_MObj) HSD_MObjAlloc(void)
{
    PTR(HSD_MObj) mobj = GC_PTR_CAST(
        HSD_MObj, hsdNew(GC_FALLS_THROUGH(default_class != NULL) ? default_class : GC_ADDRESS_OF(hsdMObj.parent)));
    if (GC_FALLS_THROUGH(mobj == NULL))
        MOBJ_ASSERT_FAILED(1098, GC_TEXT(mobj_assert_mobj, "mobj"));
    return mobj;
}

/* New material colours: all zero, opaque. */
PTR(HSD_Material) HSD_MaterialAlloc(void)
{
    PTR(HSD_Material) mat = GC_PTR_CAST(HSD_Material, hsdAllocMemPiece(sizeof(HSD_Material)));
    if (GC_FALLS_THROUGH(mat == NULL))
        MOBJ_ASSERT_FAILED(1126, GC_TEXT(mobj_assert_mat, "mat"));
    memset(mat, 0, sizeof(HSD_Material));
    mat->alpha = 1.0F;
    return mat;
}

/* Adds a texture in front of the shadow textures shared by every material (RENDER_SHADOW), unless it is already one
 * of them. */
void HSD_MObjAddShadowTexture(PTR(HSD_TObj) tobj)
{
    PTR(HSD_TObj) shadow;

    if (GC_FALLS_THROUGH(tobj == NULL))
        MOBJ_ASSERT_FAILED(1173, GC_TEXT(mobj_assert_tobj, "tobj"));
    for (shadow = tobj_shadows; GC_TAKEN(shadow != NULL); shadow = shadow->next) {
        if (GC_TAKEN(shadow == tobj))
            return;
    }
    tobj->next = tobj_shadows;
    tobj_shadows = tobj;
}

/* Takes a texture out of the shared shadow textures; with null, empties the list (each texture unlinked). */
void HSD_MObjDeleteShadowTexture(PTR(HSD_TObj) tobj)
{
    PTR(HSD_TObj)* link;
    PTR(HSD_TObj) next;

    if (GC_FALLS_THROUGH(tobj != NULL)) {
        for (link = &tobj_shadows; GC_TAKEN(*link != NULL); link = &(*link)->next) {
            if (GC_FALLS_THROUGH(*link == tobj)) {
                *link = tobj->next;
                tobj->next = NULL;
                return;
            }
        }
    } else {
        while (GC_TAKEN(tobj_shadows != NULL)) {
            next = tobj_shadows->next;
            tobj_shadows->next = NULL;
            tobj_shadows = next;
        }
    }
}

/* Releases a material (the material class's `release`): its animation, colours, textures, TEV stages and expression,
 * pixel engine settings, then what the parent class releases. */
void MObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_MObj) mobj = GC_PTR_CAST(HSD_MObj, object);

    HSD_AObjRemove(mobj->aobj);
    hsdFreeMemPiece(mobj->mat, sizeof(HSD_Material));
    HSD_TObjRemoveAll(mobj->tobj);
    if (GC_FALLS_THROUGH(mobj->tevdesc != NULL))
        HSD_TExpFreeTevDesc(mobj->tevdesc);
    if (GC_FALLS_THROUGH(mobj->texp != NULL))
        HSD_TExpFreeList(mobj->texp, HSD_TE_ALL, 1);
    if (GC_FALLS_THROUGH(mobj->pe != NULL))
        hsdFreeMemPiece(mobj->pe, sizeof(HSD_PEDesc));
    hsdMObj.parent.head.parent->release(object);
}

/* Forgets what refers to a class being forgotten (the material class's `amnesia`): the default class, the shared toon
 * and shadow textures for the material class itself; then the parent class's. */
void MObjAmnesia(PTR(HSD_ClassInfo) info)
{
    if (GC_FALLS_THROUGH(info == default_class))
        default_class = NULL;
    if (GC_FALLS_THROUGH(info == GC_ADDRESS_OF(hsdMObj.parent))) {
        tobj_toon = NULL;
        tobj_shadows = NULL;
    }
    hsdMObj.parent.head.parent->amnesia(info);
}

/* Sets up the material class: a child of the class of classes, and its functions. */
void MObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdMObj.parent), GC_ADDRESS_OF(hsdClass),
                     GC_TEXT(mobj_library_name, "sysdolphin_base_library"), GC_TEXT(mobj_class_name, "hsd_mobj"),
                     sizeof(HSD_MObjInfo), sizeof(HSD_MObj));
    hsdMObj.parent.release = GC_GUEST_FUNCTION(mobj_release_function, MObjRelease);
    hsdMObj.parent.amnesia = GC_GUEST_FUNCTION(mobj_amnesia_function, MObjAmnesia);
    hsdMObj.setup = GC_GUEST_FUNCTION(mobj_setup_function, HSD_MObjSetup);
    hsdMObj.unset = GC_GUEST_FUNCTION(mobj_unset_function, HSD_MObjUnset);
    hsdMObj.load = GC_GUEST_FUNCTION(mobj_load_function, MObjLoad);
    hsdMObj.make_texp = GC_GUEST_FUNCTION(mobj_make_texp_function, MObjMakeTExp);
    hsdMObj.setup_tev = GC_GUEST_FUNCTION(mobj_setup_tev_function, MObjSetupTev);
    hsdMObj.update = GC_GUEST_FUNCTION(mobj_update_function, MObjUpdateFunc);
}
