// Clang companion of psdisp.c (HSD particle display): binds the unit's data and the functions it calls to guest
// memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway (option A,
// decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_psdisp {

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
static_assert(offsetof(HSD_LObj, color) == 0x10 && sizeof(GXColor) == 4, "light colour read in setupChanReg");

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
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
#undef PSDISP_GUEST

#include "psdisp.c"

#undef psdisp_tev_color2
#undef psdisp_tev_color1
#undef psdisp_tev_color0
#undef psdisp_amb_color
#undef psdisp_mat_color

} // namespace hsd_psdisp

GC_DECOMP_EXPORT(setup_tev_reg, hsd_psdisp::setupTevReg, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(setup_chan_reg, hsd_psdisp::setupChanReg, gc::abi::flag_path_marked);
