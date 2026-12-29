/* HSD quaternions (sysdolphin/baselib/quatlib.c): from three angles to a quaternion, and the interpolation between two
 * quaternions.
 *
 * One source for two compilers (option A, decisions.md 2026-12-13): the console's original compiler checks it gives
 * the original code (tools/mwcc_match.py, local only), and clang compiles it into the mixed executable through
 * quatlib_exports.cpp, which binds the calls below to guest code.
 *
 * Unit bounds, function names and order: games/chibi-robo/matching.toml. Names from TeamOrre/xd-decomp's symbols (CC0
 * 1.0) [hypothesis] (order and size of the functions). The code was written from the disassembly of both versions
 * (identical in US and PAL, the addresses aside). */

#ifdef __MWERKS__
/* The original unit saves and restores registers through _savegpr_NN/_restgpr_NN, never with stmw/lmw (as the other
 * HSD C units, see dobj.c). clang never sees it. */
#pragma use_lmw_stmw off
#endif
#include "decomp/gcsrc.h"
#include "quatlib.h"

#if GC_ORIGINAL_COMPILER
/* Functions of other units and libraries this unit calls. */
f64 sin(f64 x);
f64 cos(f64 x);
f64 acos(f64 x);
#endif

#define QUAT_EPSILON 1e-10f
#define QUAT_HALF_PI 1.5707963267948966

/* The quaternion of the rotation by `angles->x`, then y, then z radians about the axes of these names. Always
 * returns 1. */
s32 EulerToQuat(PTR(Vec3) angles, PTR(Quaternion) result)
{
    f32 cos_x = GC_FRSP(cos(GC_FMULS(0.5f, angles->x)));
    f32 cos_y = GC_FRSP(cos(GC_FMULS(0.5f, angles->y)));
    f32 cos_z = GC_FRSP(cos(GC_FMULS(0.5f, angles->z)));
    f32 sin_x = GC_FRSP(sin(GC_FMULS(0.5f, angles->x)));
    f32 sin_y = GC_FRSP(sin(GC_FMULS(0.5f, angles->y)));
    f32 sin_z = GC_FRSP(sin(GC_FMULS(0.5f, angles->z)));
    f32 cos_y_cos_z = GC_FMULS(cos_y, cos_z);
    f32 sin_y_sin_z = GC_FMULS(sin_y, sin_z);

    result->w = MTX_FMADDS(cos_x, cos_y_cos_z, GC_FMULS(sin_x, sin_y_sin_z));
    result->x = MTX_FMSUBS(sin_x, cos_y_cos_z, GC_FMULS(cos_x, sin_y_sin_z));
    result->y = MTX_FMADDS(cos_z, GC_FMULS(cos_x, sin_y), GC_FMULS(sin_z, GC_FMULS(sin_x, cos_y)));
    result->z = MTX_FMSUBS(sin_z, GC_FMULS(cos_x, cos_y), GC_FMULS(cos_z, GC_FMULS(sin_x, sin_y)));
    return 1;
}

/* `*result` = from_weight * `*from` + to_weight * `*to`, one component after the other. Only inlined in the
 * original. */
static inline void blend(PTR(Quaternion) from, PTR(Quaternion) to, f32 from_weight, f32 to_weight,
                         PTR(Quaternion) result)
{
    result->x = MTX_FMADDS(from_weight, from->x, GC_FMULS(to_weight, to->x));
    result->y = MTX_FMADDS(from_weight, from->y, GC_FMULS(to_weight, to->y));
    result->z = MTX_FMADDS(from_weight, from->z, GC_FMULS(to_weight, to->z));
    result->w = MTX_FMADDS(from_weight, from->w, GC_FMULS(to_weight, to->w));
}

/* The spherical interpolation from `*from` (t = 0) to `*to` (t = 1); linear when the two are nearly equal. Always
 * returns 1.
 *
 * Between nearly opposite quaternions, the original first writes one perpendicular to `*from` in `*result`, then
 * writes over it: each half of the interval turns from `*from` to `*to` over again (kept as it is). */
s32 QuatSlerp(PTR(Quaternion) from, PTR(Quaternion) to, f32 t, PTR(Quaternion) result)
{
    f32 cos_angle;
    f32 angle;
    f32 from_weight;
    f32 to_weight;
    f32 sin_angle;

    cos_angle = MTX_FMADDS(from->w, to->w,
                           MTX_FMADDS(from->z, to->z, MTX_FMADDS(from->x, to->x, GC_FMULS(from->y, to->y))));

    if (GC_FALLS_THROUGH(GC_FADDS(1.0f, cos_angle) > QUAT_EPSILON)) {
        if (GC_FALLS_THROUGH(GC_FSUBS(1.0f, cos_angle) > QUAT_EPSILON)) {
            angle = GC_FRSP(acos(cos_angle));
            sin_angle = GC_FRSP(sin(angle));
            from_weight = MTX_FDIVS(GC_FRSP(sin(GC_FMULS(GC_FSUBS(1.0f, t), angle))), sin_angle);
            to_weight = MTX_FDIVS(GC_FRSP(sin(GC_FMULS(t, angle))), sin_angle);
        } else {
            from_weight = GC_FRSP(MTX_FSUB(1.0, t));
            to_weight = t;
        }
        blend(from, to, from_weight, to_weight, result);
    } else {
        result->x = -from->y;
        result->y = from->x;
        result->z = -from->w;
        result->w = from->z;
        if (GC_FALLS_THROUGH(t < 0.5f)) {
            f32 from_part;
            f32 to_part;
            f32 half_way;

            half_way = GC_FMULS(2.0f, t);
            from_part = GC_FRSP(sin(GC_FRSP(GC_FMUL(QUAT_HALF_PI, GC_FSUBS(1.0f, half_way)))));
            to_part = GC_FRSP(sin(GC_FRSP(GC_FMUL(QUAT_HALF_PI, half_way))));
            blend(from, to, from_part, to_part, result);
        } else {
            f32 from_part;
            f32 to_part;
            f32 half_way;

            t = GC_FSUBS(t, 0.5f);
            half_way = GC_FMULS(2.0f, t);
            from_part = GC_FRSP(sin(GC_FRSP(GC_FMUL(QUAT_HALF_PI, GC_FSUBS(1.0f, half_way)))));
            to_part = GC_FRSP(sin(GC_FRSP(GC_FMUL(QUAT_HALF_PI, half_way))));
            blend(from, to, from_part, to_part, result);
        }
    }
    return 1;
}
