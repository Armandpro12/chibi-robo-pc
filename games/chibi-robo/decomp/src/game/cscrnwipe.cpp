// Screen wipes (game/cscrnwipe.cpp): their colour and size go to their targets frame after frame, and they draw their
// colour over the whole screen, but for a shape they leave open. The unit also holds the difference and the quotient of
// vectors, and the shaking of the screen.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cscrnwipe_exports.cpp, which binds the functions
// it calls to guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI), ScreenShake is [hypothesis]; Class_Method names say what the function was seen to
// do [hypothesis]. SDK and C library names are the libraries'. Written from the disassembly of both versions (identical
// code in US and PAL, but for the number of frames in a second, which the European version reads from a variable).
#include "decomp/gcsrc.h"
#include "cscrnwipe.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void CScrnRoboeyes_Update(CScrnRoboeyes* wipe, u32 frames);
void CScrnRoboeyes_Clear(CScrnRoboeyes* wipe);
void CScrnWipeCustom_Draw(CScrnWipeCustom* wipe, CGame* game, s32 writes_depth);
void CScrnWipeTex_Draw(CScrnWipeTex* wipe, CGame* game, s32 writes_depth);
void CScrnWipeTile_Draw(CScrnWipeTile* wipe, CGame* game, s32 writes_depth);
void CScrnWipe_Draw(CScrnWipe* wipe, CGame* game, s32 writes_depth);
void CScrnWipe_Update(CScrnWipe* wipe, u32 frames);
void CScrnWipe_Start(CScrnWipe* wipe, f32 x, f32 y, f32 width, f32 height, f32 target_width, f32 target_height,
                     u8 red, u8 green, u8 blue, u8 alpha, u8 target_red, u8 target_green, u8 target_blue,
                     u8 target_alpha, f32 seconds, s32 stops_at_target_size);
void CScrnWipe_StartOneColor(CScrnWipe* wipe, f32 x, f32 y, f32 width, f32 height, f32 target_width,
                             f32 target_height, u8 red, u8 green, u8 blue, u8 alpha, f32 seconds,
                             s32 stops_at_target_size);
void CScrnWipe_Clear(CScrnWipe* wipe);
void CScrnColor_Draw(CScrnColor* color, CGame* game);
void CScrnColor_Update(CScrnColor* color, u32 frames);
void ScreenShake_Update(ScreenShake* shake, u32 frames);
CVec CVec_Divide(const CVec* vec, f32 divisor);
CVec CVec_Subtract(const CVec* vec, const Vec* other);
void ScreenShake_Clear(ScreenShake* shake);

// Functions of other units, of the C library and of the SDK this unit calls.
void CGXTev_SetPreset(CGXTev* self, s32 preset);
void CGXPixel_SetZBeforeTexture(CGXPixel* self, u8 enable);
void CGXPixel_SetDstAlpha(CGXPixel* self, u8 enable, u8 alpha);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetAlphaCompare(CGXPixel* self, u8 comparison0, u8 reference0, u8 operation, u8 comparison1,
                              u8 reference1);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void CGXPixel_SetAlphaUpdate(CGXPixel* self, u8 enable);
void CGXPixel_SetColorUpdate(CGXPixel* self, u8 enable);
void DrawContext_Prepare(CGame* game, s32 first_choice, s32 second_choice);
void DrawContext_DrawTexture(CGame* game, CTexObj* texture, u32 top_left_color, u32 top_right_color,
                             u32 bottom_right_color, u32 bottom_left_color, f32 x, f32 y, f32 z, f32 width, f32 height,
                             f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawRectangle(CGame* game, u32 top_left_color, u32 top_right_color, u32 bottom_right_color,
                               u32 bottom_left_color, f32 x, f32 y, f32 z, f32 width, f32 height, f32 angle_x,
                               f32 angle_y, f32 angle_z);
void DrawContext_DrawEllipse(CGame* game, s32 side_count, u32 centre_color, u32 edge_color, f32 x, f32 y, f32 z,
                             f32 width, f32 height, f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawQuad(CGame* game, u32 first_color, u32 second_color, u32 third_color, u32 fourth_color,
                          f32 first_x, f32 first_y, f32 first_z, f32 second_x, f32 second_y, f32 second_z, f32 third_x,
                          f32 third_y, f32 third_z, f32 fourth_x, f32 fourth_y, f32 fourth_z);
void DrawContext_DrawColoredVertices(CGame* game, u32 primitive, const Mtx34* view, const ColoredVertex* vertices,
                                     s32 count);
void DrawContext_DrawVertexArrays(CGame* game, u32 primitive, const Mtx34* view, const Vec* positions,
                                  const GXColor* colors, s32 count);
f64 sin(f64 angle);
f64 cos(f64 angle);
f64 fmod(f64 value, f64 divisor);
void PSMTXConcat(const Mtx34* left, const Mtx34* right, Mtx34* result);
void PSMTXTrans(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSMTXRotRad(Mtx34* matrix, char axis, f32 angle);
void PSMTXMultVecArray(const Mtx34* matrix, const Vec* vecs, Vec* results, u32 count);
void PSVECSubtract(const Vec* vec, const Vec* other, Vec* result);

extern const ScreenShapes screen_shapes;
#if VERSION == 1
extern s32 frames_per_second;
#endif
}

// The two functions cscrnwipe_exports.cpp leaves out are compiled.
#define CSCRNWIPE_DRAWS_ELLIPSES 1
// The bdnz of a copy the original compiler makes with a loop (marked by the companion).
#define COPY_LOOP_PATH(turns) ((void)0)
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
// A float to a byte given to a function.
#define FLOAT_TO_BYTE(x) ((u8)(x))
#endif

// How many frames a second has. The European version reads it from a variable.
#if VERSION == 1
#define FRAMES_PER_SECOND ((f32)frames_per_second)
#else
#define FRAMES_PER_SECOND 60.0f
#endif

// Operations gcsrc.h has no name for, each with one rounding: a * c + b (fmadds), a * c - b (fmsubs), b - a * c
// (fnmsubs), the single quotient (fdivs).
#if GC_ORIGINAL_COMPILER
#define SCREEN_FMADDS(a, c, b) ((a) * (c) + (b))
#define SCREEN_FMSUBS(a, c, b) ((a) * (c) - (b))
#define SCREEN_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define SCREEN_FDIVS(a, b) ((a) / (b))
#define SCREEN_HALF(a) ((a) / 2.0f)
#define SCREEN_HALF_PLUS(a, b) ((a) / 2.0f + (b))
#define SCREEN_HALF_MINUS(a, b) ((a) / 2.0f - (b))
#else
#define SCREEN_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define SCREEN_FMSUBS(a, c, b) single_fmsubs((a), (c), (b))
#define SCREEN_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define SCREEN_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define SCREEN_HALF(a) GC_FMULS((a), 0.5f)
#define SCREEN_HALF_PLUS(a, b) SCREEN_FMADDS(a, 0.5f, b)
#define SCREEN_HALF_MINUS(a, b) SCREEN_FMSUBS(a, 0.5f, b)
#endif

// Declares the local CVec `name`, a copy of `*vec` made by the copy constructor the original compiler adds: the three
// components as words, then the vtable pointer. Its address may be given to other code.
#if GC_ORIGINAL_COMPILER
#define LOCAL_VEC_COPY(name, vec) CVec name(*(vec))
#else
#define LOCAL_VEC_COPY(name, vec)                                                                                      \
    GC_GUEST_LOCAL(CVec, name);                                                                                        \
    static_cast<Vec&>(name) = *(vec);                                                                                  \
    GC_CONSTRUCT(CVec, name)
#endif

// --- values that go to a target -------------------------------------------------------------------------------------

// Moves `value` by `speed` for each frame, and stops it (no speed left) once it reaches its target or goes past it.
static inline void StepToTarget(BE(f32)& value, BE(f32)& target, BE(f32)& speed, u32 frames)
{
    if (GC_FALLS_THROUGH(value != target)) {
        value = SCREEN_FMADDS(speed, (f32)frames, value);
        if (GC_FALLS_THROUGH(speed > 0.0f) && GC_FALLS_THROUGH(value >= target)) {
            value = target;
            speed = 0.0f;
        }
        if (GC_FALLS_THROUGH(speed < 0.0f) && GC_FALLS_THROUGH(value <= target)) {
            value = target;
            speed = 0.0f;
        }
    }
}

// The four components of a screen colour (its three values are the current one, the target and the speed).
static inline void StepColor(PTR(CScrnColor) color, u32 frames)
{
    StepToTarget(color->value_a.red, color->value_b.red, color->value_c.red, frames);
    StepToTarget(color->value_a.green, color->value_b.green, color->value_c.green, frames);
    StepToTarget(color->value_a.blue, color->value_b.blue, color->value_c.blue, frames);
    StepToTarget(color->value_a.alpha, color->value_b.alpha, color->value_c.alpha, frames);
}

// --- wipes ----------------------------------------------------------------------------------------------------------

// Moves the wipe, then turns its two angles by 1.5 and 6 degrees for each frame.
void CScrnRoboeyes_Update(PTR(CScrnRoboeyes) wipe, u32 frames)
{
    GC_CALL(CScrnWipe_Update)(wipe, frames);
    if (GC_FALLS_THROUGH(wipe->active)) {
        wipe->slow_angle = SCREEN_FMADDS(0.02617993950843811f, (f32)frames, wipe->slow_angle);
        wipe->fast_angle = SCREEN_FMADDS(0.10471975803375244f, (f32)frames, wipe->fast_angle);
    }
}

static inline void ClearWipe(PTR(CScrnWipe) wipe)
{
    wipe->active = 0;
    wipe->center.x = wipe->center.y = 0.0f;
    wipe->size.x = wipe->size.y = 0.0f;
    wipe->target_size.x = wipe->target_size.y = 0.0f;
    wipe->size_speed.x = wipe->size_speed.y = 0.0f;
    wipe->value_a.Clear();
    wipe->value_b.Clear();
    wipe->value_c.Clear();
    wipe->angle = wipe->angle_speed = 0.0f;
}

void CScrnRoboeyes_Clear(PTR(CScrnRoboeyes) wipe)
{
    ClearWipe(wipe);
    wipe->slow_angle = 0.0f;
    wipe->fast_angle = 0.0f;
}

static inline bool SizeIsStill(PTR(CScrnWipe) wipe)
{
    return GC_FALLS_THROUGH(0.0f == wipe->size_speed.x) && GC_FALLS_THROUGH(0.0f == wipe->size_speed.y);
}

// --- drawing of the wipes -------------------------------------------------------------------------------------------

#define SCREEN_WIDTH 640.0f
#define SCREEN_HEIGHT 448.0f

// Values of the graphics library.
enum { GX_LESS = 1, GX_LEQUAL = 3, GX_GREATER = 4, GX_ALWAYS = 7 };
enum { GX_AOP_AND = 0 };
enum { GX_BM_NONE = 0, GX_BM_BLEND = 1 };
enum { GX_BL_SRCALPHA = 4, GX_BL_INVSRCALPHA = 5, GX_BL_DSTALPHA = 6, GX_BL_INVDSTALPHA = 7 };
enum { GX_LO_SET = 15 };
enum { GX_MODULATE = 0, GX_PASSCLR = 4 };
enum { GX_TRIANGLESTRIP = 0x98 };

// Copies four corners.
static inline void CopyCorners(Vec* corners, const ScreenCorners& source)
{
    *(ScreenCorners*)corners = source;
}

// Draws a rectangle in one colour.
static inline void DrawCorners(PTR(CGame) game, u32 color, const Vec* corners)
{
    DrawContext_DrawQuad(game, color, color, color, color, corners[0].x, corners[0].y, corners[0].z, corners[1].x,
                         corners[1].y, corners[1].z, corners[2].x, corners[2].y, corners[2].z, corners[3].x,
                         corners[3].y, corners[3].z);
}

// Four numbers from 0 to 255 as one word.
static inline u32 PackColor(f32 red, f32 green, f32 blue, f32 alpha)
{
    return (FLOAT_TO_U32(red) << 24) | (FLOAT_TO_U32(green) << 16) | (FLOAT_TO_U32(blue) << 8) | FLOAT_TO_U32(alpha);
}

// The settings every wipe starts with. With `writes_depth`, a rectangle without colour is first drawn in the depth
// buffer.
static inline void BeginWipe(PTR(CGame) game, PTR(const ScreenShapes) shapes, s32 writes_depth)
{
    if (GC_FALLS_THROUGH(writes_depth != 0)) {
        Vec corners[4];
        CopyCorners(corners, shapes->depth.first);
        CopyCorners(corners, shapes->depth.second);
        CGXPixel_SetZMode(game->pixel_settings, 1, GX_ALWAYS, 1);
        DrawCorners(game, 0, corners);
    }
    CGXPixel_SetAlphaCompare(game->pixel_settings, GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 255);
    DrawContext_Prepare(game, 0, 0);
    CGXPixel_SetBlendMode(game->pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    CGXPixel_SetZMode(game->pixel_settings, 1, GX_ALWAYS, 1);
}

// Draws the wipe's colour over the whole screen, where the depth buffer allows it, then puts the usual settings back.
static inline void EndWipe(PTR(CGame) game, PTR(const ScreenShapes) shapes, PTR(CScrnWipe) wipe, s32 writes_depth)
{
    Vec corners[4];
    CopyCorners(corners, shapes->wipe_color.first);
    CopyCorners(corners, shapes->wipe_color.second);
    u32 color = PackColor(wipe->value_a.red, wipe->value_a.green, wipe->value_a.blue, wipe->value_a.alpha);
    if (GC_FALLS_THROUGH(writes_depth != 0))
        CGXPixel_SetZMode(game->pixel_settings, 1, GX_LESS, 1);
    else
        CGXPixel_SetZMode(game->pixel_settings, 1, GX_LESS, 0);
    DrawCorners(game, color, corners);
    CGXPixel_SetAlphaCompare(game->pixel_settings, GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 255);
    CGXPixel_SetZMode(game->pixel_settings, 1, GX_LEQUAL, 0);
}

// The next functions draw the wipe's shape in the alpha of the image alone. First, the whole screen gets what the
// wipe's alpha leaves; then only what is above it is drawn, so the shape is the part with more alpha.
static inline void BeginMask(PTR(CGame) game, Vec* corners, const ScreenCornerValues& values, f32 alpha)
{
    CopyCorners(corners, values.first);
    CopyCorners(corners, values.second);
    CGXPixel_SetDstAlpha(game->pixel_settings, 0, 0);
    CGXPixel_SetColorUpdate(game->pixel_settings, 0);
    CGXPixel_SetAlphaUpdate(game->pixel_settings, 1);
    CGXPixel_SetBlendMode(game->pixel_settings, GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    CGXPixel_SetAlphaCompare(game->pixel_settings, GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 255);
    CGXPixel_SetZMode(game->pixel_settings, 0, GX_ALWAYS, 0);
    CGXTev_SetPreset(game->tev_settings, GX_PASSCLR);
    f32 opening = GC_FSUBS(255.0f, alpha);
    DrawCorners(game, FLOAT_TO_U32(opening) | 0xFF000000, corners);
    CGXPixel_SetBlendMode(game->pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    CGXPixel_SetAlphaCompare(game->pixel_settings, GX_GREATER, FLOAT_TO_BYTE(opening), GX_AOP_AND, GX_LEQUAL, 255);
}

// The colour is drawn again, all the less as the image has alpha: the shape stays open.
static inline void EndMask(PTR(CGame) game)
{
    CGXPixel_SetColorUpdate(game->pixel_settings, 1);
    CGXPixel_SetAlphaUpdate(game->pixel_settings, 0);
    CGXPixel_SetBlendMode(game->pixel_settings, GX_BM_BLEND, GX_BL_INVDSTALPHA, GX_BL_DSTALPHA, GX_LO_SET);
    CGXPixel_SetAlphaCompare(game->pixel_settings, GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 255);
    CGXPixel_SetZMode(game->pixel_settings, 1, GX_ALWAYS, 1);
}

#if CSCRNWIPE_DRAWS_ELLIPSES
// How much larger than the wipe's size the ellipses of a column are: they grow towards the middle of the screen.
static inline f32 DotGrowth(s32 column, f32 column_count)
{
    if (GC_FALLS_THROUGH((f32)column < SCREEN_HALF(column_count)))
        return GC_FMULS(0.2f, (f32)column);
    return GC_FMULS(0.2f, GC_FSUBS(column_count, (f32)column));
}

// Slot 3 of the vtable: the shape is a grid of ellipses, drawn without colour, that stay open by their depth.
void CScrnWipeCustom_Draw(PTR(CScrnWipeCustom) wipe, PTR(CGame) game, s32 writes_depth)
{
    PTR(const ScreenShapes) shapes = GC_ADDRESS_OF(screen_shapes);

    if (GC_FALLS_THROUGH(wipe->active != 0)) {
        BeginWipe(game, shapes, writes_depth);
        f32 spacing = 40.0f;
        for (s32 row = 0; GC_TAKEN((f32)row < SCREEN_HEIGHT / spacing); row++) {
            f32 top = GC_FMULS((f32)row, spacing);
            for (s32 column = 0; GC_TAKEN((f32)column < SCREEN_WIDTH / spacing); column++) {
                f32 x = SCREEN_FMADDS((f32)column, spacing, SCREEN_HALF(spacing));
                f32 growth = DotGrowth(column, SCREEN_WIDTH / spacing);
                f32 width = wipe->size.x;
                f32 height = wipe->size.y;
                width = SCREEN_FMADDS(width, growth, width);
                height = SCREEN_FMADDS(height, growth, height);
                DrawContext_DrawEllipse(game, 16, 0, 0, x, GC_FADDS(SCREEN_HALF(spacing), top), 0.0f, width, height,
                                        0.0f, 0.0f, 0.0f);
            }
        }
        EndWipe(game, shapes, wipe, writes_depth);
    }
}
#endif

// Slot 3 of the vtable: the shape is the wipe's texture.
void CScrnWipeTex_Draw(PTR(CScrnWipeTex) wipe, PTR(CGame) game, s32 writes_depth)
{
    PTR(const ScreenShapes) shapes = GC_ADDRESS_OF(screen_shapes);

    if (GC_FALLS_THROUGH(wipe->active != 0)) {
        BeginWipe(game, shapes, writes_depth);
        Vec corners[4];
        BeginMask(game, corners, shapes->texture_mask, wipe->value_a.alpha);
        CGXTev_SetPreset(game->tev_settings, GX_MODULATE);
        CGXPixel_SetZBeforeTexture(game->pixel_settings, 0);
        DrawContext_DrawTexture(game, GC_ADDRESS_OF(wipe->texture), 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                                wipe->center.x, wipe->center.y, 0.0f, wipe->size.x, wipe->size.y, 0.0f, 0.0f,
                                wipe->angle);
        CGXPixel_SetZBeforeTexture(game->pixel_settings, 1);
        EndMask(game);
        CGXTev_SetPreset(game->tev_settings, GX_PASSCLR);
        EndWipe(game, shapes, wipe, writes_depth);
    }
}

// Where the rectangle, `size` long around 0, starts and ends, and the same with its soft edge.
#define TILE_START(size) SCREEN_HALF(-(size))
#define TILE_END(size) SCREEN_HALF(size)
#define TILE_FAR_START(size, edge) SCREEN_HALF_MINUS(-(size), SCREEN_HALF(edge))
#define TILE_FAR_END(size, edge) SCREEN_HALF_PLUS(size, SCREEN_HALF(edge))
#define TILE_EDGE_WIDTH 24.0f

// Slot 3 of the vtable: the shape is a rectangle, with an edge that fades around it; both turn by the wipe's angle.
void CScrnWipeTile_Draw(PTR(CScrnWipeTile) wipe, PTR(CGame) game, s32 writes_depth)
{
    PTR(const ScreenShapes) shapes = GC_ADDRESS_OF(screen_shapes);

    if (GC_FALLS_THROUGH(wipe->active != 0)) {
        BeginWipe(game, shapes, writes_depth);
        Vec corners[4];
        BeginMask(game, corners, shapes->tile_mask, wipe->value_a.alpha);
        f32 edge_x = TILE_EDGE_WIDTH; // or the size of the shape, if it is smaller
        if (GC_FALLS_THROUGH(edge_x > wipe->size.x))
            edge_x = wipe->size.x;
        f32 edge_y = TILE_EDGE_WIDTH;
        if (GC_FALLS_THROUGH(edge_y > wipe->size.y))
            edge_y = wipe->size.y;
        DrawContext_DrawRectangle(game, 255, 255, 255, 255, wipe->center.x, wipe->center.y, 0.0f, wipe->size.x,
                                  wipe->size.y, 0.0f, 0.0f, wipe->angle);

        GC_GUEST_LOCAL(TileEdgePositions, edge);
        edge = shapes->tile_edge_positions;
        COPY_LOOP_PATH(sizeof(TileEdgePositions) / 8);
        edge.positions[0].x = TILE_START(wipe->size.x);
        edge.positions[0].y = TILE_START(wipe->size.y);
        edge.positions[1].x = TILE_FAR_START(wipe->size.x, edge_x);
        edge.positions[1].y = TILE_FAR_START(wipe->size.y, edge_y);
        edge.positions[2].x = TILE_FAR_END(wipe->size.x, edge_x);
        edge.positions[2].y = TILE_FAR_START(wipe->size.y, edge_y);
        edge.positions[3].x = TILE_START(wipe->size.x);
        edge.positions[3].y = TILE_START(wipe->size.y);
        edge.positions[4].x = TILE_END(wipe->size.x);
        edge.positions[4].y = TILE_START(wipe->size.y);
        edge.positions[5].x = TILE_FAR_END(wipe->size.x, edge_x);
        edge.positions[5].y = TILE_FAR_START(wipe->size.y, edge_y);
        edge.positions[6].x = TILE_FAR_END(wipe->size.x, edge_x);
        edge.positions[6].y = TILE_FAR_END(wipe->size.y, edge_y);
        edge.positions[7].x = TILE_END(wipe->size.x);
        edge.positions[7].y = TILE_START(wipe->size.y);
        edge.positions[8].x = TILE_END(wipe->size.x);
        edge.positions[8].y = TILE_END(wipe->size.y);
        edge.positions[9].x = TILE_FAR_END(wipe->size.x, edge_x);
        edge.positions[9].y = TILE_FAR_END(wipe->size.y, edge_y);
        edge.positions[10].x = TILE_FAR_START(wipe->size.x, edge_x);
        edge.positions[10].y = TILE_FAR_END(wipe->size.y, edge_y);
        edge.positions[11].x = TILE_END(wipe->size.x);
        edge.positions[11].y = TILE_END(wipe->size.y);
        edge.positions[12].x = TILE_START(wipe->size.x);
        edge.positions[12].y = TILE_END(wipe->size.y);
        edge.positions[13].x = TILE_FAR_START(wipe->size.x, edge_x);
        edge.positions[13].y = TILE_FAR_END(wipe->size.y, edge_y);
        edge.positions[14].x = TILE_FAR_START(wipe->size.x, edge_x);
        edge.positions[14].y = TILE_FAR_START(wipe->size.y, edge_y);
        edge.positions[15].x = TILE_START(wipe->size.x);
        edge.positions[15].y = TILE_END(wipe->size.y);
        edge.positions[16].x = TILE_START(wipe->size.x);
        edge.positions[16].y = TILE_START(wipe->size.y);
        edge.positions[17].x = TILE_FAR_START(wipe->size.x, edge_x);
        edge.positions[17].y = TILE_FAR_START(wipe->size.y, edge_y);
        GC_GUEST_LOCAL(TileEdgeColors, edge_colors);
        edge_colors = shapes->tile_edge_colors;
        COPY_LOOP_PATH(sizeof(TileEdgeColors) / 8);

        GC_GUEST_LOCAL(Mtx34, translation);
        GC_GUEST_LOCAL(Mtx34, rotation);
        GC_GUEST_LOCAL(Mtx34, placement);
        PSMTXTrans(GC_ADDRESS_OF(translation), wipe->center.x, wipe->center.y, 0.0f);
        PSMTXRotRad(GC_ADDRESS_OF(rotation), 'z', -wipe->angle);
        PSMTXConcat(GC_ADDRESS_OF(translation), GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(placement));
        PSMTXMultVecArray(GC_ADDRESS_OF(placement), GC_ADDRESS_OF(edge.positions[0]), GC_ADDRESS_OF(edge.positions[0]),
                          TILE_EDGE_VERTEX_COUNT);
        DrawContext_DrawVertexArrays(game, GX_TRIANGLESTRIP, GC_ADDRESS_OF(game->current_camera->view_matrix),
                                     GC_ADDRESS_OF(edge.positions[0]), GC_ADDRESS_OF(edge_colors.colors[0]),
                                     TILE_EDGE_VERTEX_COUNT);
        EndMask(game);
        EndWipe(game, shapes, wipe, writes_depth);
    }
}

#if CSCRNWIPE_DRAWS_ELLIPSES
#define ELLIPSE_EDGE_WIDTH 32.0f
#define ELLIPSE_SIDE_ANGLE 0.09817477f // 2 * pi / ELLIPSE_SIDE_COUNT

// Slot 3 of the vtable, of the circle too: the shape is an ellipse, with an edge that fades around it.
void CScrnWipe_Draw(PTR(CScrnWipe) wipe, PTR(CGame) game, s32 writes_depth)
{
    PTR(const ScreenShapes) shapes = GC_ADDRESS_OF(screen_shapes);

    if (GC_FALLS_THROUGH(wipe->active != 0)) {
        BeginWipe(game, shapes, writes_depth);
        Vec corners[4];
        BeginMask(game, corners, shapes->ellipse_mask, wipe->value_a.alpha);
        f32 edge_x = ELLIPSE_EDGE_WIDTH; // or the size of the shape, if it is smaller
        if (GC_FALLS_THROUGH(edge_x > wipe->size.x))
            edge_x = wipe->size.x;
        f32 edge_y = GC_FMULS(ELLIPSE_EDGE_WIDTH, SCREEN_FDIVS(wipe->size.y, wipe->size.x));
        if (GC_FALLS_THROUGH(edge_y > wipe->size.y))
            edge_y = wipe->size.y;
        DrawContext_DrawEllipse(game, ELLIPSE_SIDE_COUNT, 255, 255, wipe->center.x, wipe->center.y, 0.0f, wipe->size.x,
                                wipe->size.y, 0.0f, 0.0f, 0.0f);

        GC_GUEST_LOCAL(EllipseEdge, edge);
        for (s32 i = 0; i < ELLIPSE_SIDE_COUNT + 1; i++) {
            f32 angle = GC_FMULS(ELLIPSE_SIDE_ANGLE, (f32)i);
            EllipseEdgePoints& points = edge.points[i];

            points.inner.position.x =
                SCREEN_FNMSUBS(SCREEN_HALF(wipe->size.x), GC_FRSP(sin(angle)), wipe->center.x);
            points.inner.position.y =
                SCREEN_FMADDS(SCREEN_HALF(wipe->size.y), GC_FRSP(cos(angle)), wipe->center.y);
            points.inner.position.z = 0.0f;
            points.inner.color = 255;
            points.outer.position.x = SCREEN_FNMSUBS(SCREEN_HALF(GC_FADDS(wipe->size.x, edge_x)),
                                                     GC_FRSP(sin(angle)), wipe->center.x);
            points.outer.position.y = SCREEN_FMADDS(SCREEN_HALF(GC_FADDS(wipe->size.y, edge_y)),
                                                    GC_FRSP(cos(angle)), wipe->center.y);
            points.outer.position.z = 0.0f;
            points.outer.color = 0;
            (void)GC_TAKEN(i + 1 < ELLIPSE_SIDE_COUNT + 1); // the loop's test, at its end in the original
        }
        DrawContext_DrawColoredVertices(game, GX_TRIANGLESTRIP, GC_ADDRESS_OF(game->current_camera->view_matrix),
                                        GC_ADDRESS_OF(edge.points[0].inner), (ELLIPSE_SIDE_COUNT + 1) * 2);
        EndMask(game);
        EndWipe(game, shapes, wipe, writes_depth);
    }
}
#endif

// Turns the shape (its angle stays under a full turn), then moves its size and its colour to their targets.
void CScrnWipe_Update(PTR(CScrnWipe) wipe, u32 frames)
{
    if (GC_FALLS_THROUGH(wipe->active)) {
        if (GC_FALLS_THROUGH(0.0f != wipe->angle_speed))
            wipe->angle =
                GC_FRSP(fmod(SCREEN_FMADDS(wipe->angle_speed, (f32)frames, wipe->angle), 6.2831854820251465));
        StepToTarget(wipe->size.x, wipe->target_size.x, wipe->size_speed.x, frames);
        StepToTarget(wipe->size.y, wipe->target_size.y, wipe->size_speed.y, frames);
        StepColor(wipe, frames);
        if (GC_FALLS_THROUGH(wipe->stops_at_target_size) && GC_FALLS_THROUGH(SizeIsStill(wipe)))
            wipe->active = 0;
    }
}

static inline void StopIfStill(PTR(CScrnWipe) wipe)
{
    if (GC_FALLS_THROUGH(wipe->stops_at_target_size) && GC_FALLS_THROUGH(SizeIsStill(wipe)))
        wipe->active = 0;
}

// A size, the one it goes to and what it gains at each frame to be there in `seconds`; with no time, it is there. The
// speed is then left as it is, unless `clears_speed`.
static inline void StartSize(PTR(CScrnWipe) wipe, f32 width, f32 height, f32 target_width, f32 target_height,
                             f32 seconds, bool clears_speed)
{
    wipe->size.x = width;
    wipe->size.y = height;
    wipe->target_size.x = target_width;
    wipe->target_size.y = target_height;
    if (GC_FALLS_THROUGH(0.0f == seconds)) {
        wipe->size.x = target_width;
        wipe->size.y = target_height;
        if (clears_speed)
            wipe->size_speed.x = wipe->size_speed.y = 0.0f;
    } else {
        wipe->size_speed.x = SCREEN_FDIVS(GC_FSUBS(target_width, width), GC_FMULS(FRAMES_PER_SECOND, seconds));
        wipe->size_speed.y = SCREEN_FDIVS(GC_FSUBS(target_height, height), GC_FMULS(FRAMES_PER_SECOND, seconds));
    }
}

// Starts a wipe: its place, its first size and colour (0 to 255), the ones it goes to, and how long it takes. The order
// of the parameters is [hypothesis].
void CScrnWipe_Start(PTR(CScrnWipe) wipe, f32 x, f32 y, f32 width, f32 height, f32 target_width, f32 target_height,
                     u8 red, u8 green, u8 blue, u8 alpha, u8 target_red, u8 target_green, u8 target_blue,
                     u8 target_alpha, f32 seconds, s32 stops_at_target_size)
{
    wipe->active = 1;
    wipe->stops_at_target_size = stops_at_target_size;
    wipe->center.x = x;
    wipe->center.y = y;
    StartSize(wipe, width, height, target_width, target_height, seconds, false);
    wipe->value_a.Set(red, green, blue, alpha);
    wipe->value_b.Set(target_red, target_green, target_blue, target_alpha);
    if (GC_FALLS_THROUGH(0.0f == seconds)) {
        wipe->value_a.Set(target_red, target_green, target_blue, target_alpha);
        wipe->value_c.Clear();
    } else {
        wipe->value_c.Set(
            SCREEN_FDIVS(GC_FSUBS((f32)target_red, (f32)red), GC_FMULS(FRAMES_PER_SECOND, seconds)),
            SCREEN_FDIVS(GC_FSUBS((f32)target_green, (f32)green), GC_FMULS(FRAMES_PER_SECOND, seconds)),
            SCREEN_FDIVS(GC_FSUBS((f32)target_blue, (f32)blue), GC_FMULS(FRAMES_PER_SECOND, seconds)),
            SCREEN_FDIVS(GC_FSUBS((f32)target_alpha, (f32)alpha), GC_FMULS(FRAMES_PER_SECOND, seconds)));
    }
    StopIfStill(wipe);
}

// The same with one colour that does not change. The original gives it as the speed too: without effect, because a
// colour that is at its target does not move.
void CScrnWipe_StartOneColor(PTR(CScrnWipe) wipe, f32 x, f32 y, f32 width, f32 height, f32 target_width,
                             f32 target_height, u8 red, u8 green, u8 blue, u8 alpha, f32 seconds,
                             s32 stops_at_target_size)
{
    wipe->active = 1;
    wipe->stops_at_target_size = stops_at_target_size;
    wipe->center.x = x;
    wipe->center.y = y;
    StartSize(wipe, width, height, target_width, target_height, seconds, true);
    wipe->value_a.Set(red, green, blue, alpha);
    wipe->value_b.Set(red, green, blue, alpha);
    wipe->value_c.Set(red, green, blue, alpha);
    StopIfStill(wipe);
}

void CScrnWipe_Clear(PTR(CScrnWipe) wipe)
{
    ClearWipe(wipe);
}

static inline bool HasColor(PTR(CScrnColor) color)
{
    return GC_TAKEN(0.0f != color->value_a.red) || GC_TAKEN(0.0f != color->value_a.green) ||
           GC_TAKEN(0.0f != color->value_a.blue) || GC_FALLS_THROUGH(0.0f != color->value_a.alpha);
}

// Draws the current colour over the whole screen, unless its four numbers are zero.
void CScrnColor_Draw(PTR(CScrnColor) color, PTR(CGame) game)
{
    PTR(const ScreenShapes) shapes = GC_ADDRESS_OF(screen_shapes);

    if (GC_FALLS_THROUGH(HasColor(color))) {
        f32 red = color->value_a.red;
        Vec corners[4];
        CopyCorners(corners, shapes->color.first);
        CopyCorners(corners, shapes->color.second);
        u32 word = PackColor(red, color->value_a.green, color->value_a.blue, color->value_a.alpha);
        DrawContext_Prepare(game, 0, 0);
        CGXPixel_SetBlendMode(game->pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        CGXPixel_SetZMode(game->pixel_settings, 1, GX_LESS, 0);
        DrawCorners(game, word, corners);
    }
}

void CScrnColor_Update(PTR(CScrnColor) color, u32 frames)
{
    StepColor(color, frames);
}

// --- shaking of the screen ------------------------------------------------------------------------------------------

// Moves the amplitude to its target and turns the shaking the other way.
void ScreenShake_Update(PTR(ScreenShake) shake, u32 frames)
{
    StepToTarget(shake->amplitude.x, shake->target_amplitude.x, shake->amplitude_speed.x, frames);
    StepToTarget(shake->amplitude.y, shake->target_amplitude.y, shake->amplitude_speed.y, frames);
    StepToTarget(shake->amplitude.z, shake->target_amplitude.z, shake->amplitude_speed.z, frames);
    shake->sign = -shake->sign;
}

// --- vectors --------------------------------------------------------------------------------------------------------

// vec / divisor.
CVec CVec_Divide(PTR(const CVec) vec, f32 divisor)
{
    LOCAL_VEC_COPY(result, vec);
    result.x = SCREEN_FDIVS(result.x, divisor);
    result.y = SCREEN_FDIVS(result.y, divisor);
    result.z = SCREEN_FDIVS(result.z, divisor);
    return result;
}

// vec - other. The original takes the second vector by value: the caller gives the address of a copy.
CVec CVec_Subtract(PTR(const CVec) vec, PTR(const Vec) other)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECSubtract(GC_ADDRESS_OF(result), other, GC_ADDRESS_OF(result));
    return result;
}

// Nothing shakes; the first way is the positive one.
void ScreenShake_Clear(PTR(ScreenShake) shake)
{
    shake->amplitude.Set(0.0f, 0.0f, 0.0f);
    shake->target_amplitude.Set(0.0f, 0.0f, 0.0f);
    shake->amplitude_speed.Set(0.0f, 0.0f, 0.0f);
    shake->sign = 1;
}
