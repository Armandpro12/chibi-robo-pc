// Clang companion of psdisptev.c (HSD particle display, TEV set-up): binds the unit's data and the functions it calls
// to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the gateway
// (option A, decisions.md 2026-12-13; same pattern as wobj_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

namespace hsd_psdisptev {

#include "psdisptev.h"

// --- the unit's data (the game's, in its memory) --------------------------------------------------------------------
constexpr gc::global<BE(s32), global_id::ps_current_tev_setup> ps_current_tev_setup_global{};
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
#undef PSDISPTEV_GUEST

#include "psdisptev.c"

#undef ps_current_tev_setup
} // namespace hsd_psdisptev

GC_DECOMP_EXPORT(ps_setup_tev_common, hsd_psdisptev::psSetupTevCommon, gc::abi::flag_none);
GC_DECOMP_EXPORT(ps_setup_tev_invalid_state, hsd_psdisptev::psSetupTevInvalidState, gc::abi::flag_none);
