// Clang companion of menucursor.cpp (what the screen shows over the game): binds the unit's data and the functions it
// calls to guest memory and guest code, compiles the unit inside a namespace, then exports its functions to the
// gateway (same pattern as game_exports.cpp). Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cmath>
#include <cstddef>

// The game runs with FPSCR[NI] = 1 (non-IEEE mode, see spline.cpp): the unit's operations are computed as the console
// does in that mode.
#define GC_FP_MODE ::gc::fp::mode::non_ieee

namespace game_menucursor {

#define MENUCURSOR_DRAWS_SCAN_LINES 1 // HudState_DrawScanLines
// InfoPoint_Draw and Window_Draw are not built here yet: the European addresses of drawing functions they call are not
// proven (tools/decomp_callees.py). HudTimer_Draw is not built here yet: every address it
// needs is proven now, its wrappers come with the next batch. No other function of the unit calls these three.
#define MENUCURSOR_DRAWS_INFO_POINT 0
#define MENUCURSOR_DRAWS_WINDOW 0
#define MENUCURSOR_DRAWS_TIMER 0

// The vtables come before the headers: their inline constructors store them.
#include "xobj_guest.h"
constexpr gc::global<gc::array<BE(u32), 0x3>, global_id::menucursor_vt_9_info_point> InfoPoint_vtable{};

#include "main_game.h"
#include "menucursor.h"
#include "xobjchr.h"
#include "float_guest.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
#endif
// What __register_global_object keeps for each object: the next one in the list, its destructor, its address.
struct DestructorLink {
    BE(u32) next, destructor, object;
};
// The start of the unit's variables, up to the third InfoPoint, which has a row of its own in globals.tsv.
struct MenucursorVariables {
    BE(u8) earlier_variables[0x140];
    DestructorLink link_a;
    InfoPoint point_a;
    DestructorLink link_b;
    InfoPoint point_b;
    DestructorLink link_c;
};
static_assert(sizeof(HudPart) == 0x34 && offsetof(HudPart, gc_vtable) == 0x30 && offsetof(HudState, part_b) == 0x34 &&
                  offsetof(HudState, word_98) == 0x98 && offsetof(HudState, vec_a8) == 0xA8 &&
                  offsetof(HudState, panel_request) == 0xBC && offsetof(HudState, panel_offset) == 0xC8 &&
                  offsetof(HudState, float_dc) == 0xDC && offsetof(HudState, floats_e0) == 0xE0 &&
                  offsetof(HudState, words_f0) == 0xF0 && offsetof(HudState, bytes_100) == 0x100 &&
                  offsetof(HudState, floats_104) == 0x104 && offsetof(HudState, floats_114) == 0x114 &&
                  offsetof(HudState, byte_124) == 0x124 && offsetof(HudState, vec_128) == 0x128 &&
                  offsetof(HudState, byte_134) == 0x134 && offsetof(HudState, float_144) == 0x144 &&
                  offsetof(HudState, clock_request) == 0x148 && offsetof(HudState, byte_158) == 0x158 &&
                  offsetof(HudState, day_length) == 0x164 && offsetof(HudState, next_day_length) == 0x168 &&
                  offsetof(HudState, vec_170) == 0x170 && offsetof(HudState, word_17c) == 0x17C &&
                  offsetof(HudState, float_18c) == 0x18C && offsetof(HudState, vec_190) == 0x190 &&
                  offsetof(HudState, gauge_request) == 0x1A0 && offsetof(HudState, vec_1a8) == 0x1A8 &&
                  offsetof(HudState, timer_opacity) == 0x1B8 && offsetof(HudState, timer_frames) == 0x1BC &&
                  offsetof(HudState, byte_1c0) == 0x1C0 && offsetof(HudState, scan_line_opacity) == 0x1C8 &&
                  offsetof(HudState, float_1d4) == 0x1D4,
              "guest layout of the parts of the display");
static_assert(offsetof(InfoPoint, texture) == 4 && offsetof(InfoPoint, opacity) == 0x14 &&
                  offsetof(InfoPoint, value) == 0x1C && offsetof(InfoPoint, full_line_length) == 0x28 &&
                  offsetof(InfoPoint, arc_place) == 0x2C && offsetof(InfoPoint, arc_target) == 0x38 &&
                  offsetof(InfoPoint, digits_place) == 0x44 && offsetof(InfoPoint, digits_target) == 0x50 &&
                  offsetof(InfoPoint, icon_place) == 0x5C && offsetof(InfoPoint, icon_target) == 0x68 &&
                  offsetof(InfoPoint, icon_opacity) == 0x7C && offsetof(InfoPoint, word_80) == 0x80,
              "guest layout of InfoPoint");
static_assert(offsetof(MenucursorConstants, vec_128) == 0x48 && offsetof(MenucursorConstants, vec_1a8) == 0x6C &&
                  offsetof(MenucursorConstants, outline_points) == 0x2A0 &&
                  offsetof(MenucursorConstants, outline) == 0x318 && offsetof(MenucursorConstants, frame) == 0x390 &&
                  sizeof(MenucursorConstants) == 0x490 && sizeof(WindowFramePart) == 0x20,
              "guest layout of the constants");
static_assert(offsetof(CGame, object_bc) == 0x96BC && offsetof(XObjChr, items) == 0x9688 && sizeof(ItemEntry) == 4 &&
                  offsetof(CGame, display_textures) == 0x3C80 && offsetof(CGame, display_centre_y) == 0x4174 &&
                  offsetof(CGame, display_height) == 0x417C && offsetof(CGame, word_8580) == 0x8580,
              "guest layout of the game's fields the unit reads");
static_assert(offsetof(InfoPoint, shown) == 0x74 && offsetof(InfoPoint, state) == 0x78 &&
                  offsetof(InfoPoint, gc_vtable) == 0x84 && sizeof(InfoPoint) == 0x88 &&
                  offsetof(MenucursorVariables, point_a) == 0x14C && offsetof(MenucursorVariables, link_b) == 0x1D4 &&
                  offsetof(MenucursorVariables, point_b) == 0x1E0 && offsetof(MenucursorVariables, link_c) == 0x268 &&
                  sizeof(MenucursorVariables) == 0x274,
              "guest layout of the unit's variables");
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

// The unit's data (the game's, in its memory).
constexpr gc::global<MenucursorVariables, global_id::menucursor_menucursor_earlier_variables> variables_global{};
constexpr gc::global<InfoPoint, global_id::menucursor_info_point_c> info_point_c_global{};
constexpr gc::global<CGame, global_id::main_game> MainGame_global{};
constexpr gc::global<const MenucursorConstants, global_id::menucursor_menucursor_constants>
    menucursor_constants_global{};
constexpr gc::global<BE(f32), global_id::menucursor_hud_opacity> hud_opacity_global{};
#define MainGame (*MainGame_global)
#define menucursor_constants (*menucursor_constants_global)
#define hud_opacity (*hud_opacity_global)
constexpr gc::global<gc::array<BE(f32), SCAN_LINE_HISTORY_COUNT>, global_id::menucursor_scan_line_history>
    scan_line_history_global{};
constexpr gc::global<BE(f32), global_id::menucursor_scan_line_offset> scan_line_offset_global{};
constexpr gc::global<BE(s8), global_id::menucursor_scan_line_offset_ready> scan_line_offset_ready_global{};
#define scan_line_history (*scan_line_history_global)
#define scan_line_offset (*scan_line_offset_global)
#define scan_line_offset_ready (*scan_line_offset_ready_global)
#define info_point_a ((*variables_global).point_a)
#define info_point_a_link ((*variables_global).link_a)
#define info_point_b ((*variables_global).point_b)
#define info_point_b_link ((*variables_global).link_b)
#define info_point_c (*info_point_c_global)
#define info_point_c_link ((*variables_global).link_c)

// The destructor the original compiler makes for the class (not decompiled yet): only its address.
constexpr gc::guest_function<global_id::dt_9_info_point_fv_function> destroy_info_point{};
constexpr gc::guest_function<global_id::register_global_object> register_global_object_function{};
template <class T>
static void register_global_object(gc::ptr<T> object, u32 destructor, gc::ptr<DestructorLink> link) {
    gcsrc::call_guest<void>(register_global_object_function.address(), object, destructor, link);
}

// Functions of other units and libraries (guest code).
XOBJ_GUEST(u32, __cvt_fp2unsigned, global_id::cvt_fp2unsigned)
XOBJ_GUEST(void, DrawContext_DrawLine, global_id::draw_context_draw_line)
XOBJ_GUEST(void, DrawContext_Prepare, global_id::draw_context_prepare)
XOBJ_GUEST(void, CGXPixel_SetLineWidth, global_id::cgx_pixel_set_line_width)
XOBJ_GUEST(void, CGXPixel_SetZMode, global_id::cgx_pixel_set_z_mode)
XOBJ_GUEST(void, CGXPixel_SetBlendMode, global_id::cgx_pixel_set_blend_mode)
// A float to an unsigned word, given in a double register.
static u32 FLOAT_TO_U32(f64 value) {
    return __cvt_fp2unsigned(value);
}

// The original's branches of the switches on the way (GC_PATH_SWITCH), in its order (signed compares).
static s32 gauge_way_path(s32 way) {
    if (!GC_TAKEN(way == 1) && !GC_TAKEN(way >= 1))
        (void)GC_TAKEN(way < 0);
    return way;
}
static s32 panel_way_path(s32 way) {
    if (GC_TAKEN(way == 2))
        return way;
    if (GC_TAKEN(way >= 2))
        (void)GC_TAKEN(way >= 4);
    else if (!GC_TAKEN(way == 0))
        (void)GC_TAKEN(way >= 0);
    return way;
}

static s32 clock_way_path(s32 way) {
    if (GC_TAKEN(way == 2))
        return way;
    if (GC_TAKEN(way >= 2)) {
        if (!GC_TAKEN(way == 4))
            (void)GC_TAKEN(way >= 4);
    } else if (!GC_TAKEN(way == 0)) {
        (void)GC_TAKEN(way >= 0);
    }
    return way;
}
static s32 day_item_path(s32 item) {
    if (GC_TAKEN(item == 0x59))
        return item;
    if (GC_TAKEN(item >= 0x59))
        (void)GC_TAKEN(item >= 0x5B);
    else
        (void)GC_TAKEN(item == 0x57);
    return item;
}
static s32 info_point_kind_path(s32 kind) {
    if (GC_TAKEN(kind == 0x99))
        return kind;
    if (GC_TAKEN(kind >= 0x99))
        (void)GC_TAKEN(kind >= 0x9B);
    else
        (void)GC_TAKEN(kind >= 0x98);
    return kind;
}
// The end of the turn `turn` of a loop of `count` turns the original compiler unrolled by two: a branch every two
// turns.
#define UNROLLED_BY_TWO_PATH(turn, count) ((void)((turn) % 2 == 1 && GC_TAKEN((turn) + 1 < (count))))

#include "menucursor.cpp"

#undef info_point_a
#undef info_point_a_link
#undef info_point_b
#undef info_point_b_link
#undef info_point_c
#undef info_point_c_link
#undef MainGame
#undef menucursor_constants
#undef hud_opacity
#undef scan_line_history
#undef scan_line_offset
#undef scan_line_offset_ready

} // namespace game_menucursor

GC_DECOMP_EXPORT(info_point_reset, game_menucursor::InfoPoint_Reset, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hud_gauge_show, game_menucursor::HudGauge_Show, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hud_clock_show, game_menucursor::HudClock_Show, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hud_panel_show, game_menucursor::HudPanel_Show, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hud_state_draw_scan_lines, game_menucursor::HudState_DrawScanLines, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(info_point_set_third_state2, game_menucursor::InfoPoint_SetThirdState2, gc::abi::flag_none);
GC_DECOMP_EXPORT(hud_state_get_icon_position, game_menucursor::HudState_GetIconPosition, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(info_point_hide_all, game_menucursor::InfoPoint_HideAll, gc::abi::flag_none);
GC_DECOMP_EXPORT(hud_state_reset, game_menucursor::HudState_Reset, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_menucursor_cpp, game_menucursor::construct_info_points, gc::abi::flag_none);
