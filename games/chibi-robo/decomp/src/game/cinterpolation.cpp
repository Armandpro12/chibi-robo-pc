// Interpolations (game/cinterpolation.cpp): the methods of the one that speeds up, then slows down.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cinterpolation_exports.cpp.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names:
// CInterpolationEaseInOut from the game's type descriptors (RTTI); the methods' names are those of
// CInterpolationEaseOutDivide's in game.cpp, at the same places in the vtable [hypothesis]. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cinterpolation.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
f32 CInterpolationEaseInOut_GetValue(EaseInOutState* interpolation);
s32 CInterpolationEaseInOut_Update(EaseInOutState* interpolation, f32 elapsed_time);
u8 CInterpolationEaseInOut_UpdateTimes(EaseInOutState* interpolation, u32 count, f32 elapsed_time);
s32 CInterpolationEaseInOut_Start(EaseInOutState* interpolation, f32 value, f32 target, f32 duration);
}
#endif

// Operations gcsrc.h has no name for, each with one rounding: a * c + b (fmadds), b - a * c (fnmsubs), the single
// quotient (fdivs). The original compiler makes a product of a quotient by a power of two (OVER_2, OVER_4).
#if GC_ORIGINAL_COMPILER
#define INTERPOLATION_FMADDS(a, c, b) ((a) * (c) + (b))
#define INTERPOLATION_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define INTERPOLATION_FDIVS(a, b) ((a) / (b))
#define INTERPOLATION_OVER_2(a) ((a) / 2.0f)
#define INTERPOLATION_OVER_4(a) ((a) / 4.0f)
#else
#define INTERPOLATION_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define INTERPOLATION_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define INTERPOLATION_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define INTERPOLATION_OVER_2(a) GC_FMULS((a), 0.5f)
#define INTERPOLATION_OVER_4(a) GC_FMULS((a), 0.25f)
#endif

f32 CInterpolationEaseInOut_GetValue(PTR(EaseInOutState) interpolation)
{
    return interpolation->value;
}

// Moves the value by `elapsed_time`. Returns 1 once the time is over (the value is then its target), else 0.
s32 CInterpolationEaseInOut_Update(PTR(EaseInOutState) interpolation, f32 elapsed_time)
{
    interpolation->remaining_time = GC_FSUBS(interpolation->remaining_time, elapsed_time);
    if (GC_FALLS_THROUGH(interpolation->remaining_time < INTERPOLATION_OVER_2(interpolation->duration)))
        interpolation->speed =
            INTERPOLATION_FNMSUBS(interpolation->acceleration, elapsed_time, interpolation->speed);
    else
        interpolation->speed = INTERPOLATION_FMADDS(interpolation->acceleration, elapsed_time, interpolation->speed);
    if (GC_FALLS_THROUGH(interpolation->remaining_time <= 0.0f))
        interpolation->value = interpolation->target;
    else
        interpolation->value = INTERPOLATION_FMADDS(interpolation->speed, elapsed_time, interpolation->value);
    return interpolation->remaining_time <= 0.0f;
}

// Moves the value `count` times by `elapsed_time`, or until the time is over. Returns 1 if it is over, else 0.
u8 CInterpolationEaseInOut_UpdateTimes(PTR(EaseInOutState) interpolation, u32 count, f32 elapsed_time)
{
    u8 is_over = 0;
    u32 i;

    for (i = 0; GC_TAKEN(i < count); i++) {
        is_over = GC_VIRTUAL_CALL(interpolation, Update)(elapsed_time);
        if (GC_TAKEN(is_over == 1))
            break;
    }
    return is_over;
}

// Starts from `value`, without speed, toward `target`. Returns 0, with nothing changed, if `duration` is not positive,
// else 1.
s32 CInterpolationEaseInOut_Start(PTR(EaseInOutState) interpolation, f32 value, f32 target, f32 duration)
{
    if (GC_FALLS_THROUGH(duration <= 0.0f))
        return 0;
    interpolation->value = value;
    interpolation->target = target;
    interpolation->speed = 0.0f;
    interpolation->acceleration =
        INTERPOLATION_FDIVS(GC_FSUBS(target, value), INTERPOLATION_OVER_4(GC_FMULS(duration, duration)));
    interpolation->remaining_time = interpolation->duration = duration;
    return 1;
}
