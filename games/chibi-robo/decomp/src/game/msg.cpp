// The window that shows the messages (game/msg.cpp): its first place and its first state.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through msg_exports.cpp, which binds the unit's data to
// guest memory.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Every name says
// what the functions were seen to do [hypothesis]. Written from the disassembly of both versions (identical code in US
// and PAL).
#include "decomp/gcsrc.h"
#include "msg.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void MessageWindow_ResetPlace(MessageWindow* self);
void MessageWindow_Init(MessageWindow* self);

extern int __float_nan[]; // the C library's NaN
}

// Zeros in the original too: the vectors two fields are copied from.
extern Vec message_window_first_offset;
extern Vec message_window_place_offset;
// The colours of the texts, the first one is white; its values are in the game's data.
extern u32 message_window_color[10];

#define C_LIBRARY_NAN (*(f32*)__float_nan)
// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
#endif

#define FULL_TURN 360     // degrees
#define CHARACTER_TURN 75 // from a character to the next one

// Puts the window back at its first place: the middle of the screen, in its lower half.
void MessageWindow_ResetPlace(PTR(MessageWindow) self)
{
    self->x = 320.0f;
    self->y = 344.0f;
    self->word_44608 = 0;

    Vec offset = message_window_place_offset;
    self->vec_4460c.CopyFrom(offset);
}

static inline void ClearColor(PTR(MessageColor) color)
{
    color->red = 0;
    color->green = 0;
    color->blue = 0;
}

// The first state of the window, before any message.
void MessageWindow_Init(PTR(MessageWindow) self)
{
    s32 i;

    self->word_804 = 0;
    self->word_898 = 0;
    WINDOW_SET_OPTION(self, option_a, 0, 0);
    WINDOW_SET_OPTION(self, option_b, 1, 0);
    WINDOW_SET_OPTION(self, option_c, 2, 0);
    WINDOW_SET_OPTION(self, option_d, 3, 0);
    WINDOW_SET_OPTION(self, option_e, 4, 1);
    WINDOW_SET_OPTION(self, option_f, 5, 1);
    self->word_44518 = 0;
    self->word_4451c = 0;
    self->word_44520 = 0;

    Vec offset = message_window_first_offset;
    self->vec_44524.CopyFrom(offset);
    self->line_height = 22.0f;
    self->float_44574 = C_LIBRARY_NAN;
    self->color = message_window_color[0];
    self->float_4457c = 0.0f;
    self->float_44580 = self->float_44584 = 1.0f;
    self->byte_44588 = 0;
    self->word_4458c = -1;
    self->word_445ac = -1;
    self->float_445b0 = 0.0f;
    self->float_445b4 = 1.0f;
    self->float_445b8 = 0.0f;
    self->word_4450c = 0;
    self->float_44510 = 0.0f;
    self->float_44514 = 0.0f;
    // Eight characters at each turn of the original's loop.
    for (i = 0; i < MESSAGE_CHARACTER_COUNT; i++)
        self->characters[i].angle_a = self->characters[i].angle_b = i * CHARACTER_TURN % FULL_TURN;
    UNROLLED_LOOP_PATH(MESSAGE_CHARACTER_COUNT / 8);
    self->word_445c0 = 1;
    self->float_445c4 = self->float_445c8 = 0.0f;
    self->word_445d0 = self->word_445d4 = -1;
    self->word_445d8 = 0;
    for (i = 0; i < 3; i++) // unrolled in the original: no branch
        ClearColor(GC_ADDRESS_OF(self->colors[i]));
    self->word_445e8 = self->word_445ec = self->word_445f0 = 0;
    self->word_445f8 = 0;
    self->word_445fc = -1;
}
