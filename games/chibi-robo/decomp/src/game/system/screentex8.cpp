// The outline and the blur of the whole screen (game/system/screentex8.cpp): the outline's start, the blur's update.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through screentex8_exports.cpp.
//
// The unit's name and bounds are [hypothesis]; it may hold other functions, not decompiled yet. Names say what the
// functions were seen to do [hypothesis]; GX... are the SDK's. Written from the disassembly of both versions (identical
// code in US and PAL).
#include "decomp/gcsrc.h"
#include "screentex.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void ScreenOutline_Init(ScreenOutline* self, u16 width, u16 height);
void ScreenBlur_Update(ScreenBlur* self, u32 frames);

extern GXColor outline_first_color;
extern GXColor outline_second_color;
extern GXColor outline_third_color;
extern GXColor outline_fourth_color; // zero
}

// A structure given by value to a function the original inlines; clang takes a reference there.
#define INLINED_VALUE(type) type
// a * c + b and b - a * c, rounded once.
#define FMADDS(a, c, b) ((a) * (c) + (b))
#define FNMSUBS(a, c, b) ((b) - (a) * (c))
#endif

static inline void SetColor(GXColor& result, INLINED_VALUE(GXColor) color)
{
    result.r = color.r;
    result.g = color.g;
    result.b = color.b;
    result.a = color.a;
}

// Makes the 8-bit texture of an outline of this size and gives the fields their first values.
void ScreenOutline_Init(PTR(ScreenOutline) self, u16 width, u16 height)
{
    self->width = width;
    self->height = height;
    self->pixels = HeapAllocNamed(self->width * self->height, GC_TEXT(screentex8_outline, "(outline)"));
    GXInitTexObj(GC_ADDRESS_OF(self->texture), self->pixels, self->width, self->height, GX_TF_I8, GX_CLAMP,
                 GX_CLAMP, 0);
    GXInitTexObjLOD(GC_ADDRESS_OF(self->texture), GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    SetColor(self->first_color, outline_first_color);
    SetColor(self->second_color, outline_second_color);
    SetColor(self->third_color, outline_third_color);
    SetColor(self->fourth_color, outline_fourth_color);
    self->float_3c = 2.0f;
    self->float_40 = 0.0f;
    self->word_44 = 0;
    self->float_4c = 0.0f;
    self->float_48 = 0.0f;
    self->float_54 = 0.0f;
    self->float_50 = 0.0f;
    self->float_5c = 1.0f;
}

// Moves the strength of the blur toward its target, where it stays; a blur back to zero is no longer active. `frames`:
// the frames gone since the update before.
void ScreenBlur_Update(PTR(ScreenBlur) self, u32 frames)
{
    if (GC_FALLS_THROUGH(self->strength < self->target_strength)) {
        if (GC_FALLS_THROUGH((self->strength = FMADDS(self->speed, (f32)frames, self->strength)) >=
                             self->target_strength)) {
            self->strength = self->target_strength;
            self->speed = 0.0f;
        }
    } else if (GC_FALLS_THROUGH(self->strength > self->target_strength)) {
        if (GC_FALLS_THROUGH((self->strength = FNMSUBS(self->speed, (f32)frames, self->strength)) <=
                             self->target_strength)) {
            self->strength = self->target_strength;
            self->speed = 0.0f;
        }
    }
    if (GC_FALLS_THROUGH(self->is_active != 0) && GC_FALLS_THROUGH(self->strength <= 0.0f))
        self->is_active = 0;
}
