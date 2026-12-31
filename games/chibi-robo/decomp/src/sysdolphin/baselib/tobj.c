/* HSD texture objects (sysdolphin/baselib/tobj.c): the textures of a material, in a list. So far: allocation and
 * release, the texture maps and coordinates they get, their animations (values, requests, removal), their matrix, the
 * generation of their coordinates, their TEV expressions, the TEV stages of the bump and shadow textures, and the
 * texture class.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * tobj_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (class record, TEV descriptions, table, strings) are program data, defined for the original compiler only; clang
 * reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from cbr_decomp's tobj.c
 * (https://github.com/eavpsp/cbr_decomp, folder decomp_dtk_main/src, CC0 1.0), TeamOrre/xd-decomp's symbols (CC0 1.0)
 * and doldecomp/melee's sysdolphin (names only, project rules) [hypothesis, HSD_ImageDescAlloc aside]; the names of
 * the TEV descriptions and of the table are this project's. The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). Assertion lines are the original's, read in its code. */

#include "decomp/gcsrc.h"
#include "tobj.h"

#if GC_ORIGINAL_COMPILER
/* The texture class: its info_init, every other field zero until TObjInfoInit fills them. */
void TObjInfoInit(void);
HSD_TObjInfo hsdTObj = { { { TObjInfoInit } } };

/* The bump function of GXSetTexCoordGen2 for each light. */
u32 bump_tex_gen_types[BUMP_LIGHT_COUNT] = { GX_TG_BUMP0, GX_TG_BUMP1, GX_TG_BUMP2, GX_TG_BUMP3,
                                            GX_TG_BUMP4, GX_TG_BUMP5, GX_TG_BUMP6, GX_TG_BUMP7 };

/* The TEV stage of a shadow texture (its stage, coordinate and map are set at each use): the colour so far, multiplied
 * by the texture's; the alpha so far. */
HSD_TevDesc shadow_tev_desc = {
    NULL,             /* next */
    1,                /* flags: the full settings below */
    0xFFFFFFFF,       /* stage */
    GX_TEXCOORD_NULL, /* coord */
    GX_TEXMAP_NULL,   /* map */
    GX_COLOR_NULL,    /* color */
    {
        GX_TEV_ADD,     /* clr_op */
        GX_CC_ZERO,     /* clr_a */
        GX_CC_CPREV,    /* clr_b */
        GX_CC_TEXC,     /* clr_c */
        GX_CC_ZERO,     /* clr_d */
        GX_CS_SCALE_1,  /* clr_scale */
        GX_TB_ZERO,     /* clr_bias */
        GX_TRUE,        /* clr_clamp */
        GX_TEVPREV,     /* clr_out_reg */
        GX_TEV_ADD,     /* alpha_op */
        GX_CA_ZERO,     /* alpha_a */
        GX_CA_ZERO,     /* alpha_b */
        GX_CA_ZERO,     /* alpha_c */
        GX_CA_APREV,    /* alpha_d */
        GX_CS_SCALE_1,  /* alpha_scale */
        GX_TB_ZERO,     /* alpha_bias */
        GX_TRUE,        /* alpha_clamp */
        GX_TEVPREV,     /* alpha_out_reg */
        GX_TC_LINEAR,   /* mode */
        GX_TEV_SWAP0,   /* ras_swap */
        GX_TEV_SWAP0,   /* tex_swap */
        GX_TEV_KCSEL_1, /* kcsel */
        GX_TEV_KASEL_1  /* kasel */
    }
};

/* A TEV stage of a bump texture (its stage, coordinate, map, operations and clamps are set at each use): the texture's
 * colour multiplied by the lit colour, added to the colour so far or subtracted from it; the alpha so far. */
HSD_TevDesc bump_tev_desc = {
    NULL,             /* next */
    1,                /* flags: the full settings below */
    0xFFFFFFFF,       /* stage */
    GX_TEXCOORD_NULL, /* coord */
    GX_TEXMAP_NULL,   /* map */
    GX_COLOR0A0,      /* color */
    {
        GX_TEV_SUB,     /* clr_op */
        GX_CC_ZERO,     /* clr_a */
        GX_CC_TEXC,     /* clr_b */
        GX_CC_RASC,     /* clr_c */
        GX_CC_CPREV,    /* clr_d */
        GX_CS_SCALE_1,  /* clr_scale */
        GX_TB_ZERO,     /* clr_bias */
        GX_TRUE,        /* clr_clamp */
        GX_TEVPREV,     /* clr_out_reg */
        GX_TEV_SUB,     /* alpha_op */
        GX_CA_ZERO,     /* alpha_a */
        GX_CA_ZERO,     /* alpha_b */
        GX_CA_ZERO,     /* alpha_c */
        GX_CA_APREV,    /* alpha_d */
        GX_CS_SCALE_1,  /* alpha_scale */
        GX_TB_ZERO,     /* alpha_bias */
        GX_TRUE,        /* alpha_clamp */
        GX_TEVPREV,     /* alpha_out_reg */
        GX_TC_LINEAR,   /* mode */
        GX_TEV_SWAP0,   /* ras_swap */
        GX_TEV_SWAP0,   /* tex_swap */
        GX_TEV_KCSEL_1, /* kcsel */
        GX_TEV_KASEL_1  /* kasel */
    }
};

/* Zero-initialised data of the unit, and the parent class (object.c). */
extern HSD_ClassInfo hsdObj;
extern HSD_ClassInfo* default_tobj_class;
extern HSD_TObj* tobj_head;

/* The class functions of the unit, whose addresses are used here. */
void TObjAmnesia(HSD_ClassInfo* info);
void MakeTextureMtx(HSD_TObj* tobj);
s32 TObjLoad(HSD_TObj* tobj, HSD_TObjDesc* desc);
void TObjMakeTExp(HSD_TObj* tobj, u32 lightmap, u32 done, HSD_TExp** colour, HSD_TExp** alpha, HSD_TExp** list);
void TObjUpdateFunc(void* object, s32 type, HSD_ObjData* value);

/* A function of the unit that is not written yet: the inputs `colour` and `alpha` of a texture with TEV settings. */
void TObjMakeTevInputs(u32 lightmap, HSD_TObj* tobj, HSD_TExp** colour, HSD_TExp** alpha, HSD_TExp** list,
                       s32 alpha_done);

/* Functions of other units and libraries this unit calls. */
void HSD_AObjReqAnim(HSD_AObj* aobj, f32 frame);
void HSD_AObjRemove(HSD_AObj* aobj);
s32 HSD_LObjGetLightMaskDiffuse(void);
u32 HSD_StateAssignTev(void);
void HSD_SetupTevStage(HSD_TevDesc* desc);
HSD_TExp* HSD_TExpTev(HSD_TExp** list);
HSD_TExp* HSD_TExpCnst(void* value, s32 input, s32 type, HSD_TExp** list);
void HSD_TExpOrder(HSD_TExp* texp, HSD_TObj* tobj, s32 channel);
void HSD_TExpColorOp(HSD_TExp* texp, s32 op, s32 bias, s32 scale, u8 clamp);
void HSD_TExpColorIn(HSD_TExp* texp, s32 sel_a, HSD_TExp* exp_a, s32 sel_b, HSD_TExp* exp_b, s32 sel_c,
                     HSD_TExp* exp_c, s32 sel_d, HSD_TExp* exp_d);
void HSD_TExpAlphaOp(HSD_TExp* texp, s32 op, s32 bias, s32 scale, u8 clamp);
void HSD_TExpAlphaIn(HSD_TExp* texp, s32 sel_a, HSD_TExp* exp_a, s32 sel_b, HSD_TExp* exp_b, s32 sel_c,
                     HSD_TExp* exp_c, s32 sel_d, HSD_TExp* exp_d);
void HSD_Free(void* block);
void* hsdAllocMemPiece(s32 size);
void hsdFreeMemPiece(void* piece, s32 size);
HSD_Class* hsdNew(HSD_ClassInfo* info);
void hsdInitClassInfo(HSD_ClassInfo* info, HSD_ClassInfo* parent, char* library_name, char* class_name, s32 info_size,
                      s32 obj_size);
void PSMTXConcat(Mtx34* a, Mtx34* b, Mtx34* result);
void PSMTXTrans(Mtx34* m, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* m, f32 x, f32 y, f32 z);
void HSD_MkRotationMtx(Mtx34* m, Vec3* rotation);
void GXSetTexCoordGen2(u32 coord, u32 function, u32 source, u32 matrix, u8 normalize, u32 post_matrix);
void* memset(void* destination, int value, u32 size);
void HSD_Panic(char* file, s32 line, char* message);
void __assert(char* file, s32 line, char* expression);

/* The single quotient (fdivs). */
#define TOBJ_FDIVS(a, b) ((a) / (b))
#endif

#define TOBJ_ASSERT_FAILED(line, expression) __assert(GC_TEXT(tobj_file_tobj_c, "tobj.c"), line, expression)

/* Where the coordinates of a texture come from (a TEX_COORD_* value). */
#define TOBJ_COORD_SOURCE(tobj) ((tobj)->flags & TOBJ_COORD_MASK)

/* Functions of the unit, stored in the class before their definition. */
void TObjRelease(PTR(HSD_Class) object);
s32 TObjInit(PTR(HSD_Class) object);

/* Sets up the texture class: a child of the class of reference-counted objects, and its functions. */
void TObjInfoInit(void)
{
    hsdInitClassInfo(GC_ADDRESS_OF(hsdTObj.parent), GC_ADDRESS_OF(hsdObj),
                     GC_TEXT(tobj_library_name, "sysdolphin_base_library"), GC_TEXT(tobj_class_name, "hsd_tobj"),
                     sizeof(HSD_TObjInfo), sizeof(HSD_TObj));
    hsdTObj.parent.init = GC_GUEST_FUNCTION(tobj_init_function, TObjInit);
    hsdTObj.parent.release = GC_GUEST_FUNCTION(tobj_release_function, TObjRelease);
    hsdTObj.parent.amnesia = GC_GUEST_FUNCTION(tobj_amnesia_function, TObjAmnesia);
    hsdTObj.load = GC_GUEST_FUNCTION(tobj_load_function, TObjLoad);
    hsdTObj.make_texp = GC_GUEST_FUNCTION(tobj_make_texp_function, TObjMakeTExp);
    hsdTObj.make_mtx = GC_GUEST_FUNCTION(make_texture_mtx_function, MakeTextureMtx);
    hsdTObj.update = GC_GUEST_FUNCTION(tobj_update_func_function, TObjUpdateFunc);
}

/* Gives back the memory of a palette (nothing if the pointer is null). Only inlined in the functions written so far. */
static inline void HSD_TlutRemove(PTR(HSD_Tlut) tlut)
{
    if (GC_FALLS_THROUGH(tlut != NULL))
        hsdFreeMemPiece(tlut, sizeof(HSD_Tlut));
}

/* Gives back the memory of a texture's TEV settings (nothing if the pointer is null). Only inlined in the functions
 * written so far. */
static inline void HSD_TObjTevRemove(PTR(HSD_TObjTev) tev)
{
    if (GC_FALLS_THROUGH(tev != NULL))
        hsdFreeMemPiece(tev, sizeof(HSD_TObjTev));
}

/* Releases a texture (the texture class's `release`): its animation, its palettes and TEV settings, then what the
 * parent class releases. */
void TObjRelease(PTR(HSD_Class) object)
{
    PTR(HSD_TObj) tobj = GC_PTR_CAST(HSD_TObj, object);
    s32 i;

    HSD_AObjRemove(tobj->aobj);
    HSD_TlutRemove(tobj->tlut);
    HSD_TObjTevRemove(tobj->tev);
    if (GC_FALLS_THROUGH(tobj->tluttbl != NULL)) {
        for (i = 0; GC_TAKEN(tobj->tluttbl[i] != NULL); i++) /* tested at the bottom only */
            HSD_TlutRemove(tobj->tluttbl[i]);
        HSD_Free(tobj->tluttbl);
    }
    hsdTObj.parent.head.parent->release(object);
}

/* Sets up a new texture (the texture class's `init`): what the parent class sets up, then no animation
 * number. Negative if the parent class fails. */
s32 TObjInit(PTR(HSD_Class) object)
{
    s32 status = hsdTObj.parent.head.parent->init(object);

    if (GC_FALLS_THROUGH(status >= 0)) {
        GC_PTR_CAST(HSD_TObj, object)->anim_id = TOBJ_NO_ANIM_ID;
        status = 0;
    }
    return status;
}

/* A new image description, all zero. */
PTR(HSD_ImageDesc) HSD_ImageDescAlloc(void)
{
    PTR(HSD_ImageDesc) idesc = GC_PTR_CAST(HSD_ImageDesc, hsdAllocMemPiece(sizeof(HSD_ImageDesc)));

    if (GC_FALLS_THROUGH(idesc == NULL))
        TOBJ_ASSERT_FAILED(2482, GC_TEXT(tobj_idesc, "idesc"));
    memset(idesc, 0, sizeof(HSD_ImageDesc));
    return idesc;
}

/* A new texture of the default class (the texture class if none is set). */
PTR(HSD_TObj) HSD_TObjAlloc(void)
{
    PTR(HSD_TObj) tobj = GC_PTR_CAST(
        HSD_TObj,
        hsdNew(GC_FALLS_THROUGH(default_tobj_class != NULL) ? default_tobj_class : GC_ADDRESS_OF(hsdTObj.parent)));

    if (GC_FALLS_THROUGH(tobj == NULL))
        TOBJ_ASSERT_FAILED(2367, GC_TEXT(tobj_new, "new"));
    return tobj;
}

/* Releases a texture and gives its memory back, through its class. Only inlined in the functions written so far. */
static inline void HSD_TObjRemove(PTR(HSD_TObj) tobj)
{
    if (GC_FALLS_THROUGH(tobj != NULL)) {
        tobj->parent.parent.class_info->release(GC_PTR_CAST(HSD_Class, tobj));
        tobj->parent.parent.class_info->destroy(GC_PTR_CAST(HSD_Class, tobj));
    }
}

/* HSD_TObjRemove on each texture of the list. */
void HSD_TObjRemoveAll(PTR(HSD_TObj) tobj)
{
    PTR(HSD_TObj) next;

    for (; GC_TAKEN(tobj != NULL); tobj = next) { /* tested at the bottom only */
        next = tobj->next;
        HSD_TObjRemove(tobj);
    }
}

#if GC_ORIGINAL_COMPILER
/* Texts of functions of this unit that are not written yet, at their place among the unit's texts. Each goes away with
 * its function. */
static const char texmtx_index_text[] = "texmtx index exceed hardware limit (%d).\n";
static const char imagedesc_text[] = "imagedesc";
static const char image_ptr_text[] = "imagedesc->image_ptr";
#endif

/* The matrix, applied after the generation of its coordinates, of the texture whose map is `map`. Only inlined in the
 * original [hypothesis on the function]. */
static inline u32 matrix_of_texture_map(u32 map)
{
    switch (GC_PATH_JUMP_TABLE(map, GX_MAX_TEXMAP)) {
    case GX_TEXMAP0:
        return GX_PTTEXMTX0;
    case GX_TEXMAP1:
        return GX_PTTEXMTX1;
    case GX_TEXMAP2:
        return GX_PTTEXMTX2;
    case GX_TEXMAP3:
        return GX_PTTEXMTX3;
    case GX_TEXMAP4:
        return GX_PTTEXMTX4;
    case GX_TEXMAP5:
        return GX_PTTEXMTX5;
    case GX_TEXMAP6:
        return GX_PTTEXMTX6;
    case GX_TEXMAP7:
        return GX_PTTEXMTX7;
    default:
        HSD_Panic(GC_TEXT(tobj_file_tobj_c, "tobj.c"), 683,
                  GC_TEXT(tobj_unexpected_texmap_id, "unexpected texmap id.\n"));
        return GX_PNMTX0;
    }
}

/* The texture coordinate number `index`, checked. Only inlined in the original [hypothesis on the function]. */
static inline u32 texture_coordinate(u32 index)
{
    switch (GC_PATH_JUMP_TABLE(index, GX_MAX_TEXCOORD)) {
    case 0:
        return GX_TEXCOORD0;
    case 1:
        return GX_TEXCOORD1;
    case 2:
        return GX_TEXCOORD2;
    case 3:
        return GX_TEXCOORD3;
    case 4:
        return GX_TEXCOORD4;
    case 5:
        return GX_TEXCOORD5;
    case 6:
        return GX_TEXCOORD6;
    case 7:
        return GX_TEXCOORD7;
    default:
        TOBJ_ASSERT_FAILED(2127, GC_TEXT(tobj_0, "0"));
        return GX_TEXCOORD0;
    }
}

/* The texture map number `index`, checked. Only inlined in the original [hypothesis on the function]. */
static inline s32 texture_map(u32 index)
{
    switch (GC_PATH_JUMP_TABLE(index, GX_MAX_TEXMAP)) {
    case 0:
        return GX_TEXMAP0;
    case 1:
        return GX_TEXMAP1;
    case 2:
        return GX_TEXMAP2;
    case 3:
        return GX_TEXMAP3;
    case 4:
        return GX_TEXMAP4;
    case 5:
        return GX_TEXMAP5;
    case 6:
        return GX_TEXMAP6;
    case 7:
        return GX_TEXMAP7;
    default:
        TOBJ_ASSERT_FAILED(2242, GC_TEXT(tobj_0, "0"));
        return GX_TEXMAP0;
    }
}

/* Shares out the texture maps, matrices and coordinates of the GPU between the textures of the list, and returns the
 * number of coordinates used. One toon texture and one bump texture at most, the last of each, get the last places (a
 * bump texture takes two coordinates and leaves two maps free); the others go first, those whose coordinates come from
 * the geometry before those that have their own. A texture left without a map is not drawn. */
u32 HSD_TObjAssignResources(PTR(HSD_TObj) tobj)
{
    PTR(HSD_TObj) tp;
    u32 map_count = 0;
    u32 coord_count = 0;
    u32 map_limit = GX_MAX_TEXMAP;
    PTR(HSD_TObj) bump = NULL;
    PTR(HSD_TObj) toon = NULL;

    if (GC_FALLS_THROUGH(tobj == NULL))
        return 0;

    for (tp = tobj; GC_TAKEN(tp != NULL); tp = tp->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(TOBJ_COORD_SOURCE(tp) == TEX_COORD_TOON))
            toon = tp;
        else if (GC_FALLS_THROUGH((tp->flags & TEX_BUMP) != 0))
            bump = tp;
    }
    if (GC_FALLS_THROUGH(toon != NULL))
        map_limit -= 1;
    if (GC_FALLS_THROUGH(bump != NULL))
        map_limit -= 2;

    for (tp = tobj; GC_TAKEN(tp != NULL); tp = tp->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(TOBJ_COORD_SOURCE(tp) == TEX_COORD_TOON)) {
            if (GC_FALLS_THROUGH(tp != toon))
                tp->id = TOBJ_TEXMAP_NULL;
        } else if (GC_FALLS_THROUGH((tp->flags & TEX_BUMP) != 0)) {
            if (GC_FALLS_THROUGH(tp != bump))
                tp->id = TOBJ_TEXMAP_NULL;
        } else if (GC_FALLS_THROUGH(map_count < map_limit)) {
            tp->id = texture_map(map_count++);
            tp->mtxid = matrix_of_texture_map(tp->id);
            switch (GC_PATH_SWITCH(TOBJ_COORD_SOURCE(tp), generated_coord_path)) {
            case TEX_COORD_REFLECTION:
            case TEX_COORD_HILIGHT:
            case TEX_COORD_SHADOW:
                tp->coord = texture_coordinate(coord_count++);
                break;
            }
        } else {
            tp->id = TOBJ_TEXMAP_NULL;
        }
    }

    for (; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL) && GC_FALLS_THROUGH((tobj->flags & TEX_BUMP) == 0)) {
            switch (GC_PATH_SWITCH(TOBJ_COORD_SOURCE(tobj), own_coord_path)) {
            case TEX_COORD_UV:
                tobj->coord = texture_coordinate(coord_count++);
                break;
            }
        }
    }

    if (GC_FALLS_THROUGH(bump != NULL)) {
        bump->id = texture_map(map_count++);
        bump->mtxid = GX_TEXMTX9;
        bump->coord = texture_coordinate(coord_count);
        coord_count += 2;
    }
    if (GC_FALLS_THROUGH(toon != NULL)) {
        toon->id = texture_map(map_count++);
        toon->coord = texture_coordinate(coord_count++);
    }
    return coord_count;
}

/* Adds to the TEV expressions of a material the stage of one of its textures (the texture class's `make_texp`): the
 * colour and the alpha so far (`colour`, `alpha`), mixed with the texture's as its flags say, become the stage's.
 * `lightmap` is the kind of light being drawn and `done` the kinds already drawn: a texture that served for one of
 * them leaves the alpha as it is, having changed it then [hypothesis on the roles of the two]. */
void TObjMakeTExp(PTR(HSD_TObj) tobj, u32 lightmap, u32 done, PTR(PTR(HSD_TExp)) colour, PTR(PTR(HSD_TExp)) alpha,
                  PTR(PTR(HSD_TExp)) list)
{
    PTR(HSD_TExp) texp;
    PTR(HSD_TExp) blending;
    GC_GUEST_LOCAL(PTR(HSD_TExp), texture_colour);
    GC_GUEST_LOCAL(PTR(HSD_TExp), texture_alpha);
    s32 alpha_done = (done & (tobj->flags & TEX_LIGHTMAP_MASK)) != 0;

    texture_colour = HSD_TEXP_TEX;
    texture_alpha = HSD_TEXP_TEX;
    texp = HSD_TExpTev(list);
    if (GC_FALLS_THROUGH(tobj->tev != NULL) && GC_FALLS_THROUGH((tobj->tev->active & TOBJ_TEV_ACTIVE_MASK) != 0))
        TObjMakeTevInputs(lightmap, tobj, GC_ADDRESS_OF(texture_colour), GC_ADDRESS_OF(texture_alpha), list,
                          alpha_done);
    HSD_TExpOrder(texp, tobj, GX_COLOR_NULL);

    switch (GC_PATH_SWITCH((s32)(tobj->flags & TEX_COLOR_OP_MASK), color_op_path)) {
    case TEX_COLOR_MIX_BY_ALPHA:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_RGB, *colour, HSD_TE_RGB, texture_colour, HSD_TE_A, texture_alpha,
                        HSD_TE_0, HSD_TEXP_ZERO);
        break;
    case TEX_COLOR_MIX_BY_COLOR:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_RGB, *colour, HSD_TE_RGB, texture_colour, HSD_TE_RGB, texture_colour,
                        HSD_TE_0, HSD_TEXP_ZERO);
        break;
    case TEX_COLOR_BLEND:
        blending = HSD_TExpCnst(GC_ADDRESS_OF(tobj->blending), HSD_TE_X, HSD_TE_F32, list);
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_RGB, *colour, HSD_TE_RGB, texture_colour, HSD_TE_X, blending,
                        HSD_TE_0, HSD_TEXP_ZERO);
        break;
    case TEX_COLOR_MODULATE:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_RGB, *colour, HSD_TE_RGB, texture_colour,
                        HSD_TE_0, HSD_TEXP_ZERO);
        break;
    case TEX_COLOR_REPLACE:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, texture_colour);
        break;
    case TEX_COLOR_NONE:
    case TEX_COLOR_PASS:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, *colour);
        break;
    case TEX_COLOR_ADD:
        HSD_TExpColorOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_RGB, texture_colour, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, *colour);
        break;
    case TEX_COLOR_SUB:
        HSD_TExpColorOp(texp, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
        HSD_TExpColorIn(texp, HSD_TE_RGB, texture_colour, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                        HSD_TE_RGB, *colour);
        break;
    default:
        TOBJ_ASSERT_FAILED(1630, GC_TEXT(tobj_0, "0"));
        break;
    }
    *colour = texp;

    if (GC_FALLS_THROUGH(alpha_done == 0)) {
        switch (GC_PATH_SWITCH((s32)(tobj->flags & TEX_ALPHA_OP_MASK), alpha_op_path)) {
        case TEX_ALPHA_MIX_BY_ALPHA:
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_A, *alpha, HSD_TE_A, texture_alpha, HSD_TE_A, texture_alpha,
                            HSD_TE_0, HSD_TEXP_ZERO);
            break;
        case TEX_ALPHA_BLEND:
            blending = HSD_TExpCnst(GC_ADDRESS_OF(tobj->blending), HSD_TE_X, HSD_TE_F32, list);
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_A, *alpha, HSD_TE_A, texture_alpha, HSD_TE_X, blending,
                            HSD_TE_0, HSD_TEXP_ZERO);
            break;
        case TEX_ALPHA_MODULATE:
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_A, *alpha, HSD_TE_A, texture_alpha,
                            HSD_TE_0, HSD_TEXP_ZERO);
            break;
        case TEX_ALPHA_REPLACE:
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_A, texture_alpha);
            break;
        case TEX_ALPHA_NONE:
        case TEX_ALPHA_PASS:
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_A, *alpha);
            break;
        case TEX_ALPHA_ADD:
            HSD_TExpAlphaOp(texp, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_A, texture_alpha, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_A, *alpha);
            break;
        case TEX_ALPHA_SUB:
            HSD_TExpAlphaOp(texp, GX_TEV_SUB, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE);
            HSD_TExpAlphaIn(texp, HSD_TE_A, texture_alpha, HSD_TE_0, HSD_TEXP_ZERO, HSD_TE_0, HSD_TEXP_ZERO,
                            HSD_TE_A, *alpha);
            break;
        default:
            TOBJ_ASSERT_FAILED(1688, GC_TEXT(tobj_0, "0"));
            break;
        }
        *alpha = texp;
    }
}

/* Sets up the TEV stages that depend on the frame. Each bump texture before the first shadow texture takes two stages:
 * the texture at its coordinate is added, then the texture at the next coordinate (moved along the light) is
 * subtracted. The shadow textures, one after the other at the end of the list, take one stage each. */
void HSD_TObjSetupVolatileTev(PTR(HSD_TObj) tobj)
{
    for (; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL)) {
            if (GC_FALLS_THROUGH((tobj->flags & TEX_BUMP) != 0)) {
                bump_tev_desc.stage = HSD_StateAssignTev();
                bump_tev_desc.coord = tobj->coord;
                bump_tev_desc.map = tobj->id;
                bump_tev_desc.tevconf.clr_op = GX_TEV_ADD;
                bump_tev_desc.tevconf.alpha_op = GX_TEV_ADD;
                bump_tev_desc.tevconf.clr_clamp = GX_FALSE;
                HSD_SetupTevStage(GC_ADDRESS_OF(bump_tev_desc));

                bump_tev_desc.stage = HSD_StateAssignTev();
                bump_tev_desc.coord = tobj->coord + 1;
                bump_tev_desc.tevconf.clr_op = GX_TEV_SUB;
                bump_tev_desc.tevconf.alpha_op = GX_TEV_SUB;
                bump_tev_desc.tevconf.clr_clamp = GX_TRUE;
                HSD_SetupTevStage(GC_ADDRESS_OF(bump_tev_desc));
            }
            if (GC_FALLS_THROUGH((tobj->flags & TEX_LIGHTMAP_SHADOW) != 0)) {
                PTR(HSD_TObj) shadow = tobj;

                /* both tests at the bottom only */
                for (; GC_FALLS_THROUGH(shadow != NULL) && GC_TAKEN(TOBJ_COORD_SOURCE(shadow) == TEX_COORD_SHADOW);
                     shadow = shadow->next) {
                    shadow_tev_desc.stage = HSD_StateAssignTev();
                    shadow_tev_desc.coord = shadow->coord;
                    shadow_tev_desc.map = shadow->id;
                    HSD_SetupTevStage(GC_ADDRESS_OF(shadow_tev_desc));
                }
                return;
            }
        }
    }
}

/* Sets up the generation of the coordinates of a texture: from the position (shadow), from the normal (reflection,
 * highlight), or from its own source, the texture's matrix then applied before the bump effect or after the
 * generation. Only inlined in the original [hypothesis on the function]. */
static inline void setup_coord_gen(PTR(HSD_TObj) tobj)
{
    switch (GC_PATH_SWITCH(TOBJ_COORD_SOURCE(tobj), coord_source_path)) {
    case TEX_COORD_SHADOW:
        GXSetTexCoordGen2(tobj->coord, GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0, GX_FALSE, tobj->mtxid);
        break;
    case TEX_COORD_REFLECTION:
    case TEX_COORD_HILIGHT:
        GXSetTexCoordGen2(tobj->coord, GX_TG_MTX3x4, GX_TG_NRM, GX_TEXMTX0, GX_TRUE, tobj->mtxid);
        break;
    default:
        if (GC_FALLS_THROUGH((tobj->flags & TEX_BUMP) != 0))
            GXSetTexCoordGen2(tobj->coord, GX_TG_MTX2x4, tobj->src, tobj->mtxid, GX_FALSE, GX_PTIDENTITY);
        else
            GXSetTexCoordGen2(tobj->coord, GX_TG_MTX2x4, tobj->src, GX_IDENTITY, GX_FALSE, tobj->mtxid);
        break;
    }
}

/* The first light of the diffuse lights' mask (0 if there is none). Only inlined in the original [hypothesis on the
 * function]. */
static inline s32 first_diffuse_light(void)
{
    s32 mask = HSD_LObjGetLightMaskDiffuse();
    s32 light;

    for (light = 0; light < BUMP_LIGHT_COUNT; light++) { /* unrolled by the original compiler: no branch of its own */
        if (GC_TAKEN((mask & (1 << light)) != 0))
            break;
    }
    if (GC_FALLS_THROUGH(light >= BUMP_LIGHT_COUNT))
        light = 0;
    return light;
}

/* The generated coordinate `coord` as the source of another one. The last coordinate cannot be a source: its entry of
 * the original's jump table is the assertion's. Only inlined in the original. */
static inline u32 HSD_TexCoordID2TexGenSrc(u32 coord)
{
    switch (GC_PATH_JUMP_TABLE(coord, GX_MAX_TEXCOORD)) {
    case GX_TEXCOORD0:
        return GX_TG_TEXCOORD0;
    case GX_TEXCOORD1:
        return GX_TG_TEXCOORD1;
    case GX_TEXCOORD2:
        return GX_TG_TEXCOORD2;
    case GX_TEXCOORD3:
        return GX_TG_TEXCOORD3;
    case GX_TEXCOORD4:
        return GX_TG_TEXCOORD4;
    case GX_TEXCOORD5:
        return GX_TG_TEXCOORD5;
    case GX_TEXCOORD6:
        return GX_TG_TEXCOORD6;
    case GX_TEXCOORD7:
    default:
        TOBJ_ASSERT_FAILED(2065, GC_TEXT(tobj_0, "0"));
        return GX_TG_TEXCOORD0;
    }
}

/* Sets up the generation of the coordinates of each texture of the list that has a texture map. A bump texture takes
 * two: its own, then the same moved along the first diffuse light. */
void HSD_TObjSetupTextureCoordGen(PTR(HSD_TObj) tobj)
{
    for (; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_FALLS_THROUGH(tobj->id != TOBJ_TEXMAP_NULL)) {
            if (GC_FALLS_THROUGH((tobj->flags & TEX_BUMP) != 0)) {
                s32 light;
                u32 source;

                setup_coord_gen(tobj);
                light = first_diffuse_light();
                source = HSD_TexCoordID2TexGenSrc(tobj->coord);
                GXSetTexCoordGen2(tobj->coord + 1, bump_tex_gen_types[light], source, GX_IDENTITY, GX_FALSE,
                                  GX_PTIDENTITY);
            } else if (GC_FALLS_THROUGH(TOBJ_COORD_SOURCE(tobj) == TEX_COORD_TOON)) {
                GXSetTexCoordGen2(tobj->coord, GX_TG_SRTG, tobj->src, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
            } else {
                setup_coord_gen(tobj);
            }
        }
    }
}

/* Scale under which a texture has no size left. */
#define TOBJ_NULL_SCALE 1e-10f

/* The number of repetitions `repeat` over the scale `scale` of a texture, 0 for a scale next to zero. */
#define REPEAT_OVER_SCALE(repeat, scale)                                                                               \
    (GC_FALLS_THROUGH(GC_FRSP(GC_FABS(scale)) < TOBJ_NULL_SCALE) ? 0.0f : TOBJ_FDIVS((f32)(repeat), scale))

/* Computes the matrix of a texture (the texture class's `make_mtx`) from its translation, its rotation and its scale:
 * the coordinates are translated, turned, then scaled by the repetitions over the scale. A texture mirrored along t is
 * moved by the height of one repetition too. */
void MakeTextureMtx(PTR(HSD_TObj) tobj)
{
    f32 scale_s;
    f32 scale_t;
    f32 scale_r;
    GC_GUEST_LOCAL(Mtx34, step); /* the rotation, then the scale */
    GC_GUEST_LOCAL(HSD_TObjRotation, rotation);
    s32 repeated;

    repeated = GC_FALLS_THROUGH(tobj->repeat_s != 0) && GC_FALLS_THROUGH(tobj->repeat_t != 0);
    if (GC_FALLS_THROUGH(!repeated))
        TOBJ_ASSERT_FAILED(698, GC_TEXT(tobj_assert_repeat, "tobj->repeat_s && tobj->repeat_t"));
    scale_s = REPEAT_OVER_SCALE(tobj->repeat_s, tobj->scale[0]);
    scale_t = REPEAT_OVER_SCALE(tobj->repeat_t, tobj->scale[1]);
    scale_r = tobj->scale[2];
    rotation.angles.x = tobj->rotate[0];
    rotation.angles.y = tobj->rotate[1];
    rotation.angles.z = -tobj->rotate[2];
    PSMTXTrans(GC_ADDRESS_OF(tobj->mtx), -tobj->translate[0],
               -GC_FADDS(tobj->translate[1],
                         GC_FALLS_THROUGH((s32)tobj->wrap_t == GX_MIRROR)
                             ? TOBJ_FDIVS(1.0f, TOBJ_FDIVS((f32)tobj->repeat_t, tobj->scale[1]))
                             : 0.0f),
               tobj->translate[2]);
    HSD_MkRotationMtx(GC_ADDRESS_OF(step), GC_ADDRESS_OF(rotation.angles));
    PSMTXConcat(GC_ADDRESS_OF(step), GC_ADDRESS_OF(tobj->mtx), GC_ADDRESS_OF(tobj->mtx));
    PSMTXScale(GC_ADDRESS_OF(step), scale_s, scale_t, scale_r);
    PSMTXConcat(GC_ADDRESS_OF(step), GC_ADDRESS_OF(tobj->mtx), GC_ADDRESS_OF(tobj->mtx));
}

/* The first texture after `from` (from the head of the list being set up when `from` is null) whose coordinate source
 * is `mapping`; null if none. */
PTR(HSD_TObj) _HSD_TObjGetCurrentByType(PTR(HSD_TObj) from, u32 mapping)
{
    PTR(HSD_TObj) tobj;

    if (GC_FALLS_THROUGH(from == NULL))
        tobj = tobj_head;
    else
        tobj = from->next;
    for (; GC_TAKEN(tobj != NULL); tobj = tobj->next) { /* tested at the bottom only */
        if (GC_TAKEN(TOBJ_COORD_SOURCE(tobj) == mapping))
            return tobj;
    }
    return NULL;
}

/* An animation value, clamped to [0, 1]. Only inlined in the original [hypothesis on the name]. */
static inline f32 HSD_ClampUnit(f32 value)
{
    if (GC_FALLS_THROUGH(value <= 0.0f))
        return 0.0f;
    if (GC_FALLS_THROUGH(value >= 1.0f))
        return 1.0f;
    return value;
}

/* An animation value of a colour component as a byte: clamped to [0, 1], then scaled to [0, 255]. Only inlined in the
 * original [hypothesis on the name]. */
static inline u8 HSD_ColorByte(f32 value)
{
    return (u8)GC_FCTIWZ(GC_FMULS(255.0f, HSD_ClampUnit(value)));
}

/* NonMatching (CodeWarrior): the original has one copy of the line that marks the matrix, which the seven properties of
 * the matrix jump to. */
/* Gives a texture the value of one of its animation tracks (the texture class's `update`): its image or its palette
 * among those of its animation, its blending, a rotation, translation or scale of its matrix, the bias of its level of
 * detail, or a colour component of its TEV settings. Nothing without the object the track changes. */
void TObjUpdateFunc(PTR(void) object, s32 type, PTR(HSD_ObjData) value)
{
    PTR(HSD_TObj) tobj = GC_PTR_CAST(HSD_TObj, object);

    if (GC_TAKEN(tobj == NULL))
        return;

    switch (GC_PATH_JUMP_TABLE(type, HSD_A_T_BLENDING_AGAIN + 1)) {
    case HSD_A_T_IMAGE: {
        PTR(HSD_ImageDesc) image;

        if (GC_FALLS_THROUGH(tobj->imagetbl == NULL))
            TOBJ_ASSERT_FAILED(361, GC_TEXT(tobj_tobj_imagetbl, "tobj->imagetbl"));
        image = GC_PTR_CAST(PTR(HSD_ImageDesc), tobj->imagetbl)[GC_FCTIWZ(value->fv)];
        if (GC_FALLS_THROUGH(image != NULL))
            tobj->imagedesc = image;
        break;
    }
    case HSD_A_T_PALETTE:
        if (GC_FALLS_THROUGH(tobj->tluttbl != NULL))
            tobj->tlut_index = (u8)GC_FCTIWZ(value->fv);
        break;
    case HSD_A_T_BLENDING:
        tobj->blending = HSD_ClampUnit(value->fv);
        break;
    case HSD_A_T_ROTATE_X:
        tobj->rotate[0] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_ROTATE_Y:
        tobj->rotate[1] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_ROTATE_Z:
        tobj->rotate[2] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_TRANSLATE_S:
        tobj->translate[0] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_TRANSLATE_T:
        tobj->translate[1] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_SCALE_S:
        tobj->scale[0] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_SCALE_T:
        tobj->scale[1] = value->fv;
        tobj->flags |= TEX_MTX_DIRTY;
        break;
    case HSD_A_T_LOD_BIAS:
        if (GC_FALLS_THROUGH(tobj->lod != NULL))
            GC_PTR_CAST(HSD_TObjLod, tobj->lod)->bias = value->fv;
        break;
    case HSD_A_T_KONST_R:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->konst.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_KONST_G:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->konst.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_KONST_B:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->konst.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_KONST_A:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->konst.a = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG0_R:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg0.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG0_G:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg0.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG0_B:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg0.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG0_A:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg0.a = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG1_R:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg1.r = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG1_G:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg1.g = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG1_B:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg1.b = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_REG1_A:
        if (GC_FALLS_THROUGH(tobj->tev != NULL))
            tobj->tev->reg1.a = HSD_ColorByte(value->fv);
        break;
    case HSD_A_T_BLENDING_AGAIN:
        tobj->blending = HSD_ClampUnit(value->fv);
        break;
    }
}

/* Starts the animation of a texture at `frame`, if the flags name the textures' animations. Only inlined in the
 * functions written so far. */
static inline void HSD_TObjReqAnimByFlags(PTR(HSD_TObj) tobj, f32 frame, u32 flags)
{
    if (GC_FALLS_THROUGH(tobj != NULL) && GC_FALLS_THROUGH((flags & TOBJ_ANIM) != 0))
        HSD_AObjReqAnim(tobj->aobj, frame);
}

/* HSD_TObjReqAnimByFlags on each texture of the list. */
void HSD_TObjReqAnimAllByFlags(PTR(HSD_TObj) tobj, f32 frame, u32 flags)
{
    PTR(HSD_TObj) tp;

    if (GC_FALLS_THROUGH(tobj != NULL)) {
        for (tp = tobj; GC_TAKEN(tp != NULL); tp = tp->next) /* tested at the bottom only */
            HSD_TObjReqAnimByFlags(tp, frame, flags);
    }
}

/* Removes the animation of a texture. Only inlined in the functions written so far. */
static inline void HSD_TObjRemoveAnim(PTR(HSD_TObj) tobj)
{
    if (GC_FALLS_THROUGH(tobj != NULL)) {
        HSD_AObjRemove(tobj->aobj);
        tobj->aobj = NULL;
    }
}

/* HSD_TObjRemoveAnim on each texture of the list. */
void HSD_TObjRemoveAnimAll(PTR(HSD_TObj) tobj)
{
    PTR(HSD_TObj) tp;

    if (GC_FALLS_THROUGH(tobj != NULL)) {
        for (tp = tobj; GC_TAKEN(tp != NULL); tp = tp->next) /* tested at the bottom only */
            HSD_TObjRemoveAnim(tp);
    }
}
