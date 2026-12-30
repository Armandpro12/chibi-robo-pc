/* HSD matrix helpers (sysdolphin/baselib/mtx.c): takes the rotation, the translation and the scale out of a matrix,
 * builds a matrix from angles or from a scale, a rotation and a translation, and owns the pools of vectors and
 * matrices.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * mtx_exports.cpp, which binds the data and the calls below to guest memory and guest code. The unit's own data
 * (strings) are program data, defined for the original compiler only; clang reads the game's, in its memory.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols (CC0
 * 1.0), but HSD_MtxGetTranslation, named by this project (doldecomp/melee's sysdolphin has an HSD_MtxGetTranslate, names
 * only, project rules); all of them are [hypothesis] (order and size of the functions) but HSD_VecAlloc and
 * HSD_MtxAlloc. The code was written from the disassembly of both versions (identical in US and PAL, the addresses
 * aside). Assertion lines are the original's, read in its code. */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "mtx.h"
#include "objalloc.h"

#if GC_ORIGINAL_COMPILER
/* Zero-initialised data of the unit: the pools of vectors and matrices. */
extern HSD_ObjAllocData vec_alloc_data;
extern HSD_ObjAllocData mtx_alloc_data;

/* Functions of other units and libraries this unit calls. */
f64 sin(f64 x);
f64 cos(f64 x);
void PSMTXConcat(Mtx34* a, Mtx34* b, Mtx34* result);
void PSMTXScale(Mtx34* m, f32 x, f32 y, f32 z);
void PSMTXQuat(Mtx34* m, Quaternion* rotation);
void PSVECSubtract(Vec3* a, Vec3* b, Vec3* result);
void PSVECScale(Vec3* source, Vec3* result, f32 scale);
void PSVECNormalize(Vec3* source, Vec3* unit);
f32 PSVECSquareMag(Vec3* v);
f32 PSVECMag(Vec3* v);
f32 PSVECDotProduct(Vec3* a, Vec3* b);
void PSVECCrossProduct(Vec3* a, Vec3* b, Vec3* result);
void* HSD_ObjAlloc(HSD_ObjAllocData* data);
void HSD_ObjFree(HSD_ObjAllocData* data, void* object);
void HSD_ObjAllocInit(HSD_ObjAllocData* data, u32 size, u32 alignment);
void __assert(char* file, s32 line, char* expression);
#endif

#define MTX_ASSERT_FAILED(line, expression) __assert(GC_TEXT(mtx_file_mtx_c, "mtx.c"), line, expression)

/* Squared length under which an axis counts as null, and the offset that keeps a division away from zero. */
#define MTX_NULL_SQUARE_LENGTH 1e-10f
#define MTX_FLT_EPSILON 1.1920929e-07f

/* The column `column` of a matrix: the image of an axis, or the translation. Only inlined in the original. */
static inline void get_column(PTR(Mtx34) m, s32 column, PTR(Vec3) result)
{
    result->x = m->rows[0][column];
    result->y = m->rows[1][column];
    result->z = m->rows[2][column];
}

/* sqrt of a float, computed in line as the C library's header does: three Newton steps from the CPU's estimate of
 * 1 / sqrt(x), in double precision, then x times the result rounded to single precision (through memory). x itself
 * when it is not above zero. */
static inline f32 SquareRoot(f32 x)
{
    volatile f32 root;
    f64 estimate;

    if (GC_FALLS_THROUGH(x > 0.0f)) {
        estimate = MTX_FRSQRTE(x);
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), MTX_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        root = GC_FRSP(GC_FMUL(x, estimate));
        return root;
    }
    return x;
}

/* The rotation part of `m`: its axes made unit and perpendicular, no translation. The axis `first_axis` ('x' or 'y',
 * else z; either case) keeps its direction; `second_axis` is the other one read from `m`, turned in the plane of the
 * two to be perpendicular to the first; the third axis is computed from them. */
void HSD_MtxGetRotationMtx(PTR(Mtx34) m, PTR(Mtx34) rotation, s8 first_axis, s8 second_axis)
{
    GC_GUEST_LOCAL(Vec3, x);
    GC_GUEST_LOCAL(Vec3, y);
    GC_GUEST_LOCAL(Vec3, z);

    switch (GC_PATH_SWITCH(first_axis, first_axis_path)) {
    case 'x':
    case 'X':
        get_column(m, 0, GC_ADDRESS_OF(x));
        PSVECNormalize(GC_ADDRESS_OF(x), GC_ADDRESS_OF(x));
        switch (GC_PATH_SWITCH(second_axis, second_axis_z_path)) {
        case 'z':
        case 'Z':
            get_column(m, 2, GC_ADDRESS_OF(z));
            PSVECNormalize(GC_ADDRESS_OF(z), GC_ADDRESS_OF(z));
            PSVECCrossProduct(GC_ADDRESS_OF(z), GC_ADDRESS_OF(x), GC_ADDRESS_OF(y));
            PSVECCrossProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(y), GC_ADDRESS_OF(z));
            break;
        default:
            get_column(m, 1, GC_ADDRESS_OF(y));
            PSVECNormalize(GC_ADDRESS_OF(y), GC_ADDRESS_OF(y));
            PSVECCrossProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(y), GC_ADDRESS_OF(z));
            PSVECCrossProduct(GC_ADDRESS_OF(z), GC_ADDRESS_OF(x), GC_ADDRESS_OF(y));
            break;
        }
        break;
    case 'y':
    case 'Y':
        get_column(m, 1, GC_ADDRESS_OF(y));
        PSVECNormalize(GC_ADDRESS_OF(y), GC_ADDRESS_OF(y));
        switch (GC_PATH_SWITCH(second_axis, second_axis_x_path)) {
        case 'x':
        case 'X':
            get_column(m, 0, GC_ADDRESS_OF(x));
            PSVECNormalize(GC_ADDRESS_OF(x), GC_ADDRESS_OF(x));
            PSVECCrossProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(y), GC_ADDRESS_OF(z));
            PSVECCrossProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z), GC_ADDRESS_OF(x));
            break;
        default:
            get_column(m, 2, GC_ADDRESS_OF(z));
            PSVECNormalize(GC_ADDRESS_OF(z), GC_ADDRESS_OF(z));
            PSVECCrossProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z), GC_ADDRESS_OF(x));
            PSVECCrossProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(y), GC_ADDRESS_OF(z));
            break;
        }
        break;
    default:
        get_column(m, 2, GC_ADDRESS_OF(z));
        PSVECNormalize(GC_ADDRESS_OF(z), GC_ADDRESS_OF(z));
        switch (GC_PATH_SWITCH(second_axis, second_axis_y_path)) {
        case 'y':
        case 'Y':
            get_column(m, 1, GC_ADDRESS_OF(y));
            PSVECNormalize(GC_ADDRESS_OF(y), GC_ADDRESS_OF(y));
            PSVECCrossProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z), GC_ADDRESS_OF(x));
            PSVECCrossProduct(GC_ADDRESS_OF(z), GC_ADDRESS_OF(x), GC_ADDRESS_OF(y));
            break;
        default:
            get_column(m, 0, GC_ADDRESS_OF(x));
            PSVECNormalize(GC_ADDRESS_OF(x), GC_ADDRESS_OF(x));
            PSVECCrossProduct(GC_ADDRESS_OF(z), GC_ADDRESS_OF(x), GC_ADDRESS_OF(y));
            PSVECCrossProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z), GC_ADDRESS_OF(x));
            break;
        }
        break;
    }

    rotation->rows[0][0] = x.x;
    rotation->rows[1][0] = x.y;
    rotation->rows[2][0] = x.z;
    rotation->rows[0][1] = y.x;
    rotation->rows[1][1] = y.y;
    rotation->rows[2][1] = y.z;
    rotation->rows[0][2] = z.x;
    rotation->rows[1][2] = z.y;
    rotation->rows[2][2] = z.z;
    rotation->rows[0][3] = 0.0f;
    rotation->rows[1][3] = 0.0f;
    rotation->rows[2][3] = 0.0f;
}

/* The translation of a matrix: its last column, each float read then written in turn. */
void HSD_MtxGetTranslation(PTR(Mtx34) m, PTR(Vec3) translation)
{
    get_column(m, 3, translation);
}

/* The scale a matrix applies on each axis: the lengths of its columns once each is made perpendicular to the previous
 * ones, all three negative if the matrix mirrors space. A null axis has a null scale. */
void HSD_MtxGetScale(PTR(Mtx34) m, PTR(Vec3) scale)
{
    GC_GUEST_LOCAL(Vec3, x);
    GC_GUEST_LOCAL(Vec3, y);
    GC_GUEST_LOCAL(Vec3, z);
    GC_GUEST_LOCAL(Vec3, work); /* the part of an axis along a previous one, then the cross product of y and z */
    f32 square_length;
    f32 inverse_length;

    get_column(m, 0, GC_ADDRESS_OF(x));
    square_length = PSVECSquareMag(GC_ADDRESS_OF(x));
    if (GC_FALLS_THROUGH(square_length > MTX_NULL_SQUARE_LENGTH)) {
        inverse_length = SquareRoot(MTX_FDIVS(1.0f, square_length));
        scale->x = MTX_FDIVS(1.0f, inverse_length);
        PSVECScale(GC_ADDRESS_OF(x), GC_ADDRESS_OF(x), inverse_length);

        get_column(m, 1, GC_ADDRESS_OF(y));
        PSVECScale(GC_ADDRESS_OF(x), GC_ADDRESS_OF(work), PSVECDotProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(y)));
        PSVECSubtract(GC_ADDRESS_OF(y), GC_ADDRESS_OF(work), GC_ADDRESS_OF(y));
        square_length = PSVECSquareMag(GC_ADDRESS_OF(y));
        if (GC_FALLS_THROUGH(square_length > MTX_NULL_SQUARE_LENGTH)) {
            inverse_length = SquareRoot(MTX_FDIVS(1.0f, square_length));
            scale->y = MTX_FDIVS(1.0f, inverse_length);
            PSVECScale(GC_ADDRESS_OF(y), GC_ADDRESS_OF(y), inverse_length);

            get_column(m, 2, GC_ADDRESS_OF(z));
            PSVECScale(GC_ADDRESS_OF(y), GC_ADDRESS_OF(work), PSVECDotProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z)));
            PSVECSubtract(GC_ADDRESS_OF(z), GC_ADDRESS_OF(work), GC_ADDRESS_OF(z));
            PSVECScale(GC_ADDRESS_OF(x), GC_ADDRESS_OF(work), PSVECDotProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(z)));
            PSVECSubtract(GC_ADDRESS_OF(z), GC_ADDRESS_OF(work), GC_ADDRESS_OF(z));
            square_length = PSVECSquareMag(GC_ADDRESS_OF(z));
            if (GC_FALLS_THROUGH(square_length > MTX_NULL_SQUARE_LENGTH)) {
                scale->z = SquareRoot(square_length);
                PSVECCrossProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z), GC_ADDRESS_OF(work));
                if (GC_FALLS_THROUGH(PSVECDotProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(work)) < 0.0)) {
                    MTX_MULTIPLY_BY(scale->x, -1.0);
                    MTX_MULTIPLY_BY(scale->y, -1.0);
                    MTX_MULTIPLY_BY(scale->z, -1.0);
                }
            } else {
                scale->z = 0.0f;
            }
        } else {
            scale->y = 0.0f;
            get_column(m, 2, GC_ADDRESS_OF(z));
            PSVECScale(GC_ADDRESS_OF(x), GC_ADDRESS_OF(work), PSVECDotProduct(GC_ADDRESS_OF(x), GC_ADDRESS_OF(z)));
            PSVECSubtract(GC_ADDRESS_OF(z), GC_ADDRESS_OF(work), GC_ADDRESS_OF(z));
            square_length = PSVECSquareMag(GC_ADDRESS_OF(z));
            if (GC_FALLS_THROUGH(square_length > MTX_NULL_SQUARE_LENGTH)) {
                scale->z = SquareRoot(square_length);
            } else {
                scale->z = 0.0f;
            }
        }
    } else {
        scale->x = 0.0f;
        get_column(m, 1, GC_ADDRESS_OF(y));
        square_length = PSVECSquareMag(GC_ADDRESS_OF(y));
        if (GC_FALLS_THROUGH(square_length > MTX_NULL_SQUARE_LENGTH)) {
            inverse_length = SquareRoot(MTX_FDIVS(1.0f, square_length));
            scale->y = MTX_FDIVS(1.0f, inverse_length);
            PSVECScale(GC_ADDRESS_OF(y), GC_ADDRESS_OF(y), inverse_length);

            get_column(m, 2, GC_ADDRESS_OF(z));
            PSVECScale(GC_ADDRESS_OF(y), GC_ADDRESS_OF(work), PSVECDotProduct(GC_ADDRESS_OF(y), GC_ADDRESS_OF(z)));
            PSVECSubtract(GC_ADDRESS_OF(z), GC_ADDRESS_OF(work), GC_ADDRESS_OF(z));
            scale->z = PSVECMag(GC_ADDRESS_OF(z));
        } else {
            scale->y = 0.0f;
            get_column(m, 2, GC_ADDRESS_OF(z));
            scale->z = PSVECMag(GC_ADDRESS_OF(z));
        }
    }
}

/* The matrix of the rotation by `rotation->x`, then y, then z radians about the axes of these names. */
void HSD_MkRotationMtx(PTR(Mtx34) m, PTR(Vec3) rotation)
{
    f32 sin_x = GC_FRSP(sin(rotation->x));
    f32 cos_x = GC_FRSP(cos(rotation->x));
    f32 sin_y = GC_FRSP(sin(rotation->y));
    f32 cos_y = GC_FRSP(cos(rotation->y));
    f32 sin_z = GC_FRSP(sin(rotation->z));
    f32 cos_z = GC_FRSP(cos(rotation->z));
    f32 sin_x_sin_y;
    f32 cos_x_sin_y;

    m->rows[0][0] = GC_FMULS(cos_y, cos_z);
    m->rows[1][0] = GC_FMULS(cos_y, sin_z);
    m->rows[2][0] = -sin_y;
    sin_x_sin_y = GC_FMULS(sin_x, sin_y);
    m->rows[0][1] = MTX_FMSUBS(cos_z, sin_x_sin_y, GC_FMULS(cos_x, sin_z));
    m->rows[1][1] = MTX_FMADDS(sin_z, sin_x_sin_y, GC_FMULS(cos_x, cos_z));
    m->rows[2][1] = GC_FMULS(sin_x, cos_y);
    cos_x_sin_y = GC_FMULS(cos_x, sin_y);
    m->rows[0][2] = MTX_FMADDS(cos_z, cos_x_sin_y, GC_FMULS(sin_x, sin_z));
    m->rows[1][2] = MTX_FMSUBS(sin_z, cos_x_sin_y, GC_FMULS(sin_x, cos_z));
    m->rows[2][2] = GC_FMULS(cos_x, cos_y);
    m->rows[0][3] = 0.0f;
    m->rows[1][3] = 0.0f;
    m->rows[2][3] = 0.0f;
}

/* 1 / value, with the value moved away from zero by a tiny offset. Only inlined in the original. */
static inline f32 safe_inverse(f32 value)
{
    if (GC_FALLS_THROUGH(value >= 0.0f))
        return MTX_FDIVS(1.0f, GC_FADDS(MTX_FLT_EPSILON, value));
    return MTX_FDIVS(1.0f, GC_FSUBS(value, MTX_FLT_EPSILON));
}

/* Sine and cosine (radians) rounded to single precision. */
static inline f32 sin_f32(f32 angle)
{
    return GC_FRSP(sin(angle));
}

static inline f32 cos_f32(f32 angle)
{
    return GC_FRSP(cos(angle));
}

/* The matrix that scales, rotates (radians, x then y then z), then translates. With `parent_scale` (may be null), the
 * rotation is corrected so that the parent's scale, applied after this matrix, does not shear it: element (row,
 * column) is multiplied by parent_scale[column] / parent_scale[row]. */
void HSD_MtxSRT(PTR(Mtx34) m, PTR(Vec3) scale, PTR(Vec3) rotation, PTR(Vec3) translation, PTR(Vec3) parent_scale)
{
    f32 sin_x = sin_f32(rotation->x);
    f32 cos_x = cos_f32(rotation->x);
    f32 sin_y = sin_f32(rotation->y);
    f32 cos_y = cos_f32(rotation->y);
    f32 sin_z = sin_f32(rotation->z);
    f32 cos_z = cos_f32(rotation->z);
    f32 sin_x_sin_y;
    f32 cos_x_sin_y;
    /* the factor of each element: the scale of its column, then the parent's correction */
    f32 scale_00, scale_01, scale_02;
    f32 scale_10, scale_11, scale_12;
    f32 scale_20, scale_21, scale_22;

    scale_00 = scale_10 = scale_20 = scale->x;
    scale_01 = scale_11 = scale_21 = scale->y;
    scale_02 = scale_12 = scale_22 = scale->z;
    if (GC_FALLS_THROUGH(parent_scale != NULL)) {
        f32 inverse_x = safe_inverse(parent_scale->x);
        f32 inverse_y = safe_inverse(parent_scale->y);
        f32 inverse_z = safe_inverse(parent_scale->z);

        scale_01 = GC_FMULS(scale_01, GC_FMULS(parent_scale->y, inverse_x));
        scale_02 = GC_FMULS(scale_02, GC_FMULS(parent_scale->z, inverse_x));
        scale_10 = GC_FMULS(scale_10, GC_FMULS(parent_scale->x, inverse_y));
        scale_12 = GC_FMULS(scale_12, GC_FMULS(parent_scale->z, inverse_y));
        scale_20 = GC_FMULS(scale_20, GC_FMULS(parent_scale->x, inverse_z));
        scale_21 = GC_FMULS(scale_21, GC_FMULS(parent_scale->y, inverse_z));
    }

    m->rows[0][0] = GC_FMULS(cos_z, GC_FMULS(scale_00, cos_y));
    m->rows[1][0] = GC_FMULS(sin_z, GC_FMULS(scale_10, cos_y));
    m->rows[2][0] = GC_FMULS(-scale_20, sin_y);
    sin_x_sin_y = GC_FMULS(sin_x, sin_y);
    m->rows[0][1] = GC_FMULS(scale_01, MTX_FMSUBS(cos_z, sin_x_sin_y, GC_FMULS(cos_x, sin_z)));
    m->rows[1][1] = GC_FMULS(scale_11, MTX_FMADDS(sin_z, sin_x_sin_y, GC_FMULS(cos_x, cos_z)));
    m->rows[2][1] = GC_FMULS(cos_y, GC_FMULS(scale_21, sin_x));
    cos_x_sin_y = GC_FMULS(cos_x, sin_y);
    m->rows[0][2] = GC_FMULS(scale_02, MTX_FMADDS(cos_z, cos_x_sin_y, GC_FMULS(sin_x, sin_z)));
    m->rows[1][2] = GC_FMULS(scale_12, MTX_FMSUBS(sin_z, cos_x_sin_y, GC_FMULS(sin_x, cos_z)));
    m->rows[2][2] = GC_FMULS(cos_y, GC_FMULS(scale_22, cos_x));
    m->rows[0][3] = translation->x;
    m->rows[1][3] = translation->y;
    m->rows[2][3] = translation->z;
}

/* HSD_MtxSRT with the rotation given by a quaternion. The original multiplies element (0, 2) by the parent's y scale,
 * where HSD_MtxSRT uses its z scale: kept as it is. */
void HSD_MtxSRTQuat(PTR(Mtx34) m, PTR(Vec3) scale, PTR(Quaternion) rotation, PTR(Vec3) translation,
                    PTR(Vec3) parent_scale)
{
    GC_GUEST_LOCAL(Mtx34, turn);

    PSMTXScale(m, scale->x, scale->y, scale->z);
    PSMTXQuat(GC_ADDRESS_OF(turn), rotation);
    if (GC_FALLS_THROUGH(parent_scale != NULL)) {
        f32 inverse_x = safe_inverse(parent_scale->x);
        f32 inverse_y = safe_inverse(parent_scale->y);
        f32 inverse_z = safe_inverse(parent_scale->z);

        turn.rows[0][1] = GC_FMULS(turn.rows[0][1], GC_FMULS(parent_scale->y, inverse_x));
        turn.rows[0][2] = GC_FMULS(turn.rows[0][2], GC_FMULS(parent_scale->y, inverse_x));
        turn.rows[1][0] = GC_FMULS(turn.rows[1][0], GC_FMULS(parent_scale->x, inverse_y));
        turn.rows[1][2] = GC_FMULS(turn.rows[1][2], GC_FMULS(parent_scale->z, inverse_y));
        turn.rows[2][0] = GC_FMULS(turn.rows[2][0], GC_FMULS(parent_scale->x, inverse_z));
        turn.rows[2][1] = GC_FMULS(turn.rows[2][1], GC_FMULS(parent_scale->y, inverse_z));
    }
    PSMTXConcat(GC_ADDRESS_OF(turn), m, m);
    m->rows[0][3] = translation->x;
    m->rows[1][3] = translation->y;
    m->rows[2][3] = translation->z;
}

/* A vector from the pool of vectors, contents undefined. */
PTR(Vec3) HSD_VecAlloc(void)
{
    PTR(Vec3) vec = GC_PTR_CAST(Vec3, HSD_ObjAlloc(GC_ADDRESS_OF(vec_alloc_data)));

    if (GC_FALLS_THROUGH(vec == NULL))
        MTX_ASSERT_FAILED(908, GC_TEXT(mtx_vec, "vec"));
    return vec;
}

/* Gives a vector back to its pool (nothing if it is null). */
void HSD_VecFree(PTR(Vec3) vec)
{
    if (GC_TAKEN(vec == NULL))
        return;
    HSD_ObjFree(GC_ADDRESS_OF(vec_alloc_data), vec);
}

/* A matrix from the pool of matrices, contents undefined. */
PTR(Mtx34) HSD_MtxAlloc(void)
{
    PTR(Mtx34) mtx = GC_PTR_CAST(Mtx34, HSD_ObjAlloc(GC_ADDRESS_OF(mtx_alloc_data)));

    if (GC_FALLS_THROUGH(mtx == NULL))
        MTX_ASSERT_FAILED(939, GC_TEXT(mtx_mtx, "mtx"));
    return mtx;
}

/* Gives a matrix back to its pool (nothing if it is null). */
void HSD_MtxFree(PTR(Mtx34) mtx)
{
    if (GC_TAKEN(mtx == NULL))
        return;
    HSD_ObjFree(GC_ADDRESS_OF(mtx_alloc_data), mtx);
}

/* Sets up the pool of vectors. */
void HSD_VecInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(vec_alloc_data), sizeof(Vec3), 4);
}

/* Sets up the pool of matrices. */
void HSD_MtxInitAllocData(void)
{
    HSD_ObjAllocInit(GC_ADDRESS_OF(mtx_alloc_data), sizeof(Mtx34), 4);
}
