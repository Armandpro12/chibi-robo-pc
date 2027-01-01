// The robot's movements (game/xobjchrmove.cpp): the ring and the speed of its actions, a glow, the vectors of its
// joint, the tests on its target.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjchrmove_exports.cpp.
//
// Function order: the original's; the unit holds other functions, not decompiled yet. Names: every name is [hypothesis]
// and says what the function was seen to do; the text of the assertions comes from sysdolphin's jobj.h. Written from
// the disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "main_game.h"
#include "xobjchrmove.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void ChrAction_NoOp(ChrAction* action);
void ChrAction_UpdateRing(ChrAction* action, u32 frames);
void ChrAction_StopWithTool3(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_Reset(ChrAction* action, XObjChr* robot);
void ChrHalos_Draw(ChrHalos* set);
void ChrAction_SetSpeedByState(ChrAction* action, ChrButtons* input, f32* speed);
void ChrGlow_Draw(ChrGlow* glow, const Vec* origin, f32 angle);
void ChrGlow_Update(ChrGlow* glow, s32 is_on, u32 frames);
void ChrAction_LeaveState2Or5Or16(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_LeaveState5(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_ChooseRing(ChrAction* action, ChrButtons* input, f32* speed);
void ChrAction_Stop(ChrAction* action, ChrButtons* input, f32* speed);
void CXObj_ReadJointGroups(CXObj* object);
void ChrAction_LeaveState4Or12Or15(ChrTargetAction* action, ChrButtons* input, f32* speed);
GameBool ChrTarget_IsSubtype38(ChrTarget* target);
GameBool ChrTarget_IsSubtype16(ChrTarget* target);
GameBool ChrTarget_IsSubtype15(ChrTarget* target);
GameBool ChrTarget_IsSubtype10(ChrTarget* target);
void ChrAction_ReleaseTarget(ChrTargetAction* action, XObjChr* robot);

// Functions of other units this unit calls.
void CGame_ProjectToScreen(CGame* game, const Vec* position, f32* x, f32* y, s32 first, s32 second);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void DrawContext_DrawEllipse(CGame* game, s32 side_count, u32 centre_color, u32 edge_color, f32 x, f32 y, f32 z,
                             f32 size_x, f32 size_y, f32 angle_x, f32 angle_y, f32 angle_z);
void DrawContext_DrawColoredVertices(CGame* game, s32 primitive, const Mtx34* view_matrix,
                                     const ColoredVertex* vertices, s32 count);
void PSMTXRotRad(Mtx34* matrix, char axis, f32 angle);
void PSMTXMultVec(const Mtx34* matrix, const Vec* vec, Vec* result);
f64 sin(f64 x);
f64 cos(f64 x);
void ScreenRing_SetColors(ChrRingCircle* circle, u8 red_a, u8 green_a, u8 blue_a, u8 alpha_a, u8 red_b, u8 green_b,
                          u8 blue_b, u8 alpha_b, f32 number);
void __assert(const char* file, s32 line, const char* condition);

extern int __float_nan[]; // the C library's NaN
}

extern CGame MainGame;
// Constants of the unit: a zero vector, and a quarter of a turn backwards around x.
extern const Vec glow_position_template;
extern const Vec glow_disc_angles;

// These three functions are compiled (see xobjchrmove_exports.cpp).
#define CHR_RESETS_ACTION 1 // ChrAction_Reset
#define CHR_DRAWS_HALOS 1   // ChrHalos_Draw
#define CHR_DRAWS_GLOW 1    // ChrGlow_Draw
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))

// The word that holds a float in memory; the C library's NaN.
#define FLOAT_WORD(x) (*(s32*)&(x))
#define C_LIBRARY_NAN (*(f32*)__float_nan)
#endif

// a * c + b and b - a * c with one rounding (fmadds, fnmsubs), the double b - a * c with one rounding (fnmsub), the
// estimate of 1 / sqrt(x) (frsqrte), as in xobjchr.cpp.
#if GC_ORIGINAL_COMPILER
#define CHR_FMADDS(a, c, b) ((a) * (c) + (b))
#define CHR_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define CHR_FNMSUB(a, c, b) ((b) - (a) * (c))
#define CHR_FRSQRTE(x) __frsqrte(x)
#else
#define CHR_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define CHR_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define CHR_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define CHR_FRSQRTE(x) ::gc::fp::frsqrte(x)
#endif

#define BUTTON_A 0x100u // the console's button bits
#define BUTTON_B 0x200u
#define GAME_FLAG_8 0x100u // role not known yet
#define STATUS_IS_TARGET 0x0000400000000000ull // [hypothesis]
#define STATUS_BIT_5 0x0000000000000020ull // roles of these three not known yet
#define STATUS_BIT_16 0x0000000000010000ull
#define STATUS_BIT_58 0x0400000000000000ull
#define TARGET_TYPE 8
#define CHR_TARGET_USE_ENDED 0xF // [hypothesis]

// --- the robot's actions --------------------------------------------------------------------------------------------

// A step with nothing to do.
void ChrAction_NoOp(PTR(ChrAction) action)
{
}

// Moves the ring of an action for `frames` frames: it appears and turns while it is wanted, then fades out.
void ChrAction_UpdateRing(PTR(ChrAction) action, u32 frames)
{
    if (GC_FALLS_THROUGH(action->state == 0) && GC_FALLS_THROUGH(action->ring_wanted != 0) &&
        GC_FALLS_THROUGH(action->robot->stops_ring == 0)) {
        if (GC_FALLS_THROUGH(action->ring_strength < 1.0f)) {
            f32 strength = CHR_FMADDS(0.05f, (f32)frames, action->ring_strength);
            action->ring_strength = strength;
            if (GC_FALLS_THROUGH(strength > 1.0f))
                action->ring_strength = 1.0f;
        }
        action->ring_angle_a = GC_FSUBS(action->ring_angle_a, GC_FMULS(0.08726646f, (f32)frames));
        action->ring_angle_b = GC_FSUBS(action->ring_angle_b, GC_FMULS(0.08726646f, (f32)frames));
    } else if (GC_FALLS_THROUGH(action->ring_strength > 0.0f)) {
        f32 strength = CHR_FNMSUBS(0.05f, (f32)frames, action->ring_strength);
        action->ring_strength = strength;
        if (GC_FALLS_THROUGH(strength < 0.0f))
            action->ring_strength = 0.0f;
    }
}

// The number of what the robot holds.
static inline s32 GetHeldTool(PTR(XObjChr) robot)
{
    if (GC_FALLS_THROUGH(robot->next_tool >= 0))
        return robot->next_tool;
    return robot->tool;
}

static inline GameBool IsInState(PTR(ChrAction) action, s32 state)
{
    return state == action->state;
}

// The robot does not move in the states 1 to 5 when it holds the tool 3.
void ChrAction_StopWithTool3(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(GetHeldTool(action->robot) == 3)) {
        if (GC_TAKEN(IsInState(action, 1)) || GC_FALLS_THROUGH(IsInState(action, 2)))
            *speed = 0.0f;
        else if (GC_TAKEN(IsInState(action, 3)) || GC_TAKEN(IsInState(action, 4)) ||
                 GC_FALLS_THROUGH(IsInState(action, 5)))
            *speed = 0.0f;
    }
}

#if CHR_RESETS_ACTION
// Puts an action back to its first values, between the two steps every action has [hypothesis]. The two circles of its
// ring receive the same settings, taken for two colours.
void ChrAction_Reset(PTR(ChrAction) action, PTR(XObjChr) robot)
{
    GC_VIRTUAL_CALL(action, SetRobot)(robot);
    GC_VIRTUAL_CALL(action, EndReset)();
    action->ring_wanted = 0;
    action->vec_30.x = action->vec_30.y = action->vec_30.z = 0.0f;
    action->vec_3c.x = action->vec_3c.y = action->vec_3c.z = 0.0f;
    action->number_bc = C_LIBRARY_NAN;
    ScreenRing_SetColors(GC_ADDRESS_OF(action->ring_circles[0]), 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
    ScreenRing_SetColors(GC_ADDRESS_OF(action->ring_circles[1]), 0, 0, 0, 0, 0xFF, 0x19, 0xFF, 0, 0.0f);
    action->ring_strength = 0.0f;
}
#endif

// --- halos ----------------------------------------------------------------------------------------------------------

#define GX_BM_BLEND 1 // arguments of the graphics library's GXSetBlendMode
#define GX_BL_SRCCLR 2
#define GX_BL_SRCALPHA 4
#define GX_BL_INVSRCALPHA 5
#define GX_LO_SET 15
#define GX_TRIANGLESTRIP 0x98
#define WHITE_CLEAR 0xFFFFFF00u

#if CHR_DRAWS_HALOS
// Draws the halos of a group that have some strength: two white discs, then one of the halo's colour that shrinks as
// the strength grows. All of them fade towards their edge or their centre.
static inline void DrawHaloGroup(PTR(ChrHaloGroup) group)
{
    s32 number = 0;

    do {
        if (GC_FALLS_THROUGH(group->halos[number].strength > 0.0f)) {
            GC_GUEST_LOCAL(BE(f32), y);
            GC_GUEST_LOCAL(BE(f32), x);
            CGame_ProjectToScreen(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(group->halos[number].position),
                                  GC_ADDRESS_OF(x), GC_ADDRESS_OF(y), 0, 0);
            u32 centre_color = group->halos[number].color;
            u32 edge_color = centre_color;
            f32 white_size = GC_FMULS(group->halos[number].radius, group->halos[number].strength);
            f32 color_size = GC_FMULS(group->halos[number].radius, GC_FSUBS(1.0f, group->halos[number].strength));
            edge_color = (edge_color & WHITE_CLEAR) |
                         (u8)GC_FCTIWZ(GC_FMULS((f32)(u8)centre_color, group->halos[number].strength));
            centre_color &= WHITE_CLEAR;

            CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCCLR, GX_BL_SRCALPHA, GX_LO_SET);
            f32 size = GC_FMULS(2.0f, white_size);
            DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 16,
                                    FLOAT_TO_U32(GC_FMULS(255.0f, group->halos[number].strength)) | WHITE_CLEAR,
                                    WHITE_CLEAR, x, y, 0.0f, size, size, 0.0f, 0.0f, 0.0f);
            size = GC_FMULS(1.5f, white_size);
            DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 16,
                                    FLOAT_TO_U32(GC_FMULS(128.0f, group->halos[number].strength)) | WHITE_CLEAR,
                                    WHITE_CLEAR, x, y, 0.0f, size, size, 0.0f, 0.0f, 0.0f);
            CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
            DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 16, centre_color, edge_color, x, y, 0.0f, color_size,
                                    color_size, 0.0f, 0.0f, 0.0f);
        }
        number++;
    } while (GC_TAKEN(number < CHR_HALO_COUNT));
}

// Draws every halo of the set.
void ChrHalos_Draw(PTR(ChrHalos) set)
{
    s32 group = 0;

    do {
        DrawHaloGroup(GC_ADDRESS_OF(set->groups[group]));
        group++;
    } while (GC_TAKEN(group < CHR_HALO_GROUP_COUNT));
}
#endif

// --- the robot's actions, the glow ----------------------------------------------------------------------------------

// Full speed in the states 4 to 8, none in the others; the state 0 leaves the speed as it is.
void ChrAction_SetSpeedByState(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(IsInState(action, 4)))
        *speed = 1.0f;
    else if (GC_FALLS_THROUGH(IsInState(action, 6)))
        *speed = 1.0f;
    else if (GC_TAKEN(IsInState(action, 7)) || GC_TAKEN(IsInState(action, 8)) ||
             GC_FALLS_THROUGH(IsInState(action, 5)))
        *speed = 1.0f;
    else if (GC_FALLS_THROUGH(action->state != 0))
        *speed = 0.0f;
}


#if CHR_DRAWS_GLOW
// The original builds the vector from a zero one, then sets its three components.
static inline Vec MakePosition(f32 x, f32 y, f32 z)
{
    Vec position = glow_position_template;
    position.Set(x, y, z);
    return position;
}

#define GLOW_COLOR 0x00641E00u           // a green, to which the alpha is added
#define GLOW_STEP_ANGLE 0.2617993950843811f // a turn in 24 steps

// Draws a glow flat on the ground, near `origin`, whose object is turned by `angle`: a disc, then a band around it that
// fades towards the outside.
void ChrGlow_Draw(PTR(ChrGlow) glow, PTR(const Vec) origin, f32 angle)
{
    if (GC_FALLS_THROUGH(glow->strength > 0.0f)) {
        GC_GUEST_LOCAL(GlowBand, band);
        GC_GUEST_LOCAL(Mtx34, rotation);
        GC_GUEST_LOCAL(CVec, position);
        s32 step;

        GC_CONSTRUCT(CVec, position);
        position.CopyFrom(glow->position);
        PSMTXRotRad(GC_ADDRESS_OF(rotation), 'y', angle);
        PSMTXMultVec(GC_ADDRESS_OF(rotation), GC_ADDRESS_OF(position), GC_ADDRESS_OF(position));
        Vec centre = MakePosition(GC_FADDS(origin->x, position.x), GC_FADDS(0.01f, origin->y),
                                  GC_FADDS(origin->z, position.z));
        f32 size = GC_FMULS(6.0f, glow->strength);
        u32 color = FLOAT_TO_U32(GC_FMULS(160.0f, glow->strength)) | GLOW_COLOR;
        Vec angles = glow_disc_angles;

        DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 24, color, color, centre.x, centre.y, centre.z, size, size,
                                angles.x, angles.y, angles.z);
        f32 outer_radius = CHR_FMADDS(size, 0.5f, 1.0f);
        PTR(ColoredVertex) vertex = GC_ADDRESS_OF(band.vertices[0]);
        step = 0;
        do {
            f32 step_angle = GC_FMULS(GLOW_STEP_ANGLE, (f32)step);

            vertex[0].position.x = CHR_FNMSUBS(GC_FMULS(size, GC_FRSP(sin(step_angle))), 0.5f, centre.x);
            vertex[0].position.z = CHR_FMADDS(GC_FMULS(size, GC_FRSP(cos(step_angle))), 0.5f, centre.z);
            vertex[0].position.y = centre.y;
            vertex[0].color = color;
            vertex[1].position.x = CHR_FNMSUBS(outer_radius, GC_FRSP(sin(step_angle)), centre.x);
            vertex[1].position.z = CHR_FMADDS(outer_radius, GC_FRSP(cos(step_angle)), centre.z);
            vertex[1].position.y = centre.y;
            vertex[1].color = 0;
            step++;
            vertex += 2;
        } while (GC_TAKEN(step < GLOW_STEP_COUNT));
        DrawContext_DrawColoredVertices(GC_ADDRESS_OF(MainGame), GX_TRIANGLESTRIP,
                           GC_ADDRESS_OF(MainGame.current_camera->view_matrix), GC_ADDRESS_OF(band.vertices[0]),
                           2 * GLOW_STEP_COUNT);
    }
}
#endif

// Moves a glow for `frames` frames: slowly to its full strength while it is on, faster to zero, where it ends.
void ChrGlow_Update(PTR(ChrGlow) glow, s32 is_on, u32 frames)
{
    if (GC_FALLS_THROUGH(glow->active != 0)) {
        if (GC_FALLS_THROUGH(is_on != 0)) {
            if (GC_FALLS_THROUGH(glow->strength < 1.0f)) {
                f32 strength = CHR_FMADDS(0.01f, (f32)frames, glow->strength);
                glow->strength = strength;
                if (GC_FALLS_THROUGH(strength > 1.0f))
                    glow->strength = 1.0f;
            }
        } else if (GC_FALLS_THROUGH(glow->strength > 0.0f)) {
            f32 strength = CHR_FNMSUBS(0.05f, (f32)frames, glow->strength);
            glow->strength = strength;
            if (GC_FALLS_THROUGH(strength < 0.0f)) {
                glow->strength = 0.0f;
                glow->active = 0;
            }
        }
    }
}

// One of the first two state words is set, and not the third one.
static inline GameBool HasStateOnly(PTR(CGame) game)
{
    return (GC_TAKEN(game->state_word_a != 0) || GC_FALLS_THROUGH(game->state_word_b != 0)) &&
           GC_FALLS_THROUGH(game->state_word_c == 0);
}

// The same test as CGame_IsFlag1AloneSet (game/xobjchr.cpp).
static inline GameBool IsPausedByFlag0(PTR(CGame) game)
{
    return GC_FALLS_THROUGH((game->flags & 1) != 0) && GC_FALLS_THROUGH((game->flags & 0x22) == 0) &&
           GC_FALLS_THROUGH(!HasStateOnly(game));
}

// Classes of a float, as the C library numbers them.
#define FLOAT_IS_NAN 1
#define FLOAT_IS_INFINITE 2
#define FLOAT_IS_ZERO 3
#define FLOAT_IS_NORMAL 4
#define FLOAT_IS_SUBNORMAL 5

static inline s32 ClassifyFloat(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return FLOAT_IS_NAN;
        else
            return FLOAT_IS_INFINITE;
    case 0:
        if (GC_FALLS_THROUGH((FLOAT_WORD(x) & 0x007FFFFF) != 0))
            return FLOAT_IS_SUBNORMAL;
        else
            return FLOAT_IS_ZERO;
    }
    return FLOAT_IS_NORMAL;
}

// Square root as the C library's header computes it: three Newton steps from the estimate of 1 / sqrt(x), in double
// precision, then x times the result rounded to single precision; x itself when it is zero.
static inline f32 SquareRoot(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = CHR_FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return C_LIBRARY_NAN;
    } else if (GC_FALLS_THROUGH(ClassifyFloat(x) == FLOAT_IS_NAN)) {
        return C_LIBRARY_NAN;
    }
    return x;
}

static inline f32 GetStickLength(PTR(const ChrButtons) input)
{
    f32 x = input->stick_x;
    f32 y = input->stick_y;

    return SquareRoot(CHR_FMADDS(x, x, GC_FMULS(y, y)));
}

// The states 2 and 16 end with the button A, the button B or the stick, the state 5 with one of the buttons; the next
// state is the one after. The robot does not move, but slowly in the state 7; the state 0 leaves the speed as it is.
void ChrAction_LeaveState2Or5Or16(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(IsInState(action, 2))) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) &&
            (GC_TAKEN((input->buttons & BUTTON_A) != 0) || GC_TAKEN((input->buttons & BUTTON_B) != 0) ||
             GC_FALLS_THROUGH(GetStickLength(input) > 0.0f)))
            action->state = 3;
        *speed = 0.0f;
    } else if (GC_FALLS_THROUGH(IsInState(action, 0x10))) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) &&
            (GC_TAKEN((input->buttons & BUTTON_A) != 0) || GC_TAKEN((input->buttons & BUTTON_B) != 0) ||
             GC_FALLS_THROUGH(GetStickLength(input) > 0.0f)))
            action->state = 0x11;
        *speed = 0.0f;
    } else if (GC_FALLS_THROUGH(IsInState(action, 5))) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) &&
            (GC_TAKEN((input->buttons & BUTTON_A) != 0) || GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0)))
            action->state = 6;
        *speed = 0.0f;
    } else if (GC_FALLS_THROUGH(IsInState(action, 7))) {
        *speed = 0.8f;
    } else if (GC_FALLS_THROUGH(action->state != 0)) {
        *speed = 0.0f;
    }
}

// In the state 5, the button B asks for the state 8, and two of the robot's animations stop it; it does not move in the
// other states, but for the state 0, which leaves the speed as it is.
void ChrAction_LeaveState5(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(action->state == 5)) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0)) {
            if (GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0))
                action->state = 8;
            if (GC_TAKEN(action->robot->animation == 0x8A) || GC_FALLS_THROUGH(action->robot->animation == 0x8C))
                *speed = 0.0f;
        }
    } else if (GC_FALLS_THROUGH(action->state != 0)) {
        *speed = 0.0f;
    }
}

// In the state 5, the ring is wanted while the button B is down; the speed as above.
void ChrAction_ChooseRing(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    action->ring_wanted = 0;
    if (GC_FALLS_THROUGH(action->state == 5)) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) && GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0))
            action->ring_wanted = 1;
    } else if (GC_FALLS_THROUGH(action->state != 0)) {
        *speed = 0.0f;
    }
}

// The robot does not move, but for the state 0, which leaves the speed as it is.
void ChrAction_Stop(PTR(ChrAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(action->state != 0))
        *speed = 0.0f;
}

// --- the vectors of a joint -----------------------------------------------------------------------------------------

// The inline functions of sysdolphin's jobj.h, with its texts and line numbers. The original compiler left no trace of
// the test of the destination in the first and the last one.
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), line, GC_TEXT(jobj_h_jobj, "jobj"));
}

static inline void HSD_JObjGetTranslation(PTR(HSD_JObj) jobj, Quaternion* translate)
{
    AssertJObj(jobj, 996);
    translate->x = jobj->translate.x;
    translate->y = jobj->translate.y;
    translate->z = jobj->translate.z;
}

static inline void HSD_JObjGetRotation(PTR(HSD_JObj) jobj, Quaternion* rotate)
{
    AssertJObj(jobj, 733);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(jobj_h_file, "jobj.h"), 734, GC_TEXT(jobj_h_rotate, "rotate"));
    rotate->x = jobj->rotate.x;
    rotate->y = jobj->rotate.y;
    rotate->z = jobj->rotate.z;
    rotate->w = jobj->rotate.w;
}

static inline void HSD_JObjGetScale(PTR(HSD_JObj) jobj, Quaternion* scale)
{
    AssertJObj(jobj, 849);
    scale->x = jobj->scale.x;
    scale->y = jobj->scale.y;
    scale->z = jobj->scale.z;
}

// Puts a value in a group of three vectors, with no change to come.
static inline void SetGroup(CObjVec& object_vec, CVec& vec_a, CVec& vec_b, f32 x, f32 y, f32 z)
{
    object_vec.Set(x, y, z);
    vec_a.Set(x, y, z);
    vec_b.Set(0.0f, 0.0f, 0.0f);
}

// The three groups of the object take its joint's translation, rotation and scale, read one after the other into the
// same local.
void CXObj_ReadJointGroups(PTR(CXObj) object)
{
    Quaternion value;

    HSD_JObjGetTranslation(object->jobj, &value);
    SetGroup(object->group1_object_vec, object->group1_vec_a, object->group1_vec_b, value.x, value.y, value.z);
    HSD_JObjGetRotation(object->jobj, &value);
    SetGroup(object->group2_object_vec, object->group2_vec_a, object->group2_vec_b, value.x, value.y, value.z);
    HSD_JObjGetScale(object->jobj, &value);
    SetGroup(object->group3_object_vec, object->group3_vec_a, object->group3_vec_b, value.x, value.y, value.z);
}

// --- the robot's target ---------------------------------------------------------------------------------------------

// The type and the subtype an attribute record gives, 0 without a record.
static inline s16 GetType(PTR(ObjectAttribute) attribute)
{
    if (GC_FALLS_THROUGH(attribute != NULL))
        return attribute->type;
    return 0;
}

static inline s16 GetSubtype(PTR(ObjectAttribute) attribute)
{
    if (GC_FALLS_THROUGH(attribute != NULL))
        return attribute->subtype;
    return 0;
}

// The same for the target, -1 without a record. The record is tested twice, as in the original.
static inline s16 GetTargetType(PTR(const ChrTarget) target)
{
    if (GC_FALLS_THROUGH(target->object->attr_info.attribute != NULL))
        return GetType(target->object->attr_info.attribute);
    return -1;
}

static inline s16 GetTargetSubtype(PTR(const ChrTarget) target)
{
    if (GC_FALLS_THROUGH(target->object->attr_info.attribute != NULL))
        return GetSubtype(target->object->attr_info.attribute);
    return -1;
}

// The type of an object, -1 without a record, which is tested twice as above.
static inline s16 GetObjectType(PTR(const XObj) object)
{
    if (GC_FALLS_THROUGH(object->attr_info.attribute != NULL))
        return GetType(object->attr_info.attribute);
    return -1;
}

static inline GameBool IsActionInState(PTR(ChrTargetAction) action, s32 state)
{
    return state == action->state;
}

// In the state 4, the button A leaves for the state 6 when the action's target allows it; the button B too, or for the
// state 19 when the target is of the type 8 and the robot holds the tool 0. The states 12 and 13 end with one of the
// buttons, the state 15 with the stick to the right or the button B, the states 31 and 32 when the button A is let go.
// The states 0, 27 and 28 leave the speed as it is, and the state 4 when none of this applies; the robot does not move
// in the others.
void ChrAction_LeaveState4Or12Or15(PTR(ChrTargetAction) action, PTR(ChrButtons) input, PTR(BE(f32)) speed)
{
    if (GC_FALLS_THROUGH(IsActionInState(action, 4))) {
        PTR(XObjChr) robot = action->robot;

        if (GC_FALLS_THROUGH(robot->word_b14 == 0) && GC_FALLS_THROUGH(robot->word_ac4 == 0) &&
            GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH((MainGame.flags & GAME_FLAG_8) == 0) && GC_FALLS_THROUGH(MainGame.blocking_word == 0)) {
            if (GC_TAKEN(robot->animation == 0x895) || GC_TAKEN(robot->animation == 0x8AE) ||
                GC_FALLS_THROUGH(robot->animation == 0x8AF)) {
                *speed = 0.0f;
            } else if (GC_FALLS_THROUGH((input->buttons & BUTTON_A) != 0)) {
                if (GC_FALLS_THROUGH(action->target != NULL) &&
                    GC_FALLS_THROUGH(GetObjectType(action->target) != TARGET_TYPE)) {
                    if (GC_FALLS_THROUGH(robot->linked_object >= 0) &&
                        GC_FALLS_THROUGH((MainGame.objects[robot->linked_object]->status.flags & STATUS_BIT_5) != 0)) {
                        *speed = 0.0f;
                    } else if (GC_FALLS_THROUGH(GetObjectType(action->target) != 0x18)) {
                        action->state = 6;
                        *speed = 0.0f;
                    }
                }
            } else if (GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0)) {
                if (GC_FALLS_THROUGH(action->target != NULL)) {
                    if (GC_FALLS_THROUGH(GetObjectType(action->target) == TARGET_TYPE)) {
                        if (GC_FALLS_THROUGH(GetHeldTool(robot) == 0))
                            action->state = 0x13;
                    } else {
                        action->state = 6;
                    }
                }
                *speed = 0.0f;
            }
        }
    } else if (GC_TAKEN(IsActionInState(action, 0xC)) || GC_FALLS_THROUGH(IsActionInState(action, 0xD))) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame))) &&
            GC_FALLS_THROUGH(MainGame.blocking_word == 0) &&
            (GC_TAKEN((input->buttons & BUTTON_A) != 0) || GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0))) {
            action->state = 0xE;
            action->state_number = 0.0f;
        }
        *speed = 0.0f;
    } else if (GC_FALLS_THROUGH(IsActionInState(action, 0xF))) {
        if (GC_FALLS_THROUGH(IsPausedByFlag0(GC_ADDRESS_OF(MainGame)))) {
            if (GC_FALLS_THROUGH(input->stick_x > 0.8f)) {
                action->state = 0x10;
                action->state_number = 0.0f;
            } else if (GC_FALLS_THROUGH((input->buttons & BUTTON_B) != 0)) {
                action->state = 0x11;
                action->state_number = 0.0f;
            }
        }
        *speed = 0.0f;
    } else if (GC_FALLS_THROUGH(!IsActionInState(action, 0x1B)) && GC_FALLS_THROUGH(!IsActionInState(action, 0x1C))) {
        if (GC_TAKEN(IsActionInState(action, 0x1F)) || GC_FALLS_THROUGH(IsActionInState(action, 0x20))) {
            if (GC_FALLS_THROUGH((input->held_buttons & BUTTON_A) == 0))
                action->state = 0x21;
            *speed = 0.0f;
        } else if (GC_FALLS_THROUGH(action->state != 0)) {
            *speed = 0.0f;
        }
    }
}

static inline bool HasTarget(PTR(const ChrTarget) target)
{
    bool result = false;

    if (GC_FALLS_THROUGH(target->object != NULL) &&
        GC_FALLS_THROUGH((target->object->status.flags & STATUS_IS_TARGET) != 0))
        result = true;
    return result;
}

static inline bool HasTargetOfType(PTR(const ChrTarget) target, s32 type)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTarget(target)) && GC_FALLS_THROUGH(GetTargetType(target) == type))
        result = true;
    return result;
}

static inline bool HasTargetOfSubtype(PTR(const ChrTarget) target, s32 type, s32 subtype)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTargetOfType(target, type)) && GC_FALLS_THROUGH(GetTargetSubtype(target) == subtype))
        result = true;
    return result;
}

static inline bool IsTargetOfSubtype(PTR(const ChrTarget) target, s32 subtype)
{
    bool result = false;

    if (GC_FALLS_THROUGH(HasTargetOfSubtype(target, TARGET_TYPE, subtype)) &&
        GC_FALLS_THROUGH(target->use != CHR_TARGET_USE_ENDED))
        result = true;
    return result;
}

// The robot's target is an object of a given subtype.
GameBool ChrTarget_IsSubtype38(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x38);
}

GameBool ChrTarget_IsSubtype16(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x16);
}

GameBool ChrTarget_IsSubtype15(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x15);
}

GameBool ChrTarget_IsSubtype10(PTR(ChrTarget) target)
{
    return IsTargetOfSubtype(target, 0x10);
}

// Puts an action on an object back to its first values, between the two steps every action has [hypothesis]; its
// target, if any, loses two of its flags.
void ChrAction_ReleaseTarget(PTR(ChrTargetAction) action, PTR(XObjChr) robot)
{
    GC_VIRTUAL_CALL(action, SetRobot)(robot);
    action->state_number = 0.0f;
    action->short_48 = -1;
    if (GC_FALLS_THROUGH(action->target != NULL)) {
        action->target->status.flags &= ~STATUS_BIT_16;
        action->target->status.flags &= ~STATUS_BIT_58;
    }
    GC_VIRTUAL_CALL(action, EndReset)();
    action->word_60 = 0;
    action->word_6c = 0;
    action->word_74 = 0;
}
