// Clang companion of psdisptev.c (HSD particle display, TEV set-up): binds the unit's data and the functions it calls
// to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_psdisptev {

#include "psdisptev.h"

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<BE(u32), global_id::ps_current_tev_setup> ps_current_tev_setup_global{};
#define ps_current_tev_setup (*ps_current_tev_setup_global)

// --- functions of other units and libraries (guest code) ---------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define PSDISPTEV_GUEST(result, name, id)                                                            \
    constexpr gc::guest_function<id> name##_function{};                                        \
    template <class... A> static result name(A... args) {                                        \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                    \
    }
PSDISPTEV_GUEST(void, GXSetTevColorOp, global_id::gx_set_tev_color_op)
PSDISPTEV_GUEST(void, GXSetTevAlphaOp, global_id::gx_set_tev_alpha_op)
PSDISPTEV_GUEST(void, GXSetTevSwapMode, global_id::gx_set_tev_swap_mode)
PSDISPTEV_GUEST(void, GXSetTevOrder, global_id::gx_set_tev_order)
PSDISPTEV_GUEST(void, GXSetNumTexGens, global_id::gx_set_num_tex_gens)
PSDISPTEV_GUEST(void, GXSetNumTevStages, global_id::gx_set_num_tev_stages)
PSDISPTEV_GUEST(void, GXSetTevOp, global_id::gx_set_tev_op)
PSDISPTEV_GUEST(void, GXSetTevColorIn, global_id::gx_set_tev_color_in)
PSDISPTEV_GUEST(void, GXSetTevAlphaIn, global_id::gx_set_tev_alpha_in)
#undef PSDISPTEV_GUEST

static_assert(offsetof(HSD_Particle, kind) == 4, "field offset of HSD_Particle read in the original code");

// The branches of the switch on the set-up of a particle: the original compares it as a signed number, so the set-ups
// of a lit particle come before the others.
static s32 tev_setup_path(s32 setup) {
    constexpr s32 lit = static_cast<s32>(PARTICLE_LIT);
    constexpr s32 lit_no_primary = lit | PARTICLE_NO_PRIMARY_REGISTER;
    constexpr s32 no_primary = PARTICLE_NO_PRIMARY_REGISTER;

    if (GC_TAKEN(setup == 0))
        return setup;
    if (GC_TAKEN(setup >= 0)) {
        if (GC_TAKEN(setup == no_primary))
            return setup;
        if (GC_TAKEN(setup >= no_primary)) {
            if (GC_TAKEN(setup == (no_primary | PARTICLE_TEXTURED)))
                return setup;
            if (GC_TAKEN(setup >= (no_primary | PARTICLE_TEXTURED)))
                GC_TAKEN(setup == (no_primary | PARTICLE_TEXTURED | PARTICLE_TWO_COLORS));
            else
                GC_TAKEN(setup == (no_primary | PARTICLE_TWO_COLORS));
            return setup;
        }
        if (GC_TAKEN(setup == PARTICLE_TEXTURED))
            return setup;
        if (GC_TAKEN(setup >= PARTICLE_TEXTURED))
            GC_TAKEN(setup == (PARTICLE_TEXTURED | PARTICLE_TWO_COLORS));
        else
            GC_TAKEN(setup == PARTICLE_TWO_COLORS);
        return setup;
    }
    if (GC_TAKEN(setup == lit_no_primary))
        return setup;
    if (GC_TAKEN(setup >= lit_no_primary)) {
        if (GC_TAKEN(setup == (lit_no_primary | PARTICLE_TEXTURED)))
            return setup;
        if (GC_TAKEN(setup >= (lit_no_primary | PARTICLE_TEXTURED)))
            GC_TAKEN(setup == (lit_no_primary | PARTICLE_TEXTURED | PARTICLE_TWO_COLORS));
        else
            GC_TAKEN(setup == (lit_no_primary | PARTICLE_TWO_COLORS));
        return setup;
    }
    if (GC_TAKEN(setup == (lit | PARTICLE_TEXTURED)))
        return setup;
    if (GC_TAKEN(setup >= (lit | PARTICLE_TEXTURED))) {
        GC_TAKEN(setup == (lit | PARTICLE_TEXTURED | PARTICLE_TWO_COLORS));
        return setup;
    }
    if (GC_TAKEN(setup == (lit | PARTICLE_TWO_COLORS)))
        return setup;
    if (GC_TAKEN(setup >= (lit | PARTICLE_TWO_COLORS)))
        return setup;
    GC_TAKEN(setup >= lit + 1);
    return setup;
}

#include "psdisptev.c"

#undef ps_current_tev_setup
} // namespace hsd_psdisptev

GC_DECOMP_EXPORT(ps_setup_tev_common, hsd_psdisptev::psSetupTevCommon, gc::abi::flag_none);
GC_DECOMP_EXPORT(ps_setup_tev_invalid_state, hsd_psdisptev::psSetupTevInvalidState, gc::abi::flag_none);
GC_DECOMP_EXPORT(ps_setup_tev, hsd_psdisptev::psSetupTev, gc::abi::flag_path_marked);
