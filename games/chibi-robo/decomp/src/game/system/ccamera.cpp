// The game's camera (game/system/ccamera.cpp): CCamera, an HSD camera object with its own eye, the point it looks at
// and the angles between them, and the allocation of a CStack.
//
// One source for two compilers (runtime/core/decomp/gcsrc.h); clang compiles it through ccamera_exports.cpp. Class
// names: the game's type descriptors (RTTI); function names say what the functions do [hypothesis]; HSD names: see
// ccamera.h. Function order: the original's. Written from the disassembly of both versions.
#include "decomp/gcsrc.h"
#include "ccamera.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
extern s32 gFileHeap;
extern int __float_nan[];

void CStack_Allocate(CStack* self, s32 word_count);
void CCamera_SetVecC4From(CCamera* self, const Vec* vec);
void CCamera_SetVecC4(CCamera* self, f32 x, f32 y, f32 z);
void CCamera_UpdateDistance(CCamera* self);
void CCamera_UpdateAngles(CCamera* self);
void CCamera_UpdateEyeFromAngles(CCamera* self);
void CCamera_SetScissorFromMode(CCamera* self, const DisplayMode* mode);
void CCamera_SetViewportFromMode(CCamera* self, const DisplayMode* mode, f32 left, f32 top);
void CCamera_Detach(CCamera* self);

void* OSAllocFromHeap(s32 heap, u32 size);
void OSFreeToHeap(s32 heap, void* block);
f32 PSVECDistance(const Vec* a, const Vec* b);
f64 atan2(f64 y, f64 x);
f64 cos(f64 x);
f64 sin(f64 x);
void HSD_CObjSetScissor(HSD_CObj* cobj, HSD_CObjScissor* scissor);
void HSD_CObjSetViewportf(HSD_CObj* cobj, HSD_CObjViewport* viewport);
}

// Floating-point instructions gcsrc.h has no name for (their operands in the instruction's order; FMADDS computes its
// second factor first), the bits of a float and the C library's NaN.
#define FDIVS(a, b) ((a) / (b))
#define FMADDS(a, c, b) ((a) * (c) + (b))
#define FNMSUB(a, c, b) ((b) - (a) * (c))
#define FRSQRTE(x) __frsqrte(x)
#define FLOAT_WORD(x) (*(s32*)&(x))
#define CAMERA_NAN (*(f32*)__float_nan)

// A local whose address is given to a callee, filled with zeros from a template of the program's data.
#define EMPTY_SCISSOR(name) HSD_CObjScissor name = {0, 0, 0, 0}
#define EMPTY_VIEWPORT(name) HSD_CObjViewport name = {0.0f, 0.0f, 0.0f, 0.0f}
#endif

// The HSD camera object a CCamera starts with.
#define CAMERA_OBJECT(camera) GC_PTR_CAST(HSD_CObj, camera)

#define HALF_PI 1.5707963705062866f

// The class of a float, as the C library's fpclassify numbers it: 1 for a NaN, 2 infinite, 3 zero, 4 normal, 5
// subnormal.
static inline s32 class_of_float(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 1;
        else
            return 2;
    case 0:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return 5;
        else
            return 3;
    }
    return 4;
}

// sqrt of a float, computed in line as the C library's header does: three Newton steps from the CPU's estimate of
// 1 / sqrt(x), in double precision, then x times the result. Below zero and for a NaN: the C library's NaN. x itself
// when it is zero.
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return CAMERA_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == 1)) {
        return CAMERA_NAN;
    }
    return x;
}

// atan2, cos and sin rounded to single precision, as the C library's header does.
static inline f32 single_atan2(f32 y, f32 x)
{
    return GC_FRSP(atan2(y, x));
}
static inline f32 single_cos(f32 x)
{
    return GC_FRSP(cos(x));
}
static inline f32 single_sin(f32 x)
{
    return GC_FRSP(sin(x));
}

// Gives the memory of a stack back, if it has some.
static inline void CStack_Free(PTR(CStack) self)
{
    if (GC_FALLS_THROUGH(self->storage != NULL)) {
        if (GC_FALLS_THROUGH(self->storage != NULL)) {
            OSFreeToHeap(gFileHeap, self->storage);
            self->storage = NULL;
        }
        self->top = self->size = 0;
    }
}

// Gives a stack room for `word_count` words, from the file heap; it is empty.
void CStack_Allocate(PTR(CStack) self, s32 word_count)
{
    CStack_Free(self);
    self->storage = OSAllocFromHeap(gFileHeap, word_count * 4);
    self->top = 0;
    self->size = word_count;
}

// The same as CCamera_SetVecC4, from a vector.
void CCamera_SetVecC4From(PTR(CCamera) self, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(self, SetVecC4)(vec->x, vec->y, vec->z);
}

// Sets a vector of the camera, whose role is not known yet.
void CCamera_SetVecC4(PTR(CCamera) self, f32 x, f32 y, f32 z)
{
    self->vec_d.Set(x, y, z);
}

// Computes the distance from the eye to the point looked at.
void CCamera_UpdateDistance(PTR(CCamera) self)
{
    self->float_e4 = PSVECDistance(GC_ADDRESS_OF(self->vec_a), GC_ADDRESS_OF(self->vec_b));
}

// Computes the camera's angles from the eye to the point looked at: up or down, then around the vertical axis.
void CCamera_UpdateAngles(PTR(CCamera) self)
{
    f32 width = GC_FSUBS(self->vec_b.x, self->vec_a.x);
    f32 depth = GC_FSUBS(self->vec_b.z, self->vec_a.z);
    f32 height = GC_FSUBS(self->vec_b.y, self->vec_a.y);
    f32 distance = square_root(FMADDS(width, width, GC_FMULS(depth, depth)));
    f32 angle = single_atan2(distance, square_root(GC_FMULS(height, height)));

    self->vec_c.x = GC_FALLS_THROUGH(height < 0.0f) ? GC_FSUBS(HALF_PI, angle) : GC_FSUBS(angle, HALF_PI);
    self->vec_c.y =
        single_atan2(GC_FSUBS(self->vec_b.x, self->vec_a.x), GC_FSUBS(self->vec_b.z, self->vec_a.z));
}

// Places the eye from the point looked at, the distance and the camera's angles.
void CCamera_UpdateEyeFromAngles(PTR(CCamera) self)
{
    f32 around = GC_FADDS(HALF_PI, self->vec_c.y);
    f32 up = self->vec_c.x;

    self->vec_a.x = FMADDS(GC_FMULS(self->float_e4, single_cos(around)), single_cos(up), self->vec_b.x);
    self->vec_a.z = FMADDS(GC_FMULS(self->float_e4, -single_sin(around)), single_cos(up), self->vec_b.z);
    self->vec_a.y = FMADDS(self->float_e4, single_sin(up), self->vec_b.y);
}

// Lets an HSD camera draw on the first `width` columns and `height` lines of the frame buffer.
static inline void set_scissor_size(PTR(HSD_CObj) cobj, u16 width, u16 height)
{
    EMPTY_SCISSOR(scissor);

    scissor.right = width;
    scissor.bottom = height;
    HSD_CObjSetScissor(cobj, GC_ADDRESS_OF(scissor));
}

// Lets the camera draw on the whole frame buffer of a display mode.
void CCamera_SetScissorFromMode(PTR(CCamera) self, PTR(const DisplayMode) mode)
{
    set_scissor_size(CAMERA_OBJECT(self), mode->fbWidth, mode->efbHeight);
}

// Gives the camera the size of a display mode, its top left corner at (left, top), and the projection that goes with
// it: the same rectangle without perspective, or the ratio of the sides of the picture on the screen.
void CCamera_SetViewportFromMode(PTR(CCamera) self, PTR(const DisplayMode) mode, f32 left, f32 top)
{
    EMPTY_VIEWPORT(viewport);
    s16 columns = mode->fbWidth;
    s16 lines = mode->efbHeight;

    viewport.left = left;
    viewport.right = GC_FADDS(left, (f32)columns);
    viewport.top = top;
    viewport.bottom = GC_FADDS(top, (f32)lines);
    HSD_CObjSetViewportf(CAMERA_OBJECT(self), GC_ADDRESS_OF(viewport));

    f32 width = (f32)(u16)mode->fbWidth;
    f32 height = (f32)(u16)mode->viHeight;
    if (GC_FALLS_THROUGH(CAMERA_OBJECT(self)->projection_type == PROJ_ORTHO)) {
        CAMERA_OBJECT(self)->projection.top_or_view_angle = top;
        CAMERA_OBJECT(self)->projection.bottom_or_aspect = GC_FADDS(top, height);
        CAMERA_OBJECT(self)->projection.left = left;
        CAMERA_OBJECT(self)->projection.right = GC_FADDS(left, width);
    } else if (GC_FALLS_THROUGH(CAMERA_OBJECT(self)->projection_type == PROJ_PERSPECTIVE)) {
        CAMERA_OBJECT(self)->projection.bottom_or_aspect = FDIVS(width, height);
    }
}

// Gives its state back to the HSD camera object it was made from, if any, which it no longer holds.
void CCamera_Detach(PTR(CCamera) self)
{
    if (GC_FALLS_THROUGH(self->source != NULL)) {
        *self->source = *CAMERA_OBJECT(self);
        HSD_ObjUnref(GC_PTR_CAST(HSD_Obj, self->source));
        self->source = NULL;
    }
}
