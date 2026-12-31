// Clang only, for the companions (_exports.cpp) of the units that need it, included inside their namespace: one float
// operation of the console the shared headers have no name for.
#ifndef GAME_FLOAT_GUEST_H
#define GAME_FLOAT_GUEST_H

// The single result of b - a * c with one rounding (fnmsubs), as the console computes it: the opposite of a * c - b,
// and a result that is not a number keeps its sign.
[[maybe_unused]] static f32 single_fnmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    const f32 difference = ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
    return ::std::isnan(difference) ? difference : static_cast<f32>(::gc::fp::fneg(difference));
}

#endif // GAME_FLOAT_GUEST_H
