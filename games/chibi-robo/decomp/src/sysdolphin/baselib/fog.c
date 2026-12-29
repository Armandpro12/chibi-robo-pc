/* HSD fog (sysdolphin/baselib/fog.c), in part: gives a fog, and its range adjustment, to the GX library.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * fog_exports.cpp, which binds the data and the calls below to guest memory and guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names, all [hypothesis]: this project's, by
 * effect, except HSD_CObjGetNear and HSD_CObjGetFar, from doldecomp/melee's sysdolphin (names only, project rules). The
 * code was written from the disassembly of both versions (identical in US and PAL, the addresses aside). The panic's
 * line is the original's, read in its code. */

#ifdef __MWERKS__
/* As the other HSD C units (see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "fog.h"

#if GC_ORIGINAL_COMPILER
/* The color given with no fog: never written by this function, zero. */
extern const GXColor fog_off_color;

/* Function of this unit not decompiled yet: which fields of a range adjustment are set (HSD_FOG_ADJ_...), 0 for null
 * [hypothesis: read in its use]. */
u32 HSD_FogAdjGetFlags(HSD_FogAdj* adj);

/* Functions of other units and libraries this unit calls. */
void GXSetFog(s32 type, f32 start, f32 end, f32 near_plane, f32 far_plane, GXColor color);
void GXInitFogAdjTable(GXFogAdjTable* table, u16 width, HSD_FogProjectionMtx* projection);
void GXSetFogRangeAdj(u8 enable, u16 center, GXFogAdjTable* table);
void GXGetProjectionv(HSD_FogProjection* projection);
void GXGetViewportv(HSD_FogViewport* viewport);
HSD_CObj* HSD_CObjGetCurrent(void);
f32 HSD_CObjGetNear(HSD_CObj* cobj);
f32 HSD_CObjGetFar(HSD_CObj* cobj);
void* memset(void* destination, s32 value, u32 size);
void HSD_Panic(const char* file, s32 line, const char* message);

/* The middle of the segment that starts at `start`: one fused operation, start + length * 0.5. */
#define MIDDLE_OF(start, length) ((start) + (length) / 2.0f)
#endif

/* The fog's range adjustment, null if there is no fog. Only inlined in the original. */
static inline PTR(HSD_FogAdj) get_adjustment(PTR(HSD_Fog) fog)
{
    return GC_FALLS_THROUGH(fog != NULL) ? fog->adj : NULL;
}

/* The three fields of a range adjustment, -1 or null without one. Only inlined in the original. */
static inline s32 get_center(PTR(HSD_FogAdj) adj)
{
    return GC_FALLS_THROUGH(adj != NULL) ? (s32)adj->center : -1;
}

static inline s32 get_width(PTR(HSD_FogAdj) adj)
{
    return GC_FALLS_THROUGH(adj != NULL) ? (s32)adj->width : -1;
}

static inline PTR(HSD_FogProjectionMtx) get_projection(PTR(HSD_FogAdj) adj)
{
    return GC_FALLS_THROUGH(adj != NULL) ? GC_ADDRESS_OF(adj->projection) : NULL;
}

/* Gives a range adjustment to GX, or turns the adjustment off if there is none or if none of its fields is set. A field
 * that is not set comes from the current viewport or projection. Only inlined in the original. */
static inline void apply_adjustment(PTR(HSD_FogAdj) adj)
{
    u32 flags = HSD_FogAdjGetFlags(adj);

    if (GC_FALLS_THROUGH(adj != NULL) && GC_FALLS_THROUGH((flags & HSD_FOG_ADJ_ANY) != 0)) {
        s32 width;
        s32 center;
        PTR(HSD_FogProjectionMtx) mtx;
        GC_GUEST_LOCAL(HSD_FogProjection, projection);
        GC_GUEST_LOCAL(HSD_FogViewport, viewport);
        GC_GUEST_LOCAL(GXFogAdjTable, table);
        GC_GUEST_LOCAL(HSD_FogProjectionMtx, current_mtx);

        GXGetViewportv(GC_ADDRESS_OF(viewport));
        if (GC_FALLS_THROUGH((flags & HSD_FOG_ADJ_CENTER) != 0))
            center = GC_FCTIWZ(GC_FADDS(
                viewport.left, MTX_FDIVS(GC_FMULS(viewport.width, (f32)(get_center(adj) + 320)), 640.0f)));
        else
            center = GC_FCTIWZ(MIDDLE_OF(viewport.left, viewport.width));

        if (GC_FALLS_THROUGH((flags & HSD_FOG_ADJ_WIDTH) != 0))
            width = get_width(adj);
        else
            width = GC_FCTIWZ(viewport.width);

        if (GC_FALLS_THROUGH((flags & HSD_FOG_ADJ_PROJECTION) != 0)) {
            mtx = get_projection(adj);
        } else {
            mtx = GC_ADDRESS_OF(current_mtx);
            memset(mtx, 0, sizeof(HSD_FogProjectionMtx));
            GXGetProjectionv(GC_ADDRESS_OF(projection));
            switch (GC_PATH_SWITCH(GC_FCTIWZ(projection.type), projection_type_path)) {
            case GX_PERSPECTIVE:
                current_mtx.rows[0][0] = projection.x_scale;
                current_mtx.rows[0][2] = projection.x_offset;
                current_mtx.rows[1][1] = projection.y_scale;
                current_mtx.rows[1][2] = projection.y_offset;
                current_mtx.rows[2][2] = projection.z_scale;
                current_mtx.rows[2][3] = projection.z_offset;
                current_mtx.rows[3][2] = -1.0f;
                break;
            default: /* orthographic */
                current_mtx.rows[0][0] = projection.x_scale;
                current_mtx.rows[0][3] = projection.x_offset;
                current_mtx.rows[1][1] = projection.y_scale;
                current_mtx.rows[1][3] = projection.y_offset;
                current_mtx.rows[2][2] = projection.z_scale;
                current_mtx.rows[2][3] = projection.z_offset;
                current_mtx.rows[3][3] = 1.0f;
                break;
            }
        }
        GXInitFogAdjTable(GC_ADDRESS_OF(table), width, mtx);
        GXSetFogRangeAdj(1, center, GC_ADDRESS_OF(table));
    } else {
        GXSetFogRangeAdj(0, 0, NULL);
    }
}

/* Makes `fog` the fog of what is drawn next, seen from the current camera (there must be one), with its range
 * adjustment; null: no fog (the range adjustment stays as it is).
 * NonMatching (CodeWarrior): same instructions in the same order; the original keeps the fog, the adjustment, the width
 * and the center in other registers. */
void HSD_FogApply(PTR(HSD_Fog) fog)
{
    PTR(HSD_CObj) cobj;

    if (GC_FALLS_THROUGH(fog == NULL)) {
        GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fog_off_color);
        return;
    }
    cobj = HSD_CObjGetCurrent();
    if (GC_FALLS_THROUGH(cobj == NULL))
        HSD_Panic(GC_TEXT(fog_file_fog_c, "fog.c"), 88,
                  GC_TEXT(fog_you_must_specify_cobj_first, "You must specify CObj first.\n"));
    GXSetFog(fog->type, fog->start, fog->end, HSD_CObjGetNear(cobj), HSD_CObjGetFar(cobj), fog->color);
    apply_adjustment(get_adjustment(fog));
}
