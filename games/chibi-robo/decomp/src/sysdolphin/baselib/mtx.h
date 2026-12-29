/* HSD matrix helpers (sysdolphin, mtx.c): types of the unit, shared by mtx.c, quatlib.c and their clang companions.
 *
 * Mtx34 is the name dobj.h gives the same record (the SDK's Mtx, passed by address); Quaternion is the SDK's name. The
 * layouts were read in this game's code (both versions): offsets checked by static asserts in mtx_exports.cpp and
 * quatlib_exports.cpp. */
#ifndef HSD_MTX_H
#define HSD_MTX_H

#include "decomp/gcsrc.h"
#include "lobj.h" /* Vec3 */

/* A 3x4 matrix of the matrix library, row after row; the last column is the translation. */
typedef struct Mtx34 {
    BE(f32) rows[3][4];
} Mtx34;

/* A rotation as a quaternion: its vector part, then its scalar part. */
typedef struct Quaternion {
    BE(f32) x;
    BE(f32) y;
    BE(f32) z;
    BE(f32) w;
} Quaternion;

/* Floating-point instructions gcsrc.h has no name for, operands in the instruction's order (frA, frC, frB): the single
 * quotient (fdivs), the fused a * c + b and a * c - b (fmadds, fmsubs: one rounding), the double difference (fsub), the
 * fused double b - a * c (fnmsub) and the CPU's estimate of 1 / sqrt(x) (frsqrte). MTX_MULTIPLY_BY multiplies a float
 * in memory by a double, in double precision, then rounds it (fmul, frsp). */
#if GC_ORIGINAL_COMPILER
#define MTX_FDIVS(a, b) ((a) / (b))
#define MTX_FMADDS(a, c, b) ((a) * (c) + (b))
#define MTX_FMSUBS(a, c, b) ((a) * (c) - (b))
#define MTX_FSUB(a, b) ((f64)(a) - (f64)(b))
#define MTX_FNMSUB(a, c, b) ((b) - (a) * (c))
#define MTX_FRSQRTE(x) __frsqrte(x)
#define MTX_MULTIPLY_BY(number, factor) ((number) *= (factor))
#else
/* a * c - b is a * c + (-b) with the same single rounding; a NaN `b` is given as it is, since the instruction returns
 * it with its own sign. The same goes for the double difference. */
inline f32 mtx_fmsubs(::gc::fp::mode mode, f64 a, f64 c, f64 b) {
    return ::gc::fp::fmadds(mode, a, c, ::std::isnan(b) ? b : ::gc::fp::fneg(b));
}
inline f64 mtx_fsub(::gc::fp::mode mode, f64 a, f64 b) {
    return ::gc::fp::fadd(mode, a, ::std::isnan(b) ? b : ::gc::fp::fneg(b));
}
#define MTX_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define MTX_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define MTX_FMSUBS(a, c, b) mtx_fmsubs(GC_FP_MODE, (a), (c), (b))
#define MTX_FSUB(a, b) mtx_fsub(GC_FP_MODE, (a), (b))
#define MTX_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define MTX_FRSQRTE(x) ::gc::fp::frsqrte(x)
#define MTX_MULTIPLY_BY(number, factor) ((number) = GC_FRSP(GC_FMUL((number), (factor))))
#endif

#endif /* HSD_MTX_H */
