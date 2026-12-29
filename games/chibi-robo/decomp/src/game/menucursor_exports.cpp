// Clang companion of menucursor.cpp (what the screen shows over the game): binds the unit's data to guest memory,
// compiles the unit inside a namespace, then exports its functions to the gateway (same pattern as game_exports.cpp).
// Never compiled by the original compiler.
#include "decomp/gcsrc.h"
#include "decomp_globals.h"

#include <cstddef>

namespace game_menucursor {

// The vtables (the game's, in its memory) that the inline constructors store.
#define MENUCURSOR_VTABLE(name, id, words) constexpr gc::global<gc::array<BE(u32), words>, id> name{};
MENUCURSOR_VTABLE(CVec_vtable, global_id::cvec_vtable, 0x3)
MENUCURSOR_VTABLE(CCamera_vtable, global_id::game_vt_7_c_camera, 0x2B)
MENUCURSOR_VTABLE(CInterfaceInterpolation_vtable, global_id::game_vt_23_c_interface_interpolation, 0x7)
MENUCURSOR_VTABLE(CInterpolationEaseInOut_vtable, global_id::game_vt_23_c_interpolation_ease_in_out, 0x7)
MENUCURSOR_VTABLE(InfoPoint_vtable, global_id::menucursor_vt_9_info_point, 0x3)
#undef MENUCURSOR_VTABLE

#include "menucursor.h"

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
static_assert(offsetof(HudState, gauge_request) == 0x1A0 && offsetof(HudState, panel_request) == 0xBC &&
                  offsetof(HudState, panel_offset) == 0xC8,
              "guest layout of the parts of the display");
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

#include "menucursor.cpp"

#undef info_point_a
#undef info_point_a_link
#undef info_point_b
#undef info_point_b_link
#undef info_point_c
#undef info_point_c_link

} // namespace game_menucursor

GC_DECOMP_EXPORT(hud_gauge_show, game_menucursor::HudGauge_Show, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(hud_panel_show, game_menucursor::HudPanel_Show, gc::abi::flag_path_marked);
GC_DECOMP_EXPORT(info_point_set_third_state2, game_menucursor::InfoPoint_SetThirdState2, gc::abi::flag_none);
GC_DECOMP_EXPORT(info_point_hide_all, game_menucursor::InfoPoint_HideAll, gc::abi::flag_none);
GC_DECOMP_EXPORT(sinit_menucursor_cpp, game_menucursor::construct_info_points, gc::abi::flag_none);
