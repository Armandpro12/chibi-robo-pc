// Screen wipes (game/cscrnwipe.cpp): their colour and size go to their targets frame after frame. The unit also holds
// the difference and the quotient of vectors, and the shaking of the screen.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cscrnwipe_exports.cpp, which binds the functions
// it calls to guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI), ScreenShake is [hypothesis]; Class_Method names say what the function was seen to
// do [hypothesis]. SDK and C library names are the libraries'. Written from the disassembly of both versions (identical
// code in US and PAL).
#include "decomp/gcsrc.h"
#include "cscrnwipe.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CScrnRoboeyes_Update(CScrnRoboeyes* wipe, u32 frames);
void CScrnRoboeyes_Clear(CScrnRoboeyes* wipe);
void CScrnWipe_Update(CScrnWipe* wipe, u32 frames);
void CScrnWipe_Clear(CScrnWipe* wipe);
void CScrnColor_Update(CScrnColor* color, u32 frames);
void ScreenShake_Update(ScreenShake* shake, u32 frames);
CVec CVec_Divide(const CVec* vec, f32 divisor);
CVec CVec_Subtract(const CVec* vec, const Vec* other);
void ScreenShake_Clear(ScreenShake* shake);

// Functions of the C library and of the SDK this unit calls.
f64 fmod(f64 value, f64 divisor);
void PSVECSubtract(const Vec* vec, const Vec* other, Vec* result);
}
#endif

// Operations gcsrc.h has no name for: a * c + b with one rounding (fmadds), the single quotient (fdivs).
#if GC_ORIGINAL_COMPILER
#define SCREEN_FMADDS(a, c, b) ((a) * (c) + (b))
#define SCREEN_FDIVS(a, b) ((a) / (b))
#else
#define SCREEN_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define SCREEN_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

// Declares the local CVec `name`, a copy of `*vec` made by the copy constructor the original compiler adds: the three
// components as words, then the vtable pointer. Its address may be given to other code.
#if GC_ORIGINAL_COMPILER
#define LOCAL_VEC_COPY(name, vec) CVec name(*(vec))
#else
#define LOCAL_VEC_COPY(name, vec)                                                                                      \
    GC_GUEST_LOCAL(CVec, name);                                                                                        \
    static_cast<Vec&>(name) = *(vec);                                                                                  \
    GC_CONSTRUCT(CVec, name)
#endif

// --- values that go to a target -------------------------------------------------------------------------------------

// Moves `value` by `speed` for each frame, and stops it (no speed left) once it reaches its target or goes past it.
static inline void StepToTarget(BE(f32)& value, BE(f32)& target, BE(f32)& speed, u32 frames)
{
    if (GC_FALLS_THROUGH(value != target)) {
        value = SCREEN_FMADDS(speed, (f32)frames, value);
        if (GC_FALLS_THROUGH(speed > 0.0f) && GC_FALLS_THROUGH(value >= target)) {
            value = target;
            speed = 0.0f;
        }
        if (GC_FALLS_THROUGH(speed < 0.0f) && GC_FALLS_THROUGH(value <= target)) {
            value = target;
            speed = 0.0f;
        }
    }
}

// The four components of a screen colour (its three values are the current one, the target and the speed).
static inline void StepColor(PTR(CScrnColor) color, u32 frames)
{
    StepToTarget(color->value_a.red, color->value_b.red, color->value_c.red, frames);
    StepToTarget(color->value_a.green, color->value_b.green, color->value_c.green, frames);
    StepToTarget(color->value_a.blue, color->value_b.blue, color->value_c.blue, frames);
    StepToTarget(color->value_a.alpha, color->value_b.alpha, color->value_c.alpha, frames);
}

// --- wipes ----------------------------------------------------------------------------------------------------------

// Moves the wipe, then turns its two angles by 1.5 and 6 degrees for each frame.
void CScrnRoboeyes_Update(PTR(CScrnRoboeyes) wipe, u32 frames)
{
    GC_CALL(CScrnWipe_Update)(wipe, frames);
    if (GC_FALLS_THROUGH(wipe->active)) {
        wipe->slow_angle = SCREEN_FMADDS(0.02617993950843811f, (f32)frames, wipe->slow_angle);
        wipe->fast_angle = SCREEN_FMADDS(0.10471975803375244f, (f32)frames, wipe->fast_angle);
    }
}

static inline void ClearWipe(PTR(CScrnWipe) wipe)
{
    wipe->active = 0;
    wipe->center.x = wipe->center.y = 0.0f;
    wipe->size.x = wipe->size.y = 0.0f;
    wipe->target_size.x = wipe->target_size.y = 0.0f;
    wipe->size_speed.x = wipe->size_speed.y = 0.0f;
    wipe->value_a.Clear();
    wipe->value_b.Clear();
    wipe->value_c.Clear();
    wipe->angle = wipe->angle_speed = 0.0f;
}

void CScrnRoboeyes_Clear(PTR(CScrnRoboeyes) wipe)
{
    ClearWipe(wipe);
    wipe->slow_angle = 0.0f;
    wipe->fast_angle = 0.0f;
}

static inline bool SizeIsStill(PTR(CScrnWipe) wipe)
{
    return GC_FALLS_THROUGH(0.0f == wipe->size_speed.x) && GC_FALLS_THROUGH(0.0f == wipe->size_speed.y);
}

// Turns the shape (its angle stays under a full turn), then moves its size and its colour to their targets.
void CScrnWipe_Update(PTR(CScrnWipe) wipe, u32 frames)
{
    if (GC_FALLS_THROUGH(wipe->active)) {
        if (GC_FALLS_THROUGH(0.0f != wipe->angle_speed))
            wipe->angle =
                GC_FRSP(fmod(SCREEN_FMADDS(wipe->angle_speed, (f32)frames, wipe->angle), 6.2831854820251465));
        StepToTarget(wipe->size.x, wipe->target_size.x, wipe->size_speed.x, frames);
        StepToTarget(wipe->size.y, wipe->target_size.y, wipe->size_speed.y, frames);
        StepColor(wipe, frames);
        if (GC_FALLS_THROUGH(wipe->stops_at_target_size) && GC_FALLS_THROUGH(SizeIsStill(wipe)))
            wipe->active = 0;
    }
}

void CScrnWipe_Clear(PTR(CScrnWipe) wipe)
{
    ClearWipe(wipe);
}

void CScrnColor_Update(PTR(CScrnColor) color, u32 frames)
{
    StepColor(color, frames);
}

// --- shaking of the screen ------------------------------------------------------------------------------------------

// Moves the amplitude to its target and turns the shaking the other way.
void ScreenShake_Update(PTR(ScreenShake) shake, u32 frames)
{
    StepToTarget(shake->amplitude.x, shake->target_amplitude.x, shake->amplitude_speed.x, frames);
    StepToTarget(shake->amplitude.y, shake->target_amplitude.y, shake->amplitude_speed.y, frames);
    StepToTarget(shake->amplitude.z, shake->target_amplitude.z, shake->amplitude_speed.z, frames);
    shake->sign = -shake->sign;
}

// --- vectors --------------------------------------------------------------------------------------------------------

// vec / divisor.
CVec CVec_Divide(PTR(const CVec) vec, f32 divisor)
{
    LOCAL_VEC_COPY(result, vec);
    result.x = SCREEN_FDIVS(result.x, divisor);
    result.y = SCREEN_FDIVS(result.y, divisor);
    result.z = SCREEN_FDIVS(result.z, divisor);
    return result;
}

// vec - other. The original takes the second vector by value: the caller gives the address of a copy.
CVec CVec_Subtract(PTR(const CVec) vec, PTR(const Vec) other)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECSubtract(GC_ADDRESS_OF(result), other, GC_ADDRESS_OF(result));
    return result;
}

// Nothing shakes; the first way is the positive one.
void ScreenShake_Clear(PTR(ScreenShake) shake)
{
    shake->amplitude.Set(0.0f, 0.0f, 0.0f);
    shake->target_amplitude.Set(0.0f, 0.0f, 0.0f);
    shake->amplitude_speed.Set(0.0f, 0.0f, 0.0f);
    shake->sign = 1;
}
