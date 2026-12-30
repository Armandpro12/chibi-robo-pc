// Helpers for the models (game/system/cmodelutil.cpp): counts the vertices of a joint tree, makes the texture of the
// toon shading.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cmodelutil_exports.cpp, which binds the
// functions it calls to guest code.
//
// Function order: the original's; the unit starts with a function not decompiled yet. Names: from what the functions
// were seen to do [hypothesis]; HSD and SDK names are the libraries'. Written from the disassembly of both versions
// (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cmodelutil.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 SortedRecord_CompareKey(const SortedRecord* first, const SortedRecord* second);
void HSD_JObjCountVertices(HSD_JObj* jobj, s32* vertex_count, s32* triangle_count);
void ToonTexture_Make(ToonTexture* texture, u8 dark, u8 light, u8 steps);

void HSD_DObjCountVertices(HSD_DObj* dobj, s32* vertex_count, s32* triangle_count);
void DCFlushRange(void* address, u32 size);
void GXInvalidateTexAll(void);
}

// HSD_JObjCountVertices's recursive calls, and the test of its last argument. The original inlines two levels of the
// recursion, and a copy made for an instance does not test that argument (not reproduced here: each such copy has the
// two instructions of the test in excess). Plain code here; the clang companion follows the depth to mark the
// original's branches and make its calls.
#define COUNT_INSTANCE(jobj, vertices, triangles) HSD_JObjCountVertices(jobj, vertices, triangles)
#define COUNT_CHILD(jobj, vertices, triangles) HSD_JObjCountVertices(jobj, vertices, triangles)
#define TRIANGLES_ARE_WANTED(triangle_count) ((triangle_count) != NULL)
#endif

// What the union of an HSD joint holds, by its flags (jobj.h).
#define JOBJ_PTCL 0x00000020u
#define JOBJ_INSTANCE 0x00001000u
#define JOBJ_SPLINE 0x00004000u

// The order of two records, for a sort: 1, -1 or 0.
s32 SortedRecord_CompareKey(PTR(const SortedRecord) first, PTR(const SortedRecord) second)
{
    if (GC_FALLS_THROUGH(first->key > second->key))
        return 1;
    if (GC_FALLS_THROUGH(first->key < second->key))
        return -1;
    return 0;
}

// Whether the union of a joint holds display objects.
#define JOBJ_HOLDS_DOBJ(jobj) (((jobj)->flags & (JOBJ_PTCL | JOBJ_SPLINE)) ? 0 : 1)

// Counts the vertices and the triangles of the models under `jobj`, itself included. A null result: not wanted.
void HSD_JObjCountVertices(PTR(HSD_JObj) jobj, PTR(BE(s32)) vertex_count, PTR(BE(s32)) triangle_count)
{
    GC_GUEST_LOCAL(BE(s32), vertices);
    GC_GUEST_LOCAL(BE(s32), triangles);

    vertices = 0;
    triangles = 0;
    if (GC_FALLS_THROUGH(jobj != NULL)) {
        if (GC_FALLS_THROUGH(jobj->flags & JOBJ_INSTANCE)) {
            COUNT_INSTANCE(jobj->child, GC_ADDRESS_OF(vertices), GC_ADDRESS_OF(triangles));
        } else {
            if (GC_FALLS_THROUGH(JOBJ_HOLDS_DOBJ(jobj)))
                HSD_DObjCountVertices(jobj->dobj, GC_ADDRESS_OF(vertices), GC_ADDRESS_OF(triangles));
            for (PTR(HSD_JObj) child = jobj->child; GC_TAKEN(child != NULL); child = child->next) {
                GC_GUEST_LOCAL(BE(s32), child_vertices);
                GC_GUEST_LOCAL(BE(s32), child_triangles);

                COUNT_CHILD(child, GC_ADDRESS_OF(child_vertices), GC_ADDRESS_OF(child_triangles));
                vertices += child_vertices;
                triangles += child_triangles;
            }
        }
    }
    if (GC_FALLS_THROUGH(vertex_count != NULL))
        *vertex_count = vertices;
    if (TRIANGLES_ARE_WANTED(triangle_count))
        *triangle_count = triangles;
}

// A grey of the RGB565 format, from its 5-bit level.
static inline s32 GreyTexel(u8 level)
{
    return level | ((level << 11) | (level << 6));
}

// Fills the texture with `steps` greys, from the level `dark` to the level `light` (5 bits), and describes it.
void ToonTexture_Make(PTR(ToonTexture) texture, u8 dark, u8 light, u8 steps)
{
    texture->image.image_ptr = texture;
    texture->image.width = TOON_TEXTURE_WIDTH;
    texture->image.height = 1;
    texture->image.format = GX_TF_RGB565;
    texture->image.mipmap = 0;
    texture->image.min_lod = 0.0f;
    texture->image.max_lod = 0.0f;

    u16 texel = GreyTexel(dark);
    texture->texels[0] = texel;
    for (s32 x = 1; x < TOON_TEXTURE_WIDTH; x++) {
        s32 step_width = TOON_TEXTURE_WIDTH / steps;
        if (GC_FALLS_THROUGH(x % step_width == 0)) {
            u8 level = (TOON_TEXTURE_WIDTH / (steps - 1) * (x / step_width) - 1) >> 3;
            if (GC_FALLS_THROUGH(level > light))
                level = light;
            if (GC_FALLS_THROUGH(level < dark))
                level = dark;
            texel = GreyTexel(level);
        }
        texture->texels[x / 4 * 16 + x % 4] = texel;
        (void)GC_TAKEN(x + 1 < TOON_TEXTURE_WIDTH); // the original counts the turns down in CTR (bdnz)
    }
    DCFlushRange(texture, sizeof(texture->texels));
    GXInvalidateTexAll();
}
