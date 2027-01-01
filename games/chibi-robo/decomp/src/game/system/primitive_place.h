// What gives a primitive its place, inlined by the original in every unit of game/system/ that has primitives: circles,
// sprites, tiles, solids.
//
// The functions' names say what they do [hypothesis]; PSMTX... are the SDK's. A clang companion binds the three SDK
// functions before its unit. Written from the disassembly of both versions (identical code in US and PAL).
#ifndef GAME_SYSTEM_PRIMITIVE_PLACE_H
#define GAME_SYSTEM_PRIMITIVE_PLACE_H

#include "ccircle.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXRotRad(Mtx34* matrix, char axis, f32 angle);
}
#endif

static inline void SetTranslation(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z)
{
    transform->changed = 1;
    PSMTXTrans(GC_ADDRESS_OF(transform->translation), x, y, z);
}

static inline void SetScale(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z)
{
    transform->changed = 1;
    PSMTXScale(GC_ADDRESS_OF(transform->scale), x, y, z);
}

static inline void SetRotation(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z)
{
    transform->changed = 1;
    PSMTXRotRad(GC_ADDRESS_OF(transform->rotation_x), 'x', x);
    PSMTXRotRad(GC_ADDRESS_OF(transform->rotation_y), 'y', y);
    PSMTXRotRad(GC_ADDRESS_OF(transform->rotation_z), 'z', z);
}

// Gives a primitive its place, without billboard nor replacement matrix. The product is left as it is, marked as out
// of date.
static inline void InitTransform(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y,
                                 f32 scale_z, f32 angle_x, f32 angle_y, f32 angle_z)
{
    SetTranslation(transform, x, y, z);
    SetScale(transform, scale_x, scale_y, scale_z);
    SetRotation(transform, angle_x, angle_y, angle_z);
    transform->billboard = 0;
    transform->changed = 1;
    transform->rotation_order = ROTATION_ORDER_ZXY;
    transform->replacement = NULL;
}

#endif
