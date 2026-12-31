// Triangles read from display lists (game/system/ctrigon.cpp): the size of one vertex, and which triangles are kept.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ctrigon_exports.cpp.
//
// Function order: the original's; the unit holds other functions around these, not decompiled yet. The functions' names
// say what they were seen to do [hypothesis]; the SDK and HSD names are the libraries'. Written from the disassembly of
// both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ctrigon.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
s32 VtxDesc_GetVertexSize(HSD_VtxDescList* desc, s32* position_size, s32* normal_size, s32* texture_size,
                          s32* color_size);
s32 TriangleFilter_Accepts(TriangleFilter* self);

// Functions of the SDK, of the C library and of another unit this unit calls, and the C library's constants.
void PSVECSubtract(const Vec* a, const Vec* b, Vec* result);
void PSVECCrossProduct(const Vec* a, const Vec* b, Vec* result);
f32 PSVECMag(const Vec* vec);
f64 atan2(f64 y, f64 x);
void Triangle_GetNormal(const Vec* first, const Vec* second, const Vec* third, Vec* normal);
extern int __float_nan[];
extern int __float_epsilon[];
}

// The PowerPC square root estimate, b - a * c rounded once, and the bits of a float.
#define FNMSUB(a, c, b) ((b) - (a) * (c))
#define FRSQRTE(x) __frsqrte(x)
#define FLOAT_WORD(x) (*(s32*)&(x))
#define C_LIBRARY_NAN (*(f32*)__float_nan)
#define C_LIBRARY_EPSILON (*(f32*)__float_epsilon)
#endif

#define PI 3.1415927410125732f
#define HALF_PI 1.5707963705062866f

// --- the C library's square root, inlined by the original ------------------------------------------------------------

// The class of a float, as the C library's fpclassify numbers it: 1 for a NaN, 2 infinite, 3 zero, 4 normal, 5
// subnormal.
static inline s32 class_of_float(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 1;
        else
            return 2;
    case 0:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 5;
        else
            return 3;
    }
    return 4;
}

// sqrt of a float, computed in line as the C library's header does: three Newton steps from the CPU's estimate of
// 1 / sqrt(x), in double precision, then x times the result. Below zero and for a NaN: the C library's NaN. x itself
// when it is zero.
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return C_LIBRARY_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == 1)) {
        return C_LIBRARY_NAN;
    }
    return x;
}

// Returns the bytes one vertex takes in a display list described by `desc`, and gives those of its position, its
// normal, its texture coordinates and its colour (the last one listed of each kind; a null pointer: not wanted).
// Everything but a colour is taken to be an index, of one or two bytes.
s32 VtxDesc_GetVertexSize(PTR(HSD_VtxDescList) desc, PTR(BE(s32)) position_size, PTR(BE(s32)) normal_size,
                          PTR(BE(s32)) texture_size, PTR(BE(s32)) color_size)
{
    s32 size = 0;
    s32 position = 0;
    s32 normal = 0;
    s32 texture = 0;
    s32 color = 0;

    while (GC_FALLS_THROUGH(desc != NULL) && GC_TAKEN(desc->attr != GX_VA_NULL)) {
        switch (GC_PATH_JUMP_TABLE(desc->attr, GX_VA_NBT + 1)) {
        case GX_VA_PNMTXIDX:
        case GX_VA_TEX0MTXIDX:
        case GX_VA_TEX1MTXIDX:
        case GX_VA_TEX2MTXIDX:
        case GX_VA_TEX3MTXIDX:
        case GX_VA_TEX4MTXIDX:
        case GX_VA_TEX5MTXIDX:
        case GX_VA_TEX6MTXIDX:
        case GX_VA_TEX7MTXIDX:
            size += 1;
            break;
        case GX_VA_POS:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                position = 2;
                size += 2;
            } else {
                position = 1;
                size += 1;
            }
            break;
        case GX_VA_NRM:
        case GX_VA_NBT:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                normal = 2;
                size += 2;
            } else {
                normal = 1;
                size += 1;
            }
            break;
        case GX_VA_TEX0:
        case GX_VA_TEX1:
        case GX_VA_TEX2:
        case GX_VA_TEX3:
        case GX_VA_TEX4:
        case GX_VA_TEX5:
        case GX_VA_TEX6:
        case GX_VA_TEX7:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                texture = 2;
                size += 2;
            } else {
                texture = 1;
                size += 1;
            }
            break;
        case GX_VA_CLR0:
        case GX_VA_CLR1:
            if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX16)) {
                color = 2;
                size += 2;
            } else if (GC_FALLS_THROUGH(desc->attr_type == GX_INDEX8)) {
                color = 1;
                size += 1;
            } else {
                switch (GC_PATH_SWITCH(desc->comp_type, color_format_path)) {
                case GX_RGB565:
                case GX_RGBA4:
                    color = 2;
                    size += 2;
                    break;
                case GX_RGB8:
                case GX_RGBA6:
                    color = 3;
                    size += 3;
                    break;
                case GX_RGBX8:
                case GX_RGBA8:
                    color = 4;
                    size += 4;
                    break;
                }
            }
            break;
        }
        desc++;
    }
    if (GC_FALLS_THROUGH(position_size != NULL))
        *position_size = position;
    if (GC_FALLS_THROUGH(normal_size != NULL))
        *normal_size = normal;
    if (GC_FALLS_THROUGH(texture_size != NULL))
        *texture_size = texture;
    if (GC_FALLS_THROUGH(color_size != NULL))
        *color_size = color;
    return size;
}

// Reads the current triangle and says if it is to be kept, which it counts either way. Kept: it has an area, and its
// normal points upward (its angle above the horizontal plane is more than 0; less than pi is always true).
s32 TriangleFilter_Accepts(PTR(TriangleFilter) self)
{
    // At the original's place: the calls below get the addresses of its second and third corners.
    GC_GUEST_LOCAL_AT(TriangleCorners, corners, 0x3C);
    GC_GUEST_LOCAL(Vec, first_edge);
    GC_GUEST_LOCAL(Vec, second_edge);
    GC_GUEST_LOCAL(Vec, cross);

    self->get_vertices(self, GC_ADDRESS_OF(corners.vertices[0]));
    PSVECSubtract(&corners.vertices[2], &corners.vertices[1], &first_edge);
    PSVECSubtract(&corners.vertices[0], &corners.vertices[1], &second_edge);
    PSVECCrossProduct(&first_edge, &second_edge, &cross);
    if (GC_FALLS_THROUGH(PSVECMag(&cross) > C_LIBRARY_EPSILON)) {
        GC_GUEST_LOCAL(CVec, normal);
        GC_CONSTRUCT(CVec, normal);

        Triangle_GetNormal(&corners.vertices[0], &corners.vertices[1], &corners.vertices[2], &normal);

        f32 square_x = GC_FMULS(normal.x, normal.x);
        f32 square_z = GC_FMULS(normal.z, normal.z);
        f32 width = square_root(GC_FADDS(square_x, square_z));
        f32 angle = GC_FRSP(atan2(width, square_root(GC_FMULS(normal.y, normal.y))));

        angle = GC_FALLS_THROUGH(normal.y >= 0.0f) ? GC_FSUBS(HALF_PI, angle) : GC_FSUBS(angle, HALF_PI);
        if (GC_TAKEN(angle <= 0.0f) || GC_FALLS_THROUGH(angle >= PI)) {
            self->rejected_count++;
            return 0;
        }
        self->accepted_count++;
        return 1;
    }
    self->rejected_count++;
    return 0;
}
