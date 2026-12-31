// Where a primitive is drawn (game/system/ccircle.cpp): its matrix, computed when needed and given to the GPU, and what
// it is made of.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through ccircle_exports.cpp, which binds the functions
// the unit calls to guest code.
//
// Function order: the original's; the unit holds other functions around these, not decompiled yet. The names of the
// functions, of their class and of the two billboard functions say what they were seen to do [hypothesis]; the others
// are the SDK's. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "ccircle.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CCircle_Init(CircleObject* self, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x,
                  f32 angle_y, f32 angle_z);
Mtx34* PrimitiveTransform_Load(PrimitiveTransform* transform, Mtx34* view);
void PrimitiveTransform_Init(PrimitiveTransform* transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z,
                             f32 angle_x, f32 angle_y, f32 angle_z);

// Functions of another unit and of the SDK this unit calls.
void Mtx_MakeBillboard(Mtx34* source, Mtx34* result);
void Mtx_MakeTurnedBillboard(Mtx34* source, Mtx34* result, f32 angle);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXRotRad(Mtx34* matrix, char axis, f32 angle);
void PSMTXConcat(const Mtx34* left, const Mtx34* right, Mtx34* result);
void GXLoadPosMtxImm(const Mtx34* matrix, u32 id);
void GXSetCurrentMtx(u32 id);

extern Vec circle_default_centre; // zero
}
#endif

#define GX_PNMTX0 0 // the GPU's first position matrix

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

// Gives the circle its place (the angles are in radians) and puts the centre of its drawing at the origin.
void CCircle_Init(PTR(CircleObject) self, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y, f32 scale_z, f32 angle_x,
                  f32 angle_y, f32 angle_z)
{
    InitTransform(GC_ADDRESS_OF(self->transform), x, y, z, scale_x, scale_y, scale_z, angle_x, angle_y, angle_z);
    Vec centre = circle_default_centre;
    self->centre.CopyFrom(centre);
}

// Gives the GPU the matrix that places the primitive in front of the camera, and returns it. The product of the
// primitive's matrices is computed again only when one of them has changed; `view` is not looked at otherwise.
PTR(Mtx34) PrimitiveTransform_Load(PTR(PrimitiveTransform) transform, PTR(Mtx34) view)
{
    PTR(Mtx34) loaded;

    if (GC_FALLS_THROUGH(transform->replacement != NULL)) {
        loaded = transform->replacement;
    } else {
        if (GC_FALLS_THROUGH(transform->changed)) {
            // model = translation * the three rotations, in the primitive's order * scale
            GC_GUEST_LOCAL(Mtx34, product);
            PTR(Mtx34) translation = GC_ADDRESS_OF(transform->translation);
            PTR(Mtx34) scale = GC_ADDRESS_OF(transform->scale);
            PTR(Mtx34) x = GC_ADDRESS_OF(transform->rotation_x);
            PTR(Mtx34) y = GC_ADDRESS_OF(transform->rotation_y);
            PTR(Mtx34) z = GC_ADDRESS_OF(transform->rotation_z);

            switch (GC_PATH_SWITCH(transform->rotation_order, rotation_order_path)) {
            case ROTATION_ORDER_XYZ:
                PSMTXConcat(translation, x, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), y, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), z, GC_ADDRESS_OF(product));
                break;
            case ROTATION_ORDER_XZY:
                PSMTXConcat(translation, x, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), z, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), y, GC_ADDRESS_OF(product));
                break;
            case ROTATION_ORDER_YXZ:
                PSMTXConcat(translation, y, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), x, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), z, GC_ADDRESS_OF(product));
                break;
            case ROTATION_ORDER_YZX:
                PSMTXConcat(translation, y, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), z, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), x, GC_ADDRESS_OF(product));
                break;
            case ROTATION_ORDER_ZXY:
                PSMTXConcat(translation, z, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), x, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), y, GC_ADDRESS_OF(product));
                break;
            case ROTATION_ORDER_ZYX:
                PSMTXConcat(translation, z, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), y, GC_ADDRESS_OF(product));
                PSMTXConcat(GC_ADDRESS_OF(product), x, GC_ADDRESS_OF(product));
                break;
            }
            PSMTXConcat(GC_ADDRESS_OF(product), scale, GC_ADDRESS_OF(transform->model));
            PSMTXConcat(view, GC_ADDRESS_OF(transform->model), GC_ADDRESS_OF(transform->model_view));
            if (GC_FALLS_THROUGH(transform->billboard == BILLBOARD_FULL))
                Mtx_MakeBillboard(GC_ADDRESS_OF(transform->model_view), GC_ADDRESS_OF(transform->model_view));
            else if (GC_FALLS_THROUGH(transform->billboard == BILLBOARD_TURNED))
                Mtx_MakeTurnedBillboard(GC_ADDRESS_OF(transform->model_view), GC_ADDRESS_OF(transform->model_view),
                                        transform->billboard_angle);
        }
        transform->changed = 0;
        loaded = GC_ADDRESS_OF(transform->model_view);
    }
    GXLoadPosMtxImm(loaded, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    return loaded;
}

// Gives a primitive its place; the angles are in radians.
void PrimitiveTransform_Init(PTR(PrimitiveTransform) transform, f32 x, f32 y, f32 z, f32 scale_x, f32 scale_y,
                             f32 scale_z, f32 angle_x, f32 angle_y, f32 angle_z)
{
    InitTransform(transform, x, y, z, scale_x, scale_y, scale_z, angle_x, angle_y, angle_z);
}
