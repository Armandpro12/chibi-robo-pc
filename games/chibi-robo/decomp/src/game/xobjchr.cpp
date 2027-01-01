// The robot's unit (game/xobjchr.cpp, class XObjChr): the functions of it decompiled so far are the update of one of
// the robot's numbers, two streaks of points, access to a joint by its path, and many copies of small inline functions
// (vectors, states, fields of the game's state) that the original compiler did not inline in the largest functions.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through xobjchr_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI); Class_Method names say what the function was seen to do [hypothesis]; two
// functions with the same code are told apart by a last letter. HSD, SDK and C library names are the libraries'.
// Written from the disassembly of both versions (the same code, except the offsets of the first part of the game's
// state, and two functions where the European version divides by its number of frames in a second).
#include "decomp/gcsrc.h"
#include "main_game.h"
#include "xobjs.h"
#include "xobjchr.h"
#include "xobjchrmove.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
// Functions of the unit, under the names of the tables.
void SpiralStreaks_Draw(SpiralStreaks* effect, const CVec* position);
void SpiralStreaks_Update(SpiralStreaks* effect, u32 frames);
void KeyedValues_Set(KeyedValues* table, s32 key, s32 value);
void KeyedValues_ReadItems(KeyedValues* table);
void KeyedValues_ReadStage(KeyedValues* table);
void KeyedValues_Update(KeyedValues* table);
void KeyedValues_Init(KeyedValues* table);
void SpinEffect_Update(SpinEffect* effect, u32 frames);
s32 XObjChr_GetFloorKind(XObjChr* robot);
void CJObj_SetChildTranslate(CJObj* object, s32 depth, const s32* path, f32 x, f32 y, f32 z);
CVec CJObj_GetGrandchildTranslate(CJObj* object);
CVec CJObj_GetChildTranslate(const CJObj* object, s32 depth, const s32* path);
s32 __fpclassifyf(f32 x);
GameBool ChrState_IsA(ChrState* self, s32 state);
CVec* __ct__4CVecFRC3Vec(CVec* self, const Vec* other);
CVec* __as__4CVecFRC3Vec(CVec* self, const Vec* other);
GameBool ChrState_IsB(ChrState* self, s32 state);
GameBool ChrState_IsC(ChrState* self, s32 state);
GameBool ChrState_IsD(ChrState* self, s32 state);
CVec* __ct__4CVecFRC4CVec(CVec* self, const CVec* other);
GameBool XObj_HasStatusBit0(XObj* object);
void XObjChr_SetPartHidden(XObjChr* robot, s32 hidden);
void XObjChr_SetThreePartsHidden(XObjChr* robot, s32 hidden);
f32 XObjChr_GetSpeedFactor(XObjChr* robot);
s32 EvtCommand_IsSfxPlaying(u32 first, u32 second, const EvtCommandArguments* arguments);
f32 ChrInput_GetStickLength(const ChrInput* input);
void CStatus_Clear(u32* flags);
GameBool VecGroup_IsVecBRising(VecGroup* group);
s32 CGame_GetObjectCount(CGame* game);
f32 XObj_GetSelectedHeight(XObj* object);
void VecGroup_SetVecAY(VecGroup* group, f32 y);
s32 CGame_GetGroupObjectCount(CGame* game, s32 group);
u32 XObjChr_TestFlagsA(XObjChr* robot, u32 mask);
s16 CGame_GetGroupShort(CGame* game, s32 group, s32 index);
f32 XObj_GetTouchedShapeHeight(XObj* object);
f32 XObj_GetFloat6F8(XObj* object);
f32 Vec_DistanceXZ(const Vec* a, const Vec* b);
u32 CXObj_GetWord38(CXObj* object);
XObj* CGame_GetGroupObject(CGame* game, s32 group, s32 index);
HSD_JObj* CJObj_FindChild(CJObj* object, s32 depth, const s32* path);
Vec ShapeTable_GetOffset(const ShapeTable* table, s32 index);
Vec ShapeTable_GetSize(const ShapeTable* table, s32 index);
void VecGroup_CopyVecA(VecGroup* group, const Vec* vec);
void Vec_Set(Vec* vec, f32 x, f32 y, f32 z);
GameBool ChrState_AlwaysA(ChrState* self);
GameBool ChrState_AlwaysB(ChrState* self);
GameBool ChrState_Is0Or6Or9(ChrState* self);
GameBool ChrState_AlwaysC(ChrState* self);
GameBool ChrState_AlwaysD(ChrState* self);
GameBool ChrState_Is0Or10A(ChrState* self);
GameBool ChrState_Is0Or11(ChrState* self);
GameBool ChrState_Is0Or4(ChrState* self);
GameBool ChrState_Is0(ChrState* self);
GameBool ChrState_AlwaysE(ChrState* self);
Vec* Vec_Normalize(Vec* vec);
GameBool ChrState_IsE(ChrState* self, s32 state);
GameBool ChrState_IsF(ChrState* self, s32 state);
GameBool ChrState_Is0Or9Or10Or11(ChrState* self);
GameBool ChrState_Is0Or10Or11(ChrState* self);
GameBool ChrState_Is0Or10B(ChrState* self);
u32 CGame_GetWord8580(CGame* game);
u32 XObjChr_GetWordD3C(XObjChr* robot);
XObj* CGame_GetEntryD0(CGame* game, s32 index);
void VecGroup_SetVecBY(VecGroup* group, f32 y);
GameBool ChrState_IsG(ChrState* self, s32 state);
GameBool CGame_IsBlocked(CGame* game);
GameBool ChrState_IsH(ChrState* self, s32 state);
f32 Vec_Distance(const Vec* a, const Vec* b);
void ChrState_NoOp(ChrState* self);
u64 CGame_TestFlags(CGame* game, u64 mask);
void VecGroup_SetYAndVecAY(VecGroup* group, f32 y);
void VecGroup_SetWithVecA(VecGroup* group, f32 x, f32 y, f32 z);
void Vec_SetZ(Vec* vec, f32 z);
void Vec_SetX(Vec* vec, f32 x);
void VecGroup_SetVecBZ(VecGroup* group, f32 z);
void VecGroup_SetVecBX(VecGroup* group, f32 x);
CVec* VecGroup_GetVecB(VecGroup* group);
f32 Vec_Length(const Vec* vec);
CVec* VecGroup_GetVecA(VecGroup* group);
void VecGroup_SetVecAZ(VecGroup* group, f32 z);
void VecGroup_SetVecAX(VecGroup* group, f32 x);
f32 cosf(f32 x);
f32 sinf(f32 x);
GameBool ChrState_IsI(ChrState* self, s32 state);
CVec* XObj_GetVecA(XObj* object);
VecGroup* CXObj_GetGroup1(CXObj* object);
XObj* CGame_GetObject(CGame* game, s32 index);
GameBool ChrState_IsJ(ChrState* self, s32 state);
CVec* __ct__4CVecFfff(CVec* self, f32 x, f32 y, f32 z);
u32 XObjChr_TestFlagsB(XObjChr* robot, u32 mask);
GameBool CGame_IsFlag1AloneSet(CGame* game);
void XObjChr_UpdateSlidingValue(XObjChr* robot, u32 frames);
void XObjChr_ResetSlidingValue(XObjChr* robot);
CVec CJObj_GetChildTranslateCopy(CJObj* object, s32 depth, const s32* path);
void XObjAttachment_Hide(XObjAttachment* attachment);
void XAction_SetRobot(ChrActionBase* action, XObjChr* robot);

// Functions of other units and libraries this unit calls.
void CGXChannels_Apply(CGXChannels* self, s32 everything);
void CGXTev_Apply(CGXTev* self, s32 everything);
void CGXPixel_Apply(CGXPixel* self, s32 everything);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void DrawContext_DrawEllipse(CGame* game, s32 side_count, u32 centre_color, u32 edge_color, f32 x, f32 y, f32 z,
                             f32 size_x, f32 size_y, f32 angle_x, f32 angle_y, f32 angle_z);
CVec CVec_Add(const CVec* vec, Vec other);
s32 Sound_IsSfxPlaying(GameSound* sound, s32 sound_id);
s32 Globals_IsLoaded(void);
s32 Globals_GetSection18Value(s32 index);
s32 ItemList_Find(ItemList* list, s16 id);
s32 ChrTarget_IsSubtype10(ChrTarget* target);
s32 ChrTarget_IsSubtype15(ChrTarget* target);
s32 ChrTarget_IsSubtype16(ChrTarget* target);
s32 ChrTarget_IsSubtype38(ChrTarget* target);
s32 ChrTarget_RaisesSpeed(ChrTarget* target);
s32 XObj_GetFloorKindAt(XObj* object, s32 first, s32 second);
f64 fmod(f64 x, f64 y);
f64 sin(f64 x);
f64 cos(f64 x);
void PSVECNormalize(const Vec* source, Vec* result);
f32 PSVECMag(const Vec* vec);
f32 PSVECDistance(const Vec* a, const Vec* b);
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
void HSD_JObjSetFlagsAll(HSD_JObj* jobj, u32 flags);
void HSD_JObjClearFlagsAll(HSD_JObj* jobj, u32 flags);
void __assert(const char* file, s32 line, const char* expression);

extern CGame MainGame;
extern StageData stageData;
extern RobotConstants robot_constants;
// These two functions are compiled (see xobjchr_exports.cpp).
#define CHR_DRAWS_STREAKS 1       // SpiralStreaks_Draw
#define CHR_UPDATES_SPIN_EFFECT 1 // SpinEffect_Update
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
// The end of the turn `i` of the loop on the points of a streak, that the original unrolled by five.
#define UNROLLED_POINT_PATH(i) ((void)0)
extern JointPath5 robot_part_path;
#if VERSION == 1
extern s32 frames_per_second;
#endif
extern const u32 __vt__4CVec[3];
extern int __float_nan[]; // the C library's NaN
}

// Zeros in the original too: the vectors two functions start from, the path to the first child of the first child.
extern Vec shape_offset_template;
extern Vec shape_size_template;
extern s32 grandchild_path_first;

// A local copy of that path (two steps).
#define GRANDCHILD_PATH(name) JointPath2 name = *(JointPath2*)&grandchild_path_first
// The functions that return a CVec: the original gives them the address of the result before their other arguments.
#define CVecResult CVec
#define RESULT_PARAMETER
#define RESULT_ARGUMENT
#define RETURN_CVEC(vec) return CVec(vec)
#define RETURN_CALL(function) return GC_CALL(function)

// The word that holds a float in memory; the C library's NaN.
#define FLOAT_WORD(x) (*(s32*)&(x))
#define C_LIBRARY_NAN (*(f32*)__float_nan)
// The bdnz of a loop of a constant count the original compiler unrolled (marked by the companion).
#define UNROLLED_LOOP_PATH(turns) ((void)0)
// The condition of a loop the original turned into a counted one, tested before the first turn too.
#define COUNTED_LOOP(first_turn, condition) (condition)
// The same, when the original compiler knows that there is a first turn: no test before it.
#define KNOWN_FIRST_TURN_LOOP(first_turn, condition) (condition)

// What the constructors of CVec do on their own: here as functions, since they are compared one by one with the copies
// the original holds, the vtable pointer is stored through a view of the object.
struct CVecView {
    Vec vec;
    const u32* vtable;
};
#define STORE_CVEC_VTABLE(object) (((CVecView*)(object))->vtable = __vt__4CVec)
// The end of a local CJObj, which the original compiler adds on its own (the companion writes the same stores).
#define DESTROY_LOCAL_JOBJ(object) ((void)0)
// The same where the original does not test the address of its first member.
#define DESTROY_LOCAL_JOBJ_UNTESTED(object) ((void)0)
// A local CJObj made from a joint.
#define LOCAL_JOBJ(name, joint) CJObj name(joint)

// Inlined in this unit, as the original does; game.cpp holds the copy.
inline CJObj::~CJObj()
{
}
#else
#define STORE_CVEC_VTABLE(object) GC_CONSTRUCT(CVec, *(object))
#define LOCAL_JOBJ(name, joint)                                                                                        \
    CJObj name;                                                                                                        \
    name.gc_construct_CJObj_from_joint(joint)
#define GRANDCHILD_PATH(name)                                                                                          \
    GC_GUEST_LOCAL(JointPath2, name);                                                                                  \
    name.steps[0] = grandchild_path_first;                                                                             \
    name.steps[1] = grandchild_path_second
#define CVecResult void
#define RESULT_PARAMETER PTR(CVec) result,
#define RESULT_ARGUMENT result,
#define RETURN_CVEC(vec) result->gc_construct_CVec_from_vec(vec)
#define RETURN_CALL(function) GC_CALL(function)

CVecResult CJObj_GetChildTranslate(RESULT_PARAMETER PTR(const CJObj) object, s32 depth, PTR(const BE(s32)) path);
#endif

// A vector as three words: how the original compiler copies one when it makes a copy constructor.
struct VecWords {
    BE(u32) words[3];
};

// Operations gcsrc.h has no name for, operands in the instruction's order (frA, frC, frB): a * c + b and b - a * c with
// one rounding (fmadds, fnmsubs), the single quotient (fdivs), the double b - a * c with one rounding (fnmsub), the
// estimate of 1 / sqrt(x) (frsqrte).
#if GC_ORIGINAL_COMPILER
#define CHR_FMADDS(a, c, b) ((a) * (c) + (b))
#define CHR_FNMSUBS(a, c, b) ((b) - (a) * (c))
#define CHR_FDIVS(a, b) ((a) / (b))
#define CHR_FNMSUB(a, c, b) ((b) - (a) * (c))
#define CHR_FRSQRTE(x) __frsqrte(x)
// A shift of 32 bits or more gives 0 on the console and is undefined in C++ (see xobjchr_exports.cpp).
#define SHIFT_LEFT(value, count) ((value) << (count))
#else
#define CHR_FMADDS(a, c, b) ::gc::fp::fmadds(GC_FP_MODE, (a), (c), (b))
#define CHR_FNMSUBS(a, c, b) single_fnmsubs((a), (c), (b))
#define CHR_FDIVS(a, b) ::gc::fp::fdivs(GC_FP_MODE, (a), (b))
#define CHR_FNMSUB(a, c, b) ::gc::fp::fnmsub((a), (c), (b))
#define CHR_FRSQRTE(x) ::gc::fp::frsqrte(x)
#endif

// Flags of an HSD joint, as in game.cpp.
#define JOBJ_HIDDEN 0x00000010u           // neither the joint nor what is under it is drawn
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

// Classes of a float, as the C library numbers them.
#define FLOAT_IS_NAN 1
#define FLOAT_IS_INFINITE 2
#define FLOAT_IS_ZERO 3
#define FLOAT_IS_NORMAL 4
#define FLOAT_IS_SUBNORMAL 5

// --- inline functions of the headers --------------------------------------------------------------------------------

// The class of a float (__fpclassifyf, where the original compiler inlines it).
static inline s32 class_of_float(f32 x)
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
static inline f32 square_root(f32 x)
{
    if (GC_FALLS_THROUGH(x > 0.0f)) {
        f64 estimate = CHR_FRSQRTE(x);

        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        estimate = GC_FMUL(GC_FMUL(0.5, estimate), CHR_FNMSUB(x, GC_FMUL(estimate, estimate), 3.0));
        return GC_FRSP(GC_FMUL(x, estimate));
    } else if (GC_FALLS_THROUGH(x < 0.0)) {
        return C_LIBRARY_NAN;
    } else if (GC_FALLS_THROUGH(class_of_float(x) == FLOAT_IS_NAN)) {
        return C_LIBRARY_NAN;
    }
    return x;
}

// jobj.h's inline functions (the texts and line numbers of their assertions are jobj.h's). The vectors they fill or
// read are locals here: plain pointers.
static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(xobjchr_file_jobj_h, "jobj.h"), line, GC_TEXT(xobjchr_jobj, "jobj"));
}

static inline PTR(HSD_JObj) HSD_JObjGetChild(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    return jobj->child;
}

static inline PTR(HSD_JObj) HSD_JObjGetNext(PTR(HSD_JObj) jobj)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    return jobj->next;
}

static inline void HSD_JObjGetTranslation(PTR(HSD_JObj) jobj, Vec* translate)
{
    AssertJObj(jobj, 996);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(xobjchr_file_jobj_h, "jobj.h"), 997, GC_TEXT(xobjchr_translate, "translate"));
    translate->x = jobj->translate.x;
    translate->y = jobj->translate.y;
    translate->z = jobj->translate.z;
}

static inline void HSD_JObjGetRotation(PTR(HSD_JObj) jobj, Quaternion* rotate)
{
    AssertJObj(jobj, 733);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(xobjchr_file_jobj_h, "jobj.h"), 734, GC_TEXT(xobjchr_rotate, "rotate"));
    rotate->x = jobj->rotate.x;
    rotate->y = jobj->rotate.y;
    rotate->z = jobj->rotate.z;
    rotate->w = jobj->rotate.w;
}

static inline void HSD_JObjGetScale(PTR(HSD_JObj) jobj, Vec* scale)
{
    AssertJObj(jobj, 849);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(xobjchr_file_jobj_h, "jobj.h"), 850, GC_TEXT(xobjchr_scale, "scale"));
    scale->x = jobj->scale.x;
    scale->y = jobj->scale.y;
    scale->z = jobj->scale.z;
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

static inline void HSD_JObjSetTranslate(PTR(HSD_JObj) jobj, const Vec* translate)
{
    AssertJObj(jobj, 937);
    if (GC_FALLS_THROUGH(translate == NULL))
        __assert(GC_TEXT(xobjchr_file_jobj_h, "jobj.h"), 938, GC_TEXT(xobjchr_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    if (GC_FALLS_THROUGH(!(jobj->flags & JOBJ_MTX_NOT_FROM_SRT)))
        HSD_JObjSetMtxDirty(jobj);
}

// The joint at the end of a path of `depth` steps under `jobj` (JointPath2), NULL if there is none.
static inline PTR(HSD_JObj) FindJoint(PTR(HSD_JObj) jobj, s32 depth, PTR(const BE(s32)) path)
{
    s32 step;
    s32 sister;

    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    for (step = 0; GC_TAKEN(step < depth); step++) {
        jobj = HSD_JObjGetChild(jobj);
        // The original compiler tests the count before the first turn, then at the end of each one.
        for (sister = 0; COUNTED_LOOP(sister == 0, sister < path[step]); sister++) {
            jobj = HSD_JObjGetNext(jobj);
            if (GC_FALLS_THROUGH(jobj == NULL))
                return NULL;
        }
    }
    return jobj;
}

// The same for a path of a constant depth: the original has no test before the first step.
static inline PTR(HSD_JObj) FindPart(const BE(s32)* path, PTR(HSD_JObj) jobj)
{
    s32 step;
    s32 sister;

    if (GC_FALLS_THROUGH(jobj == NULL))
        return NULL;
    for (step = 0; KNOWN_FIRST_TURN_LOOP(step == 0, step < PART_PATH_DEPTH); step++, path++) {
        jobj = HSD_JObjGetChild(jobj);
        for (sister = 0; COUNTED_LOOP(sister == 0, sister < *path); sister++) {
            jobj = HSD_JObjGetNext(jobj);
            if (GC_FALLS_THROUGH(jobj == NULL))
                return NULL;
        }
    }
    return jobj;
}

// --- two streaks of points ------------------------------------------------------------------------------------------

#if CHR_DRAWS_STREAKS
#define GX_BM_BLEND 1 // arguments of the graphics library's GXSetBlendMode and GXSetZMode
#define GX_BL_SRCCLR 2
#define GX_BL_SRCALPHA 4
#define GX_BL_INVSRCALPHA 5
#define GX_LO_SET 15
#define GX_LEQUAL 3
#define WHITE_CLEAR 0xFFFFFF00u // white, without its alpha

// Draws the streaks around `position`. First two large white discs at the height of the highest point, whose size
// follows the strongest point; then, at each point, a white halo and a disc of the point's color, turned by its angle.
void SpiralStreaks_Draw(PTR(SpiralStreaks) effect, PTR(const CVec) position)
{
    s32 number;
    s32 i;
    f32 strongest;

    if (GC_FALLS_THROUGH(effect->active != 0)) {
        MainGame.drawing_shapes = 1;
        CGXPixel_SetZMode(MainGame.pixel_settings, 1, GX_LEQUAL, 0);
        if (GC_FALLS_THROUGH(MainGame.pixel_settings != NULL))
            CGXPixel_Apply(MainGame.pixel_settings, 0);
        if (GC_FALLS_THROUGH(MainGame.tev_settings != NULL))
            CGXTev_Apply(MainGame.tev_settings, 0);
        if (GC_FALLS_THROUGH(MainGame.channel_settings != NULL))
            CGXChannels_Apply(MainGame.channel_settings, 0);

        Vec centre = *position;
        strongest = 0.0f;
        number = 0;
        do {
            PTR(StreakPoint) points = GC_ADDRESS_OF(effect->streaks[number].points[0]);

            for (i = 0; i < STREAK_POINT_COUNT; i++) {
                if (GC_FALLS_THROUGH(points[i].strength > strongest))
                    strongest = points[i].strength;
                if (GC_FALLS_THROUGH(points[i].position.y > centre.y))
                    centre.y = points[i].position.y;
                UNROLLED_POINT_PATH(i);
            }
            number++;
        } while (GC_TAKEN(number < STREAK_COUNT));

        f32 radius = GC_FMULS(15.0f, strongest);
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        Vec inner_angles = robot_constants.inner_disc_angles;
        DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 32, FLOAT_TO_U32(GC_FMULS(64.0f, strongest)) | WHITE_CLEAR,
                                WHITE_CLEAR, centre.x, centre.y, centre.z, radius, radius, inner_angles.x,
                                inner_angles.y, inner_angles.z);
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCCLR, GX_BL_SRCALPHA, GX_LO_SET);
        Vec outer_angles = robot_constants.outer_disc_angles;
        DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 32, FLOAT_TO_U32(GC_FMULS(255.0f, strongest)) | WHITE_CLEAR,
                                WHITE_CLEAR, centre.x, centre.y, centre.z, radius, radius, outer_angles.x,
                                outer_angles.y, outer_angles.z);

        number = 0;
        do {
            i = 0;
            do {
                PTR(StreakPoint) point = GC_ADDRESS_OF(effect->streaks[number].points[i]);
                Vec place = CVec_Add(position, point->position);
                f32 size = GC_FMULS(4.0f, point->strength);
                u32 clear_color = point->color;
                u32 color = clear_color | (u8)GC_FCTIWZ(GC_FMULS(255.0f, point->strength));
                f32 angle = point->angle;

                CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCCLR, GX_BL_SRCALPHA, GX_LO_SET);
                angle = GC_FMULS(4.0f, angle);
                f32 halo_size = GC_FMULS(2.5f, size);
                Vec halo_angles = robot_constants.halo_angles;
                halo_angles.z = angle;
                DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 6, WHITE_CLEAR | 0x20, WHITE_CLEAR, place.x, place.y,
                                        place.z, halo_size, halo_size, halo_angles.x, halo_angles.y, halo_angles.z);
                CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA,
                                      GX_LO_SET);
                Vec point_angles = robot_constants.point_angles;
                point_angles.z = angle;
                DrawContext_DrawEllipse(GC_ADDRESS_OF(MainGame), 3, color, clear_color, place.x, place.y, place.z, size,
                                        size, point_angles.x, point_angles.y, point_angles.z);
                i++;
            } while (GC_TAKEN(i < STREAK_POINT_COUNT));
            number++;
        } while (GC_TAKEN(number < STREAK_COUNT));
        MainGame.drawing_shapes = 0;
    }
}
#endif

// Moves the streaks by `frames` frames: each point takes the place of the one before it, the first one turns around the
// axis at a distance that grows, then shrinks as it fades, and rises. The effect ends when all the points have faded.
void SpiralStreaks_Update(PTR(SpiralStreaks) effect, u32 frames)
{
    s32 number;
    s32 i;
    u32 point;
    f32 total;
    f32 strength;
    f32 wave;

    if (GC_FALLS_THROUGH(effect->active != 0)) {
        total = 0.0f;
        number = 0;
        do {
            PTR(StreakPoint) points = GC_ADDRESS_OF(effect->streaks[number].points[0]);

            for (i = STREAK_POINT_COUNT - 1; i > 0; i--) {
                points[i].position.CopyFrom(points[i - 1].position);
                points[i].strength = points[i - 1].strength;
                points[i].angle = points[i - 1].angle;
            }
            UNROLLED_LOOP_PATH(3);
            strength = GC_FSUBS(points->strength, GC_FMULS(0.02f, (f32)frames));
            points->strength = strength;
            if (GC_FALLS_THROUGH(strength <= 0.0f))
                points->strength = 0.0f;
            points->angle = GC_FADDS(points->angle, GC_FMULS(0.15707964f, (f32)frames));
            wave = GC_FRSP(sin(points->angle));
            points->position.x =
                GC_FMULS(points->strength, GC_FMULS(15.0f, GC_FMULS(GC_FSUBS(1.0f, points->strength), wave)));
            wave = GC_FRSP(cos(points->angle));
            points->position.z =
                GC_FMULS(points->strength, GC_FMULS(15.0f, GC_FMULS(GC_FSUBS(1.0f, points->strength), wave)));
            points->position.y = GC_FADDS(points->position.y, GC_FMULS(0.3f, (f32)frames));
            for (point = 0; point < STREAK_POINT_COUNT; point++)
                total = GC_FADDS(total, points[point].strength);
            number++;
        } while (GC_TAKEN(number < STREAK_COUNT));
        if (GC_FALLS_THROUGH(0.0f == total))
            effect->active = 0;
    }
}

// --- a table of nine keys -------------------------------------------------------------------------------------------

static inline s32 FindKey(PTR(KeyedValues) table, s32 key)
{
    s32 i;

    for (i = 0; i < KEYED_VALUE_COUNT; i++) {
        if (GC_FALLS_THROUGH(key == table->entries[i].key))
            return i;
    }
    return -1;
}

// Gives a new value to the entry whose key is `key`; nothing is done when no entry has it.
void KeyedValues_Set(PTR(KeyedValues) table, s32 key, s32 value)
{
    s32 index = FindKey(table, key);

    if (GC_FALLS_THROUGH(index >= 0))
        table->entries[index].value = value;
}

// Changes the value of a key, if the table has it.
static inline void SetValueOfKey(PTR(KeyedValues) table, s32 key, s32 value)
{
    s32 index = FindKey(table, key);

    if (GC_FALLS_THROUGH(index >= 0))
        table->entries[index].value = value;
}

// The keys of the robot's table [hypothesis on the names]: three numbers of the stage, whether the robot has four
// items, then one that is always cleared.
#define KEY_STAGE_NUMBER_A 1
#define KEY_STAGE_NUMBER_B 2
#define KEY_STAGE_NUMBER_C 3
#define KEY_ITEM_10 4
#define KEY_ITEM_15 5
#define KEY_ITEM_16 6
#define KEY_ITEM_38 7
#define KEY_CLEARED 8

static inline PTR(ChrTarget) TargetOf(PTR(XObjChr) robot)
{
    return GC_PTR_CAST(ChrTarget, GC_ADDRESS_OF(robot->target_action));
}

// The robot has an item in its list, or the item is its target.
static inline GameBool HasItem10(PTR(XObjChr) robot)
{
    GameBool result = 1;

    if (GC_FALLS_THROUGH(ItemList_Find(GC_ADDRESS_OF(robot->items), 0x10) < 0) &&
        GC_FALLS_THROUGH(ChrTarget_IsSubtype10(TargetOf(robot)) == 0))
        result = 0;
    return result;
}

static inline GameBool HasItem16(PTR(XObjChr) robot)
{
    GameBool result = 1;

    if (GC_FALLS_THROUGH(ItemList_Find(GC_ADDRESS_OF(robot->items), 0x16) < 0) &&
        GC_FALLS_THROUGH(ChrTarget_IsSubtype16(TargetOf(robot)) == 0))
        result = 0;
    return result;
}

static inline GameBool HasItem15(PTR(XObjChr) robot)
{
    GameBool result = 1;

    if (GC_FALLS_THROUGH(ItemList_Find(GC_ADDRESS_OF(robot->items), 0x15) < 0) &&
        GC_FALLS_THROUGH(ChrTarget_IsSubtype15(TargetOf(robot)) == 0))
        result = 0;
    return result;
}

static inline GameBool HasItem38(PTR(XObjChr) robot)
{
    GameBool result = 1;

    if (GC_FALLS_THROUGH(ItemList_Find(GC_ADDRESS_OF(robot->items), 0x38) < 0) &&
        GC_FALLS_THROUGH(ChrTarget_IsSubtype38(TargetOf(robot)) == 0))
        result = 0;
    return result;
}

// Writes whether the robot has each of the four items, and clears the last key.
void KeyedValues_ReadItems(PTR(KeyedValues) table)
{
    PTR(XObjChr) robot = GC_PTR_CAST(XObjChr, MainGame.object_bc);

    SetValueOfKey(table, KEY_ITEM_10, HasItem10(robot) != 0);
    SetValueOfKey(table, KEY_ITEM_16, HasItem16(robot) != 0);
    SetValueOfKey(table, KEY_ITEM_15, HasItem15(robot) != 0);
    SetValueOfKey(table, KEY_ITEM_38, HasItem38(robot) != 0);
    SetValueOfKey(table, KEY_CLEARED, 0);
}

// The three numbers of the stage, as it packs them.
#define PACKED_NUMBER_A ((stageData.packed_numbers >> 4) & 3)
#define PACKED_NUMBER_B ((stageData.packed_numbers >> 2) & 3)
#define PACKED_NUMBER_C (stageData.packed_numbers & 3)

// A number of the stage, or the one of the game's files when the stage does not say.
static inline s32 StageNumberOrDefault(s32 packed, s32 index)
{
    if (GC_FALLS_THROUGH(packed != 0))
        return packed - 1;
    return Globals_GetSection18Value(index);
}

// The same without the files: zero. The original has no branch here.
static inline s32 StageNumberOrZero(s32 packed)
{
    return packed != 0 ? packed - 1 : 0;
}

// Writes the three numbers of the stage.
void KeyedValues_ReadStage(PTR(KeyedValues) table)
{
    if (GC_FALLS_THROUGH(Globals_IsLoaded() != 0)) {
        SetValueOfKey(table, KEY_STAGE_NUMBER_A, StageNumberOrDefault(PACKED_NUMBER_A, 0));
        SetValueOfKey(table, KEY_STAGE_NUMBER_B, StageNumberOrDefault(PACKED_NUMBER_B, 1));
        SetValueOfKey(table, KEY_STAGE_NUMBER_C, StageNumberOrDefault(PACKED_NUMBER_C, 2));
    } else {
        SetValueOfKey(table, KEY_STAGE_NUMBER_A, StageNumberOrZero(PACKED_NUMBER_A));
        SetValueOfKey(table, KEY_STAGE_NUMBER_B, StageNumberOrZero(PACKED_NUMBER_B));
        SetValueOfKey(table, KEY_STAGE_NUMBER_C, StageNumberOrZero(PACKED_NUMBER_C));
    }
}

void KeyedValues_Update(PTR(KeyedValues) table)
{
    GC_CALL(KeyedValues_ReadStage)(table);
    GC_CALL(KeyedValues_ReadItems)(table);
}

// Gives their keys to the first eight entries, then their values. The ninth entry is left as it is.
void KeyedValues_Init(PTR(KeyedValues) table)
{
    table->entries[0].key = KEY_STAGE_NUMBER_A;
    table->entries[1].key = KEY_STAGE_NUMBER_B;
    table->entries[2].key = KEY_STAGE_NUMBER_C;
    table->entries[3].key = KEY_ITEM_10;
    table->entries[4].key = KEY_ITEM_15;
    table->entries[5].key = KEY_ITEM_16;
    table->entries[6].key = KEY_ITEM_38;
    table->entries[7].key = KEY_CLEARED;
    GC_CALL(KeyedValues_Update)(table);
}

// --- an effect that appears, turns and fades ------------------------------------------------------------------------

// What the strength gains or loses at each frame, to go from 0 to 1 in three tenths of a second. The European version
// computes it from its number of frames in a second.
// version-differs: spin_effect_update (the step is computed from the number of frames in a second in GGTP01)
#if VERSION == 1
#define SPIN_EFFECT_STEP CHR_FDIVS(1.0f, GC_FMULS(0.3f, (f32)frames_per_second))
#else
#define SPIN_EFFECT_STEP (1.0f / 18.0f)
#endif

#if CHR_UPDATES_SPIN_EFFECT
// Moves the effect by `frames` frames: 6 degrees a frame as long as it is seen; the phase goes on when the strength has
// come to 1.
void SpinEffect_Update(PTR(SpinEffect) effect, u32 frames)
{
    f32 value;

    if (GC_FALLS_THROUGH(effect->active != 0)) {
        if (GC_FALLS_THROUGH(effect->strength < 1.0f)) {
            value = CHR_FMADDS(SPIN_EFFECT_STEP, (f32)frames, effect->strength);
            effect->strength = value;
            if (GC_FALLS_THROUGH(value >= 1.0f))
                effect->strength = 1.0f;
            effect->phase = effect->strength;
        }
    } else if (GC_FALLS_THROUGH(effect->strength > 0.0f)) {
        value = CHR_FNMSUBS(SPIN_EFFECT_STEP, (f32)frames, effect->strength);
        effect->strength = value;
        if (GC_FALLS_THROUGH(value <= 0.0f))
            effect->strength = 0.0f;
    }

    if (GC_FALLS_THROUGH(effect->strength > 0.0f)) {
        effect->angle = GC_FRSP(fmod(GC_FADDS(effect->angle, (f32)(frames * 6)), 360.0));
        if (GC_FALLS_THROUGH(effect->strength >= 1.0f)) {
            value = CHR_FMADDS(SPIN_EFFECT_STEP, (f32)frames, effect->phase);
            effect->phase = value;
            if (GC_FALLS_THROUGH(value >= 2.0f))
                effect->phase = GC_FRSP(fmod(effect->phase, 2.0));
        }
    }
}
#endif

// --- what the robot walks on ----------------------------------------------------------------------------------------

#define ACTION_STATE_ON_OBJECT 5 // the robot is on the action's object [hypothesis]
#define FLOOR_KIND_COUNT 13

// The kind of floor under the robot, from 0 to 12. First the one of an object, the object of an action or the one under
// the robot: the kind of its first shape, or of the highest of its shapes that is at most 1 above the robot. Then, when
// there is none, the one of the scene at the two numbers the robot keeps.
s32 XObjChr_GetFloorKind(PTR(XObjChr) robot)
{
    s32 kind = 0;

    if (GC_FALLS_THROUGH(robot->word_ac4 == ACTION_STATE_ON_OBJECT) && GC_FALLS_THROUGH(robot->object_ae0 != NULL)) {
        kind = robot->object_ae0->shapes->second_half;
    } else if (GC_FALLS_THROUGH(robot->action_kind == ACTION_STATE_ON_OBJECT) &&
               GC_FALLS_THROUGH(robot->action_object != NULL)) {
        kind = robot->action_object->shapes->second_half;
    } else if (GC_FALLS_THROUGH(robot->word_b68 == ACTION_STATE_ON_OBJECT) &&
               GC_FALLS_THROUGH(robot->object_b84 != NULL)) {
        kind = robot->object_b84->shapes->second_half;
    } else if (GC_FALLS_THROUGH(robot->floor_object >= 0)) {
        PTR(XObj) object = MainGame.objects[robot->floor_object];
        f32 highest = C_LIBRARY_NAN;
        s32 i;

        for (i = 0; GC_TAKEN(object->shapes[i].type != -1); i++) {
            if (GC_FALLS_THROUGH((object->enabled_shapes & SHIFT_LEFT(1, i)) != 0) &&
                (GC_TAKEN(class_of_float(highest) == FLOAT_IS_NAN) ||
                 GC_FALLS_THROUGH(object->shape_heights[i] > highest)) &&
                GC_FALLS_THROUGH(object->shape_heights[i] <= GC_FADDS(1.0f, robot->group1_object_vec.y))) {
                highest = object->shape_heights[i];
                kind = object->shapes[i].second_half;
            }
        }
    }

    kind = (u8)kind;
    if (GC_FALLS_THROUGH(kind == 0) && GC_FALLS_THROUGH(robot->word_788 >= 0) &&
        GC_FALLS_THROUGH(robot->word_78c >= 0))
        kind = XObj_GetFloorKindAt(MainGame.object_d0, robot->word_78c, robot->word_788);
    if (GC_FALLS_THROUGH(kind >= FLOOR_KIND_COUNT))
        kind = 0;
    return kind;
}

// --- joints found by their path -------------------------------------------------------------------------------------

// Reads the joint's translation, rotation and scale into the object.
inline void CJObj::ReadJoint()
{
    HSD_JObjGetTranslation(jobj, &translate);
    HSD_JObjGetRotation(jobj, (Quaternion*)&rotate);
    HSD_JObjGetScale(jobj, &scale);
}

#if !GC_ORIGINAL_COMPILER
// The stores of CJObj's constructor from a joint (game.h): vtable pointers, the joint, then what is read from it.
inline void CJObj::gc_construct_CJObj_from_joint(PTR(HSD_JObj) joint)
{
    GC_SET_VTABLE(CJObj_vtable);
    GC_CONSTRUCT(CVec, translate);
    GC_CONSTRUCT(CVec, rotate);
    GC_CONSTRUCT(CVec, scale);
    jobj = joint;
    ReadJoint();
}
#endif

// Moves a joint under the object's: through an object made for it, which reads the joint's translation, rotation and
// scale, then sets the translation. The joint's rotation has four numbers: the last one goes over the vtable pointer
// that follows the angles, which the end of the object stores again.
void CJObj_SetChildTranslate(PTR(CJObj) object, s32 depth, PTR(const BE(s32)) path, f32 x, f32 y, f32 z)
{
#if GC_ORIGINAL_COMPILER
    CJObj child(FindJoint(object->jobj, depth, path));
#else
    CJObj child;
    child.gc_construct_CJObj_from_joint(FindJoint(object->jobj, depth, path));
#endif
    child.translate.Set(x, y, z);
    HSD_JObjSetTranslate(child.jobj, &child.translate);
    DESTROY_LOCAL_JOBJ(child);
}

// Where a joint under the object's is, from its parent: the joint at the path 0, 0 (the first child of the first
// child), then the joint at any path.
CVecResult CJObj_GetGrandchildTranslate(RESULT_PARAMETER PTR(CJObj) object)
{
    GRANDCHILD_PATH(path);

    RETURN_CALL(CJObj_GetChildTranslate)(RESULT_ARGUMENT object, 2, GC_ADDRESS_OF(path.steps[0]));
}

CVecResult CJObj_GetChildTranslate(RESULT_PARAMETER PTR(const CJObj) object, s32 depth, PTR(const BE(s32)) path)
{
    PTR(HSD_JObj) jobj = FindJoint(object->jobj, depth, path);

    AssertJObj(jobj, 996);
    RETURN_CVEC(jobj->translate);
}

// --- copies of inline functions -------------------------------------------------------------------------------------

// The class of a float: 1 not a number, 2 infinite, 3 zero, 4 normal, 5 subnormal. The original has no branch between
// the first two.
s32 __fpclassifyf(f32 x)
{
    switch (GC_PATH_SWITCH(FLOAT_WORD(x) & 0x7F800000, exponent_path)) {
    case 0x7F800000:
        if ((FLOAT_WORD(x) & 0x007FFFFF) != 0)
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

GameBool ChrState_IsA(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

// Constructors and assignment of CVec: from a vector, from another CVec (copied by words), from three numbers.
PTR(CVec) __ct__4CVecFRC3Vec(PTR(CVec) self, PTR(const Vec) other)
{
    STORE_CVEC_VTABLE(self);
    self->CopyFrom(*other);
    return self;
}

GameBool ChrState_IsB(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

GameBool ChrState_IsC(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

PTR(CVec) __as__4CVecFRC3Vec(PTR(CVec) self, PTR(const Vec) other)
{
    self->CopyFrom(*other);
    return self;
}

GameBool ChrState_IsD(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

PTR(CVec) __ct__4CVecFRC4CVec(PTR(CVec) self, PTR(const CVec) other)
{
    *GC_PTR_CAST(VecWords, self) = *GC_PTR_CAST(const VecWords, other);
    STORE_CVEC_VTABLE(self);
    return self;
}

// The lowest flag of the object's status.
GameBool XObj_HasStatusBit0(PTR(XObj) object)
{
    return (object->status.flags & 1) != 0;
}

// --- parts of the robot ---------------------------------------------------------------------------------------------

static inline void SetHidden(const CJObj& part, s32 hidden)
{
    if (GC_FALLS_THROUGH(hidden != 0))
        HSD_JObjSetFlagsAll(part.jobj, JOBJ_HIDDEN);
    else
        HSD_JObjClearFlagsAll(part.jobj, JOBJ_HIDDEN);
}

// Hides or shows a part of the robot, if the robot has its joints.
void XObjChr_SetPartHidden(PTR(XObjChr) robot, s32 hidden)
{
    if (GC_FALLS_THROUGH((robot->status.flags & 1) != 0)) {
        JointPath5 path = robot_part_path;
        LOCAL_JOBJ(part, FindPart(path.steps, robot->jobj));

        SetHidden(part, hidden);
        DESTROY_LOCAL_JOBJ_UNTESTED(part);
    }
}

// The same for three other parts together.
void XObjChr_SetThreePartsHidden(PTR(XObjChr) robot, s32 hidden)
{
    PTR(RobotConstants) constants = GC_ADDRESS_OF(robot_constants);

    if (GC_FALLS_THROUGH((robot->status.flags & 1) != 0)) {
        JointPath5 path_a = constants->part_paths[0];
        LOCAL_JOBJ(part_a, FindPart(path_a.steps, robot->jobj));
        JointPath5 path_b = constants->part_paths[1];
        LOCAL_JOBJ(part_b, FindPart(path_b.steps, robot->jobj));
        JointPath5 path_c = constants->part_paths[2];
        LOCAL_JOBJ(part_c, FindPart(path_c.steps, robot->jobj));

        if (GC_FALLS_THROUGH(hidden != 0)) {
            HSD_JObjSetFlagsAll(part_a.jobj, JOBJ_HIDDEN);
            HSD_JObjSetFlagsAll(part_b.jobj, JOBJ_HIDDEN);
            HSD_JObjSetFlagsAll(part_c.jobj, JOBJ_HIDDEN);
        } else {
            HSD_JObjClearFlagsAll(part_a.jobj, JOBJ_HIDDEN);
            HSD_JObjClearFlagsAll(part_b.jobj, JOBJ_HIDDEN);
            HSD_JObjClearFlagsAll(part_c.jobj, JOBJ_HIDDEN);
        }
        DESTROY_LOCAL_JOBJ_UNTESTED(part_c);
        DESTROY_LOCAL_JOBJ_UNTESTED(part_b);
        DESTROY_LOCAL_JOBJ_UNTESTED(part_a);
    }
}

// How fast the robot goes [hypothesis]: a little faster in one state of the action on its target. The European version
// makes up for its longer frames.
f32 XObjChr_GetSpeedFactor(PTR(XObjChr) robot)
{
    f32 factor;

    if (GC_FALLS_THROUGH(robot->target_action_state == 4) &&
        GC_FALLS_THROUGH(ChrTarget_RaisesSpeed(TargetOf(robot)) != 0))
        factor = 1.135f;
    else
        factor = 1.0f;
    // version-differs: x_obj_chr_get_speed_factor (the factor is scaled by 60 / frames in a second in GGTP01)
#if VERSION == 1
    return GC_FMULS(factor, CHR_FDIVS(60.0f, (f32)frames_per_second));
#else
    return factor;
#endif
}

// A command of the event scripts [hypothesis]: is the sound still playing? -1 yes, 0 no.
s32 EvtCommand_IsSfxPlaying(u32 first, u32 second, PTR(const EvtCommandArguments) arguments)
{
    return Sound_IsSfxPlaying(GC_ADDRESS_OF(MainGame.sound), arguments->sound_id) != 0 ? -1 : 0;
}

// The length of a pair of numbers, taken for the stick's position.
f32 ChrInput_GetStickLength(PTR(const ChrInput) input)
{
    f32 x = input->stick_x;
    f32 y = input->stick_y;

    return square_root(CHR_FMADDS(x, x, GC_FMULS(y, y)));
}

// Clears the flags of a CStatus (its first field).
void CStatus_Clear(PTR(BE(u32)) flags)
{
    *flags = 0;
}

GameBool VecGroup_IsVecBRising(PTR(VecGroup) group)
{
    return group->vec_b.y > 0.0f;
}

s32 CGame_GetObjectCount(PTR(CGame) game)
{
    return game->object_count;
}

// The object's selected height (XObj_SelectHighestShape).
f32 XObj_GetSelectedHeight(PTR(XObj) object)
{
    return object->selected_height;
}

void VecGroup_SetVecAY(PTR(VecGroup) group, f32 y)
{
    group->vec_a.y = y;
}

s32 CGame_GetGroupObjectCount(PTR(CGame) game, s32 group)
{
    return game->object_groups[group].count;
}

// The robot's flags of `mask` that are set.
u32 XObjChr_TestFlagsA(PTR(XObjChr) robot, u32 mask)
{
    return robot->chr_flags & mask;
}

s16 CGame_GetGroupShort(PTR(CGame) game, s32 group, s32 index)
{
    return game->object_groups[group].shorts[index];
}

// The height of the shape `touched_shape` designates.
f32 XObj_GetTouchedShapeHeight(PTR(XObj) object)
{
    return object->shape_heights[object->touched_shape];
}

f32 XObj_GetFloat6F8(PTR(XObj) object)
{
    return object->float_6f8;
}

// Distance between two points seen from above.
f32 Vec_DistanceXZ(PTR(const Vec) a, PTR(const Vec) b)
{
    f32 z = GC_FSUBS(a->z, b->z);
    f32 x = GC_FSUBS(a->x, b->x);

    return square_root(CHR_FMADDS(x, x, GC_FMULS(z, z)));
}

u32 CXObj_GetWord38(PTR(CXObj) object)
{
    return object->word_38;
}

PTR(XObj) CGame_GetGroupObject(PTR(CGame) game, s32 group, s32 index)
{
    return game->object_groups[group].objects[index];
}

// The joint at the end of a path under the object's joint, NULL if there is none.
PTR(HSD_JObj) CJObj_FindChild(PTR(CJObj) object, s32 depth, PTR(const BE(s32)) path)
{
    return FindJoint(object->jobj, depth, path);
}

// The offset and the size of the shape `index` of a table, stored as whole hundredths.
Vec ShapeTable_GetOffset(PTR(const ShapeTable) table, s32 index)
{
    Vec result = shape_offset_template;

    result.x = CHR_FDIVS((f32)table->shapes[index].offset_x, 100.0f);
    result.y = CHR_FDIVS((f32)table->shapes[index].offset_y, 100.0f);
    result.z = CHR_FDIVS((f32)table->shapes[index].offset_z, 100.0f);
    return result;
}

Vec ShapeTable_GetSize(PTR(const ShapeTable) table, s32 index)
{
    Vec result = shape_size_template;

    result.x = CHR_FDIVS((f32)table->shapes[index].size_x, 100.0f);
    result.y = CHR_FDIVS((f32)table->shapes[index].size_y, 100.0f);
    result.z = CHR_FDIVS((f32)table->shapes[index].size_z, 100.0f);
    return result;
}

void VecGroup_CopyVecA(PTR(VecGroup) group, PTR(const Vec) vec)
{
    group->vec_a.CopyFrom(*vec);
}

void Vec_Set(PTR(Vec) vec, f32 x, f32 y, f32 z)
{
    vec->Set(x, y, z);
}

// The rules of the robot's actions [hypothesis]: the ones that any state allows, then the ones that a few states allow.
GameBool ChrState_AlwaysA(PTR(ChrState) self)
{
    return 1;
}

GameBool ChrState_AlwaysB(PTR(ChrState) self)
{
    return 1;
}

GameBool ChrState_Is0Or6Or9(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_TAKEN(self->state == 6) || GC_FALLS_THROUGH(self->state == 9);
}

GameBool ChrState_AlwaysC(PTR(ChrState) self)
{
    return 1;
}

GameBool ChrState_AlwaysD(PTR(ChrState) self)
{
    return 1;
}

GameBool ChrState_Is0Or10A(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_FALLS_THROUGH(self->state == 10);
}

GameBool ChrState_Is0Or11(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_FALLS_THROUGH(self->state == 11);
}

GameBool ChrState_Is0Or4(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_FALLS_THROUGH(self->state == 4);
}

GameBool ChrState_Is0(PTR(ChrState) self)
{
    return self->state == 0;
}

GameBool ChrState_AlwaysE(PTR(ChrState) self)
{
    return 1;
}

PTR(Vec) Vec_Normalize(PTR(Vec) vec)
{
    PSVECNormalize(vec, vec);
    return vec;
}

GameBool ChrState_IsE(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

GameBool ChrState_IsF(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

GameBool ChrState_Is0Or9Or10Or11(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_TAKEN(self->state == 9) || GC_TAKEN(self->state == 10) ||
           GC_FALLS_THROUGH(self->state == 11);
}

GameBool ChrState_Is0Or10Or11(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_TAKEN(self->state == 10) || GC_FALLS_THROUGH(self->state == 11);
}

GameBool ChrState_Is0Or10B(PTR(ChrState) self)
{
    return GC_TAKEN(self->state == 0) || GC_FALLS_THROUGH(self->state == 10);
}

u32 CGame_GetWord8580(PTR(CGame) game)
{
    return game->word_8580;
}

u32 XObjChr_GetWordD3C(PTR(XObjChr) robot)
{
    return robot->word_d3c;
}

// The entry `index` of the table that starts with object_d0; the size of an entry is kept with the table.
PTR(XObj) CGame_GetEntryD0(PTR(CGame) game, s32 index)
{
    return GC_PTR_CAST(XObj, GC_PTR_CAST(BE(u8), game->object_d0) + index * game->object_d0_stride);
}

void VecGroup_SetVecBY(PTR(VecGroup) group, f32 y)
{
    group->vec_b.y = y;
}

GameBool ChrState_IsG(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

GameBool CGame_IsBlocked(PTR(CGame) game)
{
    return game->blocking_word != 0;
}

GameBool ChrState_IsH(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

f32 Vec_Distance(PTR(const Vec) a, PTR(const Vec) b)
{
    return PSVECDistance(a, b);
}

// A step with nothing to do.
void ChrState_NoOp(PTR(ChrState) self)
{
}

// The game's flags of `mask` that are set.
u64 CGame_TestFlags(PTR(CGame) game, u64 mask)
{
    return game->flags & mask;
}

void VecGroup_SetYAndVecAY(PTR(VecGroup) group, f32 y)
{
    group->object_vec.y = y;
    group->vec_a.y = y;
}

void VecGroup_SetWithVecA(PTR(VecGroup) group, f32 x, f32 y, f32 z)
{
    group->object_vec.Set(x, y, z);
    group->vec_a.Set(x, y, z);
}

void Vec_SetZ(PTR(Vec) vec, f32 z)
{
    vec->z = z;
}

void Vec_SetX(PTR(Vec) vec, f32 x)
{
    vec->x = x;
}

void VecGroup_SetVecBZ(PTR(VecGroup) group, f32 z)
{
    group->vec_b.z = z;
}

void VecGroup_SetVecBX(PTR(VecGroup) group, f32 x)
{
    group->vec_b.x = x;
}

PTR(CVec) VecGroup_GetVecB(PTR(VecGroup) group)
{
    return GC_ADDRESS_OF(group->vec_b);
}

f32 Vec_Length(PTR(const Vec) vec)
{
    return PSVECMag(vec);
}

PTR(CVec) VecGroup_GetVecA(PTR(VecGroup) group)
{
    return GC_ADDRESS_OF(group->vec_a);
}

void VecGroup_SetVecAZ(PTR(VecGroup) group, f32 z)
{
    group->vec_a.z = z;
}

void VecGroup_SetVecAX(PTR(VecGroup) group, f32 x)
{
    group->vec_a.x = x;
}

// Sine and cosine rounded to single precision, as the C library's header does.
f32 cosf(f32 x)
{
    return GC_FRSP(cos(x));
}

f32 sinf(f32 x)
{
    return GC_FRSP(sin(x));
}

GameBool ChrState_IsI(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

PTR(CVec) XObj_GetVecA(PTR(XObj) object)
{
    return GC_ADDRESS_OF(object->vec_a);
}

PTR(VecGroup) CXObj_GetGroup1(PTR(CXObj) object)
{
    return GC_PTR_CAST(VecGroup, GC_ADDRESS_OF(object->group1_object_vec));
}

PTR(XObj) CGame_GetObject(PTR(CGame) game, s32 index)
{
    return game->objects[index];
}

GameBool ChrState_IsJ(PTR(ChrState) self, s32 state)
{
    return state == self->state;
}

PTR(CVec) __ct__4CVecFfff(PTR(CVec) self, f32 x, f32 y, f32 z)
{
    STORE_CVEC_VTABLE(self);
    self->Set(x, y, z);
    return self;
}

u32 XObjChr_TestFlagsB(PTR(XObjChr) robot, u32 mask)
{
    return robot->chr_flags & mask;
}

// --- state of the game ----------------------------------------------------------------------------------------------

// One of the first two state words is set, and not the third one.
static inline GameBool HasStateOnly(PTR(CGame) game)
{
    return (GC_TAKEN(game->state_word_a != 0) || GC_FALLS_THROUGH(game->state_word_b != 0)) &&
           GC_FALLS_THROUGH(game->state_word_c == 0);
}

// The game's flag 1 is set, without the flags 2 and 0x20 and without the state above.
GameBool CGame_IsFlag1AloneSet(PTR(CGame) game)
{
    return GC_FALLS_THROUGH((game->flags & 1) != 0) && GC_FALLS_THROUGH((game->flags & 0x22) == 0) &&
           GC_FALLS_THROUGH(!HasStateOnly(game));
}

// --- the robot's sliding value --------------------------------------------------------------------------------------

static inline GameBool HasActionKind(PTR(XObjChr) robot, s32 kind)
{
    return robot->action_kind == kind;
}

// Moves the sliding value toward its target for `frames` frames, without going past it. The target: 8, -5 or 0 from the
// slide's direction in a slide, else 0 when the game is blocked (once it has not been) or in the first kinds of
// action, else 5.
void XObjChr_UpdateSlidingValue(PTR(XObjChr) robot, u32 frames)
{
    f32 target;
    f32 step;
    f32 value;

    if (GC_FALLS_THROUGH(robot->was_unblocked == 0) && GC_FALLS_THROUGH(MainGame.blocking_word == 0))
        robot->was_unblocked = 1;

    if (GC_TAKEN(robot->slide_mode == 1) || GC_FALLS_THROUGH(robot->slide_mode == 2)) {
        if (GC_FALLS_THROUGH(robot->slide_direction == 1))
            target = 8.0f;
        else if (GC_FALLS_THROUGH(robot->slide_direction == -1))
            target = -5.0f;
        else
            target = 0.0f;
        step = 0.4f;
    } else if (GC_FALLS_THROUGH(MainGame.blocking_word != 0) && GC_FALLS_THROUGH(robot->was_unblocked != 0)) {
        target = 0.0f;
        step = 0.2f;
    } else if (GC_TAKEN(HasActionKind(robot, 1)) || GC_TAKEN(HasActionKind(robot, 2)) ||
               GC_TAKEN(HasActionKind(robot, 3)) || GC_TAKEN(HasActionKind(robot, 4)) ||
               GC_TAKEN(HasActionKind(robot, 5)) || GC_TAKEN(HasActionKind(robot, 6)) ||
               GC_TAKEN(HasActionKind(robot, 7)) || GC_FALLS_THROUGH(HasActionKind(robot, 8))) {
        target = 0.0f;
        step = 0.2f;
    } else {
        target = 5.0f;
        step = 0.2f;
    }

    if (GC_FALLS_THROUGH(class_of_float(target) != FLOAT_IS_NAN)) {
        if (GC_FALLS_THROUGH(robot->sliding_value > target)) {
            value = CHR_FNMSUBS(step, (f32)frames, robot->sliding_value);
            robot->sliding_value = value;
            if (GC_FALLS_THROUGH(value < target))
                robot->sliding_value = target;
        } else if (GC_FALLS_THROUGH(robot->sliding_value < target)) {
            value = CHR_FMADDS(step, (f32)frames, robot->sliding_value);
            robot->sliding_value = value;
            if (GC_FALLS_THROUGH(value > target))
                robot->sliding_value = target;
        }
    }
}

void XObjChr_ResetSlidingValue(PTR(XObjChr) robot)
{
    robot->sliding_value = 5.0f;
    robot->was_unblocked = 0;
}

// The same as CJObj_GetChildTranslate.
CVecResult CJObj_GetChildTranslateCopy(RESULT_PARAMETER PTR(CJObj) object, s32 depth, PTR(const BE(s32)) path)
{
    RETURN_CALL(CJObj_GetChildTranslate)(RESULT_ARGUMENT object, depth, path);
}

// Slot 81 of the vtable of the robot's attachments: hides one, joints included when it has them.
void XObjAttachment_Hide(PTR(XObjAttachment) attachment)
{
    attachment->shown = 0;
    if (GC_FALLS_THROUGH((attachment->status.flags & 1) != 0))
        HSD_JObjSetFlagsAll(attachment->jobj, JOBJ_HIDDEN);
}

// --- the robot's actions --------------------------------------------------------------------------------------------

// Slot 0 of the vtable of several actions: gives the action its robot, then calls the next slot, which resets it.
void XAction_SetRobot(PTR(ChrActionBase) action, PTR(XObjChr) robot)
{
    action->robot = robot;
    GC_VIRTUAL_CALL(action, EndReset)();
}
