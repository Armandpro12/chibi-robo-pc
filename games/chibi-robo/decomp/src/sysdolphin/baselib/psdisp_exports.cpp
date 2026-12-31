// Clang companion of psdisp.c (HSD particle display): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_psdisp {

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

#include "psappsrt.h"
#include "psdisp.h"

static_assert(offsetof(HSD_Particle, kind) == 4 && offsetof(HSD_Particle, primary_fade_length) == 0xE &&
                  offsetof(HSD_Particle, secondary_fade_length) == 0x10 && offsetof(HSD_Particle, primary) == 0x12 &&
                  offsetof(HSD_Particle, secondary) == 0x16 && offsetof(HSD_Particle, material_fade_length) == 0x5A &&
                  offsetof(HSD_Particle, ambient_fade_length) == 0x5C &&
                  offsetof(HSD_Particle, primary_fade_place) == 0x6C &&
                  offsetof(HSD_Particle, secondary_fade_place) == 0x6E &&
                  offsetof(HSD_Particle, primary_fade_color) == 0x70 &&
                  offsetof(HSD_Particle, secondary_fade_color) == 0x74 &&
                  offsetof(HSD_Particle, material_fade_place) == 0x78 &&
                  offsetof(HSD_Particle, ambient_fade_place) == 0x7A && offsetof(HSD_Particle, material) == 0x80 &&
                  offsetof(HSD_Particle, ambient) == 0x82 && offsetof(HSD_Particle, material_fade_shade) == 0x84 &&
                  offsetof(HSD_Particle, ambient_fade_shade) == 0x86 &&
                  offsetof(HSD_Particle, link_no) == 0x1D && offsetof(HSD_Particle, velocity) == 0x2C &&
                  offsetof(HSD_Particle, appsrt) == 0x90 && sizeof(HSD_Particle) == 0x9C,
              "field offsets of HSD_Particle read in the original code");
static_assert(offsetof(HSD_Particle, first_tilt) == 0x38 && offsetof(HSD_Particle, second_tilt) == 0x3C &&
                  offsetof(HSD_Particle, position) == 0x40 && offsetof(HSD_Particle, size) == 0x4C &&
                  offsetof(HSD_Particle, rotation) == 0x50 && offsetof(HSD_Particle, generator) == 0x8C,
              "field offsets of HSD_Particle read in displayParticleWithAppSRT");
static_assert(offsetof(HSD_psAppSRT, translation) == 8 && offsetof(HSD_psAppSRT, rotation) == 0x14 &&
                  offsetof(HSD_psAppSRT, scale) == 0x24 && offsetof(HSD_psAppSRT, flag) == 0x30 &&
                  offsetof(HSD_psAppSRT, matrix_pass) == 0x31 && offsetof(HSD_psAppSRT, matrix) == 0x34 &&
                  offsetof(HSD_psAppSRT, uses_followed_mtx) == 0x72 && sizeof(Mtx34) == 0x30,
              "field offsets of HSD_psAppSRT read in displayParticleWithAppSRT");
static_assert(offsetof(HSD_Generator, position) == 0x24 && offsetof(HSD_Generator, first_number) == 0x3C &&
                  offsetof(HSD_Generator, third_number) == 0x48 && offsetof(HSD_Generator, fourth_number) == 0x4C &&
                  offsetof(HSD_Generator, shape) == 0x60,
              "field offsets of HSD_Generator read in displayParticleWithAppSRT");
static_assert(offsetof(HSD_LObj, color) == 0x10 && sizeof(GXColor) == 4, "light colour read in setupChanReg");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
// The four matrices and the projection of the unit's .bss: the original forms one address, the first one's, and reaches
// the others from it.
struct display_matrices {
    Mtx34 followed;
    Mtx34 screen;
    BE(f32) projection[7];
    Mtx34 axes;
    Mtx34 view;
};
static_assert(offsetof(display_matrices, screen) == 0x30 && offsetof(display_matrices, projection) == 0x60 &&
                  offsetof(display_matrices, axes) == 0x7C && offsetof(display_matrices, view) == 0xAC &&
                  sizeof(display_matrices) == 0xDC,
              "places of the matrices read in displayParticleWithAppSRT");
constexpr gc::global<display_matrices, global_id::hsd_psdisp_psdisp_followed_mtx> display_matrices_global{};
#define psdisp_followed_mtx ((*display_matrices_global).followed)
#define psdisp_screen_mtx ((*display_matrices_global).screen)
#define psdisp_projection ((*display_matrices_global).projection)
#define psdisp_axes_mtx ((*display_matrices_global).axes)
#define psdisp_view_mtx ((*display_matrices_global).view)
constexpr gc::global<BE(u8), global_id::hsd_psdisp_psdisp_pass> psdisp_pass_global{};
#define psdisp_pass (*psdisp_pass_global)
constexpr gc::global<GXColor, global_id::hsd_psdisp_psdisp_tev_color2> psdisp_tev_color2_global{};
#define psdisp_tev_color2 (*psdisp_tev_color2_global)
constexpr gc::global<GXColor, global_id::hsd_psdisp_psdisp_tev_color1> psdisp_tev_color1_global{};
#define psdisp_tev_color1 (*psdisp_tev_color1_global)
constexpr gc::global<GXColor, global_id::hsd_psdisp_psdisp_tev_color0> psdisp_tev_color0_global{};
#define psdisp_tev_color0 (*psdisp_tev_color0_global)
constexpr gc::global<GXColor, global_id::hsd_psdisp_psdisp_amb_color> psdisp_amb_color_global{};
#define psdisp_amb_color (*psdisp_amb_color_global)
constexpr gc::global<GXColor, global_id::hsd_psdisp_psdisp_mat_color> psdisp_mat_color_global{};
#define psdisp_mat_color (*psdisp_mat_color_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define PSDISP_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
PSDISP_GUEST(void, GXSetChanAmbColor, global_id::gx_set_chan_amb_color)
PSDISP_GUEST(void, GXSetChanMatColor, global_id::gx_set_chan_mat_color)
PSDISP_GUEST(void, GXSetTevColor, global_id::gx_set_tev_color)
PSDISP_GUEST(PTR(HSD_LObj), HSD_LObjGetActiveByID, global_id::hsd_lobj_get_active_by_id)
PSDISP_GUEST(void, HSD_MulColor, global_id::hsd_mul_color)
PSDISP_GUEST(void, HSD_MtxSRT, global_id::hsd_mtx_srt)
PSDISP_GUEST(void, PSMTXCopy, global_id::ps_mtx_copy)
PSDISP_GUEST(void, PSMTXConcat, global_id::ps_mtx_concat)
PSDISP_GUEST(void, PSMTXMultVec, global_id::ps_mtx_mult_vec)
PSDISP_GUEST(f64, sin, global_id::msl_sin)
PSDISP_GUEST(f64, cos, global_id::msl_cos)
PSDISP_GUEST(f64, tan, global_id::msl_tan)
PSDISP_GUEST(f64, atan2, global_id::msl_atan2)
#undef PSDISP_GUEST

// Functions whose numbers are singles: the types of the parameters are the callee's.
constexpr gc::guest_function<global_id::ps_mtx_scale> ps_mtx_scale{};
static void PSMTXScale(PTR(Mtx34) m, f32 x, f32 y, f32 z) {
    gcsrc::call_guest<void>(ps_mtx_scale.address(), m, x, y, z);
}
constexpr gc::guest_function<global_id::ps_mtx_rot_axis_rad> ps_mtx_rot_axis_rad{};
static void PSMTXRotAxisRad(PTR(Mtx34) m, PTR(Vec3) axis, f32 angle) {
    gcsrc::call_guest<void>(ps_mtx_rot_axis_rad.address(), m, axis, angle);
}
// The last four numbers go on the stack.
constexpr gc::guest_function<global_id::display_particle_shape> display_particle_shape{};
static void displayParticleShape(PTR(HSD_Particle) particle, u32 by_sides, f32 x, f32 y, f32 z, f32 move_x, f32 move_y,
                                 f32 move_z, f32 first_x, f32 first_y, f32 first_z, f32 second_x, f32 second_y,
                                 f32 second_z) {
    gcsrc::call_guest<void>(display_particle_shape.address(), particle, by_sides, x, y, z, move_x, move_y, move_z,
                            first_x, first_y, first_z, second_x, second_y, second_z);
}

// The C library's smallest normal float (__float_min, which the original reads in memory).
constexpr gc::global<BE(f32), global_id::c_library_float_min> float_min_global{};
#define PSDISP_FLT_MIN (*float_min_global)

#include "psdisp.c"

#undef PSDISP_FLT_MIN
#undef psdisp_followed_mtx
#undef psdisp_screen_mtx
#undef psdisp_projection
#undef psdisp_axes_mtx
#undef psdisp_view_mtx
#undef psdisp_pass
#undef psdisp_tev_color2
#undef psdisp_tev_color1
#undef psdisp_tev_color0
#undef psdisp_amb_color
#undef psdisp_mat_color

} // namespace hsd_psdisp

GC_DECOMP_EXPORT(display_particle_with_app_srt, hsd_psdisp::displayParticleWithAppSRT, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(setup_tev_reg, hsd_psdisp::setupTevReg, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(setup_chan_reg, hsd_psdisp::setupChanReg, gc::abi::flag_path_marked);
