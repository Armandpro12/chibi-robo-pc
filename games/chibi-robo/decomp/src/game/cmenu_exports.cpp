// Clang companion of cmenu.cpp (the base class of the menus): binds the unit's data to guest memory, compiles the unit
// inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled by
// the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_cmenu {

// The vtables (the game's, in its memory) that the inline constructors store.
#define CMENU_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
CMENU_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
CMENU_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
CMENU_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
CMENU_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
CMENU_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
#undef CMENU_VTABLE

#include "main_game.h"
#include "cmenu.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(CMenu, word_c) == 0xC && offsetof(CMenu, x) == 0x10 && offsetof(CMenu, width) == 0x18 &&
                  offsetof(CMenu, height) == 0x1C && offsetof(CMenu, texture) == 0x20 &&
                  offsetof(CMenu, texture_x) == 0x120 && offsetof(CMenu, texture_scale_x) == 0x128 &&
                  offsetof(CMenu, texture_scale_y) == 0x12C && offsetof(CMenu, float_130) == 0x130 &&
                  offsetof(CMenu, word_138) == 0x138 && offsetof(CMenu, float_144) == 0x144 &&
                  offsetof(CMenu, gc_vtable) == 0x148 && sizeof(CMenu) == 0x14C,
              "guest layout of CMenu");
static_assert(offsetof(StatusEntry, status) == 4 && offsetof(CStatus, gc_vtable) == 4 && sizeof(StatusEntry) == 0xC,
              "guest layout of StatusEntry");
static_assert(offsetof(XObj, coord_info) == 0x238 && offsetof(CoordInfo, coord) == 0 &&
                  offsetof(StartCoord, x) == 0x1C && offsetof(StartCoord, z) == 0x24 &&
                  offsetof(CVec, gc_vtable) == 0xC,
              "guest layout of an object's first place");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<Vec, global_id::cmenu_vec_zero_start_position> vec_zero_start_position_global{};
#define vec_zero_start_position (*vec_zero_start_position_global)

constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define CMENU_GUEST(result, name, id)                                                                                  \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
CMENU_GUEST(void, XObj_Reset, global_id::x_obj_reset)
CMENU_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
CMENU_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
CMENU_GUEST(u16, GXGetTexObjWidth, global_id::gx_get_tex_obj_width)
CMENU_GUEST(u16, GXGetTexObjHeight, global_id::gx_get_tex_obj_height)
CMENU_GUEST(gc::ptr<CTexObj>, CTexObj_InitFromEntry, global_id::c_tex_obj_init_from_entry)
#undef CMENU_GUEST

#include "cmenu.cpp"

#undef MainGame

#undef vec_zero_start_position

} // namespace game_cmenu

GC_DECOMP_EXPORT(c_menu_reset, game_cmenu::CMenu_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(c_menu_load_texture, game_cmenu::CMenu_LoadTexture, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_cursor_reset, game_cmenu::MenuCursor_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(x_obj_get_start_position, game_cmenu::XObj_GetStartPosition, gc::abi::flag_none);
GC_DECOMP_EXPORT(ct_11_status_entry_fv,
                 gcsrc::constructor_entry<&game_cmenu::StatusEntry::gc_construct_StatusEntry>::call,
                 gc::abi::flag_none);
