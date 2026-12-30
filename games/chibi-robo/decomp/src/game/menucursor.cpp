// What the screen shows over the game (game/menucursor.cpp): the functions that show or hide two parts of it, and the
// three InfoPoint objects of the unit.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menucursor_exports.cpp, which binds the unit's
// data to guest memory.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the class
// InfoPoint from the game's type descriptors (RTTI), the functions and the other classes from what they were seen to do
// [hypothesis]: that a flag which is not zero shows and does not hide is [hypothesis] too. Written from the disassembly
// of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "menucursor.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void HudGauge_Show(HudState* self, u8 shown, s32 way);
void HudPanel_Show(HudState* self, u8 shown, s32 way);
void InfoPoint_SetThirdState2(void);
s32 InfoPoint_HideAll(void);
}

// The variables of the unit before the three objects, used by functions not decompiled yet [hypothesis on what they
// are]: they keep the place of the next ones.
u8 menucursor_earlier_variables[0x140];
// Constructed when the program starts, and registered to be destroyed when it ends, by the function the compiler makes
// for the unit's global objects (__sinit_menucursor_cpp).
InfoPoint info_point_a;
InfoPoint info_point_b;
InfoPoint info_point_c;
#endif

#define HUD_PANEL_HIDDEN_OFFSET (-52.0f)

// Asks for a part of the display to be shown or hidden, in one of two ways.
void HudGauge_Show(PTR(HudState) self, u8 shown, s32 way)
{
    switch (GC_PATH_SWITCH(way, gauge_way_path)) {
    case 0:
        if (GC_FALLS_THROUGH(shown))
            self->gauge_request = HUD_SHOW_FIRST_WAY;
        else
            self->gauge_request = HUD_HIDE_FIRST_WAY;
        break;
    case 1:
        if (GC_FALLS_THROUGH(shown))
            self->gauge_request = HUD_SHOW_SECOND_WAY;
        else
            self->gauge_request = HUD_HIDE_SECOND_WAY;
        break;
    }
}

// The same for another part, in one of three ways; the way 2 moves it at once instead.
void HudPanel_Show(PTR(HudState) self, u8 shown, s32 way)
{
    switch (GC_PATH_SWITCH(way, panel_way_path)) {
    case 0:
        if (GC_FALLS_THROUGH(shown))
            self->panel_request = HUD_SHOW_FIRST_WAY;
        else
            self->panel_request = HUD_HIDE_FIRST_WAY;
        break;
    case 1:
        if (GC_FALLS_THROUGH(shown))
            self->panel_request = HUD_SHOW_SECOND_WAY;
        else
            self->panel_request = HUD_HIDE_SECOND_WAY;
        break;
    case 2:
        if (GC_FALLS_THROUGH(shown))
            self->panel_offset = HUD_PANEL_HIDDEN_OFFSET;
        else
            self->panel_offset = 0.0f;
        break;
    case 3:
        if (GC_FALLS_THROUGH(shown))
            self->panel_request = HUD_SHOW_THIRD_WAY;
        else
            self->panel_request = HUD_HIDE_THIRD_WAY;
        break;
    }
}

void InfoPoint_SetThirdState2(void)
{
    info_point_c.state = 2;
}

// Returns 1, as the other first steps of the game's start [hypothesis].
s32 InfoPoint_HideAll(void)
{
    info_point_b.shown = 0;
    info_point_a.shown = 0;
    info_point_c.shown = 0;
    return 1;
}

#if !GC_ORIGINAL_COMPILER
static void construct_info_points()
{
    GC_CONSTRUCT(InfoPoint, info_point_a);
    register_global_object(GC_ADDRESS_OF(info_point_a), destroy_info_point.address(), GC_ADDRESS_OF(info_point_a_link));
    GC_CONSTRUCT(InfoPoint, info_point_b);
    register_global_object(GC_ADDRESS_OF(info_point_b), destroy_info_point.address(), GC_ADDRESS_OF(info_point_b_link));
    GC_CONSTRUCT(InfoPoint, info_point_c);
    register_global_object(GC_ADDRESS_OF(info_point_c), destroy_info_point.address(), GC_ADDRESS_OF(info_point_c_link));
}
#endif
