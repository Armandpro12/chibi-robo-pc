/* HSD shadows (sysdolphin/baselib/shadow.c): the rectangle that holds the points of a shadow, then the shadows: their
 * creation, their size, the objects that cast them, whether they are drawn, and the copy into their texture. Some
 * functions of the original unit are not written yet.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * shadow_exports.cpp, which binds the texts and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from the symbol supplement of this
 * project and, for HSD_ShadowAlloc, from doldecomp/melee's sysdolphin (names only, project rules) [hypothesis]. The
 * code was written from the disassembly of both versions (identical in US and PAL, the addresses aside). The assertion
 * lines are the original's, read in its code. */

#include "decomp/gcsrc.h"
#include "shadow.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pool of shadows. */
extern HSD_ObjAllocData shadow_alloc_data;

/* Functions of other units and libraries this unit calls. */
void* memset(void* destination, s32 value, u32 size);
void PSVECSubtract(Vec3* a, Vec3* b, Vec3* result);
void PSVECScale(Vec3* source, Vec3* result, f32 scale);
f32 PSVECDotProduct(Vec3* a, Vec3* b);
void PSVECNormalize(Vec3* source, Vec3* result);
void PSVECCrossProduct(Vec3* a, Vec3* b, Vec3* result);
f32 PSVECMag(Vec3* vector);
void HSD_VecGetOrthogonal(Vec3* vector, Vec3* result);
u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, u8 mipmap, u8 max_lod);
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height);
void GXSetTexCopyDst(u16 width, u16 height, s32 format, u8 mipmap);
HSD_ImageDesc* HSD_ImageDescAlloc(void);
HSD_TObj* HSD_TObjAlloc(void);
void HSD_MObjAddShadowTexture(HSD_TObj* tobj);
void HSD_MObjDeleteShadowTexture(HSD_TObj* tobj);
void HSD_CObjSetScissorx4(HSD_CObj* cobj, u16 left, u16 right, u16 top, u16 bottom);
void HSD_CObjSetViewportfx4(HSD_CObj* cobj, f32 left, f32 right, f32 top, f32 bottom);
HSD_CObj* HSD_CObjAlloc(void);
void HSD_JObjUnref(HSD_JObj* jobj);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
HSD_SList* HSD_SListRemove(HSD_SList* list);
void HSD_Free(void* block);
void* HSD_Alloc(u32 size);
void __assert(char* file, s32 line, char* expression);

/* The single quotient (fdivs). */
#define SHADOW_FDIVS(a, b) ((a) / (b))

/* The C library's smallest normal float, read in its data. */
extern int __float_min[];
#define SHADOW_FLT_MIN (*(f32*)__float_min)
#endif

/* The C library's largest float. */
#define SHADOW_FLT_MAX 3.4028234663852886e+38F

/* An assertion of this unit at `line` (the original's line), with the text of its condition. */
#define SHADOW_ASSERT(line, condition, text)                                                                           \
    if (GC_FALLS_THROUGH(!(condition)))                                                                                \
    __assert(GC_TEXT(shadow_file_shadow_c, "shadow.c"), line, text)

/* Widens a rectangle so that it holds the point `position` and what surrounds it: `top` and `right` (above zero) and
 * `bottom` and `left` (below zero) are its extent around the point, in the rectangle's plane. With a perspective, a
 * point behind the eye is left out, and the extent shrinks with the distance. */
void HSD_ViewingRectAddRect(PTR(HSD_ViewingRect) rect, PTR(Vec3) position, f32 top, f32 bottom, f32 left, f32 right)
{
    f32 depth;
    f32 x;
    f32 y;
    GC_GUEST_LOCAL(Vec3, offset);   /* the point from the eye */
    GC_GUEST_LOCAL(Vec3, in_plane); /* its projection, from the plane's origin */
    GC_GUEST_LOCAL(Vec3, along);    /* the part of the offset across the plane */

    SHADOW_ASSERT(1025, rect != NULL, GC_TEXT(shadow_rect, "rect"));
    SHADOW_ASSERT(1026, position != NULL, GC_TEXT(shadow_position, "position"));
    if (GC_TAKEN(VIEWING_RECT_REJECTED(rect) != 0))
        return;

    PSVECSubtract(position, GC_ADDRESS_OF(rect->eye), GC_ADDRESS_OF(offset));
    depth = PSVECDotProduct(GC_ADDRESS_OF(offset), GC_ADDRESS_OF(rect->view_direction));
    if (GC_FALLS_THROUGH(VIEWING_RECT_PERSPECTIVE(rect) != 0)) {
        f32 scale;

        if (GC_TAKEN(depth <= 0.0f))
            return;
        scale = SHADOW_FDIVS(rect->distance, depth);
        PSVECScale(GC_ADDRESS_OF(offset), GC_ADDRESS_OF(offset), scale);
        PSVECSubtract(GC_ADDRESS_OF(offset), GC_ADDRESS_OF(rect->plane_origin), GC_ADDRESS_OF(in_plane));
        x = PSVECDotProduct(GC_ADDRESS_OF(rect->right_axis), GC_ADDRESS_OF(in_plane));
        y = PSVECDotProduct(GC_ADDRESS_OF(rect->up), GC_ADDRESS_OF(in_plane));
        top = GC_FMULS(top, scale);
        bottom = GC_FMULS(bottom, scale);
        left = GC_FMULS(left, scale);
        right = GC_FMULS(right, scale);
    } else {
        PSVECScale(GC_ADDRESS_OF(rect->view_direction), GC_ADDRESS_OF(along), depth);
        PSVECSubtract(GC_ADDRESS_OF(offset), GC_ADDRESS_OF(along), GC_ADDRESS_OF(in_plane));
        x = PSVECDotProduct(GC_ADDRESS_OF(rect->right_axis), GC_ADDRESS_OF(in_plane));
        y = PSVECDotProduct(GC_ADDRESS_OF(rect->up), GC_ADDRESS_OF(in_plane));
    }

    if (GC_FALLS_THROUGH(GC_FADDS(x, right) > rect->right))
        rect->right = GC_FADDS(x, right);
    if (GC_FALLS_THROUGH(GC_FADDS(x, left) < rect->left))
        rect->left = GC_FADDS(x, left);
    if (GC_FALLS_THROUGH(GC_FADDS(y, top) > rect->top))
        rect->top = GC_FADDS(y, top);
    if (GC_FALLS_THROUGH(GC_FADDS(y, bottom) < rect->bottom))
        rect->bottom = GC_FADDS(y, bottom);
}

/* Whether a rectangle holds something: not rejected, and not empty in either direction. */
s32 HSD_ViewingRectCheck(PTR(HSD_ViewingRect) rect)
{
    SHADOW_ASSERT(987, rect != NULL, GC_TEXT(shadow_rect, "rect"));
    return GC_FALLS_THROUGH(VIEWING_RECT_REJECTED(rect) == 0) && GC_FALLS_THROUGH(rect->top > rect->bottom) &&
           GC_FALLS_THROUGH(rect->right > rect->left);
}

/* The vector `source` made one unit long in `result`; -1 without touching `result` if it has no length to speak of or
 * a pointer is null, else 0. Only inlined in the original [hypothesis on the function]. */
static inline s32 normalize_if_not_null(PTR(Vec3) source, PTR(Vec3) result)
{
    if (GC_TAKEN(source == NULL) || GC_FALLS_THROUGH(result == NULL))
        return -1;
    if (GC_FALLS_THROUGH(GC_FABS(source->x) <= SHADOW_FLT_MIN) &&
        GC_FALLS_THROUGH(GC_FABS(source->y) <= SHADOW_FLT_MIN) &&
        GC_FALLS_THROUGH(GC_FABS(source->z) <= SHADOW_FLT_MIN))
        return -1;
    PSVECNormalize(source, result);
    return 0;
}

/* Prepares an empty rectangle seen from `eye` towards `target`, with the axes of its plane chosen so that `up` points
 * to its top; any direction across the view does if `up` is along it. Rejected if the eye is on the target. */
void HSD_ViewingRectInit(PTR(HSD_ViewingRect) rect, PTR(Vec3) eye, PTR(Vec3) target, PTR(Vec3) up, s32 perspective)
{
    SHADOW_ASSERT(957, rect != NULL, GC_TEXT(shadow_rect, "rect"));
    VIEWING_RECT_SET_REJECTED(rect, 0);
    rect->eye = *eye;
    PSVECSubtract(target, eye, GC_ADDRESS_OF(rect->plane_origin));
    if (GC_FALLS_THROUGH(normalize_if_not_null(GC_ADDRESS_OF(rect->plane_origin),
                                               GC_ADDRESS_OF(rect->view_direction)) < 0)) {
        VIEWING_RECT_SET_REJECTED(rect, 1);
        return;
    }
    PSVECCrossProduct(GC_ADDRESS_OF(rect->view_direction), up, GC_ADDRESS_OF(rect->right_axis));
    if (GC_FALLS_THROUGH(normalize_if_not_null(GC_ADDRESS_OF(rect->right_axis),
                                               GC_ADDRESS_OF(rect->right_axis)) < 0)) {
        HSD_VecGetOrthogonal(GC_ADDRESS_OF(rect->view_direction), GC_ADDRESS_OF(rect->right_axis));
        PSVECNormalize(GC_ADDRESS_OF(rect->right_axis), GC_ADDRESS_OF(rect->right_axis));
    }
    PSVECCrossProduct(GC_ADDRESS_OF(rect->right_axis), GC_ADDRESS_OF(rect->view_direction), GC_ADDRESS_OF(rect->up));
    rect->distance = PSVECMag(GC_ADDRESS_OF(rect->plane_origin));
    rect->top = rect->right = -SHADOW_FLT_MAX;
    rect->bottom = rect->left = SHADOW_FLT_MAX;
    VIEWING_RECT_SET_PERSPECTIVE(rect, perspective != 0);
}

#if GC_ORIGINAL_COMPILER
/* Texts of functions of this unit that are not written yet, at their place among the unit's texts, which
 * HSD_ShadowSetSize reaches by their distance. Each goes away with its function. */
static const char positive_a_text[] = "a > 0.0F";
static const char object_file_text[] = "object.h";
static const char object_reference_text[] = "HSD_OBJ(o)->ref_count != HSD_OBJ_NOREF";
#endif

/* Takes the object `jobj` out of the objects that cast a shadow, or all of them if it is null; each loses the
 * reference the list had on it. Nothing without a shadow. */
void HSD_ShadowDeleteObject(PTR(HSD_Shadow) shadow, PTR(HSD_JObj) jobj)
{
    if (GC_TAKEN(shadow == NULL))
        return;
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        PTR(HSD_SList)* link;

        for (link = &shadow->objects; GC_TAKEN(*link != NULL); link = &(*link)->next) { /* tested at the bottom only */
            if (GC_FALLS_THROUGH((*link)->data == jobj)) {
                HSD_JObjUnref(jobj);
                *link = HSD_SListRemove(*link);
                return;
            }
        }
    } else {
        while (GC_TAKEN(shadow->objects != NULL)) { /* tested at the bottom only */
            HSD_JObjUnref(GC_PTR_CAST(HSD_JObj, shadow->objects->data));
            shadow->objects = HSD_SListRemove(shadow->objects);
        }
    }
}

/* Gives a shadow a texture image of `width` by `height` pixels, and its camera the same size; the previous image is
 * given back. Nothing if it already has an image of that size. Written before HSD_ShadowSetActive, which
 * the original places first in memory, because it is inlined there. */
void HSD_ShadowSetSize(PTR(HSD_Shadow) shadow, u16 width, u16 height)
{
    u32 size;
    PTR(HSD_ImageDesc) image;

    SHADOW_ASSERT(303, shadow != NULL, GC_TEXT(shadow_shadow, "shadow"));
    SHADOW_ASSERT(304, width > 0, GC_TEXT(shadow_width_0, "width > 0"));
    SHADOW_ASSERT(305, height > 0, GC_TEXT(shadow_height_0, "height > 0"));
    image = shadow->texture->imagedesc;
    if (GC_TAKEN(image->image_ptr == NULL) || GC_TAKEN(image->width != width) ||
        GC_FALLS_THROUGH(image->height != height)) {
        if (GC_FALLS_THROUGH(image->image_ptr != NULL))
            HSD_Free(image->image_ptr);
        size = GXGetTexBufferSize(width, height, GX_TF_I8, GX_FALSE, 0);
        SHADOW_ASSERT(320, size > 0, GC_TEXT(shadow_size_0, "size > 0"));
        image->image_ptr = HSD_Alloc(size);
        image->width = width;
        image->height = height;
        HSD_CObjSetViewportfx4(shadow->camera, 0.0f, width, 0.0f, height);
        HSD_CObjSetScissorx4(shadow->camera, 0, width, 0, height);
    }
}

/* Draws a shadow (`active` not zero) or no longer: its texture joins the shadow textures of the materials, with an
 * image of its size if it has none yet, or leaves them. Nothing if it already is as asked. */
void HSD_ShadowSetActive(PTR(HSD_Shadow) shadow, s32 active)
{
    SHADOW_ASSERT(663, shadow != NULL, GC_TEXT(shadow_shadow, "shadow"));
    if ((GC_FALLS_THROUGH(shadow->active != 0) && GC_TAKEN(active != 0)) ||
        (GC_FALLS_THROUGH(shadow->active == 0) && GC_FALLS_THROUGH(active == 0)))
        return;

    shadow->active = active;
    if (GC_FALLS_THROUGH(active != 0)) {
        PTR(HSD_ImageDesc) image = shadow->texture->imagedesc;

        if (GC_FALLS_THROUGH(image->image_ptr == NULL))
            HSD_ShadowSetSize(shadow, image->width, image->height);
        HSD_MObjAddShadowTexture(shadow->texture);
    } else {
        HSD_MObjDeleteShadowTexture(shadow->texture);
    }
}

/* Prepares the copy of the drawn shadow into its texture: the top left corner of the frame buffer, of the size of the
 * texture's image, copied as one component. */
void HSD_ShadowInit(PTR(HSD_Shadow) shadow)
{
    PTR(HSD_ImageDesc) image;

    if (GC_FALLS_THROUGH(shadow == NULL))
        __assert(GC_TEXT(shadow_file_shadow_c, "shadow.c"), 260, GC_TEXT(shadow_shadow, "shadow"));
    image = shadow->texture->imagedesc;
    GXSetTexCopySrc(0, 0, image->width, image->height);
    GXSetTexCopyDst(image->width, image->height, GX_CTF_R8, GX_FALSE);
}

/* A new shadow: no object, a camera, and a texture without an image yet, of the default size. */
PTR(HSD_Shadow) HSD_ShadowAlloc(void)
{
    PTR(HSD_Shadow) shadow;
    PTR(HSD_TObj) tobj;

    shadow = GC_PTR_CAST(HSD_Shadow, HSD_ObjAlloc(GC_ADDRESS_OF(shadow_alloc_data)));
    memset(shadow, 0, sizeof(HSD_Shadow));
    shadow->camera = HSD_CObjAlloc();
    tobj = HSD_TObjAlloc();
    tobj->src = GX_TG_POS;
    tobj->wrap_s = GX_CLAMP;
    tobj->wrap_t = GX_CLAMP;
    tobj->flags = TEX_SHADOW_OPERATIONS | TEX_LIGHTMAP_SHADOW | TEX_COORD_SHADOW;
    tobj->imagedesc = HSD_ImageDescAlloc();
    shadow->texture = tobj;
    shadow->scale_s = 0.5f;
    shadow->scale_t = -0.5f;
    shadow->translate_s = 0.5f;
    shadow->translate_t = 0.5f;
    shadow->flag_cleared_at_creation = 0;
    shadow->texture->imagedesc->format = GX_TF_I8;
    shadow->texture->imagedesc->format = GX_TF_I8; /* written twice in the original */
    shadow->texture->imagedesc->width = SHADOW_DEFAULT_SIZE;
    shadow->texture->imagedesc->height = SHADOW_DEFAULT_SIZE;
    HSD_CObjSetViewportfx4(shadow->camera, 0.0f, SHADOW_DEFAULT_SIZE, 0.0f, SHADOW_DEFAULT_SIZE);
    HSD_CObjSetScissorx4(shadow->camera, 0, SHADOW_DEFAULT_SIZE, 0, SHADOW_DEFAULT_SIZE);
    return shadow;
}

/* Prepares the pool of shadows. */
void HSD_ShadowInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(shadow_alloc_data), sizeof(HSD_Shadow), 4);
}
