// The game objects' base class (game/xobj.cpp): the shapes around an object and the height of their tops, its shadow,
// its two colours that fade to a target, its first state. The unit also holds the product and the half angle of
// vectors.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobj_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI); Class_Method names say what the function was seen to do [hypothesis]. HSD, SDK
// and C library names are the libraries'. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "xobj.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
CVec CVec_Multiply(const CVec* vec, Vec other);
void XObj_SelectHighestShape(XObj* object);
void XObj_UpdateShapeHeights(XObj* object);
void XObj_DisableShapes(XObj* object);
CVec CVec_HalfAngle(const Vec* vec, const Vec* other);
void XObj_RemoveAnimation(XObj* object);
void XObj_DrawShadow(XObj* object, const Vec* position, f32 strength);
void XObj_FadeColors(XObj* object, u32 frames);
void JObj_SetDstAlpha(HSD_JObj* jobj, DstAlphaSettings* settings);
void XObj_Reset(XObj* object);

// Functions of another unit, of the SDK and of the HSD library this unit calls.
CVec CVec_Add(const CVec* vec, Vec other);
CVec CVec_Scale(const CVec* vec, f32 scale);
void CXObj_RemoveAnimation(XObj* object);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void DrawContext_DrawEllipse(CGame* game, s32 side_count, u32 centre_color, u32 edge_color, f32 x, f32 y, f32 z,
                             f32 size_x, f32 size_z, f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawColoredVertices(CGame* game, u32 primitive, const Mtx34* view, const ColoredVertex* vertices,
                                     s32 count);
f64 sin(f64 angle);
f64 cos(f64 angle);
void PSMTXConcat(const Mtx34* left, const Mtx34* right, Mtx34* result);
void PSMTXRotRad(Mtx34* matrix, char axis, f32 angle);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXMultVec(const Mtx34* matrix, const Vec* vec, Vec* result);
void PSMTXMultVecArray(const Mtx34* matrix, const Vec* vecs, Vec* results, u32 count);
void PSVECHalfAngle(const Vec* vec, const Vec* other, Vec* result);
HSD_DObj* HSD_JObjGetDObj(HSD_JObj* jobj);

extern const Vec shadow_angles; // the shadow lies flat: a quarter turn around x
extern CGame MainGame;
}

// Data of the unit, and the C library's float that is not a number.
extern Vec box_corners[BOX_CORNER_COUNT];
extern Vec shape_offset_template;
extern Vec shape_size_template;
extern s8 box_corners_ready;
extern int __float_nan[];
#define C_LIBRARY_NAN (*(f32*)__float_nan)

// A vector given by value: the original compiler gives the address of a copy.
#define VEC_BY_VALUE Vec
#define VALUE_OF(vec) (vec)
#define VEC_PRODUCT(vec, other) CVec_Multiply(vec, other)
// The word that holds a float in memory.
#define FLOAT_WORD(x) (*(s32*)&(x))
#define UNROLLED_LOOP_PATH(turns) ((void)0)
// XObj_DrawShadow is compiled (see xobj_exports.cpp).
#define XOBJ_DRAWS_SHADOW 1
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
#endif

// Operations gcsrc.h has no name for: a * c + b with one rounding (fmadds), b - a * c in double precision with one
// rounding (fnmsub), b - a * c (fnmsubs), the single quotient (fdivs), the estimate of 1 / sqrt(x) (frsqrte).
#if GC_ORIGINAL_COMPILER
#define XOBJ_FMADDS(a, c, b) ((a) * (c) + (b))
#define XOBJ_FNMSUB(a, c, b) ((b) - (a) * (c))
#define XOBJ_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define XOBJ_FDIVS(a, b) ((a) / (b))
#define XOBJ_FRSQRTE(x) __frsqrte(x)
#else
#define XOBJ_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define XOBJ_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define XOBJ_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define XOBJ_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define XOBJ_FRSQRTE(x) ::gc::fp::frsqrte(x)
#endif

// a / 2, which the original computes with a product by 0.5 (the same number).
#if GC_ORIGINAL_COMPILER
#define XOBJ_HALF(a) ((a) / 2.0f)
#else
#define XOBJ_HALF(a) GC_FMULS((a), 0.5f)
#endif

// a / 2 + b, which the original computes with one fmadds: the compiler turns the division into a product by 0.5.
#if GC_ORIGINAL_COMPILER
#define XOBJ_HALF_PLUS(a, b) ((a) / 2.0f + (b))
#else
#define XOBJ_HALF_PLUS(a, b) XOBJ_FMADDS(a, 0.5f, b)
#endif

// Declares the local CVec `name`, a copy of `*vec` made by the copy constructor the original compiler adds.
#if GC_ORIGINAL_COMPILER
#define LOCAL_VEC_COPY(name, vec) CVec name(*(vec))
#else
#define LOCAL_VEC_COPY(name, vec)                                                                                      \
    CVec name;                                                                                                         \
    static_cast<Vec&>(name) = *(vec);                                                                                  \
    GC_CONSTRUCT(CVec, name)
#endif

// Status of an object (names are [hypothesis]).
#define STATUS_HAS_SHAPES 0x0200000000000000ULL
#define STATUS_SHAPES_MOVED 0x0010000000000000ULL // cleared once the heights are computed again

#define SHAPE_TABLE_END (-1)
#define SHAPE_HEIGHT_COUNT 32

// flags of HSD_PEDesc (state.h of sysdolphin)
#define PE_ALPHA_UPDATE 0x02
#define PE_DST_ALPHA 0x04

// What the C library's fpclassify answers.
enum FloatClass {
    FLOAT_IS_NAN = 1,
    FLOAT_IS_INFINITE = 2,
    FLOAT_IS_ZERO = 3,
    FLOAT_IS_NORMAL = 4,
    FLOAT_IS_SUBNORMAL = 5
};

static inline s32 ClassifyFloat(f32 value)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(value) & 0x7F800000, float_exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH(FLOAT_WORD(value) & 0x007FFFFF))
            return FLOAT_IS_NAN;
        else
            return FLOAT_IS_INFINITE;
    case 0:
        if (GC_FALLS_THROUGH(FLOAT_WORD(value) & 0x007FFFFF))
            return FLOAT_IS_SUBNORMAL;
        else
            return FLOAT_IS_ZERO;
    }
    return FLOAT_IS_NORMAL;
}

// --- vectors --------------------------------------------------------------------------------------------------------

// The product of two vectors, component by component.
CVec CVec_Multiply(PTR(const CVec) vec, VEC_BY_VALUE other)
{
    LOCAL_VEC_COPY(result, vec);
    result.x = GC_FMULS(result.x, VALUE_OF(other).x);
    result.y = GC_FMULS(result.y, VALUE_OF(other).y);
    result.z = GC_FMULS(result.z, VALUE_OF(other).z);
    return result;
}

// --- shapes of an object --------------------------------------------------------------------------------------------

static inline u32 IsShapeEnabled(PTR(const XObj) object, s32 index)
{
    return object->enabled_shapes & (1 << index);
}

// Finds the enabled shape whose top is the highest.
void XObj_SelectHighestShape(PTR(XObj) object)
{
    object->selected_height = C_LIBRARY_NAN;
    for (s32 i = 0; GC_TAKEN(object->shapes[i].type != SHAPE_TABLE_END); i++) {
        if (GC_FALLS_THROUGH(IsShapeEnabled(object, i))) {
            if (GC_TAKEN(ClassifyFloat(object->selected_height) == FLOAT_IS_NAN) ||
                GC_FALLS_THROUGH(object->shape_heights[i] > object->selected_height)) {
                object->selected_shape = i;
                object->selected_height = object->shape_heights[i];
            }
        }
    }
}

// The place and the size of a shape, from hundredths. The original builds each vector from a zero one.
static inline Vec ShapeOffset(PTR(XObj) object, s32 index)
{
    Vec offset = shape_offset_template;
    offset.Set(XOBJ_FDIVS((f32)object->shapes[index].offset_x, 100.0f),
               XOBJ_FDIVS((f32)object->shapes[index].offset_y, 100.0f),
               XOBJ_FDIVS((f32)object->shapes[index].offset_z, 100.0f));
    return offset;
}

static inline Vec ShapeSize(PTR(XObj) object, s32 index)
{
    Vec size = shape_size_template;
    size.Set(XOBJ_FDIVS((f32)object->shapes[index].size_x, 100.0f),
             XOBJ_FDIVS((f32)object->shapes[index].size_y, 100.0f),
             XOBJ_FDIVS((f32)object->shapes[index].size_z, 100.0f));
    return size;
}

static inline f32 DegreesToRadians(f32 degrees)
{
    return GC_FMULS(0.017453292f, degrees);
}

// The angle of a shape around y, in the world.
static inline f32 ShapeAngle(PTR(const XObj) object, s32 index)
{
    return GC_FADDS(object->group2_object_vec.y, DegreesToRadians((f32)object->shapes[index].angle));
}

static inline s32 ShapeType(PTR(const XObj) object, s32 index)
{
    return object->shapes[index].type;
}

#define TRANSLATE_TO_OBJECT(matrix, object)                                                                            \
    PSMTXTrans(GC_ADDRESS_OF(matrix), object->group1_object_vec.x, object->group1_object_vec.y,                        \
               object->group1_object_vec.z)

// The C library's square root of a positive number: an estimate, then three steps of Newton's method.
static inline f32 SquareRoot(f64 x)
{
    f64 guess = XOBJ_FRSQRTE(x);
    guess = GC_FMUL(GC_FMUL(0.5, guess), XOBJ_FNMSUB(x, GC_FMUL(guess, guess), 3.0));
    guess = GC_FMUL(GC_FMUL(0.5, guess), XOBJ_FNMSUB(x, GC_FMUL(guess, guess), 3.0));
    guess = GC_FMUL(GC_FMUL(0.5, guess), XOBJ_FNMSUB(x, GC_FMUL(guess, guess), 3.0));
    return GC_FRSP(GC_FMUL(x, guess));
}

// Computes the height of the top of each shape, and the highest one.
void XObj_UpdateShapeHeights(PTR(XObj) object)
{
    for (s32 i = 0; i < SHAPE_HEIGHT_COUNT; i++)
        object->shape_heights[i] = C_LIBRARY_NAN;
    UNROLLED_LOOP_PATH(2);
    object->highest_height = C_LIBRARY_NAN;
    if (GC_FALLS_THROUGH((object->status.flags & STATUS_HAS_SHAPES) != 0)) {
        object->status.flags &= ~STATUS_SHAPES_MOVED;
        for (s32 i = 0; GC_TAKEN(object->shapes[i].type != SHAPE_TABLE_END); i++) {
            Vec offset = VEC_PRODUCT(GC_ADDRESS_OF(object->group3_object_vec),
                                     CVec_Add(GC_ADDRESS_OF(object->vec_b), ShapeOffset(object, i)));
            Vec size = VEC_PRODUCT(GC_ADDRESS_OF(object->group3_object_vec), ShapeSize(object, i));
            f32 angle = ShapeAngle(object, i);
            switch (GC_PATH_SWITCH(ShapeType(object, i), shape_type_path)) {
            case 0:
            case 1: {
                // A round shape: the height of its centre plus its size.
                GC_GUEST_LOCAL(CVec, centre);
                GC_GUEST_LOCAL(Mtx34, translation);
                GC_GUEST_LOCAL(Mtx34, shape_translation);
                GC_GUEST_LOCAL(Mtx34, rotation);
                GC_GUEST_LOCAL(Mtx34, scale);
                GC_GUEST_LOCAL(Mtx34, matrix);
                GC_CONSTRUCT(CVec, centre);
                centre.Set(0.0f, 0.0f, 0.0f);
                TRANSLATE_TO_OBJECT(translation, object);
                PSMTXTrans(GC_ADDRESS_OF(shape_translation), offset.x, offset.y, offset.z);
                PSMTXScale(GC_ADDRESS_OF(scale), size.x, size.y, size.z);
                PSMTXRotRad(GC_ADDRESS_OF(rotation), 'y', angle);
                PSMTXConcat(GC_ADDRESS_OF(translation), GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(matrix));
                PSMTXConcat(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(shape_translation), GC_ADDRESS_OF(matrix));
                PSMTXConcat(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(scale), GC_ADDRESS_OF(matrix));
                PSMTXMultVec(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(centre), GC_ADDRESS_OF(centre));
                object->shape_heights[i] = GC_FADDS(centre.y, size.y);
                break;
            }
            case 2: {
                // A box: the height of a corner of its upper side. The four edges of that side (two corners for each
                // one) are computed once, for the cube inside a sphere of radius 1.
                GC_GUEST_LOCAL(BoxCorners, points);
                GC_GUEST_LOCAL(Mtx34, translation);
                GC_GUEST_LOCAL(Mtx34, shape_translation);
                GC_GUEST_LOCAL(Mtx34, rotation);
                GC_GUEST_LOCAL(Mtx34, scale);
                GC_GUEST_LOCAL(Mtx34, matrix);
                TRANSLATE_TO_OBJECT(translation, object);
                PSMTXTrans(GC_ADDRESS_OF(shape_translation), offset.x, offset.y, offset.z);
                PSMTXScale(GC_ADDRESS_OF(scale), size.x, size.y, size.z);
                PSMTXRotRad(GC_ADDRESS_OF(rotation), 'y', angle);
                PSMTXConcat(GC_ADDRESS_OF(translation), GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(matrix));
                PSMTXConcat(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(shape_translation), GC_ADDRESS_OF(matrix));
                PSMTXConcat(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(scale), GC_ADDRESS_OF(matrix));
                f32 half = XOBJ_FDIVS(XOBJ_FDIVS(2.0f, SquareRoot(3.0)), 2.0f);
                if (GC_FALLS_THROUGH(!box_corners_ready)) {
                    box_corners[0].Set(-half, half, -half);
                    box_corners[1].Set(half, half, -half);
                    box_corners[2].Set(half, half, -half);
                    box_corners[3].Set(half, half, half);
                    box_corners[4].Set(half, half, half);
                    box_corners[5].Set(-half, half, half);
                    box_corners[6].Set(-half, half, half);
                    box_corners[7].Set(-half, half, -half);
                    box_corners_ready = 1;
                }
                PSMTXMultVecArray(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(box_corners[0]),
                                  GC_ADDRESS_OF(points.corners[0]), BOX_CORNER_COUNT);
                object->shape_heights[i] = GC_FSUBS(points.corners[0].y, 0.01f);
                break;
            }
            case 3: // no height
                break;
            case 5: {
                // A quadrilateral, whose corners are the places of four shapes in a row: the height of the first corner
                // plus half of the size, for the four of them.
                GC_GUEST_LOCAL(Mtx34, translation);
                GC_GUEST_LOCAL(Mtx34, rotation);
                GC_GUEST_LOCAL(Mtx34, scale);
                GC_GUEST_LOCAL(Mtx34, matrix);
                GC_GUEST_LOCAL(QuadCorners, points);
                s32 corner = 0;
                do {
                    points.corners[corner].CopyFrom(
                        CVec_Add(GC_ADDRESS_OF(object->vec_b), ShapeOffset(object, i + corner)));
                    corner++;
                } while (GC_TAKEN(corner < QUAD_CORNER_COUNT));
                Vec quad_size = VEC_PRODUCT(GC_ADDRESS_OF(object->group3_object_vec), ShapeSize(object, i));
                angle = ShapeAngle(object, i);
                TRANSLATE_TO_OBJECT(translation, object);
                PSMTXScale(GC_ADDRESS_OF(scale), quad_size.x, quad_size.y, quad_size.z);
                PSMTXRotRad(GC_ADDRESS_OF(rotation), 'y', angle);
                PSMTXConcat(GC_ADDRESS_OF(translation), GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(matrix));
                PSMTXConcat(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(scale), GC_ADDRESS_OF(matrix));
                PSMTXMultVecArray(GC_ADDRESS_OF(matrix), GC_ADDRESS_OF(points.corners[0]),
                                  GC_ADDRESS_OF(points.corners[0]), QUAD_CORNER_COUNT);
                object->shape_heights[i] = object->shape_heights[i + 1] = object->shape_heights[i + 2] =
                    object->shape_heights[i + 3] = GC_FSUBS(XOBJ_HALF_PLUS(size.y, points.corners[0].y), 0.01f);
                i += QUAD_CORNER_COUNT - 1;
                break;
            }
            }
            if (GC_TAKEN(ClassifyFloat(object->highest_height) == FLOAT_IS_NAN) ||
                GC_FALLS_THROUGH(object->shape_heights[i] > object->highest_height))
                object->highest_height = object->shape_heights[i];
        }
    }
}

// Disables every shape, and keeps the ones that were enabled.
void XObj_DisableShapes(PTR(XObj) object)
{
    if (GC_FALLS_THROUGH((object->status.flags & STATUS_HAS_SHAPES) != 0)) {
        object->previous_enabled_shapes = object->enabled_shapes;
        for (s32 i = 0; GC_TAKEN(object->shapes[i].type != SHAPE_TABLE_END); i++) {
            if (GC_FALLS_THROUGH(IsShapeEnabled(object, i)))
                object->enabled_shapes &= ~(1 << i);
        }
    }
}

// The direction halfway between two others.
CVec CVec_HalfAngle(PTR(const Vec) vec, PTR(const Vec) other)
{
    GC_GUEST_LOCAL(CVec, result);
    GC_CONSTRUCT(CVec, result);
    PSVECHalfAngle(vec, other, GC_ADDRESS_OF(result));
    return result;
}

// --- animation and shadow of an object ------------------------------------------------------------------------------

// Slot 31 of the vtable: takes the animation away from the object's joints.
void XObj_RemoveAnimation(PTR(XObj) object)
{
    CXObj_RemoveAnimation(object);
    object->status.flags &= ~OBJECT_STATUS_ANIMATED;
}

#if XOBJ_DRAWS_SHADOW
static inline u32 ShadowSize(PTR(const XObj) object)
{
    PTR(ObjectAttribute) attribute = object->attr_info.attribute;
    if (GC_FALLS_THROUGH(attribute != NULL))
        return attribute->shadow_size;
    return 0;
}

#define GX_BM_BLEND 1
#define GX_BL_SRCALPHA 4
#define GX_BL_INVSRCALPHA 5
#define GX_LO_SET 15
#define GX_TRIANGLESTRIP 0x98
#define ONE_SIDE_ANGLE 0.5235988f // 2 * pi / SHADOW_SIDE_COUNT

// Slot 45 of the vtable: draws at `position` a dark ellipse of the object's size, whose edge fades to nothing.
// `strength` is from 0 to 1.
void XObj_DrawShadow(PTR(XObj) object, PTR(const Vec) position, f32 strength)
{
    if (GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_SHADOW) != 0) &&
        GC_FALLS_THROUGH(ShadowSize(object) != 0)) {
        Vec centre = *position;
        Vec angles = shadow_angles;
        Vec size = CVec_Scale(&object->group3_object_vec, (f32)ShadowSize(object));

        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        u32 edge_color = FLOAT_TO_U32(GC_FMULS(128.0f, strength));
        u32 centre_color = FLOAT_TO_U32(GC_FMULS(160.0f, strength));
        DrawContext_DrawEllipse(&MainGame, SHADOW_SIDE_COUNT, centre_color, edge_color, centre.x, centre.y, centre.z,
                                size.x, size.z, angles.x, angles.y, angles.z);

        // The edge: from the ellipse, at half its size, to one and a half of the object's vector further.
        GC_GUEST_LOCAL(ShadowEdge, edge);
        for (s32 i = 0; i < SHADOW_SIDE_COUNT + 1; i++) {
            f32 angle = GC_FMULS(ONE_SIDE_ANGLE, (f32)i);
            ShadowEdgePoints& points = edge.points[i];

            points.inner.position.x = XOBJ_FNMSUBS(XOBJ_HALF(size.x), GC_FRSP(sin(angle)), centre.x);
            points.inner.position.z = XOBJ_FMADDS(XOBJ_HALF(size.z), GC_FRSP(cos(angle)), centre.z);
            points.inner.position.y = centre.y;
            points.inner.color = edge_color;
            points.outer.position.x = XOBJ_FNMSUBS(
                XOBJ_FMADDS(1.5f, object->group3_object_vec.x, XOBJ_HALF(size.x)), GC_FRSP(sin(angle)), centre.x);
            points.outer.position.z = XOBJ_FMADDS(
                XOBJ_FMADDS(1.5f, object->group3_object_vec.z, XOBJ_HALF(size.z)), GC_FRSP(cos(angle)), centre.z);
            points.outer.position.y = centre.y;
            points.outer.color = 0;
            (void)GC_TAKEN(i + 1 < SHADOW_SIDE_COUNT + 1); // the loop's test, at its end in the original
        }
        DrawContext_DrawColoredVertices(&MainGame, GX_TRIANGLESTRIP, &MainGame.current_camera->view_matrix,
                                        &edge.points[0].inner, (SHADOW_SIDE_COUNT + 1) * 2);
    }
}
#endif

// --- colours of an object -------------------------------------------------------------------------------------------

// Moves a number of a colour by its step for each frame, and stops it (no step left) once it reaches its target or goes
// past it.
static inline void StepToTarget(BE(f32)& value, BE(f32)& target, BE(f32)& step, u32 frames)
{
    if (GC_FALLS_THROUGH(value != target)) {
        value = XOBJ_FMADDS(step, (f32)frames, value);
        if (GC_FALLS_THROUGH(step > 0.0f) && GC_FALLS_THROUGH(value >= target)) {
            value = target;
            step = 0.0f;
        }
        if (GC_FALLS_THROUGH(step < 0.0f) && GC_FALLS_THROUGH(value <= target)) {
            value = target;
            step = 0.0f;
        }
    }
}

static inline void StepColor(ColorFade& fade, u32 frames)
{
    StepToTarget(fade.value[0], fade.target[0], fade.step[0], frames);
    StepToTarget(fade.value[1], fade.target[1], fade.step[1], frames);
    StepToTarget(fade.value[2], fade.target[2], fade.step[2], frames);
}

// The three numbers as the three high bytes of a word.
static inline u32 PackColor(ColorFade& fade)
{
    u32 color = FLOAT_TO_U32(fade.value[1]) << 16;
    color = (FLOAT_TO_U32(fade.value[0]) << 24) | color;
    return (FLOAT_TO_U32(fade.value[2]) << 8) | color;
}

// Moves the object's two colours, then packs each one into a word, for an object that has a joint.
void XObj_FadeColors(PTR(XObj) object, u32 frames)
{
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        for (s32 i = 0; i < 2; i++) {
            StepColor(object->color_fades[i], frames);
            GC_TAKEN(i + 1 < 2); // the original counts the turns down in CTR (bdnz)
        }
        object->first_color = PackColor(object->color_fades[0]);
        object->second_color = PackColor(object->color_fades[1]);
    }
}

// The next object of a joint, and the material of one (inline functions of dobj.h).
static inline PTR(HSD_DObj) HSD_DObjGetNext(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj != NULL) ? dobj->next : NULL;
}

static inline PTR(HSD_MObj) HSD_DObjGetMObj(PTR(HSD_DObj) dobj)
{
    return GC_FALLS_THROUGH(dobj != NULL) ? dobj->mobj : NULL;
}

// Sets the alpha that every material of the joint writes into the picture, or that they write none.
void JObj_SetDstAlpha(PTR(HSD_JObj) jobj, PTR(DstAlphaSettings) settings)
{
    s32 enabled;
    u8 alpha;
    alpha = (u8)settings->alpha;
    enabled = settings->enabled;
    for (PTR(HSD_DObj) dobj = HSD_JObjGetDObj(jobj); GC_TAKEN(dobj != NULL); dobj = HSD_DObjGetNext(dobj)) {
        PTR(HSD_MObj) mobj = HSD_DObjGetMObj(dobj);
        if (GC_FALLS_THROUGH(mobj != NULL) && GC_FALLS_THROUGH(mobj->pe != NULL)) {
            if (GC_FALLS_THROUGH(enabled))
                mobj->pe->flags |= PE_ALPHA_UPDATE | PE_DST_ALPHA;
            else
                mobj->pe->flags &= ~(PE_ALPHA_UPDATE | PE_DST_ALPHA);
            mobj->pe->dst_alpha = alpha;
        }
    }
}

// --- first state ----------------------------------------------------------------------------------------------------

static inline void ResetColorFade(ColorFade& fade, f32 value)
{
    fade.value[0] = fade.value[1] = fade.value[2] = value;
    fade.target[0] = fade.target[1] = fade.target[2] = value;
    fade.step[0] = fade.step[1] = fade.step[2] = 0.0f;
}

// Slot 36 of the vtable: what every object starts from.
void XObj_Reset(PTR(XObj) object)
{
    object->anm_queue.first_word = 0;
    object->word_788 = -1;
    object->word_78c = 0;
    object->float_790 = 0.0f;
    object->vec_b.Set(0.0f, 0.0f, 0.0f);
    object->anm_queue.second_word = 0;
    for (s32 i = 0; i < 16; i++) // unrolled in the original: no branch
        object->anm_queue.entries[i].animation = -1;
    object->float_898 = object->float_89c = C_LIBRARY_NAN;
    object->color_flags = 0;
    object->color_flags |= 0x80000000;
    ResetColorFade(object->color_fades[0], 255.0f);
    ResetColorFade(object->color_fades[1], 0.0f);
}
