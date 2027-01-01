// The game's main C++ unit (game/game.cpp): constructors of its base classes (game.h), the setters of a joint's
// translation, rotation and scale, small methods of the camera, the light, the camera actions and the interpolations,
// and the start of the disc and auxiliary memory libraries.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through game_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. A constructor's
// steps (GC_CONSTRUCT, GC_SET_VTABLE) are the ones the original compiler adds on its own, in its order. Names: classes
// from the game's type descriptors (RTTI); Class_Method names say what the function was seen to do [hypothesis], the
// numbers in the camera actions' names are the place in their vtable or in the object. HSD, SDK and C library names are
// the libraries'. Written from the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "game.h"
#include "game_types.h"
#include "main_game.h"
#include "xobjchr.h"
#include "xobj_constructors.h"
#include "xobjlight.h"
#include "xobjmap.h"

class CScrnFade; // the class of a function that does nothing: nothing of it is read here

#if GC_ORIGINAL_COMPILER
extern "C" {
// Methods of the unit, under the names of the tables.
s32 CGame_GetMode8(CGame* game);
CCamera* GetMotionCamera(CGame* game);
s32 CGame_GetWordBeforeFlags(CGame* game);
CCamera* CGame_GetCamera(CGame* game);
u32* CGame_GetMember14(CGame* game);
void XObj_NoOp46(XObj* object);
void CLight_SetPosition(CLight* light, f32 x, f32 y, f32 z);
void CCamera_SetVecA4(CCamera* camera, f32 x, f32 y, f32 z);
CVec CVec_Add(const CVec* vec, const Vec* other);
CVec CVec_Scale(const CVec* vec, f32 scale);
void CGame_ListActiveObjects(CGame* game);
void CGame_SelectLights(CGame* game);
void CCamera_SetScissor(CCamera* camera, u16 left, u16 right, u16 top, u16 bottom);
void CCamera_SetViewport(CCamera* camera, f32 left, f32 right, f32 top, f32 bottom);
void CScrnFade_NoOp1(CScrnFade* fade);
void CCamera_SetFov(CCamera* camera, f32 fov);
void CCamera_SetFloatE4(CCamera* camera, f32 value);
void FbSubwin_Clear(FbSubwin* window);
void CCamera_SetVec94(CCamera* camera, f32 x, f32 y, f32 z);
void FbMirror_NoOp1(FbMirror* mirror);
f32 CCameraActionArea_GetGlobalDistance(CCameraAction* action);
void CCameraActionAnim_NoOp1(CCameraAction* action);
void CCameraActionDefault_NoOp5(CCameraAction* action);
void CCameraActionAnim_NoOp6(CCameraAction* action);
void CCameraAction_SetVecA(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetVecB(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetVecC(CCameraAction* action, f32 x, f32 y, f32 z);
void CCameraAction_SetFloat30(CCameraAction* action, f32 value);
void CCameraAction_SetFloat34(CCameraAction* action, f32 value);
s32 CCameraAction_ReturnZero18(CCameraAction* action);
s32 CCameraAction_GetResult(CCameraAction* action);
f32 CCameraAction_GetConstant20(CCameraAction* action);
s32 CCameraAction_ReturnZero21(CCameraAction* action);
s32 CInterpolationEaseOutDivide_Start(CInterpolationEaseOutDivide* interpolation, f32 value, f32 target, f32 divisor);
s32 CInterpolationEaseOutDivide_Update(CInterpolationEaseOutDivide* interpolation);
f32 CInterpolationEaseOutDivide_GetValue(CInterpolationEaseOutDivide* interpolation);
void CJObj_SetTranslate(CJObj* object, const Vec* translate, s32 force);
void CJObj_SetScaleXYZ(CJObj* object, f32 x, f32 y, f32 z, s32 force);
void CJObj_SetScale(CJObj* object, const Vec* scale, s32 force);
void CJObj_SetRotation(CJObj* object, const Vec* rotate, s32 force);
void CLight_SetInterest(CLight* light, f32 x, f32 y, f32 z);
void CCamera_SetScale(CCamera* camera, f32 x, f32 y, f32 z);
void CCamera_SetVecB4(CCamera* camera, f32 x, f32 y, f32 z);
void init_dvd(void);
void init_aram(void);
void vi_draw_done_xfb(s32 idx);
void Microphone_MeasureLevel(void* buffer);
void CGame_DrawMovie(CGame* game);
void CCamera_SetVecA4From(CCamera* camera, const Vec* vec);
void CCameraActionArea_PrepareGameWork(CInterfaceCameraAction* action);
void CGame_ParseStageData(CGame* game, s32 argc, char** argv);
void FbSubwin_Update(FbSubwin* window, u32 frames);
void CCamera_SetVec94From(CCamera* camera, const Vec* vec);
void CCameraAction_SetVecAFrom(CInterfaceCameraAction* action, const Vec* vec);
void CCameraAction_SetVecBFrom(CInterfaceCameraAction* action, const Vec* vec);
void CCameraAction_SetVecCFrom(CInterfaceCameraAction* action, const Vec* vec);
s32 CVectorEaseInOutInterpolation_Start(CVectorEaseInOutInterpolation* interpolation, const Vec* from, const Vec* to,
                                        f32 duration);
u8 CVectorEaseInOutInterpolation_UpdateSteps(CVectorEaseInOutInterpolation* interpolation, u32 steps, f32 elapsed);
Vec CVectorEaseInOutInterpolation_GetValue(CVectorEaseInOutInterpolation* interpolation);
u8 CInterpolationEaseOutDivide_UpdateSteps(CInterpolationEaseOutDivide* interpolation, u32 steps, f32 elapsed);
CLight* SceneLights_InitSecondSet(CLight* lights);
CLight* SceneLights_InitMainSet(CLight* lights);
void DrawContext_SetUpForGame(DrawContext* self);

// Functions of the SDK and of the HSD library this unit calls.
void PSMTXScale(Mtx34* matrix, f32 x, f32 y, f32 z);
void PSVECAdd(const Vec* vec, const Vec* other, Vec* result);
void PSVECScale(const Vec* vec, Vec* result, f32 scale);
s32 DVDSetAutoFatalMessaging(s32 enable);
s32 DVDChangeDir(const char* path);
u32 ARInit(u32* block_table, u32 block_count);
void ARQInit(void);
void HSD_LObjSetInterest(HSD_LObj* lobj, Vec* interest);
void HSD_LObjSetPosition(HSD_LObj* lobj, Vec* position);
void HSD_CObjSetFov(HSD_CObj* cobj, f32 fov);
void HSD_CObjSetScissorx4(HSD_CObj* cobj, u16 left, u16 right, u16 top, u16 bottom);
void HSD_CObjSetViewportfx4(HSD_CObj* cobj, f32 left, f32 right, f32 top, f32 bottom);
void HSD_CObjSetProjectionType(HSD_CObj* cobj, u8 projection_type);
void HSD_ShadowSetActive(HSD_Shadow* shadow, s32 active);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
void HSD_VIDrawDoneXFB(s32 idx);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void __assert(const char* file, s32 line, const char* expression);

// The microphone, the movies, the settings the game draws with, the lights and the game's state (other units).
s32 Microphone_GetChannel(void);
s32 Microphone_GetSampleCount(void);
void Microphone_ReadSamples(s16** samples, s32 count);
void Microphone_SkipSamples(s32 count);
s32 CMovie_PrepareFrame(CMovie* movie);
void CMovie_DrawPreparedFrame(CMovie* movie, f32 x, f32 y, f32 width, f32 height);
void CMovie_FinishFrame(CMovie* movie);
void CMovie_DrawFrame(CMovie* movie, f32 x, f32 y, f32 width, f32 height);
void CGXPixel_SetColorUpdate(CGXPixel* self, u8 enable);
void CGXPixel_SetAlphaUpdate(CGXPixel* self, u8 enable);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void CGXPixel_SetAlphaCompare(CGXPixel* self, u8 comparison0, u8 reference0, u8 operation, u8 comparison1,
                              u8 reference1);
void CGXPixel_Apply(CGXPixel* self, s32 everything);
void CGXTev_Apply(CGXTev* self, s32 everything);
void CGXChannels_Apply(CGXChannels* self, s32 everything);
void GameWork_Prepare(GameWork* work);
s32 find_stage_index(const char* name);
void CLight_Init(CLight* self, u32 flags, s32 makes_shadow);
void DrawContext_SetRenderMode(DrawContext* self, u32 mode, s32 horizontal_overscan, s32 vertical_overscan, s32 last);
void DrawContext_SetScale(DrawContext* self, f32 scale);
void DrawContext_InitPixel(DrawContext* self, CGXPixel* pixel, u8 color_update, u8 alpha_update, PixelBlend blend,
                           PixelAlphaCompare alpha_compare, PixelDstAlpha dst_alpha, PixelZMode z_mode,
                           u8 z_before_texture, u8 dither, s32 cull_mode, PixelSize line, PixelSize point);
void DrawContext_InitTev(DrawContext* self, CGXTev* tev, s32 stage, TevOrder order, TevOperation color_operation,
                         TevInputs color_inputs, TevOperation alpha_operation, TevInputs alpha_inputs);
void DrawContext_InitChannel(DrawContext* self, CGXChannels* channels, s32 channel, ChannelControl control,
                             GXColor ambient, GXColor material);
void HSD_StateInvalidate(s32 state);
void HSD_LObjSetColor(HSD_LObj* lobj, GXColor color);
void HSD_SetRenderPixelFormat(s32 pixel_format, s32 z_format);
void HSD_ZListSetSortModes(s32 translucent, s32 textured_edge);
VIDrawDoneCallback HSD_VISetUserGXDrawDoneCallback(VIDrawDoneCallback callback);
void GXSetPixelFmt(s32 pixel_format, s32 z_format);
void GXSetCopyFilter(u8 antialiased, const u8* sample_pattern, u8 vertical_filter, const u8* filter);
void GXSetClipMode(s32 mode);
void* memset(void* destination, s32 value, u32 size);
char* strtok(char* text, const char* separators);
s32 strcmp(const char* text, const char* other);
}

// Zero-initialised data of the unit.
extern Vec vec_zero_template;
extern GameWork game_work;
extern u32 aram_block_table[8];

// Other data, of the unit and of the game.
extern CGame MainGame;
extern StageData stageData;
extern VideoState hsd_vi;
#if VERSION == 1
extern s32 frames_per_second;
#endif
extern const s32 microphone_sample_steps[3];
extern const s32 microphone_sample_thresholds[3];
extern s32 microphone_peak;
extern s32 microphone_peak_above_1000;
extern u32 microphone_positions[2];

// The settings DrawContext_SetUpForGame gives; the structures are below.
extern const u8 display_color_update;
extern const u8 display_alpha_update;
extern const PixelDstAlpha display_dst_alpha;
extern const u8 display_z_before_texture;
extern const u8 display_dither;
extern const s32 display_cull_mode;
extern const PixelSize display_line;
extern const PixelSize display_point;
extern const s32 display_tev_stage;
extern const s32 display_color0_channel;
extern const s32 display_alpha0_channel;
extern const GXColor display_color0_ambient;
extern const GXColor display_color0_material;
extern const GXColor display_alpha0_ambient;
extern const GXColor display_alpha0_material;
extern const GXColor display_background_color;

// The word that holds a float in memory.
#define FLOAT_WORD(x) (*(s32*)&(x))
// These three are compiled (see game_exports.cpp).
#define GAME_PREPARES_GAME_WORK 1
#define GAME_PARSES_STAGE_DATA 1
#define GAME_SETS_UP_DISPLAY 1
#endif

// Operations gcsrc.h has no name for: a * c + b with one rounding (fmadds), the single quotient (fdivs).
#if GC_ORIGINAL_COMPILER
#define GAME_FMADDS(a, c, b) ((a) * (c) + (b))
#define GAME_FDIVS(a, b) ((a) / (b))
#else
#define GAME_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define GAME_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#endif

// b - a * c with one rounding (fnmsubs); a / 2, which the original compiler computes with 0.5; the condition of a loop
// the original tests before its first turn (falls through), then at the end of each turn (taken).
#if GC_ORIGINAL_COMPILER
#define GAME_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define HALF_OF(a) ((a) / 2.0f)
#define COUNTED_LOOP(first_turn, condition) (condition)
#else
#define GAME_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define HALF_OF(a) GC_FMULS((a), 0.5f)
#define COUNTED_LOOP(first_turn, condition) ((first_turn) ? GC_FALLS_THROUGH(condition) : GC_TAKEN(condition))
#endif

// Arguments of the graphics library's GXSetBlendMode, GXSetAlphaCompare and GXSetZMode.
enum {
    GX_BM_NONE = 0,
    GX_BM_BLEND = 1,
    GX_BL_SRCALPHA = 4,
    GX_BL_INVSRCALPHA = 5,
    GX_LO_SET = 15,
    GX_LEQUAL = 3,
    GX_GREATER = 4,
    GX_ALWAYS = 7,
    GX_AOP_AND = 0
};

#if GC_ORIGINAL_COMPILER
// The structures of DrawContext_SetUpForGame, among the constants of the unit: DisplayDefaults (game_types.h) is where
// they are. Blending by the alpha of the source, nothing drawn below an alpha of 1, a depth test that always passes;
// the combiner gives the colour of the channel.
static const PixelBlend display_blend = {GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET};
static const PixelAlphaCompare display_alpha_compare = {GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF};
static const PixelZMode display_z_mode = {1, GX_ALWAYS, 1};
static const TevOrder display_tev_order = {0xFF, 0xFF, 4};
static const TevOperation display_color_operation = {0, 0, 0, 1, 0};
static const TevInputs display_color_inputs = {10, 15, 15, 15};
static const TevOperation display_alpha_operation = {0, 0, 0, 1, 0};
static const TevInputs display_alpha_inputs = {5, 7, 7, 7};
static const ChannelControl display_color0_control = {0, 0, 0, 0, 2, 2};
static const ChannelControl display_alpha0_control = {0, 0, 0, 0, 0, 2};
#endif

// Flags of an HSD joint: the first two are jobj.h's; the names of the others come from their effect here [hypothesis].
#define JOBJ_MTX_DIRTY 0x00000040u    // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u // its matrix is set by the game, never computed
#define JOBJ_ROTATE_IS_QUATERNION 0x00020000u // its rotation is a quaternion, otherwise three angles
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u     // a new scale, rotation or translation does not change its matrix

// Flags of the state of an object [hypothesis on the names, from the lists they decide].
#define OBJECT_STATUS_ACTIVE 1
#define OBJECT_STATUS_LISTED_FIRST 0x4000

// The kind of projection of an HSD camera, by its number in sysdolphin/baselib/cobj.h.
#define PROJ_ORTHO 3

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

// --- the game's state -----------------------------------------------------------------------------------------------

// __dt__4CVecFv comes before these functions: the original compiler makes it (game_exports.cpp has clang's).

static inline bool IsInRange(s32 value, s32 first, s32 end)
{
    return GC_FALLS_THROUGH(value >= first) && GC_FALLS_THROUGH(value < end);
}

static inline bool IsEitherWordInRange(PTR(CGame) game)
{
    bool in_range = false;
    if (GC_TAKEN(IsInRange(game->word_472c, 1, 15)) || GC_FALLS_THROUGH(IsInRange(game->word_4930, 1, 23)))
        in_range = true;
    return in_range;
}

// 1 when one of two numbers is in its range, otherwise 2 [hypothesis on the name: what the numbers are is not known].
s32 CGame_GetMode8(PTR(CGame) game)
{
    return IsEitherWordInRange(game) ? 1 : 2;
}

PTR(CCamera) GetMotionCamera(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->motion_camera);
}

s32 CGame_GetWordBeforeFlags(PTR(CGame) game)
{
    return game->word_before_flags;
}

PTR(CCamera) CGame_GetCamera(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->camera);
}

PTR(BE(u32)) CGame_GetMember14(PTR(CGame) game)
{
    return GC_ADDRESS_OF(game->member_14);
}

// --- the microphone -------------------------------------------------------------------------------------------------

#define MICROPHONE_BUFFER_SIZE 0x280 // 160 samples for each of two channels
#define MICROPHONE_BUFFER_SAMPLES 160
#define LOUD_LEVEL 1000

// Called with a buffer of sound to fill [hypothesis]: leaves it silent, and keeps the highest level of the samples of
// the microphone that the same time takes. A position in the samples is in 16.16; what is left of it after the last
// whole sample is kept for the next call. The more samples wait, the larger the step.
void Microphone_MeasureLevel(PTR(void) buffer)
{
    s32 channel;
    s32 count;
    s32 whole;
    s32 step;
    u32 position;
    PTR(BE(u32)) fraction;
    PTR(BE(s16)) sample;
    s32 i;
    // Left as it is when Microphone_ReadSamples gives nothing: the original reads it all the same.
    GC_GUEST_LOCAL_AT(PTR(BE(s16)), samples, 0x28);

    memset(buffer, 0, MICROPHONE_BUFFER_SIZE);
    channel = Microphone_GetChannel();
    fraction = GC_ADDRESS_OF(microphone_positions[channel]);
    count = Microphone_GetSampleCount();
    if (GC_FALLS_THROUGH(count < 0)) {
        *fraction = 0;
        return;
    }
    if (GC_TAKEN(count < microphone_sample_thresholds[0]))
        return;

    if (GC_FALLS_THROUGH(count < microphone_sample_thresholds[1]))
        step = microphone_sample_steps[0];
    else if (GC_FALLS_THROUGH(count < microphone_sample_thresholds[2]))
        step = microphone_sample_steps[1];
    else
        step = microphone_sample_steps[2];

    position = *fraction;
    position += step * (MICROPHONE_BUFFER_SAMPLES - 1);
    whole = position >> 16;
    Microphone_ReadSamples(GC_ADDRESS_OF(samples), whole + 4);
    sample = samples;
    for (i = 0; COUNTED_LOOP(i == 0, i < whole + 4); i++) {
        s32 level = *sample;

        if (GC_FALLS_THROUGH(level > microphone_peak))
            microphone_peak = level;
        if (GC_FALLS_THROUGH(level > LOUD_LEVEL) && GC_FALLS_THROUGH(level > microphone_peak_above_1000))
            microphone_peak_above_1000 = level;
        sample++;
    }

    position += step;
    *fraction = position & 0xFFFF;
    Microphone_SkipSamples(position >> 16);
}

// --- the movie ------------------------------------------------------------------------------------------------------

#define SCREEN_WIDTH 640.0f
#define SCREEN_HEIGHT 448.0f
#define FP_CLASS_NAN 1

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

static inline void MarkChanged(BE(s32)& changed)
{
    if (GC_FALLS_THROUGH(changed == 0))
        changed = 1;
}

// Every setting will be given again: the movie's own drawing left others in the graphics processor.
static inline void MarkSettingsChanged(PTR(CGame) game)
{
    if (GC_FALLS_THROUGH(game->pixel_settings != NULL)) {
        PTR(CGXPixel) pixel = game->pixel_settings;

        MarkChanged(pixel->description_changed);
        MarkChanged(pixel->cull_mode_changed);
        MarkChanged(pixel->line_width_changed);
        MarkChanged(pixel->point_size_changed);
    }
    if (GC_FALLS_THROUGH(game->tev_settings != NULL)) {
        PTR(CGXTev) tev = game->tev_settings;

        MarkChanged(tev->stage_changed);
        MarkChanged(tev->coord_count_changed);
        MarkChanged(tev->coord_changed);
    }
    if (GC_FALLS_THROUGH(game->channel_settings != NULL))
        MarkChanged(game->channel_settings->changed);
}

// Draws the movie, if there is one. A size that is not a number is the frame's own one; a place that is not a number
// is the one that puts the movie in the middle of the screen.
void CGame_DrawMovie(PTR(CGame) game)
{
    f32 width;
    f32 height;
    f32 x;
    f32 y;
    s32 pass;

    if (GC_FALLS_THROUGH(game->movie.state != 0)) {
        if (GC_FALLS_THROUGH(class_of_float(game->movie_width) == FP_CLASS_NAN))
            width = (f32)game->movie.frame_width;
        else
            width = game->movie_width;
        if (GC_FALLS_THROUGH(class_of_float(game->movie_height) == FP_CLASS_NAN))
            height = (f32)game->movie.frame_height;
        else
            height = game->movie_height;
        if (GC_FALLS_THROUGH(class_of_float(game->movie_x) == FP_CLASS_NAN))
            x = HALF_OF(GC_FSUBS(SCREEN_WIDTH, width));
        else
            x = game->movie_x;
        if (GC_FALLS_THROUGH(class_of_float(game->movie_y) == FP_CLASS_NAN))
            y = HALF_OF(GC_FSUBS(SCREEN_HEIGHT, height));
        else
            y = game->movie_y;

        CGXPixel_SetColorUpdate(MainGame.pixel_settings, 1);
        CGXPixel_SetAlphaUpdate(MainGame.pixel_settings, 0);
        CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_ALWAYS, 0);
        if (GC_FALLS_THROUGH(game->movie.drawn_in_passes != 0)) {
            CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
            CGXPixel_SetAlphaCompare(MainGame.pixel_settings, GX_GREATER, 0x20, GX_AOP_AND, GX_LEQUAL, 0xFF);
            if (GC_FALLS_THROUGH(MainGame.pixel_settings != NULL))
                CGXPixel_Apply(MainGame.pixel_settings, 0);
            if (GC_FALLS_THROUGH(MainGame.tev_settings != NULL))
                CGXTev_Apply(MainGame.tev_settings, 0);
            if (GC_FALLS_THROUGH(MainGame.channel_settings != NULL))
                CGXChannels_Apply(MainGame.channel_settings, 0);
            if (GC_FALLS_THROUGH(CMovie_PrepareFrame(GC_ADDRESS_OF(game->movie)) >= 0)) {
                pass = 0;
                do {
                    CMovie_DrawPreparedFrame(GC_ADDRESS_OF(game->movie), x, y, width, height);
                    pass++;
                } while (GC_TAKEN(pass < 3));
                CMovie_FinishFrame(GC_ADDRESS_OF(game->movie));
            }
        } else {
            CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
            CGXPixel_SetAlphaCompare(MainGame.pixel_settings, GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0xFF);
            if (GC_FALLS_THROUGH(MainGame.pixel_settings != NULL))
                CGXPixel_Apply(MainGame.pixel_settings, 0);
            if (GC_FALLS_THROUGH(MainGame.tev_settings != NULL))
                CGXTev_Apply(MainGame.tev_settings, 0);
            if (GC_FALLS_THROUGH(MainGame.channel_settings != NULL))
                CGXChannels_Apply(MainGame.channel_settings, 0);
            CMovie_DrawFrame(GC_ADDRESS_OF(game->movie), x, y, width, height);
        }
        CGXPixel_SetAlphaCompare(MainGame.pixel_settings, GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF);
        HSD_StateInvalidate(-1);
        MarkSettingsChanged(GC_ADDRESS_OF(MainGame));
    }
}

// A virtual function with nothing to do in the base class.
void XObj_NoOp46(PTR(XObj) object)
{
}

// --- light, camera and vectors --------------------------------------------------------------------------------------

// Moves the light. The object starts with its HSD light object.
void CLight_SetPosition(PTR(CLight) light, f32 x, f32 y, f32 z)
{
    light->vec_a.Set(x, y, z);
    HSD_LObjSetPosition(GC_PTR_CAST(HSD_LObj, light), GC_ADDRESS_OF(light->vec_a));
}

void CCamera_SetVecA4From(PTR(CCamera) camera, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(camera, SetVecA4)(vec->x, vec->y, vec->z);
}

void CCamera_SetVecA4(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_b.Set(x, y, z);
}

// The sum of two vectors, computed in a copy of the first one.
CVec CVec_Add(PTR(const CVec) vec, PTR(const Vec) other)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECAdd(GC_ADDRESS_OF(result), other, GC_ADDRESS_OF(result));
    return result;
}

CVec CVec_Scale(PTR(const CVec) vec, f32 scale)
{
    LOCAL_VEC_COPY(result, vec);
    PSVECScale(GC_ADDRESS_OF(result), GC_ADDRESS_OF(result), scale);
    return result;
}

// --- objects and lights of the scene --------------------------------------------------------------------------------

// Lists the active objects of the scene in the first group, each one with its number: first the ones with the flag
// OBJECT_STATUS_LISTED_FIRST, then the others. Two special objects come last, without a number.
void CGame_ListActiveObjects(PTR(CGame) game)
{
    s32 count = 0;
    s32 i;
    for (i = 0; GC_TAKEN(i < game->object_count); i++) {
        PTR(XObj) object = game->objects[i];
        if (GC_FALLS_THROUGH(object != game->object_bc) && GC_FALLS_THROUGH(object != game->object_94) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_LISTED_FIRST) != 0)) {
            game->object_groups[0].objects[count] = object;
            game->object_groups[0].shorts[count] = i;
            count++;
        }
    }
    for (i = 0; GC_TAKEN(i < game->object_count); i++) {
        PTR(XObj) object = game->objects[i];
        if (GC_FALLS_THROUGH(object != game->object_bc) && GC_FALLS_THROUGH(object != game->object_94) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
            GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_LISTED_FIRST) == 0)) {
            game->object_groups[0].objects[count] = object;
            game->object_groups[0].shorts[count] = i;
            count++;
        }
    }
    if (GC_FALLS_THROUGH((game->object_bc->status.flags & OBJECT_STATUS_ACTIVE) != 0))
        game->object_groups[0].objects[count++] = game->object_bc;
    if (GC_FALLS_THROUGH((game->object_94->status.flags & OBJECT_STATUS_ACTIVE) != 0))
        game->object_groups[0].objects[count++] = game->object_94;
    game->object_groups[0].count = count;
}

// The first light of an object that holds lights, or null when it has none.
static inline PTR(CLight) FirstMapLight(PTR(XObjMap) map)
{
    return GC_FALLS_THROUGH(map->light_count > 0) ? GC_ADDRESS_OF(map->lights[0]) : NULL;
}

static inline PTR(CLight) FirstObjectLight(PTR(XObjLight) object)
{
    return GC_FALLS_THROUGH(object->light_count > 0) ? GC_ADDRESS_OF(object->lights[0]) : NULL;
}

static inline bool HasActiveShadow(PTR(CLight) light)
{
    return GC_FALLS_THROUGH(light->shadow.hsd_shadow != NULL) && GC_FALLS_THROUGH(light->shadow.in_use != 0);
}

// Chooses the lights of the scene: those of the map, otherwise those of the light object, otherwise the game's own
// ones. With lights of the scene, the cameras of their shadows become orthographic and the shadows of the game's own
// lights stop.
void CGame_SelectLights(PTR(CGame) game)
{
    PTR(CLight) light;
    game->lights_in_use = NULL;
    PTR(XObjMap) map = GC_PTR_CAST(XObjMap, game->object_d0);
    if (GC_FALLS_THROUGH((map->status.flags & OBJECT_STATUS_ACTIVE) != 0) &&
        GC_FALLS_THROUGH(FirstMapLight(map) != NULL)) {
        game->lights_in_use = FirstMapLight(GC_PTR_CAST(XObjMap, game->object_d0));
    } else {
        PTR(XObjLight) object = GC_PTR_CAST(XObjLight, game->object_a8);
        if (GC_FALLS_THROUGH((object->status.flags & OBJECT_STATUS_ACTIVE) != 0))
            game->lights_in_use = FirstObjectLight(object);
    }
    if (GC_FALLS_THROUGH(game->lights_in_use != NULL)) {
        for (light = game->lights_in_use; GC_TAKEN(light != NULL); light = light->next) {
            if (GC_FALLS_THROUGH(HasActiveShadow(light)))
                HSD_CObjSetProjectionType(light->shadow.hsd_shadow->camera, PROJ_ORTHO);
        }
        for (light = GC_ADDRESS_OF(game->lights[0]); GC_TAKEN(light != NULL); light = light->next) {
            if (GC_FALLS_THROUGH(HasActiveShadow(light)))
                HSD_ShadowSetActive(light->shadow.hsd_shadow, light->shadow.in_use = 0);
        }
    } else {
        game->lights_in_use = GC_ADDRESS_OF(game->lights[0]);
    }
}

#if GAME_PREPARES_GAME_WORK
void CCameraActionArea_PrepareGameWork(PTR(CInterfaceCameraAction) action)
{
    GameWork_Prepare(GC_ADDRESS_OF(game_work));
}
#endif // GAME_PREPARES_GAME_WORK

// --- camera, effects on the screen ----------------------------------------------------------------------------------

// The part of the screen the camera draws in. A CCamera starts with its HSD camera object.
void CCamera_SetScissor(PTR(CCamera) camera, u16 left, u16 right, u16 top, u16 bottom)
{
    HSD_CObjSetScissorx4(GC_PTR_CAST(HSD_CObj, camera), left, right, top, bottom);
}

void CCamera_SetViewport(PTR(CCamera) camera, f32 left, f32 right, f32 top, f32 bottom)
{
    HSD_CObjSetViewportfx4(GC_PTR_CAST(HSD_CObj, camera), left, right, top, bottom);
}

void CScrnFade_NoOp1(PTR(CScrnFade) fade)
{
}

#if GAME_PARSES_STAGE_DATA
// Reads the options of the command line: "/stage:<name>" gives the stage, "/slot:<letter>" the slot, from A.
void CGame_ParseStageData(PTR(CGame) game, s32 argc, PTR(PTR(char)) argv)
{
    PTR(PTR(char)) argument = argv + 1;
    s32 i;

    for (i = 1; GC_TAKEN(i < argc); argument++, i++) {
        PTR(char) text = *argument;

        switch (GC_PATH_SWITCH((u8)*text, option_path)) {
        case '/': {
            PTR(char) name = strtok(text + 1, GC_TEXT(stage_data_name_end_text, ":"));

            if (GC_FALLS_THROUGH(strcmp(name, GC_TEXT(stage_data_stage_text, "stage")) == 0))
                stageData.stage = find_stage_index(strtok(NULL, GC_TEXT(stage_data_value_end_text, " ")));
            else if (GC_FALLS_THROUGH(strcmp(name, GC_TEXT(stage_data_slot_text, "slot")) == 0))
                stageData.slot = *strtok(NULL, GC_TEXT(stage_data_value_end_text, " ")) - 'A';
            break;
        }
        }
    }
}
#endif // GAME_PARSES_STAGE_DATA

void CCamera_SetFov(PTR(CCamera) camera, f32 fov)
{
    camera->fov = fov;
    HSD_CObjSetFov(GC_PTR_CAST(HSD_CObj, camera), fov);
}

void CCamera_SetFloatE4(PTR(CCamera) camera, f32 value)
{
    camera->float_e4 = value;
}

// What the number of the window gains or loses at each frame, to go from 0 to 1 in three tenths of a second. The
// European version computes it from its number of frames in a second.
// version-differs: fb_subwin_update (the step is computed from the number of frames in a second in GGTP01)
#if VERSION == 1
#define SUBWINDOW_STEP GAME_FDIVS(1.0f, GC_FMULS(0.3f, (f32)frames_per_second))
#else
#define SUBWINDOW_STEP (1.0f / 18.0f)
#endif

// Moves the number of the window by `frames` frames: up to 1 while word_124 is set, else down to 0.
void FbSubwin_Update(PTR(FbSubwin) window, u32 frames)
{
    f32 value;

    if (GC_FALLS_THROUGH(window->word_124 != 0)) {
        if (GC_FALLS_THROUGH(window->float_130 < 1.0f)) {
            value = GAME_FMADDS(SUBWINDOW_STEP, (f32)frames, window->float_130);
            window->float_130 = value;
            if (GC_FALLS_THROUGH(value >= 1.0f))
                window->float_130 = 1.0f;
        }
    } else if (GC_FALLS_THROUGH(window->float_130 > 0.0f)) {
        value = GAME_FNMSUBS(SUBWINDOW_STEP, (f32)frames, window->float_130);
        window->float_130 = value;
        if (GC_FALLS_THROUGH(value <= 0.0f))
            window->float_130 = 0.0f;
    }
}

void FbSubwin_Clear(PTR(FbSubwin) window)
{
    window->word_124 = 0;
    window->float_130 = 0.0f;
}

void CCamera_SetVec94From(PTR(CCamera) camera, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(camera, SetVec94)(vec->x, vec->y, vec->z);
}

void CCamera_SetVec94(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_a.Set(x, y, z);
}

void FbMirror_NoOp1(PTR(FbMirror) mirror)
{
}

// --- camera actions -------------------------------------------------------------------------------------------------

// The distance all the area actions share, kept in the game's state.
f32 CCameraActionArea_GetGlobalDistance(PTR(CCameraAction) action)
{
    return game_work.camera_area_distance;
}

// Virtual functions with nothing to do in these classes.
void CCameraActionAnim_NoOp1(PTR(CCameraAction) action)
{
}

void CCameraActionDefault_NoOp5(PTR(CCameraAction) action)
{
}

void CCameraActionAnim_NoOp6(PTR(CCameraAction) action)
{
}

// These three give the components of a vector to the function of the same vector.
void CCameraAction_SetVecAFrom(PTR(CInterfaceCameraAction) action, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(action, SetVecA)(vec->x, vec->y, vec->z);
}

// Set the action's three vectors.
void CCameraAction_SetVecA(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_a.Set(x, y, z);
}

void CCameraAction_SetVecBFrom(PTR(CInterfaceCameraAction) action, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(action, SetVecB)(vec->x, vec->y, vec->z);
}

void CCameraAction_SetVecB(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_b.Set(x, y, z);
}

void CCameraAction_SetVecCFrom(PTR(CInterfaceCameraAction) action, PTR(const Vec) vec)
{
    GC_VIRTUAL_CALL(action, SetVecC)(vec->x, vec->y, vec->z);
}

void CCameraAction_SetVecC(PTR(CCameraAction) action, f32 x, f32 y, f32 z)
{
    action->vec_c.Set(x, y, z);
}

// Set the action's two numbers.
void CCameraAction_SetFloat30(PTR(CCameraAction) action, f32 value)
{
    action->float_a = value;
}

void CCameraAction_SetFloat34(PTR(CCameraAction) action, f32 value)
{
    action->float_b = value;
}

// Default answers of the virtual functions the actions may override.
s32 CCameraAction_ReturnZero18(PTR(CCameraAction) action)
{
    return 0;
}

s32 CCameraAction_GetResult(PTR(CCameraAction) action)
{
    return action->result;
}

f32 CCameraAction_GetConstant20(PTR(CCameraAction) action)
{
    return 12.0f;
}

s32 CCameraAction_ReturnZero21(PTR(CCameraAction) action)
{
    return 0;
}

// --- interpolation of a vector --------------------------------------------------------------------------------------

// Starts from `from` toward `to`. Returns 0, with nothing changed, if `duration` is not positive, else 1.
s32 CVectorEaseInOutInterpolation_Start(PTR(CVectorEaseInOutInterpolation) interpolation, PTR(const Vec) from,
                                        PTR(const Vec) to, f32 duration)
{
    if (GC_FALLS_THROUGH(duration <= 0.0f))
        return 0;
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->x), Start)(from->x, to->x, duration);
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->y), Start)(from->y, to->y, duration);
    GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->z), Start)(from->z, to->z, duration);
    interpolation->finished = 0;
    return 1;
}

// Makes up to `steps` steps with each component. Returns 1 when the three are at their target. The original does not
// test y before it writes that the interpolation is finished.
u8 CVectorEaseInOutInterpolation_UpdateSteps(PTR(CVectorEaseInOutInterpolation) interpolation, u32 steps, f32 elapsed)
{
    u8 x_done = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->x), UpdateSteps)(steps, elapsed);
    u8 y_done = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->y), UpdateSteps)(steps, elapsed);
    u8 z_done = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->z), UpdateSteps)(steps, elapsed);
    u8 done;

    if (GC_FALLS_THROUGH(x_done != 0) && GC_FALLS_THROUGH(z_done != 0))
        interpolation->finished = 1;
    done = 0;
    if (GC_FALLS_THROUGH(x_done != 0) && GC_FALLS_THROUGH(y_done != 0) && GC_FALLS_THROUGH(z_done != 0))
        done = 1;
    return done;
}

// The original makes a CVec, then gives back its three numbers.
#if GC_ORIGINAL_COMPILER
#define RETURN_VEC(x, y, z) return CVec(x, y, z)
#else
#define RETURN_VEC(x, y, z)                                                                                            \
    Vec result;                                                                                                        \
    result.Set(x, y, z);                                                                                               \
    return result
#endif

Vec CVectorEaseInOutInterpolation_GetValue(PTR(CVectorEaseInOutInterpolation) interpolation)
{
    f32 z = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->z), GetValue)();
    f32 y = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->y), GetValue)();
    f32 x = GC_VIRTUAL_CALL(GC_ADDRESS_OF(interpolation->x), GetValue)();

    RETURN_VEC(x, y, z);
}

// --- interpolation by division --------------------------------------------------------------------------------------

// Starts from `value` toward `target`. Returns 0, with nothing changed, if `divisor` is not positive, else 1.
s32 CInterpolationEaseOutDivide_Start(PTR(CInterpolationEaseOutDivide) interpolation, f32 value, f32 target,
                                      f32 divisor)
{
    if (GC_FALLS_THROUGH(divisor <= 0.0f))
        return 0;
    interpolation->value = value;
    interpolation->target = target;
    interpolation->divisor = divisor;
    return 1;
}

// Makes up to `steps` steps, and stops at the first one that says the target is reached. Returns what the last one did,
// 0 when there is none.
u8 CInterpolationEaseOutDivide_UpdateSteps(PTR(CInterpolationEaseOutDivide) interpolation, u32 steps, f32 elapsed)
{
    u8 done = 0;
    u32 i;

    for (i = 0; GC_TAKEN(i < steps); i++) {
        done = GC_VIRTUAL_CALL(interpolation, Update)(elapsed);
        if (GC_TAKEN(done == 1))
            break;
    }
    return done;
}

// One step toward the target. Returns 1 once the value moves by less than a thousandth, else 0.
s32 CInterpolationEaseOutDivide_Update(PTR(CInterpolationEaseOutDivide) interpolation)
{
    f32 divisor = interpolation->divisor;
    f32 previous = interpolation->value;
    if (GC_FALLS_THROUGH(divisor > 0.0f))
        interpolation->value =
            GAME_FDIVS(GAME_FMADDS(previous, GC_FSUBS(divisor, 1.0f), interpolation->target), divisor);
    if (GC_FALLS_THROUGH(GC_FRSP(GC_FABS(GC_FSUBS(interpolation->value, previous))) < 0.001f))
        return 1;
    return 0;
}

f32 CInterpolationEaseOutDivide_GetValue(PTR(CInterpolationEaseOutDivide) interpolation)
{
    return interpolation->value;
}

// --- game objects: the joint and its transformation -----------------------------------------------------------------

// The compiler destroys the members, last one first, and frees the memory for a `delete`. Under clang, the same steps
// are written out in game_exports.cpp.
#if GC_ORIGINAL_COMPILER
CJObj::~CJObj()
{
}
#endif

// jobj.h's inline functions, as this unit's functions use them (the texts and line numbers of their assertions are
// jobj.h's).
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), line, GC_TEXT(game_jobj, "jobj"));
}

static inline bool HSD_JObjMtxIsDirty(PTR(HSD_JObj) jobj)
{
    AssertJObj(jobj, 605);
    return GC_FALLS_THROUGH(!(jobj->flags & JOBJ_USER_DEF_MTX)) && GC_FALLS_THROUGH(jobj->flags & JOBJ_MTX_DIRTY);
}

static inline void HSD_JObjSetMtxDirty(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj != NULL) && GC_FALLS_THROUGH(!HSD_JObjMtxIsDirty(jobj)))
        HSD_JObjSetMtxDirtySub(jobj);
}

// After a change of the joint's scale, rotation or translation.
static inline void SRTChanged(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        HSD_JObjSetMtxDirty(jobj);
}

static inline void HSD_JObjSetTranslate(PTR(HSD_JObj) jobj, PTR(Vec) translate)
{
    AssertJObj(jobj, 937);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 938, GC_TEXT(game_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, PTR(Vec) scale)
{
    AssertJObj(jobj, 790);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 791, GC_TEXT(game_scale, "scale"));
    jobj->scale.x = scale->x;
    jobj->scale.y = scale->y;
    jobj->scale.z = scale->z;
    SRTChanged(jobj);
}

// The rest of the joint's rotation setter, after its assertions.
static inline void StoreRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    jobj->rotate.x = rotate->x;
    jobj->rotate.y = rotate->y;
    jobj->rotate.z = rotate->z;
    jobj->rotate.w = rotate->w;
    SRTChanged(jobj);
}

// Moves the object: its own copy, then its joint. Nothing is done when it is there already, unless `force`.
void CJObj_SetTranslate(PTR(CJObj) object, PTR(const Vec) translate, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->translate.DiffersFrom(*translate))) {
        object->translate.CopyFrom(*translate);
        HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
    }
}

// The original builds the vector to compare from a zero one, then sets its three components.
static inline bool ScaleDiffersFrom(PTR(CJObj) object, f32 x, f32 y, f32 z)
{
    Vec scale = vec_zero_template;
    scale.Set(x, y, z);
    return object->scale.DiffersFrom(scale);
}

// Scales the object, as CJObj_SetTranslate moves it.
void CJObj_SetScaleXYZ(PTR(CJObj) object, f32 x, f32 y, f32 z, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(ScaleDiffersFrom(object, x, y, z))) {
        object->scale.Set(x, y, z);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

void CJObj_SetScale(PTR(CJObj) object, PTR(const Vec) scale, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->scale.DiffersFrom(*scale))) {
        object->scale.CopyFrom(*scale);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(game_file_jobj_h, "jobj.h"), 657, GC_TEXT(game_rotate, "rotate"));
    StoreRotation(jobj, rotate);
}

// The same with a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    StoreRotation(jobj, rotate);
}

// Turns the object, as CJObj_SetTranslate moves it; the angles are converted for a joint that holds a quaternion. For a
// joint that holds angles, the original copies four words: the joint's fourth one, unused, receives the vtable pointer
// that follows the angles.
void CJObj_SetRotation(PTR(CJObj) object, PTR(const Vec) rotate, s32 force)
{
    if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->rotate.DiffersFrom(*rotate))) {
        object->rotate.CopyFrom(*rotate);
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_ROTATE_IS_QUATERNION)) {
            GC_GUEST_LOCAL(Quaternion, quaternion);
            EulerToQuat(GC_ADDRESS_OF(object->rotate), GC_ADDRESS_OF(quaternion));
            HSD_JObjSetRotationFromLocal(object->jobj, GC_ADDRESS_OF(quaternion));
        } else {
            HSD_JObjSetRotation(object->jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(object->rotate)));
        }
    }
}

// --- constructors ---------------------------------------------------------------------------------------------------

// The inline constructors of the bases and members first: the original has no function for them, or only the copy of an
// inline one (CTexObj, CFile). Those of CVec, CCamera and CInterpolationEaseInOut, which other units inline too, are
// in game.h; those of XObj, its bases and its members are in xobj_constructors.h.
inline GC_CONSTRUCTOR_OF(CTexObj)
{
    GC_SET_VTABLE(CTexObj_vtable);
}

// No file is open; the first ReadEx starts a read (state 1).
inline GC_CONSTRUCTOR_OF(CFile)
{
    GC_SET_VTABLE(CFile_vtable);
    archive = NULL;
    entry_num = -1;
    buffer = NULL;
    status = 0;
    state = 1;
}

inline GC_CONSTRUCTOR_OF(CColor)
{
    GC_SET_VTABLE(CColor_vtable);
}

inline GC_CONSTRUCTOR_OF(CShadow)
{
    GC_SET_VTABLE(CShadow_vtable);
    GC_CONSTRUCT(CCamera, camera);
    in_use = 0;
    hsd_shadow = 0;
}

inline GC_CONSTRUCTOR_OF(PrimitiveImage)
{
    GC_CONSTRUCT(CTexObj, texture);
}

inline GC_CONSTRUCTOR_OF(CPrimitive)
{
    GC_CONSTRUCT(PrimitiveImage, *this);
    GC_SET_VTABLE(CPrimitive_vtable);
}

inline GC_CONSTRUCTOR_OF(CFbTexEff)
{
    GC_SET_VTABLE(CFbTexEff_vtable);
    GC_CONSTRUCT(CTexObj, texture);
}

inline GC_CONSTRUCTOR_OF(FbMirror)
{
    GC_CONSTRUCT(CFbTexEff, *this);
    GC_SET_VTABLE(FbMirror_vtable);
    GC_CONSTRUCT(CCamera, camera);
}

// The constructors of the unit, in the original's order.
GC_CONSTRUCTOR_OF(FbMirrorEx)
{
    GC_CONSTRUCT(FbMirror, *this);
    GC_SET_VTABLE(FbMirrorEx_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationNone)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationNone_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationEaseOutDivide)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationEaseOutDivide_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationEaseOut)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationEaseOut_vtable);
}

GC_CONSTRUCTOR_OF(CInterpolationLinear)
{
    GC_CONSTRUCT(CInterfaceInterpolation, *this);
    GC_SET_VTABLE(CInterpolationLinear_vtable);
}

GC_CONSTRUCTOR_OF(CSprite)
{
    GC_CONSTRUCT(CPrimitive, *this);
    GC_SET_VTABLE(CSprite_vtable);
}

GC_CONSTRUCTOR_OF(CursorHolder)
{
    GC_CONSTRUCT_CALL(Cursor, cursor);
}

GC_CONSTRUCTOR_OF(Cursor)
{
    GC_CONSTRUCT_CALL(XObj, *this);
    GC_SET_VTABLE(Cursor_vtable);
}

GC_CONSTRUCTOR_OF(CObjArchive)
{
    GC_SET_VTABLE(CObjArchive_vtable);
    GC_CONSTRUCT(CFile, file);
    loaded = 0;
}

GC_CONSTRUCTOR_OF(CGenerator)
{
    GC_SET_VTABLE(CGenerator_vtable);
    id = -1;
    generator = 0;
}

GC_CONSTRUCTOR_OF(MenuEx)
{
    GC_SET_VTABLE(MenuEx_vtable);
    GC_CONSTRUCT_CALL(MenuCursor, cursor);
}

GC_CONSTRUCTOR_OF(MenuCursor)
{
    GC_CONSTRUCT_CALL(Cursor, *this);
    GC_SET_VTABLE(MenuCursor_vtable);
}

GC_CONSTRUCTOR_OF(CLight)
{
    GC_SET_VTABLE(CLight_vtable);
    GC_CONSTRUCT(CVec, vec_a);
    GC_CONSTRUCT(CVec, interest);
    GC_CONSTRUCT(CVec, vec_b);
    GC_CONSTRUCT(CColor, color_a);
    GC_CONSTRUCT(CColor, color_b);
    GC_CONSTRUCT(CShadow, shadow);
}

GC_CONSTRUCTOR_OF(CStopwatch)
{
    GC_SET_VTABLE(CStopwatch_vtable);
}

GC_CONSTRUCTOR_OF(CGsChannel)
{
    GC_SET_VTABLE(CGsChannel_vtable);
}

GC_CONSTRUCTOR_OF(CGsTevStage)
{
    GC_SET_VTABLE(CGsTevStage_vtable);
}

// Constructed when the program starts: under the original compiler, by the function it makes for the unit's global
// objects (__sinit_game_cpp).
#if GC_ORIGINAL_COMPILER
GameRecord game_record;
#else
static void construct_game_record()
{
    GC_CONSTRUCT(GameRecord, game_record);
}
#endif

// --- the lights of the scene ----------------------------------------------------------------------------------------

// The kinds of lights, as CLight_Init receives them.
enum {
    LIGHT_AMBIENT = 4,
    LIGHT_INFINITE = 5,
    LIGHT_POINT = 6,
    LIGHT_SPOT = 7
};

static inline void SetLightColor(PTR(CLight) light, u8 red, u8 green, u8 blue)
{
    light->color_a.color.Set(red, green, blue, 0xFF);
    HSD_LObjSetColor(GC_PTR_CAST(HSD_LObj, light), light->color_a.color);
}

// The second set: a grey ambient light, then a white infinite one. Returns the set.
PTR(CLight) SceneLights_InitSecondSet(PTR(CLight) lights)
{
    PTR(CLight) light;

    CLight_Init(lights, LIGHT_AMBIENT, 0);
    SetLightColor(lights, 0x80, 0x80, 0x80);
    lights->next = lights + 1;
    light = lights + 1;

    CLight_Init(light, LIGHT_INFINITE, 0);
    GC_VIRTUAL_CALL(light, SetPosition)(1.0f, -1.0f, 1.0f);
    SetLightColor(light, 0xFF, 0xFF, 0xFF);
    light->next = NULL;
    return lights;
}

// The main set: an ambient light and an infinite one with a shadow, in one list, then a point light and a spot, each
// one alone. Returns the set.
PTR(CLight) SceneLights_InitMainSet(PTR(CLight) lights)
{
    PTR(CLight) infinite;
    PTR(CLight) point;
    PTR(CLight) spot;

    CLight_Init(lights, LIGHT_AMBIENT, 0);
    SetLightColor(lights, 200, 200, 200);
    lights->next = lights + 1;
    infinite = lights + 1;

    CLight_Init(infinite, LIGHT_INFINITE, 1);
    GC_VIRTUAL_CALL(infinite, SetPosition)(-2.0f, 20.0f, 2.0f);
    SetLightColor(infinite, 200, 200, 200);
    infinite->next = NULL;

    point = lights + 2;
    CLight_Init(point, LIGHT_POINT, 0);
    GC_VIRTUAL_CALL(point, SetPosition)(0.0f, 20.0f, -20.0f);
    SetLightColor(point, 0, 0xFF, 0xFF);
    point->next = NULL;

    spot = lights + 3;
    CLight_Init(spot, LIGHT_SPOT, 0);
    GC_VIRTUAL_CALL(spot, SetPosition)(0.0f, 20.0f, 0.0f);
    GC_VIRTUAL_CALL(spot, SetInterest)(0.0f, 0.0f, 20.0f);
    SetLightColor(spot, 0xFF, 0, 0);
    spot->next = NULL;
    return lights;
}

// --- light and camera -----------------------------------------------------------------------------------------------

// Aims the light at a point. The object starts with its HSD light object.
void CLight_SetInterest(PTR(CLight) light, f32 x, f32 y, f32 z)
{
    light->interest.Set(x, y, z);
    HSD_LObjSetInterest(GC_PTR_CAST(HSD_LObj, light), GC_ADDRESS_OF(light->interest));
}

// Sets the camera's scale and the matrix made from it.
void CCamera_SetScale(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->scale.Set(x, y, z);
    PSMTXScale(GC_ADDRESS_OF(camera->scale_matrix), x, y, z);
}

void CCamera_SetVecB4(PTR(CCamera) camera, f32 x, f32 y, f32 z)
{
    camera->vec_c.Set(x, y, z);
}

// --- start of the libraries, display --------------------------------------------------------------------------------

// The game's files are read from this directory of the disc; the SDK shows the disc errors itself.
void init_dvd(void)
{
    DVDSetAutoFatalMessaging(1);
    DVDChangeDir(GC_TEXT(game_qp, "/qp/"));
}

// Auxiliary memory, with room for 8 allocated blocks, and its transfer queue.
void init_aram(void)
{
    ARInit(aram_block_table, 8);
    ARQInit();
}

#if GAME_SETS_UP_DISPLAY
// The render mode and the vertical overscan, by version.
#if VERSION == 1
#define DISPLAY_RENDER_MODE 0x15
#define DISPLAY_VERTICAL_OVERSCAN 0
#else
#define DISPLAY_RENDER_MODE 4
#define DISPLAY_VERTICAL_OVERSCAN 16
#endif

// The first settings the game draws with. In the European version the picture is stretched from 448 lines to those of
// its render mode, and shown on 480 lines.
void DrawContext_SetUpForGame(PTR(DrawContext) self)
{
    DrawContext_SetRenderMode(self, DISPLAY_RENDER_MODE, 0, DISPLAY_VERTICAL_OVERSCAN, 0);
#if VERSION == 1
    self->vertical_scale = GAME_FDIVS((f32)MainGame.xfb_height, 448.0f);
    self->vi_height = 480;
#endif
    DrawContext_SetScale(self, 1.2f);
    HSD_SetRenderPixelFormat(1, 0);
    GXSetPixelFmt(1, 0);
    GXSetCopyFilter(0, NULL, 0, NULL);
    {
        GXColor background = display_background_color;

        hsd_vi.clear_z = 0xFFFFFF;
        hsd_vi.clear_color.Set(background.r, background.g, background.b, background.a);
        hsd_vi.gamma = 0;
    }
    GXSetClipMode(0);
    HSD_ZListSetSortModes(1, 1);

    DrawContext_InitPixel(self, NULL, display_color_update, display_alpha_update, display_blend,
                          display_alpha_compare, display_dst_alpha, display_z_mode,
                          display_z_before_texture, display_dither, display_cull_mode, display_line,
                          display_point);
    DrawContext_InitTev(self, NULL, display_tev_stage, display_tev_order, display_color_operation,
                        display_color_inputs, display_alpha_operation,
                        display_alpha_inputs);
    DrawContext_InitChannel(self, NULL, display_color0_channel, display_color0_control, display_color0_ambient,
                            display_color0_material);
    DrawContext_InitChannel(self, NULL, display_alpha0_channel, display_alpha0_control, display_alpha0_ambient,
                            display_alpha0_material);

    if (GC_FALLS_THROUGH(self->pixel != NULL))
        CGXPixel_Apply(self->pixel, 1);
    if (GC_FALLS_THROUGH(self->tev != NULL))
        CGXTev_Apply(self->tev, 1);
    if (GC_FALLS_THROUGH(self->channels_in_use != NULL))
        CGXChannels_Apply(self->channels_in_use, 1);
    HSD_VISetUserGXDrawDoneCallback(GC_GUEST_FUNCTION(vi_draw_done_xfb_function, vi_draw_done_xfb));
}
#endif // GAME_SETS_UP_DISPLAY

// The image of the external frame buffer `idx` is drawn.
void vi_draw_done_xfb(s32 idx)
{
    HSD_VIDrawDoneXFB(idx);
}

#if GC_ORIGINAL_COMPILER
// Not a function of the original. The original holds a copy of these inline constructors because functions not
// decompiled yet construct arrays of their objects [hypothesis]; until they are, this makes the compiler emit the
// copies, so that they are compared. Scaffolding: to be removed when the functions that construct these arrays are
// decompiled, since they will make the compiler emit the copies themselves.
void EmitInlineConstructors(s32 count)
{
    new CInterpolationEaseInOut[count];
    new CTexObj[count];
    new CVec[count];
    new CFile[count];
    new CCamera[count];
}
#endif
