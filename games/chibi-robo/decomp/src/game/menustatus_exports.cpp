// Clang companion of menustatus.cpp (class MenuStatus): compiles the unit inside a namespace, then exports its function
// to the gateway (same pattern as cmenu_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_menustatus {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MENU_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MENU_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MENU_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MENU_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MENU_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
MENU_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
#undef MENU_VTABLE

#include "menustatus.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(MenuStatus, word_8) == 8 && offsetof(MenuStatus, word_c) == 0xC &&
                  offsetof(MenuStatus, x) == 0x10 && offsetof(MenuStatus, y) == 0x14 &&
                  offsetof(MenuStatus, width) == 0x18 && offsetof(MenuStatus, height) == 0x1C &&
                  offsetof(MenuStatus, float_130) == 0x130 && offsetof(MenuStatus, word_134) == 0x134 &&
                  offsetof(MenuStatus, gc_vtable) == 0x148,
              "guest layout of MenuStatus");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include "menustatus.cpp"

} // namespace game_menustatus

GC_DECOMP_EXPORT(menu_status_init, game_menustatus::MenuStatus_Init, gc::abi::flag_none);
