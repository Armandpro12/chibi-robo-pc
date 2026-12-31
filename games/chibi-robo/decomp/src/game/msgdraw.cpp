// The texts of a message window (game/msgdraw.cpp [hypothesis on the name and the bounds of the file]): their start.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through msgdraw_exports.cpp, which binds the unit's data
// to guest memory.
//
// The unit holds other functions, not decompiled yet. Every name says what was seen to happen [hypothesis]; PSMTX...
// and GX... are the SDK's. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "msgdraw.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void MessageText_Init(MessageText* self, MessageStyle* style, s32 word_43c80, s32 has_line_widths, s32 word_aa8,
                      f32 float_43c94, f32 float_43ca0);

CTexObj* CTexObj_InitFromEntry(CTexObj* self, TextureEntry* entry, u32 color_table_id);
u16 GXGetTexObjWidth(const CTexObj* texture);
u16 GXGetTexObjHeight(const CTexObj* texture);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);

extern CGame MainGame;
extern int __float_nan[]; // the C library's NaN
}

// The data of msg.cpp: a vector of zeros, and the colours of the texts, the first one is white.
extern Vec message_window_first_offset;
extern u32 message_window_color[10];

#define C_LIBRARY_NAN (*(f32*)__float_nan)
// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#define FDIVS(a, b) ((a) / (b))
// a / 2, and a / 2 + b rounded once: the original compiler multiplies by 0.5.
#define HALF(a) ((a) / 2.0f)
#define HALF_PLUS(a, b) ((a) / 2.0f + (b))
#define NEGATIVE(x) (-(x))
#endif

#include "display_texture.h"

// The numbers of the textures in the display's file.
enum {
    TEXTURE_WINDOW = 138,
    TEXTURE_WINDOW_PART_A = 115, // roles not known yet
    TEXTURE_WINDOW_PART_B = 116,
    TEXTURE_WINDOW_PART_C = 119,
    TEXTURE_WINDOW_PART_D = 117,
    TEXTURE_WINDOW_PART_E = 118
};

#define FULL_TURN 360     // degrees
#define CHARACTER_TURN 75 // from a character to the next one
#define LINE_HEIGHT 22.0f

// The first state of the texts, before any message: the same code as in MessageWindow_Init (msg.cpp).
static inline void ResetText(PTR(MessageText) self)
{
    s32 i;

    TEXT_SET_OPTION(self, option_a, 0, 0);
    TEXT_SET_OPTION(self, option_b, 1, 0);
    TEXT_SET_OPTION(self, option_c, 2, 0);
    TEXT_SET_OPTION(self, option_d, 3, 0);
    TEXT_SET_OPTION(self, has_line_widths, 4, 1);
    TEXT_SET_OPTION(self, option_f, 5, 1);
    self->word_43c78 = 0;
    self->line = 0;
    self->word_43c80 = 0;

    Vec offset = message_window_first_offset;
    self->vec_43c84.CopyFrom(offset);
    self->line_height = LINE_HEIGHT;
    self->float_43cd4 = C_LIBRARY_NAN;
    self->color = message_window_color[0];
    self->float_43cdc = 0.0f;
    self->float_43ce0 = self->float_43ce4 = 1.0f;
    self->byte_43ce8 = 0;
    self->word_43cec = -1;
    self->word_43d0c = -1;
    self->float_43d10 = 0.0f;
    self->float_43d14 = 1.0f;
    self->float_43d18 = 0.0f;
    self->word_43c6c = 0;
    self->float_43c70 = 0.0f;
    self->float_43c74 = 0.0f;
    // Eight characters at each turn of the original's loop.
    for (i = 0; i < TEXT_CHARACTER_COUNT; i++)
        self->characters[i].angle_a = self->characters[i].angle_b = i * CHARACTER_TURN % FULL_TURN;
    UNROLLED_LOOP_PATH(TEXT_CHARACTER_COUNT / 8);
}

// Prepares the texts of a window of the size `style` gives: the background, stretched to that size, the sprite of each
// character, the place of the first line in the middle of the window's height, and five more textures.
void MessageText_Init(PTR(MessageText) self, PTR(MessageStyle) style, s32 word_43c80, s32 has_line_widths, s32 word_aa8,
                      f32 float_43c94, f32 float_43ca0)
{
    s32 i;

    self->style = style;
    ResetText(self);
    TEXT_SET_OPTION(self, option_a, 0, 1);
    TEXT_SET_OPTION(self, option_b, 1, 1);
    TEXT_SET_OPTION(self, option_c, 2, 0);
    TEXT_SET_OPTION(self, option_d, 3, 0);
    TEXT_SET_OPTION(self, has_line_widths, 4, has_line_widths);
    TEXT_SET_OPTION(self, option_f, 5, 1);

    f32 width = self->style->width;
    f32 height = self->style->height;
    COPY_TEXTURE(self->background, DisplayTexture(TEXTURE_WINDOW));
    self->background_x = self->background_y = 0.0f;
    SetTextureStart(self->background, self->background_x, self->background_y);
    self->background_scale_x = FDIVS(width, TEXTURE_WIDTH(self->background));
    self->background_scale_y = FDIVS(height, TEXTURE_HEIGHT(self->background));
    SetTextureScale(self->background, self->background_scale_x, self->background_scale_y);

    self->word_aa8 = word_aa8;
    for (i = 0; i < TEXT_CHARACTER_COUNT; i++) {
        GC_VIRTUAL_CALL(&self->characters[i].sprite, Init)(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        self->characters[i].sprite.texture = GC_ADDRESS_OF(self->characters[i].texture);
        self->characters[i].color = message_window_color[0];
        self->characters[i].word_28c = 0;
        (void)GC_TAKEN(i + 1 < TEXT_CHARACTER_COUNT);
    }

    self->word_43c80 = word_43c80;
    f32 line_width =
        GC_FALLS_THROUGH(TEXT_OPTION(self, has_line_widths, 4)) ? (f32)self->style->line_widths[self->line] : width;
    self->x = NEGATIVE(HALF(line_width));
    self->float_43c94 = float_43c94;
    self->width = width;
    self->y = 0.0f;
    self->float_43ca0 = float_43ca0;
    self->height = height;
    self->line_y[self->line] = HALF_PLUS(GC_FSUBS(self->style->text_height, LINE_HEIGHT), self->y);

    COPY_TEXTURE(self->textures[0], DisplayTexture(TEXTURE_WINDOW_PART_A));
    COPY_TEXTURE(self->textures[1], DisplayTexture(TEXTURE_WINDOW_PART_B));
    COPY_TEXTURE(self->textures[2], DisplayTexture(TEXTURE_WINDOW_PART_C));
    COPY_TEXTURE(self->textures[3], DisplayTexture(TEXTURE_WINDOW_PART_D));
    COPY_TEXTURE(self->textures[4], DisplayTexture(TEXTURE_WINDOW_PART_E));
}
