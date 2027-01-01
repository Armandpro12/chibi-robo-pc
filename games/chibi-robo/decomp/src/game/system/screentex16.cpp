// The blur of the whole screen (game/system/screentex16.cpp): its start.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through screentex16_exports.cpp.
//
// The unit's name and bounds are [hypothesis]; it may hold other functions, not decompiled yet. Names say what the
// functions were seen to do [hypothesis]; GX... are the SDK's. Written from the disassembly of both versions (identical
// code in US and PAL).
#include "decomp/gcsrc.h"
#include "screentex.h"

#if GC_ORIGINAL_COMPILER
extern "C" void ScreenBlur_Init(ScreenBlur* self, u16 width, u16 height);
#endif

// Makes the 16-bit texture of a blur of this size; the blur has no strength and is not active.
void ScreenBlur_Init(PTR(ScreenBlur) self, u16 width, u16 height)
{
    self->width = width;
    self->height = height;
    self->pixels = HeapAllocNamed(self->width * self->height * 2, GC_TEXT(screentex16_blur, "(blur)"));
    GXInitTexObj(GC_ADDRESS_OF(self->texture), self->pixels, self->width, self->height, GX_TF_RGB565, GX_CLAMP,
                 GX_CLAMP, 0);
    GXInitTexObjLOD(GC_ADDRESS_OF(self->texture), GX_NEAR, GX_NEAR, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    self->speed = 0.0f;
    self->target_strength = 0.0f;
    self->strength = 0.0f;
    self->float_38 = 0.0f;
    self->float_34 = 0.0f;
    self->is_active = 0;
}
