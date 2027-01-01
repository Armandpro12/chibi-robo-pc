// Clang companion of menu.cpp (the game's menus): binds the unit's data and the functions it calls to guest memory and
// guest code, compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as
// game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_menu {

// Menu_DrawFrame is not built here yet: the European addresses of the functions that draw its band and its lines are not
// proven.
#define MENU_DRAWS_FRAME 0

// The vtables (the game's, in its memory) that the inline constructors store.
#define MENU_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MENU_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MENU_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MENU_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MENU_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
MENU_VTABLE(CStatus_vtable, global_id::xobjs_vt_7_c_status, 0x3)
MENU_VTABLE(CTexObj_vtable, global_id::game_vt_7_c_tex_obj, 0x3)
#undef MENU_VTABLE

#include "menu.h"
#include "float_guest.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
static_assert(offsetof(MenuSave, word_138) == 0x138 && offsetof(MenuSave, float_144) == 0x144 &&
                  offsetof(MenuSave, word_28c) == 0x28C && offsetof(MenuPC, word_384) == 0x384 &&
                  offsetof(MenuPC, word_3a4) == 0x3A4 && sizeof(MenuStageSelect) == 0x14C,
              "guest layout of the menus");
static_assert(offsetof(MenuRecord, float_8) == 8 && offsetof(MenuRecord, words_10) == 0x10 &&
                  offsetof(MenuRecord, state) == 0x40 && offsetof(MenuRecord, byte_44) == 0x44 &&
                  sizeof(MenuFlags) == 0x210,
              "guest layout of the unit's records");
static_assert(sizeof(ColoredVertex) == 0x10 && offsetof(ColoredVertex, color) == 0xC &&
                  offsetof(MenuConstants, frame_positions) == 0x1C30 &&
                  offsetof(MenuConstants, frame_vertices) == 0x1D50 && sizeof(MenuConstants) == 0x1ED0,
              "guest layout of the constants of the frame");
static_assert(offsetof(CTexObj, image_header) == 0x20 && offsetof(CTexObj, gx_color_table) == 0x28 &&
                  offsetof(CTexObj, color_table_id) == 0x34 && offsetof(CTexObj, reset_word) == 0x38 &&
                  offsetof(CTexObj, matrices) == 0x3C && offsetof(CTexObj, gc_vtable) == 0xFC &&
                  sizeof(TextureMatrices) == 0xC0,
              "guest layout of CTexObj");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<MenuFlags, global_id::menu_menu_flags> menu_flags_global{};
#define menu_flags (*menu_flags_global)
#if MENU_DRAWS_FRAME
constexpr gc::global<const MenuConstants, global_id::menu_menu_constants> menu_constants_global{};
#define menu_constants (*menu_constants_global)
#endif
constexpr gc::global<BE(f32), global_id::menu_slide_distance> menu_slide_distance_global{};
#define menu_slide_distance (*menu_slide_distance_global)
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
#define MainGame (*MainGame_global)

// --- functions of other units and libraries (guest code) ------------------------------------------------------------
// A guest function called with the source's arguments (gcsrc::guest_argument converts each one).
#define MENU_GUEST(result, name, id)                                                                                   \
    constexpr gc::guest_function<id> name##_function{};                                                                \
    template <class... A> static result name(A... args) {                                                              \
        return gcsrc::call_guest<result>(name##_function.address(), args...);                                          \
    }
MENU_GUEST(gc::ptr<const BE(char)>, Globals_GetText, global_id::globals_get_text)
MENU_GUEST(u32, Globals_GetSection4CValue, global_id::globals_get_section4_c_value)
MENU_GUEST(u32, __cvt_fp2unsigned, global_id::cvt_fp2unsigned)
MENU_GUEST(f64, sin, global_id::msl_sin)
MENU_GUEST(void, PSMTXTrans, global_id::ps_mtx_trans)
MENU_GUEST(void, PSMTXScale, global_id::ps_mtx_scale)
MENU_GUEST(u16, GXGetTexObjWidth, global_id::gx_get_tex_obj_width)
MENU_GUEST(u16, GXGetTexObjHeight, global_id::gx_get_tex_obj_height)
MENU_GUEST(void, DrawContext_DrawTexture, global_id::draw_context_draw_texture)
MENU_GUEST(void, CGXTev_SetPreset, global_id::cgx_tev_set_preset)
MENU_GUEST(gc::ptr<CTexObj>, CTexObj_InitFromEntry, global_id::c_tex_obj_init_from_entry)
#undef MENU_GUEST

// The bdnz of a loop of a constant count: taken at each of its `turns` turns but the last one.
static void copy_loop_path(u32 turns) {
    for (u32 turn = 1; turn <= turns; turn++)
        (void)GC_TAKEN(turn < turns);
}
#define COPY_LOOP_PATH(turns) copy_loop_path(turns)

static u32 FLOAT_TO_U32(f64 value) {
    return __cvt_fp2unsigned(value);
}

// The single result of a * c - b (fmsubs), with one rounding (see float_guest.h).
static f32 single_fmsubs(f32 a, f32 c, f32 b) {
    const f64 opposite = ::std::isnan(b) ? f64{b} : ::gc::fp::fneg(b);
    return ::gc::fp::fmadds(GC_FP_MODE, a, c, opposite);
}

#define LOCAL_TEXTURE(name)                                                                                            \
    GC_GUEST_LOCAL(CTexObj, name);                                                                                     \
    GC_CONSTRUCT(CTexObj, name)

// The branches of a loop of `count` turns the original compiler unrolled by eight: the turns by eight while more than
// eight are left, then one by one.
static void unrolled_by_eight_path(s32 count) {
    if (GC_TAKEN(count <= 0))
        return;
    s32 done = 0;
    if (!GC_TAKEN(count <= 8) && !GC_TAKEN(count - 8 <= 0)) {
        const u32 turns = static_cast<u32>(count - 8 + 7) >> 3;
        copy_loop_path(turns);
        done = static_cast<s32>(turns) * 8;
    }
    if (!GC_TAKEN(done >= count))
        copy_loop_path(static_cast<u32>(count - done));
}
#define UNROLLED_BY_EIGHT_PATH(count) unrolled_by_eight_path(count)

// The original's branches of the switch on the icon (GC_PATH_SWITCH), in its order (signed compares).
static s32 menu_icon_path(s32 icon) {
    if (GC_TAKEN(icon == 180))
        return icon;
    (void)(GC_TAKEN(icon >= 180) ? GC_TAKEN(icon == 243) : GC_TAKEN(icon == 154));
    return icon;
}

#include "menu.cpp"

#undef UNROLLED_BY_EIGHT_PATH
#undef LOCAL_TEXTURE
#undef COPY_LOOP_PATH
#undef MainGame
#undef menu_slide_distance
#undef menu_constants
#undef menu_flags

} // namespace game_menu

GC_DECOMP_EXPORT(menu_stage_select_init, game_menu::MenuStageSelect_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_index_of_latest, game_menu::Menu_IndexOfLatest, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_draw_time, game_menu::Menu_DrawTime, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_draw_number, game_menu::Menu_DrawNumber, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_save_reset, game_menu::MenuSave_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_save_init, game_menu::MenuSave_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_get_text, game_menu::Menu_GetText, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_record_state_is_not_one, game_menu::MenuRecord_StateIsNotOne, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_record_reset, game_menu::MenuRecord_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(as_7_c_tex_obj_frc7_c_tex_obj, game_menu::__as__7CTexObjFRC7CTexObj, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(menu_pc_init, game_menu::MenuPC_Init, gc::abi::flag_none);
GC_DECOMP_EXPORT(menu_is_file_flag_set, game_menu::Menu_IsFileFlagSet, gc::abi::flag_path_marked);
