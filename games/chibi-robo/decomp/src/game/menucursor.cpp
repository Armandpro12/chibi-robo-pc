// What the screen shows over the game (game/menucursor.cpp): its clock, its gauge, a time, scan lines, the three
// InfoPoint objects (an icon and a number), and the windows of the menus.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menucursor_exports.cpp, which binds the unit's
// data and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the class
// InfoPoint from the game's type descriptors (RTTI), the functions and the other classes from what they were seen to do
// [hypothesis]: that a flag which is not zero shows and does not hide is [hypothesis] too. Written from the disassembly
// of both versions (the same code in US and PAL, but for the number of frames in a second).
#include "decomp/gcsrc.h"
#include "menucursor.h"
#include "main_game.h"
#include "xobjchr.h"

#if GC_ORIGINAL_COMPILER
// The functions menucursor_exports.cpp leaves out are compiled.
#define MENUCURSOR_DRAWS_INFO_POINT 1
#define MENUCURSOR_DRAWS_WINDOW 1
#define MENUCURSOR_DRAWS_SCAN_LINES 1
#define MENUCURSOR_DRAWS_TIMER 1

extern "C" {
void InfoPoint_Draw(InfoPoint* self);
void InfoPoint_Reset(InfoPoint* self, s32 kind);
void Window_Draw(u32 color, u32 frame_color, f32 centre_x, f32 top, f32 width, f32 height, f32 openness);
void HudGauge_Show(HudState* self, u8 shown, s32 way);
void HudClock_Show(HudState* self, u8 shown, s32 way);
void HudPanel_Show(HudState* self, u8 shown, s32 way);
void HudState_DrawScanLines(HudState* self);
void HudTimer_Draw(HudState* self);
void InfoPoint_SetThirdState2(void);
void HudState_GetIconPosition(HudState* self, f32* x, f32* y);
s32 InfoPoint_HideAll(void);
void HudState_Reset(HudState* self);

// Functions of other units, of the C library and of the SDK this unit calls.
void DrawContext_DrawTexture(CGame* game, CTexObj* texture, u32 top_left_color, u32 top_right_color,
                             u32 bottom_right_color, u32 bottom_left_color, f32 x, f32 y, f32 z, f32 width, f32 height,
                             f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawEllipse(CGame* game, s32 side_count, u32 centre_color, u32 edge_color, f32 x, f32 y, f32 z,
                             f32 size_x, f32 size_y, f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawQuad(CGame* game, u32 color_a, u32 color_b, u32 color_c, u32 color_d, f32 x_a, f32 y_a, f32 z_a,
                          f32 x_b, f32 y_b, f32 z_b, f32 x_c, f32 y_c, f32 z_c, f32 x_d, f32 y_d, f32 z_d);
void DrawContext_DrawVertices(CGame* game, u32 primitive, const Mtx34* view, const Vec* vertices, u32 color, s32 count);
void DrawContext_DrawLineStrip(CGame* game, const Vec* vertices, u32 color, s32 count);
void DrawContext_DrawLine(CGame* game, s32 first_choice, u32 first_color, u32 last_color, f32 first_x, f32 first_y,
                          f32 first_z, f32 last_x, f32 last_y, f32 last_z);
void DrawContext_Prepare(CGame* game, s32 first_choice, s32 second_choice);
void CGXTev_SetPreset(CGXTev* self, s32 preset);
void CGXPixel_SetLineWidth(CGXPixel* self, u8 width, s32 texture_offset);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
CTexObj* CTexObj_InitFromEntry(CTexObj* self, TextureEntry* entry, u32 color_table_id);
u16 GXGetTexObjWidth(const CTexObj* texture);
u16 GXGetTexObjHeight(const CTexObj* texture);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
f64 sin(f64 angle);
f64 cos(f64 angle);

extern const MenucursorConstants menucursor_constants;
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
// A copy of a texture, made by the assignment the original compiler adds.
#define COPY_TEXTURE(texture, source) ((texture) = *(source))
// A texture of the function, empty or made as the copy of another one.
#define LOCAL_TEXTURE(name) CTexObj name
#define LOCAL_TEXTURE_COPY(name, source) CTexObj name(*(source))
// The branches of the loops the original compiler makes: a copy, a loop unrolled by eight or by two.
#define COPY_LOOP_PATH(turns) ((void)0)
#define UNROLLED_BY_EIGHT_PATH(count) ((void)0)
#define UNROLLED_BY_TWO_PATH(turn, count) ((void)0)
#endif

// What the functions that draw textures share.
#if MENUCURSOR_DRAWS_INFO_POINT || MENUCURSOR_DRAWS_WINDOW || MENUCURSOR_DRAWS_TIMER
// The constructor of the local textures.
inline GC_CONSTRUCTOR_OF(CTexObj)
{
    GC_SET_VTABLE(CTexObj_vtable);
}

#endif

// Operations gcsrc.h has no name for, each with one rounding: a * c + b (fmadds), a * c - b (fmsubs), b - a * c
// (fnmsubs), the single quotient (fdivs); the opposite (fneg); a / 2 and a / 2 + b, which the original computes with
// 0.5 (the second one with one rounding); a product stored in its first factor; a whole number
// that a float is added to.
#if GC_ORIGINAL_COMPILER
#define HUD_FMADDS(a, c, b) ((a) * (c) + (b))
#define HUD_FMSUBS(a, c, b) ((a) * (c) - (b))
#define HUD_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define HUD_FDIVS(a, b) ((a) / (b))
#define HUD_FNEG(a) (-(a))
#define HUD_HALF(a) ((a) / 2.0f)
#define HUD_HALF_PLUS(a, b) ((a) / 2.0f + (b))
#define HUD_MULTIPLY(variable, factor) ((variable) *= (factor))
#define ADVANCE_LINE(line, distance) ((line) += (distance))
#else
#define HUD_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define HUD_FMSUBS(a, c, b) single_fmsubs((a), (c), (b))
#define HUD_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define HUD_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define HUD_FNEG(a) (static_cast<f32>(::gc::fp::fneg(a)))
#define HUD_HALF(a) GC_FMULS((a), 0.5f)
#define HUD_HALF_PLUS(a, b) HUD_FMADDS((a), 0.5f, (b))
#define HUD_MULTIPLY(variable, factor) ((variable) = GC_FMULS((variable), (factor)))
#define ADVANCE_LINE(line, distance) ((line) = GC_FCTIWZ(GC_FADDS((f32)(line), (distance))))
#endif

// The number of frames in a second: a variable of the European version.
#if VERSION == 1
#if GC_ORIGINAL_COMPILER
extern s32 frames_per_second;
#endif
#define FRAMES_PER_SECOND frames_per_second
#else
#define FRAMES_PER_SECOND 60
#endif

#define HUD_PANEL_HIDDEN_OFFSET (-52.0f)

// Values of the graphics library.
enum {
    GX_BM_BLEND = 1,
    GX_BM_SUBTRACT = 3,
    GX_BL_SRCALPHA = 4,
    GX_BL_INVSRCALPHA = 5,
    GX_LO_SET = 15,
    GX_NEVER = 0,
    GX_LESS = 1,
    GX_LEQUAL = 3,
    GX_ALWAYS = 7,
    GX_TO_ONE = 5,
    GX_TRIANGLEFAN = 0xA0
};
// The presets of a combiner stage: the texture times the colour, the colour alone.
enum { GX_MODULATE = 0, GX_PASSCLR = 4 };

#define THIN_LINE 12
#define THICK_LINE 18

// What the functions that draw textures share: the display's textures, by number.
#if MENUCURSOR_DRAWS_INFO_POINT || MENUCURSOR_DRAWS_WINDOW || MENUCURSOR_DRAWS_TIMER
enum {
    TEXTURE_WINDOW_FRAME = 114,
    TEXTURE_DIGITS = 125, // ten digits, one under the other
    TEXTURE_TIME_MARKS = 129,
    TEXTURE_LINE_END = 155
};

// Makes the texture `number` of the display's file; the next call uses the same object.
static inline PTR(CTexObj) DisplayTexture(s32 number)
{
    return CTexObj_InitFromEntry(GC_ADDRESS_OF(MainGame.display_textures.texture),
                                 GC_PTR_CAST(TextureTable, MainGame.display_textures.buffer)->entries + number, 0);
}

#define TEXTURE_WIDTH(texture) ((f32)GXGetTexObjWidth(GC_ADDRESS_OF(texture)))
#define TEXTURE_HEIGHT(texture) ((f32)GXGetTexObjHeight(GC_ADDRESS_OF(texture)))
// The height of one digit of TEXTURE_DIGITS.
#define DIGIT_HEIGHT(texture) ((f32)(GXGetTexObjHeight(GC_ADDRESS_OF(texture)) / 10))

static inline f32 PowerOfTen(s32 exponent)
{
    f32 power = 1.0f;
    UNROLLED_BY_EIGHT_PATH(exponent);
    for (s32 i = 0; i < exponent; i++)
        HUD_MULTIPLY(power, 10.0f);
    return power;
}

// The same, as the digits' loops compute it: with one more test of the exponent.
static inline f32 DigitUnit(s32 place)
{
    f32 unit = 1.0f;
    if (GC_FALLS_THROUGH(place > 0)) {
        UNROLLED_BY_EIGHT_PATH(place);
        for (s32 i = 0; i < place; i++)
            HUD_MULTIPLY(unit, 10.0f);
    }
    return unit;
}

// Shows only the digit `digit` of TEXTURE_DIGITS.
static inline void SelectDigit(CTexObj& texture, s32 digit)
{
    PSMTXTrans(GC_ADDRESS_OF(texture.matrices[0]), 0.0f, GC_FMULS(0.1f, (f32)digit), 0.0f);
    texture.reset_word = 1;
}

static inline void SelectDigitHeight(CTexObj& texture)
{
    PSMTXScale(GC_ADDRESS_OF(texture.matrices[1]), 1.0f, 0.1f, 1.0f);
    texture.reset_word = 1;
}

// Draws a texture upright, its upper corners in one colour and the lower ones in another.
static inline void DrawFlat(CTexObj& texture, u32 top_color, u32 bottom_color, f32 x, f32 y, f32 width, f32 height)
{
    DrawContext_DrawTexture(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(texture), top_color, top_color, bottom_color,
                            bottom_color, x, y, 0.0f, width, height, 0.0f, 0.0f, 0.0f);
}

#endif

#if MENUCURSOR_DRAWS_INFO_POINT
#define ARC_POINT_COUNT 65
struct ArcPoints {
    Vec points[ARC_POINT_COUNT];
};

#define INFO_DIGIT_COUNT 7
// The sizes are whole numbers of pixels at this scale: the products are the original's constants, to the last bit.
#define INFO_SCALE 1.2f
#define INFO_COLUMN_GAP (3.0f * INFO_SCALE) // two digits overlap by this much
#define GREY_CLEAR 0xC8C8C800u // the opacity is the last byte of a colour

// Draws an arc that turns around the icon, the line that goes on from it with its end, the icon, then the digits of the
// number, from the last one.
void InfoPoint_Draw(PTR(InfoPoint) self)
{
    f32 opacity = GC_FMULS(self->opacity, hud_opacity);

    if (GC_FALLS_THROUGH(opacity > 0.0f)) {
        LOCAL_TEXTURE(texture);
        GC_GUEST_LOCAL(ArcPoints, arc);
        s32 digit_count = 1;
        f32 arc_x = self->arc_place.x;
        f32 arc_y = self->arc_place.y;
        f32 digits_x = self->digits_place.x;
        f32 icon_x = self->icon_place.x;
        s32 i;

        while (true) {
            if (GC_TAKEN(GC_FCTIWZ(HUD_FDIVS(self->value, PowerOfTen(digit_count))) == 0))
                break;
            digit_count++;
        }

        f32 centre_y = GC_FSUBS(arc_y, 6.0f * INFO_SCALE);
        f32 radius = 12.0f * INFO_SCALE;
        for (i = 0; i < ARC_POINT_COUNT; i++) {
            f32 angle = HUD_FMSUBS(0.09817477f, (f32)i, 1.5707964f);
            f32 sine = GC_FRSP(sin(angle));
            f32 cosine = HUD_FNEG(GC_FRSP(cos(angle)));

            arc.points[i].Set(HUD_FMADDS(sine, radius, arc_x), HUD_FMADDS(cosine, radius, centre_y), 0.0f);
            (void)GC_TAKEN(i + 1 < ARC_POINT_COUNT);
        }
        f32 opacity_255 = GC_FMULS(255.0f, opacity);
        u32 line_color = FLOAT_TO_U32(opacity_255);
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THICK_LINE, GX_TO_ONE);
        DrawContext_DrawLineStrip(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(arc.points[0]), line_color, ARC_POINT_COUNT);
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THIN_LINE, GX_TO_ONE);

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_DIGITS));
        f32 column_width = GC_FMULS(INFO_SCALE, TEXTURE_WIDTH(texture));
        self->full_line_length = HUD_FMADDS((f32)digit_count, GC_FSUBS(column_width, INFO_COLUMN_GAP), 34.0f);
        f32 line_y = GC_FADDS(centre_y, radius);
        arc.points[0].x = arc_x;
        arc.points[0].y = line_y;
        arc.points[1].x = GC_FADDS(arc_x, self->line_length);
        arc.points[1].y = line_y;
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THICK_LINE, GX_TO_ONE);
        DrawContext_DrawLineStrip(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(arc.points[0]), line_color, 2);
        CGXPixel_SetLineWidth(MainGame.pixel_settings, THIN_LINE, GX_TO_ONE);

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_LINE_END));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        {
            u16 width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            u16 height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            u32 color = line_color | GREY_CLEAR;
            DrawFlat(texture, color, color, arc.points[1].x, arc.points[1].y, GC_FMULS((f32)width, INFO_SCALE),
                     GC_FMULS((f32)height, INFO_SCALE));
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);

        COPY_TEXTURE(texture, DisplayTexture(self->texture));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        {
            f32 width = GC_FMULS(0.8f, TEXTURE_WIDTH(texture));
            f32 height = GC_FMULS(0.8f, TEXTURE_HEIGHT(texture));
            f32 icon_y = GC_FSUBS(arc_y, 9.0f);

            if (GC_FALLS_THROUGH(self->kind == INFO_POINT_HIGH)) {
                u32 color = FLOAT_TO_U32(GC_FMULS(opacity_255, self->icon_opacity)) | GREY_CLEAR;
                DrawFlat(texture, color, color, icon_x, GC_FADDS(4.0f, icon_y), width, height);
            } else {
                u32 color = FLOAT_TO_U32(GC_FMULS(opacity_255, self->icon_opacity)) | GREY_CLEAR;
                DrawFlat(texture, color, color, icon_x, icon_y, width, height);
            }
        }

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_DIGITS));
        f32 last_digit_x = GC_FSUBS(digits_x, 12.0f);
        f32 digits_y = GC_FSUBS(arc_y, 4.0f);
        f32 digit_width = GC_FMULS(INFO_SCALE, TEXTURE_WIDTH(texture));
        f32 digit_height = GC_FMULS(INFO_SCALE, DIGIT_HEIGHT(texture));
        SelectDigitHeight(texture);

        u8 alpha = (u8)GC_FCTIWZ(opacity_255);
        f32 all_digits_width = GC_FMULS(7.0f, digit_width);
        f32 number_x = HUD_FMSUBS((f32)digit_count, GC_FSUBS(digit_width, INFO_COLUMN_GAP), 98.0f * INFO_SCALE);
        u32 top_color;
        u32 bottom_color;
        for (i = 0; i < INFO_DIGIT_COUNT; i++) {
            s32 left_digits = GC_FCTIWZ(HUD_FDIVS(self->value, DigitUnit(i)));

            if (GC_TAKEN(i == 0) || GC_FALLS_THROUGH(left_digits != 0)) {
                SelectDigit(texture, left_digits % 10);
                CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
                switch (GC_PATH_SWITCH(self->kind, info_point_kind_path)) {
                case INFO_POINT_HIGH:
                    top_color = alpha | 0xCECEFF00u;
                    bottom_color = alpha | 0xE037EE00u;
                    break;
                case INFO_POINT_MIDDLE:
                    top_color = alpha | 0xEFEBC500u;
                    bottom_color = alpha | 0xEDA83600u;
                    break;
                case INFO_POINT_LOW:
                    top_color = alpha | 0xCECEFF00u;
                    bottom_color = alpha | 0x5959FF00u;
                    break;
                }
                DrawFlat(texture, top_color, bottom_color,
                         GC_FADDS(number_x, GC_FADDS(all_digits_width,
                                                     HUD_FNMSUBS((f32)i, GC_FSUBS(digit_width, INFO_COLUMN_GAP),
                                                                 last_digit_x))),
                         GC_FSUBS(digits_y, 2.0f), digit_width, digit_height);
                CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
            }
            (void)GC_TAKEN(i + 1 < INFO_DIGIT_COUNT);
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    }
}

#endif

// Where the lowest part of the display goes, at most 418 - 64.
static inline f32 LowestPlace()
{
    f32 bottom = HUD_HALF_PLUS(MainGame.display_height, MainGame.display_centre_y);
    return GC_FSUBS(GC_FALLS_THROUGH(bottom >= 418.0f) ? 418.0f : bottom, 64.0f);
}

#define INFO_POINT_HIDDEN_X (-220.0f)
#define INFO_POINT_DISTANCE 40.0f

// The first state of an InfoPoint: hidden, out of the screen, at the height of its kind.
void InfoPoint_Reset(PTR(InfoPoint) self, s32 kind)
{
    self->kind = kind;
    self->word_18 = 0;
    self->word_8 = 0;
    self->word_c = 0;
    self->word_10 = 0;
    self->opacity = 0.0f;
    self->arc_place.x = INFO_POINT_HIDDEN_X;
    self->arc_target.x = INFO_POINT_HIDDEN_X;
    self->digits_place.x = INFO_POINT_HIDDEN_X;
    self->digits_target.x = INFO_POINT_HIDDEN_X;
    self->icon_place.x = INFO_POINT_HIDDEN_X;
    self->icon_target.x = INFO_POINT_HIDDEN_X;
    self->value = 0.0f;
    self->float_20 = 0.0f;
    self->line_length = 0.0f;
    self->full_line_length = 0.0f;
    self->shown = 0;
    self->byte_75 = 0;
    switch (GC_PATH_SWITCH(self->kind, info_point_kind_path)) {
    case INFO_POINT_HIGH:
        self->texture = self->kind;
        self->arc_place.y = GC_FSUBS(LowestPlace(), INFO_POINT_DISTANCE);
        self->arc_target.y = GC_FSUBS(LowestPlace(), INFO_POINT_DISTANCE);
        break;
    case INFO_POINT_MIDDLE:
        self->texture = self->kind;
        self->arc_place.y = LowestPlace();
        self->arc_target.y = LowestPlace();
        break;
    case INFO_POINT_LOW:
        self->texture = self->kind;
        self->arc_place.y = GC_FADDS(INFO_POINT_DISTANCE, LowestPlace());
        self->arc_target.y = GC_FADDS(INFO_POINT_DISTANCE, LowestPlace());
        break;
    }
    self->state = 0;
    self->icon_opacity = 0.0f;
    self->word_80 = 0;
}

// --- windows --------------------------------------------------------------------------------------------------------

#if MENUCURSOR_DRAWS_WINDOW
#define WINDOW_CORNER 8.0f       // from the outline to the centre of the disc of a corner
#define WINDOW_CORNER_SIZE 16.0f // that disc
#define WINDOW_SHADOW_DISTANCE 9.0f
#define WINDOW_MASK_Z (-1.0f)
#define WINDOW_MASK_COLOR 0xFF000000u

static inline void DrawCorner(u32 color, f32 x, f32 y)
{
    DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 16, color, color, x, y, 0.0f, WINDOW_CORNER_SIZE,
                            WINDOW_CORNER_SIZE, 0.0f, 0.0f, 0.0f);
}

static inline void DrawOutline(WindowOutline& outline, u32 color)
{
    DrawContext_DrawVertices(GC_ADDRESS_OF(MainGame), GX_TRIANGLEFAN,
                             GC_ADDRESS_OF(MainGame.current_camera->view_matrix), GC_ADDRESS_OF(outline.points[0]),
                             color, WINDOW_OUTLINE_COUNT);
}

// Sets the depth of a rectangle that holds the window and its shadow.
static inline void DrawWindowMask(f32 left, f32 top, f32 right, f32 bottom)
{
    DrawContext_DrawQuad(GC_ADDRESS_OF(MainGame), WINDOW_MASK_COLOR, WINDOW_MASK_COLOR, WINDOW_MASK_COLOR,
                         WINDOW_MASK_COLOR, left, top, WINDOW_MASK_Z, right, top, WINDOW_MASK_Z, right, bottom,
                         WINDOW_MASK_Z, left, bottom, WINDOW_MASK_Z);
}

static inline void SetPoint(WindowOutline& outline, s32 i, f32 x, f32 y)
{
    Vec point = menucursor_constants.outline_points.points[i];
    point.x = x;
    point.y = y;
    outline.points[i] = point;
}

static inline f32 NotNegative(f32 value)
{
    if (GC_FALLS_THROUGH(value < 0.0f))
        value = 0.0f;
    return value;
}

// Draws a window of the menus: its inside with round corners, the same shape again as its shadow, then the eight
// textured parts of its frame. `openness` goes from 0 to 1 while the window opens: its sides then swing by up to 4
// pixels, and the shadow gets its opacity.
void Window_Draw(u32 color, u32 frame_color, f32 centre_x, f32 top, f32 width, f32 height, f32 openness)
{
    f32 angle = GC_FMULS(4.712389f, GC_FSUBS(1.0f, openness));
    f32 swing_x = GC_FMULS(4.0f, GC_FRSP(sin(angle)));
    f32 swing_y = GC_FMULS(4.0f, GC_FRSP(sin(angle)));
    f32 half_width = HUD_HALF(width);
    f32 left = GC_FSUBS(GC_FSUBS(GC_FSUBS(centre_x, half_width), 40.0f), swing_x);
    f32 right = GC_FADDS(swing_x, GC_FADDS(40.0f, GC_FADDS(centre_x, half_width)));
    f32 upper = GC_FSUBS(GC_FSUBS(top, 8.0f), swing_y);
    f32 lower = GC_FADDS(swing_y, GC_FADDS(8.0f, GC_FADDS(top, height)));

    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 1);
    f32 mask_bottom = GC_FADDS(WINDOW_SHADOW_DISTANCE, GC_FADDS(8.0f, lower));
    f32 mask_right = GC_FADDS(WINDOW_SHADOW_DISTANCE, GC_FADDS(8.0f, right));
    DrawWindowMask(GC_FSUBS(left, 8.0f), GC_FSUBS(upper, 8.0f), mask_right, mask_bottom);

    GC_GUEST_LOCAL(WindowOutline, outline);
    outline = menucursor_constants.outline;
    COPY_LOOP_PATH(15); // two words at each turn
    f32 inner_left = GC_FADDS(1.0f, left);
    f32 inner_top = GC_FADDS(1.0f, upper);
    f32 inner_right = GC_FSUBS(right, 1.0f);
    f32 inner_bottom = GC_FSUBS(lower, 1.0f);
    f32 corner_top = GC_FADDS(WINDOW_CORNER, inner_top);
    f32 corner_left = GC_FADDS(WINDOW_CORNER, inner_left);
    f32 corner_right = GC_FSUBS(inner_right, WINDOW_CORNER);
    f32 corner_bottom = GC_FSUBS(inner_bottom, WINDOW_CORNER);
    SetPoint(outline, 0, centre_x, top);
    SetPoint(outline, 1, inner_left, corner_top);
    SetPoint(outline, 2, corner_left, inner_top);
    SetPoint(outline, 3, corner_right, inner_top);
    SetPoint(outline, 4, inner_right, corner_top);
    SetPoint(outline, 5, inner_right, corner_bottom);
    SetPoint(outline, 6, corner_right, inner_bottom);
    SetPoint(outline, 7, corner_left, inner_bottom);
    SetPoint(outline, 8, inner_left, corner_bottom);
    SetPoint(outline, 9, inner_left, corner_top);
    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 1);
    DrawOutline(outline, color);
    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_LESS, 1);
    DrawCorner(color, corner_left, corner_top);
    DrawCorner(color, corner_right, corner_top);
    DrawCorner(color, corner_left, corner_bottom);
    DrawCorner(color, corner_right, corner_bottom);

    u32 shadow_color = FLOAT_TO_U32(GC_FMULS(64.0f, openness));
    for (s32 i = 0; i < WINDOW_OUTLINE_COUNT; i++) { // unrolled in the original: no branch
        outline.points[i].x = GC_FADDS(outline.points[i].x, WINDOW_SHADOW_DISTANCE);
        outline.points[i].y = GC_FADDS(outline.points[i].y, WINDOW_SHADOW_DISTANCE);
    }
    DrawOutline(outline, shadow_color);
    corner_left = GC_FADDS(WINDOW_CORNER, GC_FADDS(1.0f, GC_FADDS(WINDOW_SHADOW_DISTANCE, left)));
    corner_top = GC_FADDS(WINDOW_CORNER, GC_FADDS(1.0f, GC_FADDS(WINDOW_SHADOW_DISTANCE, upper)));
    DrawCorner(shadow_color, corner_left, corner_top);
    corner_right = GC_FSUBS(GC_FSUBS(GC_FADDS(WINDOW_SHADOW_DISTANCE, right), 1.0f), WINDOW_CORNER);
    DrawCorner(shadow_color, corner_right, corner_top);
    corner_bottom = GC_FSUBS(GC_FSUBS(GC_FADDS(WINDOW_SHADOW_DISTANCE, lower), 1.0f), WINDOW_CORNER);
    DrawCorner(shadow_color, corner_left, corner_bottom);
    DrawCorner(shadow_color, corner_right, corner_bottom);

    LOCAL_TEXTURE_COPY(texture, DisplayTexture(TEXTURE_WINDOW_FRAME));
    f32 texture_width = TEXTURE_WIDTH(texture);
    f32 texture_height = TEXTURE_HEIGHT(texture);
    f32 side_width = NotNegative(GC_FSUBS(GC_FSUBS(right, left), 128.0f));
    f32 side_height = NotNegative(GC_FSUBS(GC_FSUBS(lower, upper), 64.0f));

    // The corners and the sides, clockwise or not; only the numbers that depend on the window are given here.
    WindowFrame frame = menucursor_constants.frame;
    COPY_LOOP_PATH(32);
    f32 left_x = GC_FSUBS(GC_FADDS(32.0f, left), 3.0f);
    f32 right_x = GC_FADDS(3.0f, GC_FSUBS(right, 32.0f));
    f32 upper_y = GC_FADDS(8.0f, GC_FSUBS(GC_FADDS(16.0f, upper), 10.0f));
    f32 lower_y = GC_FADDS(10.0f, GC_FSUBS(lower, 16.0f));
    f32 middle_y = GC_FADDS(4.0f, HUD_HALF_PLUS(height, top));
    frame.parts[0].x = left_x;
    frame.parts[0].y = upper_y;
    frame.parts[1].texture_scale_x = HUD_FDIVS(1.0f, texture_width);
    frame.parts[1].x = centre_x;
    frame.parts[1].y = upper_y;
    frame.parts[1].width = GC_FADDS(6.0f, side_width);
    frame.parts[2].x = right_x;
    frame.parts[2].y = upper_y;
    frame.parts[3].texture_scale_y = HUD_FDIVS(1.0f, texture_height);
    frame.parts[3].x = left_x;
    frame.parts[3].y = middle_y;
    frame.parts[3].height = GC_FSUBS(GC_FADDS(20.0f, side_height), 8.0f);
    frame.parts[4].texture_scale_y = HUD_FDIVS(1.0f, texture_height);
    frame.parts[4].x = right_x;
    frame.parts[4].y = middle_y;
    frame.parts[4].height = GC_FSUBS(GC_FADDS(20.0f, side_height), 8.0f);
    frame.parts[5].x = left_x;
    frame.parts[5].y = lower_y;
    frame.parts[6].texture_scale_x = HUD_FDIVS(1.0f, texture_width);
    frame.parts[6].x = centre_x;
    frame.parts[6].y = lower_y;
    frame.parts[6].width = GC_FADDS(6.0f, side_width);
    frame.parts[7].x = right_x;
    frame.parts[7].y = lower_y;

    CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_LESS, 1);
    for (s32 i = 0; i < WINDOW_FRAME_PART_COUNT; i++) {
        const WindowFramePart& part = frame.parts[i];

        PSMTXTrans(GC_ADDRESS_OF(texture.matrices[0]), part.texture_x, part.texture_y, 0.0f);
        texture.reset_word = 1;
        PSMTXScale(GC_ADDRESS_OF(texture.matrices[1]), part.texture_scale_x, part.texture_scale_y, 1.0f);
        texture.reset_word = 1;
        DrawContext_DrawTexture(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(texture), frame_color, frame_color, frame_color,
                                frame_color, part.x, part.y, 1.0f, part.width, part.height, 0.0f, 0.0f, 0.0f);
        (void)GC_TAKEN(i + 1 < WINDOW_FRAME_PART_COUNT);
    }
    CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 1);
    DrawWindowMask(GC_FSUBS(left, 8.0f), GC_FSUBS(upper, 8.0f), mask_right, mask_bottom);
    CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_LEQUAL, 0);
}

#endif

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

#if MENUCURSOR_DRAWS_TIMER
#define TIMER_DIGIT_COUNT 6 // two for each of the minutes, the seconds and the hundredths
#define TIMER_HUNDREDTH_DIGITS 2 // smaller than the others
#define TIMER_COLUMN_GAP 3.6f // two digits overlap by this much

// Writes a time given in frames: the hundredths from the right, then the seconds and the minutes, and what separates
// them. The first digit of the minutes is not written when it is zero.
void HudTimer_Draw(PTR(HudState) self)
{
    f32 opacity = GC_FMULS(self->timer_opacity, hud_opacity);
    LOCAL_TEXTURE(texture);

    if (GC_FALLS_THROUGH(opacity > 0.0f)) {
        u32 alpha = FLOAT_TO_U32(GC_FMULS(255.0f, opacity));
        u32 top_color = alpha | 0xEFEBC500u;
        u32 bottom_color = alpha | 0xEDA83600u;
        f32 frames = self->timer_frames;
        s32 whole_frames = GC_FCTIWZ(frames);
        f32 seconds = HUD_FDIVS(frames, (f32)FRAMES_PER_SECOND);
        s32 hundredths = whole_frames % FRAMES_PER_SECOND * 100 / FRAMES_PER_SECOND;

        // The time stops at 99 minutes, 59 seconds and 99 hundredths.
        if (GC_FALLS_THROUGH(frames >= (f32)(FRAMES_PER_SECOND * 6000 - 1)))
            hundredths = 99;
        f32 minutes = (f32)GC_FCTIWZ(HUD_FDIVS(seconds, 60.0f));
        f32 time = GC_FADDS((f32)hundredths,
                            HUD_FMADDS(6000.0f, minutes, (f32)(GC_FCTIWZ(seconds) % 60 * 100)));
        f32 number = HUD_FMADDS(10000.0f, (f32)GC_FCTIWZ(HUD_FDIVS(time, 6000.0f)), (f32)(GC_FCTIWZ(time) % 6000));

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_DIGITS));
        f32 width = GC_FMULS(1.8f, TEXTURE_WIDTH(texture));
        f32 height = GC_FMULS(1.8f, DIGIT_HEIGHT(texture));
        f32 small_width = GC_FMULS(0.7f, GC_FMULS(1.8f, TEXTURE_WIDTH(texture)));
        f32 small_height = GC_FMULS(0.7f, GC_FMULS(1.8f, DIGIT_HEIGHT(texture)));
        SelectDigitHeight(texture);
        f32 all_digits_width = GC_FMULS(7.0f, width);

        for (s32 i = 0; i < TIMER_DIGIT_COUNT; i++) {
            s32 digit = GC_FCTIWZ(HUD_FDIVS(number, DigitUnit(i))) % 10;
            SelectDigit(texture, digit);
            CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);

            f32 shift = 0.0f;
            if (GC_FALLS_THROUGH(i == 0))
                shift = -7.2f;
            else if (GC_FALLS_THROUGH(i == 1))
                shift = -1.8f;
            else if (GC_TAKEN(i == 4) || GC_FALLS_THROUGH(i == 5))
                shift = -9.0f;

            if (GC_TAKEN(i != TIMER_DIGIT_COUNT - 1) || GC_FALLS_THROUGH(digit != 0)) {
                if (GC_FALLS_THROUGH(i < TIMER_HUNDREDTH_DIGITS)) {
                    DrawFlat(texture, top_color, bottom_color,
                             GC_FADDS(shift, GC_FSUBS(GC_FADDS(all_digits_width,
                                                               HUD_FNMSUBS((f32)i, GC_FSUBS(width, TIMER_COLUMN_GAP),
                                                                           372.0f)),
                                                      14.4f)),
                             75.6f, small_width, small_height);
                } else {
                    DrawFlat(texture, top_color, bottom_color,
                             GC_FADDS(shift, GC_FSUBS(GC_FADDS(all_digits_width,
                                                               HUD_FNMSUBS((f32)i, GC_FSUBS(width, TIMER_COLUMN_GAP),
                                                                           372.0f)),
                                                      14.4f)),
                             72.0f, width, height);
                }
                CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
            }
            (void)GC_TAKEN(i + 1 < TIMER_DIGIT_COUNT);
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_TIME_MARKS));
        u16 marks_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
        u16 marks_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        DrawFlat(texture, top_color, bottom_color, 472.8f, 72.9f, GC_FMULS(0.6f, GC_FMULS((f32)marks_width, 1.8f)),
                 GC_FMULS(0.6f, GC_FMULS((f32)marks_height, 1.8f)));
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    }
}

#endif

void InfoPoint_SetThirdState2(void)
{
    info_point_c.state = 2;
}

// Where the icon of the highest InfoPoint is drawn; each of the two pointers may be null. The original does not read
// `self`.
void HudState_GetIconPosition(PTR(HudState) self, PTR(BE(f32)) x, PTR(BE(f32)) y)
{
    f32 icon_y = GC_FSUBS(GC_FSUBS(LowestPlace(), INFO_POINT_DISTANCE), 9.0f);

    (void)self;
    if (GC_FALLS_THROUGH(x != NULL))
        *x = 60.0f;
    if (GC_FALLS_THROUGH(y != NULL))
        *y = icon_y;
}

// Returns 1, as the other first steps of the game's start [hypothesis].
s32 InfoPoint_HideAll(void)
{
    info_point_b.shown = 0;
    info_point_a.shown = 0;
    info_point_c.shown = 0;
    return 1;
}

// --- first state ----------------------------------------------------------------------------------------------------

// Gives a field its first value, through the copy the original makes.
static inline void SetVec(Vec& vec, const Vec& value)
{
    Vec copy = value;
    vec.CopyFrom(copy);
}

// Slot 2 of CGame calls it: nothing is shown, the three InfoPoint objects are hidden.
void HudState_Reset(PTR(HudState) self)
{
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(self->part_a), Reset)();
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(self->part_b), Reset)();
    self->vec_a8.x = 0.0f;
    self->vec_a8.y = 0.0f;
    self->vec_a8.z = 0.0f;
    self->float_140 = 0.0f;
    self->float_144 = 0.0f;
    self->word_98 = 0;
    self->word_9c = 0;
    self->word_a0 = 0;
    self->word_a4 = 0;
    self->word_b4 = 0;
    self->float_1d4 = 0.0f;
    self->word_b8 = 0;
    self->word_17c = 0;
    self->word_180 = 0;
    GC_CALL(InfoPoint_Reset)(GC_ADDRESS_OF(info_point_b), INFO_POINT_HIGH);
    GC_CALL(InfoPoint_Reset)(GC_ADDRESS_OF(info_point_a), INFO_POINT_MIDDLE);
    GC_CALL(InfoPoint_Reset)(GC_ADDRESS_OF(info_point_c), INFO_POINT_LOW);
    InfoPoint_HideAll();

    self->panel_request = 0;
    self->float_c0 = 0.0f;
    self->float_c4 = 0.0f;
    self->panel_offset = 0.0f;
    SetVec(self->vec_128, menucursor_constants.vec_128);
    self->clock_request = 0;
    self->float_14c = 0.0f;
    self->word_150 = 0;
    self->word_154 = 0;
    self->byte_158 = 0;
    SetVec(self->vec_170, menucursor_constants.vec_170);
    self->float_16c = 1.0f;
    self->word_188 = 0;
    self->float_18c = 0.0f;
    SetVec(self->vec_190, menucursor_constants.vec_190);
    self->word_19c = 0;
    self->gauge_request = 0;
    self->float_1a4 = 0.0f;
    SetVec(self->vec_1a8, menucursor_constants.vec_1a8);
    self->word_1b4 = 0;
    self->timer_opacity = 0.0f;
    self->timer_frames = 0.0f;
    self->byte_1c0 = 0;
    self->word_1c4 = 0;
    self->scan_line_opacity = 0.0f;
    self->float_1cc = 0.0f;
    self->word_184 = 0;
    self->word_1d0 = 0;
    self->float_cc = 0.0f;
    self->float_d0 = 0.0f;
    self->word_d4 = 0;
    self->word_d8 = 0;
    self->float_dc = 1.4f;
    f32 difference = GC_FSUBS(self->float_cc, self->float_d0);
    for (s32 i = 0; i < HUD_CURSOR_COUNT; i++) { // unrolled in the original: no branch
        self->floats_e0[i] = 0.0f;
        self->words_f0[i] = 0;
        self->bytes_100[i] = 0;
        self->floats_104[i] = difference;
        self->floats_114[i] = 0.0f;
    }
    self->byte_124 = 0;
    self->byte_134 = 0;
    self->float_138 = 0.0f;
    self->float_13c = 0.0f;
    hud_opacity = 1.0f;
    self->day_length = 5;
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
