/* HSD shadows (sysdolphin, shadow.c): types of the unit, shared by shadow.c and its clang companion
 * shadow_exports.cpp. The texture and image types are tobj.c's (tobj.h), the lists list.c's (list.h). Layouts read in
 * this game's code (both versions): offsets checked by static asserts in shadow_exports.cpp. */
#ifndef HSD_SHADOW_H
#define HSD_SHADOW_H

#include "decomp/gcsrc.h"
#include "list.h"
#include "tobj.h"

/* Objects of other units, reached only through their functions. */
typedef struct HSD_CObj HSD_CObj;
typedef struct HSD_JObj HSD_JObj;

/* The rectangle that holds a set of points, seen from a point: the points are projected onto a plane, then measured
 * along two axes of that plane. The names come from what the unit's functions do with each field [hypothesis]. */
typedef struct HSD_ViewingRect {
    Vec3 eye;
    Vec3 up;             /* axis of top and bottom */
    Vec3 right_axis;     /* axis of left and right */
    Vec3 plane_origin;   /* origin of the measures, from the eye */
    Vec3 view_direction; /* unit normal of the plane */
    BE(f32) distance;    /* from the eye to the plane, with a perspective */
    BE(f32) top;
    BE(f32) bottom;
    BE(f32) left;
    BE(f32) right;
#if GC_ORIGINAL_COMPILER
    s8 perspective : 1; /* the points are projected towards the eye, else along view_direction */
    s8 rejected : 1;    /* the rectangle takes no more points and holds nothing */
#else
    gc::bitword<u8> flags; /* the byte the original reads */
#endif
} HSD_ViewingRect;

#if GC_ORIGINAL_COMPILER
#define VIEWING_RECT_PERSPECTIVE(rect) ((rect)->perspective)
#define VIEWING_RECT_REJECTED(rect) ((rect)->rejected)
#define VIEWING_RECT_SET_PERSPECTIVE(rect, value) ((rect)->perspective = (value))
#define VIEWING_RECT_SET_REJECTED(rect, value) ((rect)->rejected = (value))
#else
#define VIEWING_RECT_PERSPECTIVE(rect) ((rect)->flags.get(gc::bits<u8, 0, 1>{}))
#define VIEWING_RECT_REJECTED(rect) ((rect)->flags.get(gc::bits<u8, 1, 1>{}))
#define VIEWING_RECT_SET_PERSPECTIVE(rect, value) ((rect)->flags.set(gc::bits<u8, 0, 1>{}, (value)))
#define VIEWING_RECT_SET_REJECTED(rect, value) ((rect)->flags.set(gc::bits<u8, 1, 1>{}, (value)))
#endif

/* A shadow (HSD_Shadow, 0x28 bytes): the objects that cast it, the camera that draws them and the texture it is drawn
 * into. The names come from what the unit's functions do with each field [hypothesis]. */
typedef struct HSD_Shadow {
    PTR(HSD_SList) objects; /* list of HSD_JObj */
    PTR(HSD_CObj) camera;
    PTR(HSD_TObj) texture;
    BE(f32) scale_s; /* from the camera's image to texture coordinates: scales, then translations */
    BE(f32) scale_t;
    BE(f32) translate_s;
    BE(f32) translate_t;
    BE(s32) active; /* the texture is among the shadow textures of the materials (mobj.c) */
    BE(u8) flag_cleared_at_creation;
    BE(u8) fields_not_used_here[7];
} HSD_Shadow;

/* Size in pixels of the texture of a new shadow, both ways. */
#define SHADOW_DEFAULT_SIZE 256

/* The operations of a shadow texture on the colour and on the alpha, in the flags of HSD_TObj [hypothesis on the
 * split: the original writes the whole word]. */
#define TEX_SHADOW_OPERATIONS 0x540000

/* GX_CTF_R8 of the GX library (GXEnum.h): a copy of the red component alone. */
enum { GX_CTF_R8 = 0x28 };
/* The same: a texture of 8 bits of intensity per pixel, texture coordinates clamped to the image. */
enum { GX_TF_I8 = 1, GX_CLAMP = 0 };

#endif /* HSD_SHADOW_H */
