/* HSD fog (sysdolphin, fog.c): types of the unit, shared by fog.c and its clang companion fog_exports.cpp.
 *
 * The names are this project's, from what the unit does with each field [hypothesis]; GXFogAdjTable is the GX library's
 * name. The class and color types are lobj.c's (lobj.h). Layouts read in this game's code (both versions): offsets
 * checked by static asserts in fog_exports.cpp. */
#ifndef HSD_FOG_H
#define HSD_FOG_H

#include "decomp/gcsrc.h"
#include "lobj.h"
#include "mtx.h"

/* A 4x4 projection matrix, as GX takes it. */
typedef struct HSD_FogProjectionMtx {
    BE(f32) rows[4][4];
} HSD_FogProjectionMtx;

/* The range adjustment of a fog: it corrects the fog's distance toward the sides of the screen. Without a field (see
 * the HSD_FOG_ADJ_* flags), the current viewport or projection is used instead. */
typedef struct HSD_FogAdj {
    HSD_Obj parent;
    BE(u32) flags_not_used_here;   /* [hypothesis: what HSD_FogAdjGetFlags reads] */
    BE(s16) center;                /* column where the fog is not corrected, from the middle of a 640-column screen */
    BE(u16) width;                 /* columns of the viewport */
    HSD_FogProjectionMtx projection;
} HSD_FogAdj;

/* The fields of a range adjustment that are set (HSD_FogAdjGetFlags). */
enum {
    HSD_FOG_ADJ_CENTER = 1 << 0,
    HSD_FOG_ADJ_WIDTH = 1 << 1,
    HSD_FOG_ADJ_PROJECTION = 1 << 2,
    HSD_FOG_ADJ_ANY = 0x7
};

/* A fog. */
typedef struct HSD_Fog {
    HSD_Obj parent;
    BE(s32) type;         /* GX_FOG_..., how the fog thickens with the distance */
    PTR(HSD_FogAdj) adj;  /* null: no range adjustment */
    BE(f32) start;        /* distances where the fog starts and where it hides everything */
    BE(f32) end;
    GXColor color;
} HSD_Fog;

/* Type of the GX library: no fog. */
enum { GX_FOG_NONE = 0 };

/* What GXGetViewportv gives. */
typedef struct HSD_FogViewport {
    BE(f32) left;
    BE(f32) top;
    BE(f32) width;
    BE(f32) height;
    BE(f32) near_z;
    BE(f32) far_z;
} HSD_FogViewport;

/* What GXGetProjectionv gives: the kind of projection (a whole number), then the six numbers of the matrix that are not
 * constant: the first two of the first row, those of the second row, those of the third row. */
typedef struct HSD_FogProjection {
    BE(f32) type;
    BE(f32) x_scale;
    BE(f32) x_offset;
    BE(f32) y_scale;
    BE(f32) y_offset;
    BE(f32) z_scale;
    BE(f32) z_offset;
} HSD_FogProjection;

/* Kind of projection of the GX library. */
enum { GX_PERSPECTIVE = 0 };

/* Table of the GX library: the correction of the fog on ten columns (0x14 bytes). */
typedef struct GXFogAdjTable {
    BE(u16) range[10];
} GXFogAdjTable;

#endif /* HSD_FOG_H */
