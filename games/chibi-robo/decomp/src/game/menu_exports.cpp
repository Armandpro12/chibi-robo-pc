// Clang companion of menu.cpp (the game's menus): binds the unit's data to guest memory, compiles the unit
// inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp). Never compiled by
// the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_menu {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MENU_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MENU_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MENU_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MENU_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MENU_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
#undef MENU_VTABLE

#include "menu.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(MenuSave, word_138) == 0x138 && offsetof(MenuSave, float_144) == 0x144 &&
                  offsetof(MenuSave, word_28c) == 0x28C,
              "guest layout of MenuSave");
static_assert(offsetof(CTexObj, image_header) == 0x20 && offsetof(CTexObj, gx_color_table) == 0x28 &&
                  offsetof(CTexObj, color_table_id) == 0x34 && offsetof(CTexObj, reset_word) == 0x38 &&
                  offsetof(CTexObj, matrices) == 0x3C && offsetof(CTexObj, gc_vtable) == 0xFC &&
                  sizeof(TextureMatrices) == 0xC0,
              "guest layout of CTexObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void copy_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define COPY_LOOP_PATH(turns) copy_loop_path(turns)

#include "menu.cpp"

#undef COPY_LOOP_PATH

} // namespace game_menu

GC_DECOMP_EXPORT(menu_index_of_latest, game_menu::Menu_IndexOfLatest, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_save_reset, game_menu::MenuSave_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(as_7_c_tex_obj_frc7_c_tex_obj, game_menu::__as__7CTexObjFRC7CTexObj, gc::abi::flag_path_marked);
