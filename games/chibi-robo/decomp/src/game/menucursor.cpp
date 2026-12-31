// What the screen shows over the game (game/menucursor.cpp): its clock, its gauge, scan lines and the three
// InfoPoint objects.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menucursor_exports.cpp, which binds the unit's
// data and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the class
// InfoPoint from the game's type descriptors (RTTI), the functions and the other classes from what they were seen to do
// [hypothesis]: that a flag which is not zero shows and does not hide is [hypothesis] too. Written from the disassembly
// of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "menucursor.h"
#include "main_game.h"
#include "xobjchr.h"

#if GC_ORIGINAL_COMPILER
// HudState_DrawScanLines is compiled (see menucursor_exports.cpp).
#define MENUCURSOR_DRAWS_SCAN_LINES 1

extern "C" {
void HudGauge_Show(HudState* self, u8 shown, s32 way);
void HudClock_Show(HudState* self, u8 shown, s32 way);
void HudPanel_Show(HudState* self, u8 shown, s32 way);
void HudState_DrawScanLines(HudState* self);
void InfoPoint_SetThirdState2(void);
s32 InfoPoint_HideAll(void);

// Functions of other units, of the C library and of the SDK this unit calls.
void DrawContext_DrawLine(CGame* game, s32 first_choice, u32 first_color, u32 last_color, f32 first_x, f32 first_y,
                          f32 first_z, f32 last_x, f32 last_y, f32 last_z);
void DrawContext_Prepare(CGame* game, s32 first_choice, s32 second_choice);
void CGXPixel_SetLineWidth(CGXPixel* self, u8 width, s32 texture_offset);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);

extern CGame MainGame;
// How far the scan lines have gone down, and whether it has its first value: a static variable of
// HudState_DrawScanLines [hypothesis], kept in the original's place.
extern f32 scan_line_offset;
extern s8 scan_line_offset_ready;
}

// The variables of the unit before the three objects, used by functions not decompiled yet [hypothesis on what they
// are]: they keep the place of the next ones.
u8 menucursor_earlier_variables[0x140];
// Constructed when the program starts, and registered to be destroyed when it ends, by the function the compiler makes
// for the unit's global objects (__sinit_menucursor_cpp).
InfoPoint info_point_a;
InfoPoint info_point_b;
InfoPoint info_point_c;
// Moved by one place each time the scan lines are drawn; what else writes it is not known yet.
f32 scan_line_history[SCAN_LINE_HISTORY_COUNT];
// Every opacity of the display is multiplied by this one.
f32 hud_opacity = 1.0f;

// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
// The branch of a loop the original compiler unrolled by two.
#define UNROLLED_BY_TWO_PATH(turn, count) ((void)0)
#endif

// A whole number that a float is added to.
#if GC_ORIGINAL_COMPILER
#define ADVANCE_LINE(line, distance) ((line) += (distance))
#else
#define ADVANCE_LINE(line, distance) ((line) = GC_FCTIWZ(GC_FADDS((f32)(line), (distance))))
#endif

#define HUD_PANEL_HIDDEN_OFFSET (-52.0f)

// Values of the graphics library.
enum {
    GX_BM_BLEND = 1,
    GX_BM_SUBTRACT = 3,
    GX_BL_SRCALPHA = 4,
    GX_BL_INVSRCALPHA = 5,
    GX_LO_SET = 15,
    GX_ALWAYS = 7,
    GX_TO_ONE = 5
};
#define THIN_LINE 12

// --- requests -------------------------------------------------------------------------------------------------------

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

// The three items that set the length of a day.
enum { ITEM_SHORT_DAY = 0x57, ITEM_MIDDLE_DAY = 0x59, ITEM_LONG_DAY = 0x5A };

static inline s16 ItemId(PTR(const ItemList) items, s32 i)
{
    return items->entries[i].id;
}

static inline s16 ItemCount(PTR(const ItemList) items, s32 i)
{
    return items->entries[i].count;
}

// The length of a day, in minutes [hypothesis], from the first of these items the robot has.
static inline s32 DayLength()
{
    PTR(XObjChr) robot = GC_PTR_CAST(XObjChr, MainGame.object_bc);

    for (s32 i = 0; i < ITEM_LIST_COUNT; i++) {
        s16 id = ItemId(GC_ADDRESS_OF(robot->items), i);
        s16 count = ItemCount(GC_ADDRESS_OF(robot->items), i);

        if (GC_FALLS_THROUGH(id >= 0) && GC_FALLS_THROUGH(count > 0)) {
            switch (GC_PATH_SWITCH(id, day_item_path)) {
            case ITEM_SHORT_DAY:
                return 5;
            case ITEM_MIDDLE_DAY:
                return 10;
            case ITEM_LONG_DAY:
                return 15;
            }
        }
        UNROLLED_BY_TWO_PATH(i, ITEM_LIST_COUNT);
    }
    return 5;
}

// The same for the clock, in one of four ways; the way 2 only gives it the length of the day.
void HudClock_Show(PTR(HudState) self, u8 shown, s32 way)
{
    switch (GC_PATH_SWITCH(way, clock_way_path)) {
    case 0:
        if (GC_FALLS_THROUGH(shown))
            self->clock_request = HUD_SHOW_FIRST_WAY;
        else
            self->clock_request = HUD_HIDE_FIRST_WAY;
        break;
    case 1:
        if (GC_FALLS_THROUGH(shown))
            self->clock_request = HUD_SHOW_SECOND_WAY;
        else
            self->clock_request = HUD_HIDE_SECOND_WAY;
        break;
    case 2:
        self->day_length = DayLength();
        break;
    case 3:
        self->clock_request = HUD_SHOW_THIRD_WAY;
        self->next_day_length = DayLength();
        break;
    case 4:
        if (GC_FALLS_THROUGH(shown))
            self->clock_request = HUD_SHOW_LAST_WAY;
        else
            self->clock_request = HUD_HIDE_LAST_WAY;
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

// --- drawing --------------------------------------------------------------------------------------------------------

#if MENUCURSOR_DRAWS_SCAN_LINES
#define SCREEN_WIDTH 640.0f
#define SCREEN_HEIGHT 448
#define SCAN_LINE_DISTANCE 4.0f
#define SCAN_LINE_CLEAR 0x30303000u

// Darkens a line out of four of the whole screen; the lines go down by one pixel at each call, unless the game's
// word_8580 is not zero.
void HudState_DrawScanLines(PTR(HudState) self)
{
    f32 opacity = self->scan_line_opacity;

    if (GC_FALLS_THROUGH(opacity > 0.0f)) {
        DrawContext_Prepare(GC_ADDRESS_OF(MainGame), 0, 0);
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 1);
        CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 0);
        u32 alpha = FLOAT_TO_U32(GC_FMULS(255.0f, opacity));

        if (GC_FALLS_THROUGH(scan_line_offset_ready == 0)) {
            scan_line_offset = 0.0f;
            scan_line_offset_ready = 1;
        }
        if (GC_FALLS_THROUGH((s32)MainGame.word_8580 == 0)) {
            scan_line_offset = GC_FADDS(1.0f, scan_line_offset);
            if (GC_FALLS_THROUGH(scan_line_offset >= SCAN_LINE_DISTANCE))
                scan_line_offset = 0.0f;
        }
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_SUBTRACT, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THIN_LINE, GX_TO_ONE);
        u32 color = alpha | SCAN_LINE_CLEAR;
        s32 y = 0;
        while (GC_TAKEN(y < SCREEN_HEIGHT)) {
            f32 line_y = GC_FADDS((f32)y, scan_line_offset);
            DrawContext_DrawLine(GC_ADDRESS_OF(MainGame), 0, color, color, 0.0f, line_y, 0.0f, SCREEN_WIDTH, line_y,
                                 0.0f);
            ADVANCE_LINE(y, SCAN_LINE_DISTANCE);
        }
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THIN_LINE, GX_TO_ONE);
        for (s32 i = SCAN_LINE_HISTORY_COUNT - 1; i > 0; i--) // unrolled in the original: no branch
            scan_line_history[i] = scan_line_history[i - 1];
        scan_line_history[0] = 0.0f;
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THIN_LINE, GX_TO_ONE);
    }
}

#endif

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
