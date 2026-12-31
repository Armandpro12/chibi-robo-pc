// The game's menus (game/menu.cpp): the first values of three of them, the most recent of three dates, the frame, the
// time and the numbers they show, a text, a flag, the copy of a texture.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through menu_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: the classes
// from the game's type descriptors (RTTI), the functions from what they were seen to do [hypothesis]. Written from the
// disassembly of both versions (identical code in US and PAL, but for the places of two fields of MainGame).
#include "decomp/gcsrc.h"
#include "menu.h"

#if GC_ORIGINAL_COMPILER
// The function menu_exports.cpp leaves out is compiled.
#define MENU_DRAWS_FRAME 1

extern "C" {
void MenuStageSelect_Init(MenuStageSelect* self);
s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third);
void Menu_DrawFrame(f32 opacity);
void Menu_DrawTime(s32 icon, s32 hours, s32 minutes, f32 x, f32 y, f32 opacity, f32 slide);
void Menu_DrawNumber(s32 icon, s32 number, f32 x, f32 y, f32 opacity, f32 slide);
void MenuSave_Reset(MenuSave* self);
void MenuSave_Init(MenuSave* self);
const char* Menu_GetText(s32 index);
s32 MenuRecord_StateIsNotOne(const MenuRecord* self);
void MenuRecord_Reset(MenuRecord* self);
CTexObj* __as__7CTexObjFRC7CTexObj(CTexObj* self, const CTexObj* other);
void MenuPC_Init(MenuPC* self);
s32 Menu_IsFileFlagSet(void);

// Functions of other units, of the C library and of the SDK this unit calls.
const char* Globals_GetText(s32 index);
u32 Globals_GetSection4CValue(s32 index);
void DrawContext_DrawTexture(CGame* game, CTexObj* texture, u32 top_left_color, u32 top_right_color,
                             u32 bottom_right_color, u32 bottom_left_color, f32 x, f32 y, f32 z, f32 width, f32 height,
                             f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawColoredVertices(CGame* game, u32 primitive, const Mtx34* view, const ColoredVertex* vertices,
                                     s32 count);
void DrawContext_DrawLine(CGame* game, s32 first_choice, u32 first_color, u32 last_color, f32 first_x, f32 first_y,
                          f32 first_z, f32 last_x, f32 last_y, f32 last_z);
void CGXTev_SetPreset(CGXTev* self, s32 preset);
CTexObj* CTexObj_InitFromEntry(CTexObj* self, TextureEntry* entry, u32 color_table_id);
u16 GXGetTexObjWidth(const CTexObj* texture);
u16 GXGetTexObjHeight(const CTexObj* texture);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
f64 sin(f64 angle);

extern const MenuConstants menu_constants;
extern CGame MainGame;
extern MenuFlags menu_flags;
}

// How far the texts of a menu slide in from the side.
f32 menu_slide_distance = 10.0f;

// The bdnz of a copy the original compiler makes with a loop (marked by the companion).
#define COPY_LOOP_PATH(turns) ((void)0)
// The branches of a loop the original compiler unrolled by eight.
#define UNROLLED_BY_EIGHT_PATH(count) ((void)0)
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
// A texture of the function, empty.
#define LOCAL_TEXTURE(name) CTexObj name
#endif

// Operations gcsrc.h has no name for, each with one rounding: a * c + b (fmadds), a * c - b (fmsubs), b - a * c
// (fnmsubs), the single quotient (fdivs); a product stored in its first factor.
#if GC_ORIGINAL_COMPILER
#define MENU_FMADDS(a, c, b) ((a) * (c) + (b))
#define MENU_FMSUBS(a, c, b) ((a) * (c) - (b))
#define MENU_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define MENU_FDIVS(a, b) ((a) / (b))
#define MENU_MULTIPLY(variable, factor) ((variable) *= (factor))
#else
#define MENU_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define MENU_FMSUBS(a, c, b) single_fmsubs((a), (c), (b))
#define MENU_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define MENU_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define MENU_MULTIPLY(variable, factor) ((variable) = GC_FMULS((variable), (factor)))
#endif

// Slot 0 of the vtable: in the middle of the screen.
void MenuStageSelect_Init(PTR(MenuStageSelect) self)
{
    InitMenuPlace(self);
}

// Which of three dates is the latest: 0, 1 or 2. Two equal dates: the first one, except that the third one must be
// earlier than the second or equal to it to lose.
s32 Menu_IndexOfLatest(s64 first, s64 second, s64 third)
{
    if (GC_FALLS_THROUGH(first >= second)) {
        if (GC_FALLS_THROUGH(first >= third))
            return 0;
        return 2;
    }
    if (GC_FALLS_THROUGH(second >= third))
        return 1;
    return 2;
}

// --- what the menus draw --------------------------------------------------------------------------------------------

#include "display_texture.h"

// The constructor of the local textures.
inline GC_CONSTRUCTOR_OF(CTexObj)
{
    GC_SET_VTABLE(CTexObj_vtable);
}

enum { GX_TRIANGLEFAN = 0xA0 }; // of the graphics library
// The presets of a combiner stage: the texture times the colour, the colour alone.
enum { GX_MODULATE = 0, GX_PASSCLR = 4 };

#define WHITE_CLEAR 0xFFFFFF00u // the opacity is the last byte of a colour
#define GREY_CLEAR 0xC8C8C800u
#define DIGIT_TOP_CLEAR 0xEFEBC500u
#define DIGIT_BOTTOM_CLEAR 0xEDA83600u

#if MENU_DRAWS_FRAME
static inline void SetFrameVertex(FrameVertices& frame, const FramePositions& first_positions, s32 i, f32 x, f32 y,
                                  u32 color)
{
    FramePoint position = first_positions.positions[i];
    position.coordinates[0] = x;
    position.coordinates[1] = y;
    frame.vertices[i].position = position;
    frame.vertices[i].color = color;
}

static inline void DrawFrameBand(FrameVertices& frame, s32 first)
{
    DrawContext_DrawColoredVertices(GC_ADDRESS_OF(MainGame), GX_TRIANGLEFAN,
                                    GC_ADDRESS_OF(MainGame.current_camera->view_matrix),
                                    GC_ADDRESS_OF(frame.vertices[first]), 4);
}

static inline void DrawFrameLine(u32 left_color, u32 right_color, f32 left, f32 right, f32 y)
{
    DrawContext_DrawLine(GC_ADDRESS_OF(MainGame), 0, left_color, right_color, left, y, 0.0f, right, y, 0.0f);
}

// Draws the frame of a question in the middle of the screen: a dark band and a line above and under it, all of which
// fade to nothing at their two ends. The frame grows with its opacity, which goes from 0 to 1.
void Menu_DrawFrame(f32 opacity)
{
    const MenuConstants& constants = menu_constants;
    GC_GUEST_LOCAL(FrameVertices, frame);
    f32 growth = GC_FRSP(sin(GC_FMULS(1.5707964f, opacity)));
    f32 margin = GC_FMULS(44.4f, growth);
    f32 half_height = MENU_FMADDS(20.0f, growth, 60.0f);
    f32 left = MENU_FMADDS(-2.2f, half_height, 320.0f);
    u32 dark = FLOAT_TO_U32(GC_FMULS(160.0f, opacity));
    f32 lower_opacity = 0.0f;
    u32 lower_dark = FLOAT_TO_U32(lower_opacity);

    frame = constants.frame_vertices;
    COPY_LOOP_PATH(sizeof(FrameVertices) / 8); // two words at a time
    f32 fade_width = GC_FMULS(2.0f, margin);
    left = GC_FSUBS(left, margin);
    f32 far_left = GC_FSUBS(left, fade_width);
    f32 top = GC_FSUBS(GC_FSUBS(224.0f, margin), fade_width);
    f32 bottom = GC_FADDS(fade_width, GC_FADDS(224.0f, margin));
    f32 right = GC_FADDS(MENU_FMADDS(2.2f, half_height, 320.0f), margin);
    f32 far_right = GC_FADDS(fade_width, right);
    SetFrameVertex(frame, constants.frame_positions, 0, far_left, top, 0);
    SetFrameVertex(frame, constants.frame_positions, 1, left, top, dark);
    SetFrameVertex(frame, constants.frame_positions, 2, left, bottom, dark);
    SetFrameVertex(frame, constants.frame_positions, 3, far_left, bottom, 0);
    SetFrameVertex(frame, constants.frame_positions, 4, left, top, dark);
    SetFrameVertex(frame, constants.frame_positions, 5, right, top, dark);
    SetFrameVertex(frame, constants.frame_positions, 6, right, bottom, dark);
    SetFrameVertex(frame, constants.frame_positions, 7, left, bottom, dark);
    SetFrameVertex(frame, constants.frame_positions, 8, right, top, dark);
    SetFrameVertex(frame, constants.frame_positions, 9, far_right, top, 0);
    SetFrameVertex(frame, constants.frame_positions, 10, far_right, bottom, 0);
    SetFrameVertex(frame, constants.frame_positions, 11, right, bottom, dark);
    // Three more bands, lower and without opacity, which nothing draws.
    f32 lower_top = 248.0f;
    f32 lower_bottom = GC_FADDS(fade_width, GC_FADDS(248.0f, margin));
    SetFrameVertex(frame, constants.frame_positions, 12, far_left, lower_top, 0);
    SetFrameVertex(frame, constants.frame_positions, 13, left, lower_top, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 14, left, lower_bottom, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 15, far_left, lower_bottom, 0);
    SetFrameVertex(frame, constants.frame_positions, 16, left, lower_top, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 17, right, lower_top, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 18, right, lower_bottom, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 19, left, lower_bottom, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 20, right, lower_top, lower_dark);
    SetFrameVertex(frame, constants.frame_positions, 21, far_right, lower_top, 0);
    SetFrameVertex(frame, constants.frame_positions, 22, far_right, lower_bottom, 0);
    SetFrameVertex(frame, constants.frame_positions, 23, right, lower_bottom, lower_dark);
    DrawFrameBand(frame, 0);
    DrawFrameBand(frame, 4);
    DrawFrameBand(frame, 8);

    u32 line_color = FLOAT_TO_U32(GC_FMULS(255.0f, opacity)) | WHITE_CLEAR;
    DrawFrameLine(line_color, line_color, left, right, top);
    DrawFrameLine(WHITE_CLEAR, line_color, far_left, left, top);
    DrawFrameLine(line_color, WHITE_CLEAR, right, far_right, top);
    DrawFrameLine(line_color, line_color, left, right, bottom);
    DrawFrameLine(WHITE_CLEAR, line_color, far_left, left, bottom);
    DrawFrameLine(line_color, WHITE_CLEAR, right, far_right, bottom);
}
#endif

// The textures of the display's file, by number.
enum {
    TEXTURE_DIGITS = 125, // ten digits, one under the other
    TEXTURE_TIME_MARK = 129,
    TEXTURE_ICON_LOWER = 154, // icons that are not drawn as the others
    TEXTURE_NO_NUMBER = 167,
    TEXTURE_ICON_SMALLER = 180,
    TEXTURE_ICON_MAY_HAVE_NONE = 243
};

#define TIME_LIMIT 9959 // 99 hours 59
#define TIME_DIGIT_COUNT 4
#define NUMBER_DIGIT_COUNT 7
// The sizes are whole numbers of pixels at this scale: the products are the original's constants, to the last bit.
#define TEXT_SCALE 1.2f
#define COLUMN_GAP (3.0f * TEXT_SCALE) // two digits overlap by this much

// Draws a texture upright, its upper corners in one colour and the lower ones in another.
static inline void DrawFlat(CTexObj& texture, u32 top_color, u32 bottom_color, f32 x, f32 y, f32 width, f32 height)
{
    DrawContext_DrawTexture(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(texture), top_color, top_color, bottom_color,
                            bottom_color, x, y, 0.0f, width, height, 0.0f, 0.0f, 0.0f);
}

// How far to the right a number of `column_count` columns starts.
static inline f32 NumberStart(f32 column_count, f32 column_width)
{
    return GC_FADDS(12.0f, GC_FSUBS(MENU_FMSUBS(column_count, GC_FSUBS(column_width, COLUMN_GAP), 98.0f * TEXT_SCALE),
                                    12.0f));
}

// Draws an icon, then a time: two digits for the hours, a mark, two digits for the minutes, without the first digit
// when it is zero. `opacity` and `slide` (how far to the right) go from 0 to 1.
void Menu_DrawTime(s32 icon, s32 hours, s32 minutes, f32 x, f32 y, f32 opacity, f32 slide)
{
    if (GC_FALLS_THROUGH(opacity > 0.0f)) {
        LOCAL_TEXTURE(texture);
        s32 number = minutes + hours * 100;

        if (GC_FALLS_THROUGH(number >= TIME_LIMIT))
            number = TIME_LIMIT;
        // The original counts the digits, and does not use the result.
        s32 digit_count = 1;
        while (true) {
            f32 power_of_ten = 1.0f;
            UNROLLED_BY_EIGHT_PATH(digit_count);
            for (s32 j = 0; j < digit_count; j++)
                MENU_MULTIPLY(power_of_ten, 10.0f);
            if (GC_TAKEN(GC_FCTIWZ(MENU_FDIVS((f32)number, power_of_ten)) == 0))
                break;
            digit_count++;
        }

        COPY_TEXTURE(texture, DisplayTexture(icon));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        f32 icon_width = GC_FMULS(0.6f, TEXTURE_WIDTH(texture));
        u16 icon_image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
        f32 opacity_255 = GC_FMULS(255.0f, opacity);
        u32 icon_color = FLOAT_TO_U32(opacity_255) | GREY_CLEAR;
        DrawFlat(texture, icon_color, icon_color, x, y, icon_width, GC_FMULS(0.6f, (f32)icon_image_height));

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_DIGITS));
        u16 digits_image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
        f32 digit_width = GC_FMULS(TEXT_SCALE, (f32)digits_image_width);
        u16 digits_image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
        f32 digit_height = GC_FMULS(TEXT_SCALE, (f32)(digits_image_height / 10));
        SetTextureScale(texture, 1.0f, 0.1f);

        u8 alpha = (u8)GC_FCTIWZ(opacity_255);
        u32 top_color = alpha | DIGIT_TOP_CLEAR;
        u32 bottom_color = alpha | DIGIT_BOTTOM_CLEAR;
        f32 all_digits_width = GC_FMULS(7.0f, digit_width);
        f32 start = NumberStart(6.0f, digit_width);
        for (s32 i = 0; i < TIME_DIGIT_COUNT; i++) {
            f32 unit = 1.0f;
            if (GC_FALLS_THROUGH(i > 0)) {
                UNROLLED_BY_EIGHT_PATH(i);
                for (s32 j = 0; j < i; j++)
                    MENU_MULTIPLY(unit, 10.0f);
            }
            s32 left_digits = GC_FCTIWZ(MENU_FDIVS((f32)number, unit));

            if (GC_TAKEN(i != 3) || GC_FALLS_THROUGH(left_digits != 0)) {
                left_digits %= 10;
                SetTextureStart(texture, 0.0f, GC_FMULS(0.1f, (f32)left_digits));
                CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
                f32 mark_width = 0.0f;
                if (GC_FALLS_THROUGH(i < 2))
                    mark_width = GC_FSUBS(digit_width, COLUMN_GAP);
                f32 column = GC_FADDS(
                    all_digits_width, MENU_FNMSUBS((f32)i, GC_FSUBS(digit_width, COLUMN_GAP), x));
                DrawFlat(texture, top_color, bottom_color,
                         MENU_FMADDS(menu_slide_distance, slide, GC_FADDS(mark_width, GC_FADDS(start, column))),
                         GC_FSUBS(y, 2.0f * TEXT_SCALE), digit_width, digit_height);
            }
            (void)GC_TAKEN(i + 1 < TIME_DIGIT_COUNT);
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);

        COPY_TEXTURE(texture, DisplayTexture(TEXTURE_TIME_MARK));
        u16 mark_image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
        u16 mark_image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        DrawFlat(texture, top_color, bottom_color,
                 MENU_FMADDS(menu_slide_distance, slide, GC_FADDS(12.0f, GC_FADDS(x, 81.0f * TEXT_SCALE))),
                 GC_FSUBS(y, TEXT_SCALE), GC_FMULS(0.7f, GC_FMULS(TEXT_SCALE, (f32)mark_image_width)),
                 GC_FMULS(0.7f, GC_FMULS(TEXT_SCALE, (f32)mark_image_height)));
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    }
}

// Draws an icon, then a number of up to 7 digits, from the last one. With one of the icons, the number -1 is shown by a
// texture of its own. `opacity` and `slide` (how far to the right) go from 0 to 1.
void Menu_DrawNumber(s32 icon, s32 number, f32 x, f32 y, f32 opacity, f32 slide)
{
    if (GC_FALLS_THROUGH(opacity > 0.0f)) {
        LOCAL_TEXTURE(texture);
        u8 shows_none = 0;

        // The original counts the digits, and does not use the result.
        s32 digit_count = 1;
        while (true) {
            f32 power_of_ten = 1.0f;
            UNROLLED_BY_EIGHT_PATH(digit_count);
            for (s32 j = 0; j < digit_count; j++)
                MENU_MULTIPLY(power_of_ten, 10.0f);
            if (GC_TAKEN(GC_FCTIWZ(MENU_FDIVS((f32)number, power_of_ten)) == 0))
                break;
            digit_count++;
        }

        f32 icon_scale = 0.7f;
        f32 icon_offset = 0.0f;
        COPY_TEXTURE(texture, DisplayTexture(icon));
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
        switch (GC_PATH_SWITCH(icon, menu_icon_path)) {
        case TEXTURE_ICON_LOWER:
            icon_offset = 4.0f;
            break;
        case TEXTURE_ICON_MAY_HAVE_NONE:
            if (GC_FALLS_THROUGH(number == -1))
                shows_none = 1;
            break;
        case TEXTURE_ICON_SMALLER:
            icon_scale = 0.6f;
            break;
        }
        u16 icon_image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
        u16 icon_image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
        opacity = GC_FMULS(255.0f, opacity);
        u32 icon_color = FLOAT_TO_U32(opacity) | GREY_CLEAR;
        DrawFlat(texture, icon_color, icon_color, x, GC_FADDS(y, icon_offset),
                 GC_FMULS(icon_scale, (f32)icon_image_width), GC_FMULS(icon_scale, (f32)icon_image_height));

        u8 alpha = (u8)GC_FCTIWZ(opacity);
        u32 top_color = alpha | DIGIT_TOP_CLEAR;
        u32 bottom_color = alpha | DIGIT_BOTTOM_CLEAR;
        if (GC_FALLS_THROUGH(shows_none)) {
            COPY_TEXTURE(texture, DisplayTexture(TEXTURE_NO_NUMBER));
            u16 image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            f32 width = GC_FMULS(TEXT_SCALE, (f32)image_width);
            u16 image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
            f32 start = NumberStart(7.0f, width);
            DrawFlat(texture, top_color, bottom_color,
                     MENU_FMADDS(menu_slide_distance, slide,
                                 GC_FADDS(start, MENU_FMADDS(7.0f, width, x))),
                     GC_FSUBS(y, 2.0f * TEXT_SCALE), width, GC_FMULS(TEXT_SCALE, (f32)image_height));
            CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
        } else {
            COPY_TEXTURE(texture, DisplayTexture(TEXTURE_DIGITS));
            u16 digits_image_width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            f32 digit_width = GC_FMULS(TEXT_SCALE, (f32)digits_image_width);
            u16 digits_image_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            f32 digit_height = GC_FMULS(TEXT_SCALE, (f32)(digits_image_height / 10));
            SetTextureScale(texture, 1.0f, 0.1f);

            f32 start = NumberStart(7.0f, digit_width);
            f32 all_digits_width = GC_FMULS(7.0f, digit_width);
            for (s32 i = 0; i < NUMBER_DIGIT_COUNT; i++) {
                f32 unit = 1.0f;
                if (GC_FALLS_THROUGH(i > 0)) {
                    UNROLLED_BY_EIGHT_PATH(i);
                    for (s32 j = 0; j < i; j++)
                        MENU_MULTIPLY(unit, 10.0f);
                }
                s32 left_digits = GC_FCTIWZ(MENU_FDIVS((f32)number, unit));

                if (GC_TAKEN(i == 0) || GC_FALLS_THROUGH(left_digits != 0)) {
                    left_digits %= 10;
                    SetTextureStart(texture, 0.0f, GC_FMULS(0.1f, (f32)left_digits));
                    CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);
                    f32 column = GC_FADDS(
                        all_digits_width, MENU_FNMSUBS((f32)i, GC_FSUBS(digit_width, COLUMN_GAP), x));
                    DrawFlat(texture, top_color, bottom_color,
                             MENU_FMADDS(menu_slide_distance, slide, GC_FADDS(start, column)),
                             GC_FSUBS(y, 2.0f * TEXT_SCALE), digit_width, digit_height);
                    CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
                }
                (void)GC_TAKEN(i + 1 < NUMBER_DIGIT_COUNT);
            }
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    }
}

// Slot 2 of the vtable: the state of any menu when it opens [hypothesis], then the word of this one.
void MenuSave_Reset(PTR(MenuSave) self)
{
    self->word_0 = 0;
    self->float_4 = 0.0f;
    self->word_8 = 0;
    self->word_138 = 0;
    self->word_13c = 0;
    self->float_140 = 0.0f;
    self->float_144 = 1.0f;
    self->word_28c = -1;
}

// Slot 0 of the vtable: in the middle of the screen.
void MenuSave_Init(PTR(MenuSave) self)
{
    InitMenuPlace(self);
    self->word_28c = -1;
}

#define FIRST_MENU_TEXT 94

// A text of the menus, by its number among them.
PTR(const BE(char)) Menu_GetText(s32 index)
{
    return Globals_GetText(index + FIRST_MENU_TEXT);
}

s32 MenuRecord_StateIsNotOne(PTR(const MenuRecord) self)
{
    return self->state != 1;
}

void MenuRecord_Reset(PTR(MenuRecord) self)
{
    self->word_0 = 0;
    self->word_4 = 0;
    self->float_8 = 0.0f;
    self->float_c = 0.0f;
    self->words_10[0] = 0;
    self->words_10[1] = 0;
    self->words_10[2] = 0;
    self->words_10[3] = 0;
    self->words_10[4] = 0;
    self->words_10[5] = 0;
    self->words_10[6] = 0;
    self->words_10[7] = 0;
    self->state = 0;
    self->byte_44 = 0;
}

// The assignment of a texture, which the original compiler makes on its own: every field but the vtable pointer.
PTR(CTexObj) __as__7CTexObjFRC7CTexObj(PTR(CTexObj) self, PTR(const CTexObj) other)
{
    *GC_PTR_CAST(TextureWords, GC_ADDRESS_OF(self->gx_texture[0])) =
        *GC_PTR_CAST(const TextureWords, GC_ADDRESS_OF(other->gx_texture[0]));
    self->image_header = other->image_header;
    self->color_table_header = other->color_table_header;
    *GC_PTR_CAST(TexturePair, GC_ADDRESS_OF(self->gx_color_table[0])) =
        *GC_PTR_CAST(const TexturePair, GC_ADDRESS_OF(other->gx_color_table[0]));
    self->gx_color_table[2] = other->gx_color_table[2];
    self->color_table_id = other->color_table_id;
    self->reset_word = other->reset_word;
    *GC_PTR_CAST(TextureMatrices, GC_ADDRESS_OF(self->matrices[0])) =
        *GC_PTR_CAST(const TextureMatrices, GC_ADDRESS_OF(other->matrices[0]));
    COPY_LOOP_PATH(24); // two words at each turn
    return self;
}

// Slot 0 of the vtable: in the middle of the screen.
void MenuPC_Init(PTR(MenuPC) self)
{
    InitMenuPlace(self);
    self->word_384 = 0;
    self->word_3a4 = 0;
}

// Whether the flag whose number is the value 3 of a table of the game's data file is set.
s32 Menu_IsFileFlagSet(void)
{
    s32 is_set = 0;
    s32 number = Globals_GetSection4CValue(3);

    if (GC_FALLS_THROUGH(((1 << ((u32)number % 32)) & menu_flags.words[(u32)number / 32]) != 0))
        is_set = 1;
    return is_set;
}
