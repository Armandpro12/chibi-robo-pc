// Clang companion of cscrnwipe.cpp (the wipes over the whole screen): binds the functions the unit calls to guest code,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cscrnwipe {

#include "xobj_guest.h"

#include "cscrnwipe.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// Guest layout: the fields the unit reaches.
static_assert(offsetof(CScrnColor, value_b) == 0x10 && offsetof(CScrnColor, value_c) == 0x20 &&
                  offsetof(CScrnWipe, active) == 0x34 && offsetof(CScrnWipe, stops_at_target_size) == 0x38 &&
                  offsetof(CScrnWipe, center) == 0x3C && offsetof(CScrnWipe, size) == 0x44 &&
                  offsetof(CScrnWipe, target_size) == 0x4C && offsetof(CScrnWipe, size_speed) == 0x54 &&
                  offsetof(CScrnWipe, angle) == 0x5C && offsetof(CScrnWipe, angle_speed) == 0x60 &&
                  offsetof(CScrnRoboeyes, slow_angle) == 0x64 && offsetof(CScrnRoboeyes, fast_angle) == 0x68,
              "guest layout of the wipes");
static_assert(offsetof(ScreenShake, target_amplitude) == 0x10 && offsetof(ScreenShake, amplitude_speed) == 0x20 &&
                  offsetof(ScreenShake, sign) == 0x30,
              "guest layout of ScreenShake");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CSCRNWIPE_GUEST(result, name, id)                                                                              \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CSCRNWIPE_GUEST(void, PSVECSubtract, global_id::ps_vec_subtract)
#undef CSCRNWIPE_GUEST
constexpr gc::guest_function<global_id::msl_fmod> fmod_function{};
static f64 fmod(f64 value, f64 divisor) {
    return gcsrc::call_guest<f64>(fmod_function.address(), value, divisor);
}

void CScrnWipe_Update(PTR(CScrnWipe) wipe, u32 frames); // called before its definition

#include "cscrnwipe.cpp"

} // namespace game_cscrnwipe

GC_DECOMP_EXPORT(c_scrn_roboeyes_update, game_cscrnwipe::CScrnRoboeyes_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_roboeyes_clear, game_cscrnwipe::CScrnRoboeyes_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_wipe_update, game_cscrnwipe::CScrnWipe_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_scrn_wipe_clear, game_cscrnwipe::CScrnWipe_Clear, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_scrn_color_update, game_cscrnwipe::CScrnColor_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(screen_shake_update, game_cscrnwipe::ScreenShake_Update, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(c_vec_divide, game_cscrnwipe::CVec_Divide, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_vec_subtract, game_cscrnwipe::CVec_Subtract, gc::abi::flag_none);
GC_DECOMP_EXPORT(screen_shake_clear, game_cscrnwipe::ScreenShake_Clear, gc::abi::flag_none);
