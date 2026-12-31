// The joint of a game object (game/cxobj.cpp): the methods of CXObj that move, turn and scale it, the ones a cursor
// replaces, and three small methods of XObj; a picture shown over the screen.
//
// One source for two compilers: the console's original compiler checks it gives the original code (tools/mwcc_match.py,
// local only), and clang compiles it into the mixed executable through cxobj_exports.cpp, which binds the unit's data
// and the functions it calls to guest memory and guest code.
//
// Function order: the original's; the unit holds other functions between these, not decompiled yet. Names: classes from
// the game's type descriptors (RTTI), except VecHistory [hypothesis]; Class_Method names say what the function was seen
// to do [hypothesis], a number at their end is the place in the vtable. HSD names are the library's. Written from the
// disassembly of both versions (identical code in US and PAL).
#include "decomp/gcsrc.h"
#include "cxobj.h"

#if GC_ORIGINAL_COMPILER
extern "C" {
void Cursor_SetScaleXYZ(Cursor* cursor, f32 x, f32 y, f32 z, s32 force);
void Cursor_SetScale(Cursor* cursor, const Vec* scale, s32 force);
void XObj_NoOp35(XObj* object);
s32 XObj_ReturnSecondArgument62(XObj* object, s32 first, s32 second);
s32 XObj_GetAnmQueueWord(XObj* object);
void CXObj_SetRotationY(CXObj* object, f32 angle, s32 force);
void CXObj_SetRotationZ(CXObj* object, f32 angle, s32 force);
void CXObj_SetTranslateXYZ(CXObj* object, f32 x, f32 y, f32 z, s32 force);
void CXObj_SetTranslate(CXObj* object, const Vec* translate, s32 force);
void CXObj_SetRotation(CXObj* object, const Vec* rotate, s32 force);
void NoticeScreen_Draw(NoticeScreen* screen);
void VecHistory_Clear(VecHistory* history);
void CXObj_SetScaleXYZ(CXObj* object, f32 x, f32 y, f32 z, s32 force);
void CXObj_SetScale(CXObj* object, const Vec* scale, s32 force);

// Functions of the HSD and C libraries this unit calls.
void HSD_JObjSetMtxDirtySub(HSD_JObj* jobj);
s32 EulerToQuat(Vec* angles, Quaternion* result);
void __assert(const char* file, s32 line, const char* expression);

// What NoticeScreen_Draw calls: functions of other units, of the C library and of the SDK.
void DrawContext_Prepare(CGame* game, s32 first_choice, s32 second_choice);
void DrawContext_DrawTexture(CGame* game, CTexObj* texture, u32 top_left_color, u32 top_right_color,
                             u32 bottom_right_color, u32 bottom_left_color, f32 x, f32 y, f32 z, f32 width, f32 height,
                             f32 angle_x, f32 angle_y, f32 angle_z);
CTexObj* CTexObj_InitFromEntry(CTexObj* self, TextureEntry* entry, u32 color_table_id);
void CGXTev_SetPreset(CGXTev* self, s32 preset);
void CGXPixel_SetZMode(CGXPixel* self, u8 compare, u8 comparison, u8 update);
void CGXPixel_SetAlphaCompare(CGXPixel* self, u8 comparison0, u8 reference0, u8 operation, u8 comparison1,
                              u8 reference1);
void CGXPixel_SetBlendMode(CGXPixel* self, u8 type, u8 source_factor, u8 destination_factor, u8 logic_operation);
void CGXPixel_SetAlphaUpdate(CGXPixel* self, u8 enable);
void CGXPixel_SetColorUpdate(CGXPixel* self, u8 enable);
u16 GXGetTexObjWidth(const CTexObj* texture);
u16 GXGetTexObjHeight(const CTexObj* texture);
f64 sin(f64 x);
}

extern CGame MainGame;

// NoticeScreen_Draw is compiled (see cxobj_exports.cpp).
#define CXOBJ_DRAWS_NOTICE 1
// A float to an unsigned word: the original compiler calls its library's __cvt_fp2unsigned.
#define FLOAT_TO_U32(x) ((u32)(x))
// The copy of a texture, which the original compiler makes on its own: every field but the vtable pointer.
#define COPY_TEXTURE(destination, source) ((destination) = *(source))

// Zero-initialised data of the unit.
extern Vec vec_zero_translate;
extern Vec vec_zero_cursor_scale;
extern Vec vec_zero_scale;
#endif

// Flags of an HSD joint: the first two are jobj.h's; the names of the others come from their effect here [hypothesis],
// except the third one's, which an assertion of jobj.h gives.
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_USE_QUATERNION 0x00020000u   // its rotation is a quaternion, otherwise three angles
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

// --- jobj.h's inline functions, as this unit's functions use them (texts and line numbers of the assertions: jobj.h's)

static inline void AssertJObj(PTR(HSD_JObj) jobj, s32 line)
{
    if (GC_FALLS_THROUGH(jobj == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), line, GC_TEXT(cxobj_jobj, "jobj"));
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
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 938, GC_TEXT(cxobj_translate, "translate"));
    jobj->translate.x = translate->x;
    jobj->translate.y = translate->y;
    jobj->translate.z = translate->z;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetScale(PTR(HSD_JObj) jobj, PTR(Vec) scale)
{
    AssertJObj(jobj, 790);
    if (GC_FALLS_THROUGH(scale == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 791, GC_TEXT(cxobj_scale, "scale"));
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

static inline void HSD_JObjSetRotation(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    if (GC_FALLS_THROUGH(rotate == NULL))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), 657, GC_TEXT(cxobj_rotate, "rotate"));
    StoreRotation(jobj, rotate);
}

// The same with a local, whose address the original compiler does not test.
static inline void HSD_JObjSetRotationFromLocal(PTR(HSD_JObj) jobj, PTR(Quaternion) rotate)
{
    AssertJObj(jobj, 656);
    StoreRotation(jobj, rotate);
}

static inline void AssertHoldsAngles(PTR(HSD_JObj) jobj, s32 line)
{
    AssertJObj(jobj, line);
    if (GC_FALLS_THROUGH(jobj->flags & JOBJ_USE_QUATERNION))
        __assert(GC_TEXT(cxobj_file_jobj_h, "jobj.h"), line + 1,
                 GC_TEXT(cxobj_jobj_flags_jobj_use_quaternion, "!(jobj->flags & JOBJ_USE_QUATERNION)"));
}

static inline void HSD_JObjSetRotationY(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 696);
    jobj->rotate.y = angle;
    SRTChanged(jobj);
}

static inline void HSD_JObjSetRotationZ(PTR(HSD_JObj) jobj, f32 angle)
{
    AssertHoldsAngles(jobj, 716);
    jobj->rotate.z = angle;
    SRTChanged(jobj);
}

// The joint's rotation from the object's angles, for a joint that holds a quaternion.
static inline void SetJointQuaternion(PTR(CXObj) object)
{
    GC_GUEST_LOCAL(Quaternion, quaternion);
    EulerToQuat(GC_ADDRESS_OF(object->rotate), GC_ADDRESS_OF(quaternion));
    HSD_JObjSetRotationFromLocal(object->jobj, GC_ADDRESS_OF(quaternion));
}

// --- cursors --------------------------------------------------------------------------------------------------------

// The setters of this unit keep the value in two vectors of the object, whether it has a joint or not. Then they change
// the object's own copy and its joint; that is not done when both hold the value already, unless `force`. A cursor's
// images point down the screen: its scale is turned over [hypothesis on why].
void Cursor_SetScaleXYZ(PTR(Cursor) cursor, f32 x, f32 y, f32 z, s32 force)
{
    y = -y;
    cursor->group3_object_vec.Set(x, y, z);
    cursor->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(cursor->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec scale = vec_zero_cursor_scale;
            scale.Set(x, y, z);
            if (GC_TAKEN(!cursor->scale.DiffersFrom(scale)))
                return;
        }
        cursor->scale.Set(x, y, z);
        HSD_JObjSetScale(cursor->jobj, GC_ADDRESS_OF(cursor->scale));
    }
}

void Cursor_SetScale(PTR(Cursor) cursor, PTR(const Vec) scale, s32 force)
{
    f32 x = scale->x;
    f32 y = -scale->y;
    f32 z = scale->z;
    cursor->group3_object_vec.Set(x, y, z);
    cursor->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(cursor->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec wanted = vec_zero_cursor_scale;
            wanted.Set(x, y, z);
            if (GC_TAKEN(!cursor->scale.DiffersFrom(wanted)))
                return;
        }
        cursor->scale.Set(x, y, z);
        HSD_JObjSetScale(cursor->jobj, GC_ADDRESS_OF(cursor->scale));
    }
}

// --- small methods of the objects -----------------------------------------------------------------------------------

void XObj_NoOp35(PTR(XObj) object)
{
}

s32 XObj_ReturnSecondArgument62(PTR(XObj) object, s32 first, s32 second)
{
    return second;
}

s32 XObj_GetAnmQueueWord(PTR(XObj) object)
{
    return object->anm_queue.first_word;
}

// --- rotation, translation ------------------------------------------------------------------------------------------

// Turn the object around one axis.
void CXObj_SetRotationY(PTR(CXObj) object, f32 angle, s32 force)
{
    object->group2_object_vec.y = angle;
    object->group2_vec_a.y = angle;
    if (GC_FALLS_THROUGH(object->jobj != NULL) &&
        (GC_TAKEN(force) || GC_FALLS_THROUGH(angle != object->rotate.y))) {
        object->rotate.y = angle;
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationY(object->jobj, angle);
    }
}

void CXObj_SetRotationZ(PTR(CXObj) object, f32 angle, s32 force)
{
    object->group2_object_vec.z = angle;
    object->group2_vec_a.z = angle;
    if (GC_FALLS_THROUGH(object->jobj != NULL) &&
        (GC_TAKEN(force) || GC_FALLS_THROUGH(angle != object->rotate.z))) {
        object->rotate.z = angle;
        if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
            SetJointQuaternion(object);
        else
            HSD_JObjSetRotationZ(object->jobj, angle);
    }
}

// Move the object.
void CXObj_SetTranslateXYZ(PTR(CXObj) object, f32 x, f32 y, f32 z, s32 force)
{
    object->group1_object_vec.Set(x, y, z);
    object->group1_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec translate = vec_zero_translate;
            translate.Set(x, y, z);
            if (GC_TAKEN(!object->translate.DiffersFrom(translate)))
                return;
        }
        object->translate.Set(x, y, z);
        HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
    }
}

void CXObj_SetTranslate(PTR(CXObj) object, PTR(const Vec) translate, s32 force)
{
    f32 x = translate->x;
    f32 y = translate->y;
    f32 z = translate->z;
    object->group1_object_vec.Set(x, y, z);
    object->group1_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->translate.DiffersFrom(*translate))) {
            object->translate.CopyFrom(*translate);
            HSD_JObjSetTranslate(object->jobj, GC_ADDRESS_OF(object->translate));
        }
    }
}

// Turns the object; the angles are converted for a joint that holds a quaternion. For a joint that holds angles, the
// original copies four words: the joint's fourth one, unused, receives the vtable pointer that follows the angles.
void CXObj_SetRotation(PTR(CXObj) object, PTR(const Vec) rotate, s32 force)
{
    f32 x = rotate->x;
    f32 y = rotate->y;
    f32 z = rotate->z;
    object->group2_object_vec.Set(x, y, z);
    object->group2_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->rotate.DiffersFrom(*rotate))) {
            object->rotate.CopyFrom(*rotate);
            if (GC_FALLS_THROUGH(object->jobj->flags & JOBJ_USE_QUATERNION))
                SetJointQuaternion(object);
            else
                HSD_JObjSetRotation(object->jobj, GC_PTR_CAST(Quaternion, GC_ADDRESS_OF(object->rotate)));
        }
    }
}

// --- a picture over the screen --------------------------------------------------------------------------------------

#if CXOBJ_DRAWS_NOTICE
// a / 2 + b, which gcsrc.h has no name for: the original computes it with 0.5 and one rounding (fmadds).
#if GC_ORIGINAL_COMPILER
#define CXOBJ_HALF_PLUS(a, b) ((a) / 2.0f + (b))
#else
#define CXOBJ_HALF_PLUS(a, b) ::gc::fp::fmadds(GC_FP_MODE, (a), 0.5f, (b))
#endif

// Values of the graphics library.
enum {
    GX_BM_BLEND = 1,
    GX_BL_SRCALPHA = 4,
    GX_BL_INVSRCALPHA = 5,
    GX_LO_SET = 15,
    GX_LEQUAL = 3,
    GX_GREATER = 4,
    GX_ALWAYS = 7,
    GX_AOP_AND = 0
};
// The presets of a combiner stage: the texture times the colour, the colour alone.
enum { GX_MODULATE = 0, GX_PASSCLR = 4 };

#define SCREEN_CENTRE_X 320.0f
#define SCREEN_CENTRE_Y 224.0f
#define WHITE_CLEAR 0xFFFFFF00u // white, whose opacity is added
#define RED_CLEAR 0xDC000000u

// The constructor of the local texture.
inline GC_CONSTRUCTOR_OF(CTexObj)
{
    GC_SET_VTABLE(CTexObj_vtable);
}

static inline bool IsNoticeShown(s32 state)
{
    bool shown = false;
    if (GC_FALLS_THROUGH(state >= 1) && GC_FALLS_THROUGH(state < 15))
        shown = true;
    return shown;
}

// Is `state` one of the three states that start at `first`?
#define IS_NOTICE_STATE(state, first)                                                                                  \
    (GC_TAKEN((state) == (first)) || GC_TAKEN((state) == (first) + 1) || GC_FALLS_THROUGH((state) == (first) + 2))

// Makes the texture `number` of the screen's file; the next call uses the same object.
static inline PTR(CTexObj) NoticeTexture(PTR(NoticeScreen) screen, s32 number)
{
    return CTexObj_InitFromEntry(GC_ADDRESS_OF(screen->texture), screen->textures->entries + number, 0);
}

static inline void DrawNotice(CTexObj& texture, u32 color, f32 y, f32 width, f32 height)
{
    DrawContext_DrawTexture(GC_ADDRESS_OF(MainGame), GC_ADDRESS_OF(texture), color, color, color, color,
                            SCREEN_CENTRE_X, y, 0.0f, width, height, 0.0f, 0.0f, 0.0f);
}

// Draws the picture of the screen's state, more or less clear; the first three states have a second one under it, whose
// strength follows a sine.
void NoticeScreen_Draw(PTR(NoticeScreen) screen)
{
    if (GC_FALLS_THROUGH(IsNoticeShown(screen->state)) && GC_FALLS_THROUGH(screen->opacity > 0.0f)) {
        DrawContext_Prepare(GC_ADDRESS_OF(MainGame), 0, 0);
        CGXPixel_SetColorUpdate(MainGame.pixel_settings, 1);
        CGXPixel_SetAlphaUpdate(MainGame.pixel_settings, 0);
        CGXPixel_SetAlphaCompare(MainGame.pixel_settings, GX_GREATER, 0, GX_AOP_AND, GX_LEQUAL, 0xFF);
        CGXPixel_SetBlendMode(MainGame.pixel_settings, GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
        CGXPixel_SetZMode(MainGame.pixel_settings, 0, GX_ALWAYS, 0);
        CGXTev_SetPreset(MainGame.tev_settings, GX_MODULATE);

        GC_GUEST_LOCAL(CTexObj, texture);
        GC_CONSTRUCT(CTexObj, texture);
        f32 height;
        f32 second_y;
        f32 second_width;
        f32 first_height;
        if (IS_NOTICE_STATE(screen->state, 3)) {
            COPY_TEXTURE(texture, NoticeTexture(screen, 3));
            u16 width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            first_height = (f32)GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            DrawNotice(texture, FLOAT_TO_U32(GC_FMULS(255.0f, screen->opacity)) | WHITE_CLEAR, SCREEN_CENTRE_Y,
                       (f32)width, first_height);

            COPY_TEXTURE(texture, NoticeTexture(screen, 4));
            second_width = (f32)GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            height = (f32)GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            second_y = CXOBJ_HALF_PLUS(height, 359.0f);
            f32 wave = GC_FRSP(sin(screen->angle));
            f32 strength = wave;
            if (GC_FALLS_THROUGH(wave < 0.0f))
                strength = 0.0f;
            DrawNotice(texture, FLOAT_TO_U32(GC_FMULS(GC_FMULS(255.0f, screen->opacity), strength)) | WHITE_CLEAR,
                       second_y, second_width, height);
        }
        if (IS_NOTICE_STATE(screen->state, 6)) {
            COPY_TEXTURE(texture, NoticeTexture(screen, 0));
            u16 width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            height = (f32)GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            DrawNotice(texture, FLOAT_TO_U32(GC_FMULS(255.0f, screen->opacity)) | RED_CLEAR,
                       CXOBJ_HALF_PLUS(height, 154.0f), (f32)width, height);
        }
        if (IS_NOTICE_STATE(screen->state, 9)) {
            COPY_TEXTURE(texture, NoticeTexture(screen, 1));
            u16 width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            u16 whole_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            DrawNotice(texture, FLOAT_TO_U32(GC_FMULS(255.0f, screen->opacity)) | WHITE_CLEAR, SCREEN_CENTRE_Y,
                       (f32)width, (f32)whole_height);
        }
        if (IS_NOTICE_STATE(screen->state, 12)) {
            COPY_TEXTURE(texture, NoticeTexture(screen, 2));
            u16 width = GXGetTexObjWidth(GC_ADDRESS_OF(texture));
            u16 whole_height = GXGetTexObjHeight(GC_ADDRESS_OF(texture));
            DrawNotice(texture, FLOAT_TO_U32(GC_FMULS(255.0f, screen->opacity)) | WHITE_CLEAR, SCREEN_CENTRE_Y,
                       (f32)width, (f32)whole_height);
        }
        CGXTev_SetPreset(MainGame.tev_settings, GX_PASSCLR);
    }
}
#endif // CXOBJ_DRAWS_NOTICE

// --- vectors, scale -------------------------------------------------------------------------------------------------

void VecHistory_Clear(PTR(VecHistory) history)
{
    history->count = 0;
    history->last.Set(0.0f, 0.0f, 0.0f);
}

// Scale the object.
void CXObj_SetScaleXYZ(PTR(CXObj) object, f32 x, f32 y, f32 z, s32 force)
{
    object->group3_object_vec.Set(x, y, z);
    object->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_FALLS_THROUGH(!force)) {
            // The original builds the vector to compare from a zero one, then sets its three components.
            Vec scale = vec_zero_scale;
            scale.Set(x, y, z);
            if (GC_TAKEN(!object->scale.DiffersFrom(scale)))
                return;
        }
        object->scale.Set(x, y, z);
        HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
    }
}

void CXObj_SetScale(PTR(CXObj) object, PTR(const Vec) scale, s32 force)
{
    f32 x = scale->x;
    f32 y = scale->y;
    f32 z = scale->z;
    object->group3_object_vec.Set(x, y, z);
    object->group3_vec_a.Set(x, y, z);
    if (GC_FALLS_THROUGH(object->jobj != NULL)) {
        if (GC_TAKEN(force) || GC_FALLS_THROUGH(object->scale.DiffersFrom(*scale))) {
            object->scale.CopyFrom(*scale);
            HSD_JObjSetScale(object->jobj, GC_ADDRESS_OF(object->scale));
        }
    }
}
