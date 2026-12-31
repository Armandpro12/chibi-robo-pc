// A noise texture over the whole screen (game/system/screentex.cpp): it jumps to another place every few frames.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through screentex_exports.cpp.
//
// The unit's name and bounds are [hypothesis]; it may hold other functions, not decompiled yet. Names say what the
// functions were seen to do [hypothesis]; GX... are the SDK's. Written from the disassembly of both versions (identical
// code in US and PAL).
#include "decomp/gcsrc.h"
#include "screentex.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void ScreenNoise_Update(ScreenNoise* self, s32 frames);

int rand(void);
u16 GXGetTexObjWidth(TextureObject* texture);
u16 GXGetTexObjHeight(TextureObject* texture);
}

#define FDIVS(a, b) ((a) / (b))
#endif

// Every four frames, gives the texture another place and a scale 1.3 to 1.5 times the one that covers the screen.
// `frames`: the frames gone since the update before.
void ScreenNoise_Update(PTR(ScreenNoise) self, s32 frames)
{
    if (GC_FALLS_THROUGH(self->texture != NULL)) {
        if (GC_FALLS_THROUGH(self->frame == 0)) {
            self->scale_x = (f32)(self->width / GXGetTexObjWidth(self->texture));
            self->scale_y = (f32)(self->height / GXGetTexObjHeight(self->texture));
            self->scale_x = GC_FMULS(self->scale_x, GC_FADDS(1.3f, FDIVS((f32)(rand() % 200), 1000.0f)));
            self->scale_y = GC_FMULS(self->scale_y, GC_FADDS(1.3f, FDIVS((f32)(rand() % 200), 1000.0f)));
            self->x = FDIVS((f32)(rand() % 300), 100.0f);
            self->y = FDIVS((f32)(rand() % 300), 100.0f);
        }
        if (GC_FALLS_THROUGH((self->frame += frames) > 3))
            self->frame = 0;
    }
}
