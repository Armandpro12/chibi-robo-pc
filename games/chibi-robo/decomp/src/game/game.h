// Classes of the game's main C++ unit (game/game.cpp), shared by the units whose objects are built from them: vectors,
// the wrapper of an HSD joint (CJObj) and the game objects derived from it, camera, light, sprite, interpolations.
//
// One header for two compilers (runtime/core/decomp/gcsrc.h): real C++ classes for the console's original compiler, a
// guest view without `virtual` under clang, where the vtable pointer is an explicit field (GC_VTABLE_POINTER).
//
// Under clang, the companion of a unit that includes this header declares these vtables before it, because inline
// constructors store them: CVec_vtable, CCamera_vtable, CInterfaceInterpolation_vtable, CInterpolationEaseInOut_vtable.
// The other constructors are defined in game.cpp; another unit defines the ones it calls as guest calls.
//
// Class names: the game's type descriptors (RTTI), except the ones marked [hypothesis]. Field names are [hypothesis]:
// they say what the constructors and the few methods decompiled so far do with the field, or give its offset when its
// role is not known (word_54, float_e4). Only the fields this code reaches are named: fields_not_used_here holds the
// bytes between them. Where such bytes separate two objects, which of the two they belong to is [hypothesis]. Every
// vtable starts with the class's destructor (slot 0); the other virtual functions are declared (GC_VIRTUAL) only when
// decompiled code calls them, and none is decompiled as a method yet. Written from the disassembly of both versions;
// the layouts are the same in US and PAL.
#ifndef GAME_GAME_H
#define GAME_GAME_H

#include "decomp/gcsrc.h"
// A unit of game/system/ includes "cfile.h" before this header: the original compiler searches this path from the unit's
// own folder only.
#ifndef GAME_SYSTEM_CFILE_H
#include "system/cfile.h"
#endif

#if GC_ORIGINAL_COMPILER
typedef unsigned long long u64;
#else
using gc::u64;
#endif

// The inline virtual destructor of a class whose vtable the original compiler must not make here. The original has
// these vtables in this unit, but most of the functions they point to are not decompiled yet, so what the compiler
// would make could not be compared with them. It makes a class's vtable where the first virtual function that is not
// inline is defined: VtableMadeElsewhere, which is not the original's and is never defined nor called, keeps it from
// doing so. Scaffolding: to be removed from a class when the functions its vtable points to are decompiled; until then
// the vtables of this unit are not compared with the original's.
#if GC_ORIGINAL_COMPILER
#define GAME_DESTRUCTOR(Class)                                                                                         \
    virtual void VtableMadeElsewhere();                                                                                \
    virtual ~Class() {}
#else
#define GAME_DESTRUCTOR(Class)
#endif

// The places of a vtable between the virtual functions declared here: the original compiler counts the functions to
// find the place of each one. GAME_DESTRUCTOR takes the first two places. Scaffolding again: these functions are never
// defined nor called, and each goes when the function of its place is declared. GAME_SLOTS_OF_TEN(4): 40 to 49.
#if GC_ORIGINAL_COMPILER
#define GAME_SLOT(number) virtual void FunctionNotDeclaredYet##number();
#else
#define GAME_SLOT(number)
#endif
#define GAME_SLOTS_OF_TEN(ten)                                                                                         \
    GAME_SLOT(ten##0) GAME_SLOT(ten##1) GAME_SLOT(ten##2) GAME_SLOT(ten##3) GAME_SLOT(ten##4)                          \
    GAME_SLOT(ten##5) GAME_SLOT(ten##6) GAME_SLOT(ten##7) GAME_SLOT(ten##8) GAME_SLOT(ten##9)

// --- vectors --------------------------------------------------------------------------------------------------------

struct Vec {
    BE(f32) x, y, z;

    void CopyFrom(const Vec& other)
    {
        x = other.x;
        y = other.y;
        z = other.z;
    }

    void Set(f32 new_x, f32 new_y, f32 new_z)
    {
        x = new_x;
        y = new_y;
        z = new_z;
    }
    // The original compares with a copy of the other vector. A component that is not a number always differs.
    bool DiffersFrom(Vec other)
    {
        return GC_TAKEN(x != other.x) || GC_TAKEN(y != other.y) || GC_FALLS_THROUGH(z != other.z);
    }
};

// A 3x4 matrix of the matrix library, row after row (Mtx34 of sysdolphin/baselib/mtx.h).
struct Mtx34 {
    BE(f32) rows[3][4];
};

// A rotation as a quaternion: its vector part, then its scalar part.
struct Quaternion {
    BE(f32) x, y, z, w;
};

// A vector with a destructor (0x10 bytes). Its components are left as they are by the constructor.
class CVec : public Vec {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CVec) { GC_SET_VTABLE(CVec_vtable); }
    GAME_DESTRUCTOR(CVec)
    // Inline constructor from a vector; the original keeps a copy of it (__ct__4CVecFRC3Vec).
#if GC_ORIGINAL_COMPILER
    CVec(const Vec& other) { CopyFrom(other); }
    CVec(f32 new_x, f32 new_y, f32 new_z)
    {
        x = new_x;
        y = new_y;
        z = new_z;
    }
#else
    void gc_construct_CVec_from_vec(const Vec& other)
    {
        GC_SET_VTABLE(CVec_vtable);
        CopyFrom(other);
    }
#endif
};

class CObjVec : public CVec {
public:
    GC_CONSTRUCTOR(CObjVec);
    GAME_DESTRUCTOR(CObjVec)
};

// --- game objects ---------------------------------------------------------------------------------------------------

// The fields of an HSD joint this unit reaches (sysdolphin/baselib/jobj.h describes it whole; the original compiler
// does not find that header's own includes from this folder).
struct HSD_JObj {
    BE(u8) fields_not_used_here[8];
    PTR(HSD_JObj) next; // its next sister
    BE(u8) fields_not_used_here_c[4];
    PTR(HSD_JObj) child; // its first child
    BE(u32) flags; // the JOBJ_* flags of game.cpp
    PTR(struct HSD_DObj) dobj; // its display objects, unless its flags say it holds something else
    Quaternion rotate;
    Vec scale;
    Vec translate;
};
struct HSD_LObj; // a light of sysdolphin/baselib/lobj.h, reached only through its functions
struct HSD_CObj; // a camera of sysdolphin/baselib/cobj.h, the same
// The shadow of a light (sysdolphin/baselib/shadow.h); only the field the code reaches is described.
struct HSD_Shadow {
    BE(u8) fields_not_used_here[4];
    PTR(HSD_CObj) camera;
};

// An HSD joint with its own copy of the joint's translation, rotation (angles) and scale (0x38 bytes).
class CJObj {
public:
    PTR(HSD_JObj) jobj;
    CVec translate;
    CVec rotate;
    CVec scale;
    GC_VTABLE_POINTER

    void ReadJoint(); // inline, in xobjchr.cpp
    GC_CONSTRUCTOR(CJObj);
#if GC_ORIGINAL_COMPILER
    virtual void VtableMadeElsewhere(); // GAME_DESTRUCTOR, but defined in game.cpp
    virtual ~CJObj();
    // Inline constructor seen in CJObj_SetChildTranslate, the original has no copy of its own [hypothesis].
    CJObj(HSD_JObj* joint)
    {
        jobj = joint;
        ReadJoint();
    }
#else
    void gc_construct_CJObj_from_joint(PTR(HSD_JObj) joint); // the same stores (xobjchr.cpp)
#endif
    // The table of a CJObj has 17 places. These three are CJObj_SetTranslate, CJObj_SetScale and CJObj_SetRotation.
    GAME_SLOT(2) GAME_SLOT(3) GAME_SLOT(4) GAME_SLOT(5) GAME_SLOT(6) GAME_SLOT(7) GAME_SLOT(8) GAME_SLOT(9)
    GC_VIRTUAL(SetJointTranslate, 10) void SetJointTranslate(PTR(const Vec) translate, s32 force);
    GAME_SLOT(11)
    GC_VIRTUAL(SetJointScale, 12) void SetJointScale(PTR(const Vec) scale, s32 force);
    GAME_SLOT(13)
    GC_VIRTUAL(SetJointRotation, 14) void SetJointRotation(PTR(const Vec) rotate, s32 force);
    GAME_SLOT(15) GAME_SLOT(16)
};

// An archive and what is taken from one of its scenes (CJArchive_SetScene). Its constructor stores the vtable only.
class CJArchive {
public:
    PTR(struct HSD_Archive) archive;
    BE(u8) fields_not_used_here[0x18 - 4];
    PTR(struct HSD_Joint) joint; // the description of the model's joints
    PTR(PTR(struct HSD_AnimJoint)) joint_animations; // three lists that end with a null pointer
    PTR(PTR(struct HSD_MatAnimJoint)) material_animations;
    PTR(PTR(struct HSD_ShapeAnimJoint)) shape_animations;
    PTR(struct SceneObject) scene_camera;
    PTR(struct SceneObject) scene_lights[8];
    PTR(struct SceneObject) scene_fog;
    BE(s32) animation_count;
    BE(s32) camera_animation_count;
    BE(s32) light_animation_counts[8];
    BE(s32) fog_animation_count;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CJArchive);
#if GC_ORIGINAL_COMPILER
    virtual ~CJArchive() {}
#endif
    GC_VIRTUAL(Reset, 1) void Reset(); // forgets the archive and what was taken from it [hypothesis on the name]
};

class CJAnim : public CJArchive {
public:
    GC_CONSTRUCTOR(CJAnim);
    GAME_DESTRUCTOR(CJAnim)
};

// A joint loaded from an archive, with three groups of three vectors, all zero at first (one group for each of the
// translation, rotation and scale? [hypothesis]).
class CXObj : public CJObj {
public:
    BE(u32) word_38; // roles not known yet
    BE(u32) word_3c; // 0 at first (CXObjIntp_Reset)
    BE(u8) fields_not_used_here[0x48 - 0x40];
    CJArchive archive;
    CObjVec group1_object_vec;
    CVec group1_vec_a;
    CVec group1_vec_b;
    CObjVec group2_object_vec;
    CVec group2_vec_a;
    CVec group2_vec_b;
    CObjVec group3_object_vec;
    CVec group3_vec_a;
    CVec group3_vec_b;

    GC_CONSTRUCTOR(CXObj);
    GAME_DESTRUCTOR(CXObj)
};

// A value to give to one track of a joint (CXObjIntp_AddJointValue).
struct JointValue {
    PTR(HSD_JObj) jobj; // null: a free place
    BE(u32) kind;       // which track: JOINT_TURN_* of system/cobj.h for the rotations
    BE(f32) value;
};

// A CXObj with a second joint wrapper (for an interpolation, from the class's name [hypothesis]).
class CXObjIntp : public CXObj {
public:
    BE(s32) animation; // the number of an animation [hypothesis]
    BE(f32) float_15c;    // 0 at first (CXObjIntp_Reset); roles not known yet
    BE(f32) float_160;
    BE(u32) second_color; // red, green, blue in its three high bytes (XObj_FadeColors), the last one 0
    BE(u32) first_color;
    BE(s32) has_joint_values; // not zero once a value has been added
    JointValue joint_values[10];
    CJObj interpolated;

    GC_CONSTRUCTOR(CXObjIntp);
    GAME_DESTRUCTOR(CXObjIntp)
};

// 64 flags (sister of the flag set of decomp/src/flag_set64.cpp, which reaches the same field of an XObj).
class CStatus64 {
public:
    BE(u64) flags;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CStatus64);
    GAME_DESTRUCTOR(CStatus64)
};

// Records of the game's tables an object designates; only what the code reaches is described [hypothesis on the names].
struct ObjectCoord {
    BE(s32) id;
    BE(s32) position_x, position_y, position_z; // in hundredths
    BE(s32) angle_x, angle_y, angle_z;          // in degrees
};
struct ObjectAttribute {
    BE(u8) fields_not_used_here[0xC];
    BE(u32) shadow_size; // 0: no shadow
    BE(u8) fields_not_used_here_b[0x14 - 0x10];
    BE(s16) type;
    BE(s16) subtype;
};
struct ObjectModel {
    BE(s32) id;
};

class CoordInfo {
public:
    PTR(ObjectCoord) coord; // [hypothesis]
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CoordInfo);
    GAME_DESTRUCTOR(CoordInfo)
};

class AttrInfo {
public:
    PTR(ObjectAttribute) attribute; // [hypothesis]
    PTR(ObjectModel) model;         // [hypothesis]; not set by the constructor
    GC_VTABLE_POINTER

    // The number of the object's model, -1: none.
    s32 GetModelId() const
    {
        if (GC_FALLS_THROUGH(model != NULL))
            return model->id;
        return -1;
    }

    GC_CONSTRUCTOR(AttrInfo);
    GAME_DESTRUCTOR(AttrInfo)
};

class CEvtData {
public:
    BE(s32) first_word; // [hypothesis]
    BE(s32) second_word;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CEvtData);
    GAME_DESTRUCTOR(CEvtData)
};

// A stack of words; which of the two numbers is its top is [hypothesis].
class CStack {
public:
    PTR(void) storage; // `size` words of the file heap, or null (CStack_Allocate)
    BE(s32) top;
    BE(s32) size;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CStack);
    GAME_DESTRUCTOR(CStack)
};

// The event script of an object [hypothesis, from the class's name].
class CEvt {
public:
    CEvtData data;
    BE(u32) word_0c; // these five are cleared when an event starts (Evt_Start); roles not known yet
    BE(u32) word_10;
    BE(u32) word_14;
    BE(u32) word_18;
    BE(u32) word_1c;
    CStack stack_a;
    CStack stack_b;
    CStack stack_c;
    PTR(struct MessageWindow) message_window; // the window of msg.h, or null
    BE(u32) word_54;  // the same as word_0c
    BE(s16) short_58; // two numbers given with the event, -1: none [hypothesis]
    BE(s16) short_5a;
    BE(u8) fields_not_used_here_b[4];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CEvt);
    GAME_DESTRUCTOR(CEvt)
};

// Animations waiting to be played [hypothesis, from the class's name]; where the object starts is [hypothesis].
struct AnimationQueueEntry {
    BE(s32) animation; // -1: none
    BE(u32) second_word; // role not known yet
};
class CAnmQueue {
public:
    BE(s32) first_word; // two words cleared with the object: the places of the first and last entries? [hypothesis]
    BE(s32) second_word;
    AnimationQueueEntry entries[16];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CAnmQueue);
    GAME_DESTRUCTOR(CAnmQueue)
};

// A shape around an object (0x20 bytes), used to know how high the object is and maybe where it is hit [hypothesis]. A
// table of them ends with a type of -1. Positions and sizes are in hundredths, the angle in degrees around y.
struct ObjectShape {
    BE(s16) type;
    BE(s16) second_half; // role not known yet
    BE(s32) offset_x, offset_y, offset_z;
    BE(s32) angle;
    BE(s32) size_x, size_y, size_z;
};

// Three numbers (red, green, blue, from 0 to 255) that go to their targets by a step for each frame.
struct ColorFade {
    BE(f32) value[3];
    BE(f32) target[3];
    BE(f32) step[3];
};

// An object of the game (0x980 bytes, the distance between the two XObj members of XObjActorToy).
class XObj : public CXObjIntp {
public:
    BE(u8) fields_not_used_here_b[0x228 - 0x220];
    CStatus64 status;
    CoordInfo coord_info;
    AttrInfo attr_info;
    PTR(ObjectShape) shapes;
    BE(u32) enabled_shapes; // one bit for each shape
    BE(u32) previous_enabled_shapes;
    BE(s32) rank_in_kind; // 0 for the first object of a kind, which also resets what they share [hypothesis]
    BE(u8) fields_not_used_here_c[0x260 - 0x25C];
    BE(s32) flag_number; // the object's place among the flags of its kind, not positive: none [hypothesis]
    CVec vec_a;
    BE(s32) touched_shape; // the number of a shape whose height is read [hypothesis on the name]
    BE(u8) fields_not_used_here_d[0x6F8 - 0x278];
    BE(f32) float_6f8; // role not known yet
    BE(f32) shape_heights[32]; // the height of the top of each shape
    BE(f32) highest_height;
    BE(f32) selected_height; // the highest one among the enabled shapes, and the number of its shape
    BE(s32) selected_shape;
    BE(s32) word_788; // reset to -1, 0 and 0; roles not known yet
    BE(s32) word_78c;
    BE(f32) float_790;
    CVec vec_b; // the centre of the shapes, from the object's position
    BE(u8) fields_not_used_here_e[0x7A8 - 0x7A4];
    CEvt evt;
    CAnmQueue anm_queue;
    BE(f32) float_898; // reset to "not a number"; roles not known yet
    BE(f32) float_89c;
    BE(u8) fields_not_used_here_f[0x8B0 - 0x8A0];
    BE(u32) color_flags; // [hypothesis on the name]: reset to its highest bit
    ColorFade color_fades[2];
    CJAnim anim;
    BE(u8) fields_not_used_here_g[0x980 - 0x97C];

    GC_CONSTRUCTOR(XObj);
    GAME_DESTRUCTOR(XObj)
    // Virtual functions of the object and of its bases, whose own ones are not told apart here, except the first 17,
    // CJObj's. The table of an XObj has 81 places: the next one, 81, is the first of a class derived from it.
    GAME_SLOT(17) GAME_SLOT(18) GAME_SLOT(19)
    GAME_SLOT(20) GAME_SLOT(21) GAME_SLOT(22)
    GC_VIRTUAL(SetTranslate, 23) void SetTranslate(PTR(const Vec) translate, s32 force); // CXObj_SetTranslate
    GAME_SLOT(24) GAME_SLOT(25) GAME_SLOT(26) GAME_SLOT(27) GAME_SLOT(28) GAME_SLOT(29)
    GAME_SLOT(30) GAME_SLOT(31) GAME_SLOT(32) GAME_SLOT(33) GAME_SLOT(34)
    GC_VIRTUAL(ResetState, 35) void ResetState(); // XObj_NoOp35
    GC_VIRTUAL(Reset, 36) void Reset();           // XObj_Reset
    GAME_SLOT(37) GAME_SLOT(38) GAME_SLOT(39)
    GAME_SLOTS_OF_TEN(4)
    GAME_SLOTS_OF_TEN(5)
    GAME_SLOTS_OF_TEN(6)
    GAME_SLOT(70) GAME_SLOT(71) GAME_SLOT(72)
    // Gives color_fades[fade] its target; at once if `seconds` is 0, else by a step for each frame.
    GC_VIRTUAL(StartColorFade, 73) void StartColorFade(s32 fade, u8 red, u8 green, u8 blue, f32 seconds);
    GAME_SLOT(74) GAME_SLOT(75) GAME_SLOT(76) GAME_SLOT(77) GAME_SLOT(78) GAME_SLOT(79) GAME_SLOT(80)
};

// --- cursors --------------------------------------------------------------------------------------------------------

class Cursor : public XObj {
public:
    GC_CONSTRUCTOR(Cursor);
    GAME_DESTRUCTOR(Cursor)
};

class MenuCursor : public Cursor {
public:
    GC_CONSTRUCTOR(MenuCursor);
    GAME_DESTRUCTOR(MenuCursor)
};

// A record that starts with a cursor and has no vtable of its own [hypothesis on the name].
struct CursorHolder {
    Cursor cursor;

    GC_CONSTRUCTOR(CursorHolder);
};

// A menu and its cursor.
class MenuEx {
public:
    BE(u8) fields_not_used_here[0x28];
    MenuCursor cursor;
    BE(u8) fields_not_used_here_b[8]; // or the end of MenuCursor or Cursor [hypothesis]
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(MenuEx);
    GAME_DESTRUCTOR(MenuEx)
};

// --- camera, light, images ------------------------------------------------------------------------------------------

// A camera (0x194 bytes).
class CCamera {
public:
    BE(u8) fields_not_used_here[0x90]; // its HSD camera object (HSD_CObj, 0x8C bytes), then a word
    PTR(HSD_CObj) source;              // the HSD camera object this one was made from, or null (CCamera_Detach)
    CVec vec_a; // where the camera is [hypothesis]
    CVec vec_b; // the point it looks at [hypothesis]
    CVec vec_c; // CCamera_SetVecB4; roles of this one and of vec_d not known yet
    CVec vec_d;
    BE(u8) fields_not_used_here_b[4];
    BE(f32) fov; // CCamera_SetFov
    BE(u8) fields_not_used_here_d[0xE4 - 0xDC];
    BE(f32) float_e4; // the distance between the two [hypothesis]
    Mtx34 view_matrix; // given to the drawing functions
    CVec scale;         // CCamera_SetScale
    Mtx34 scale_matrix; // the scaling matrix of `scale`
    BE(u8) fields_not_used_here_c[0x190 - 0x158];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CCamera)
    {
        GC_SET_VTABLE(CCamera_vtable);
        GC_CONSTRUCT(CVec, vec_a);
        GC_CONSTRUCT(CVec, vec_b);
        GC_CONSTRUCT(CVec, vec_c);
        GC_CONSTRUCT(CVec, vec_d);
        GC_CONSTRUCT(CVec, scale);
    }
    GAME_DESTRUCTOR(CCamera)
    GAME_SLOT(2) GAME_SLOT(3) GAME_SLOT(4) GAME_SLOT(5) GAME_SLOT(6) GAME_SLOT(7) GAME_SLOT(8) GAME_SLOT(9)
    GAME_SLOTS_OF_TEN(1)
    GC_VIRTUAL(SetVec94, 20) void SetVec94(f32 x, f32 y, f32 z); // CCamera_SetVec94: vec_a
    GC_VIRTUAL(SetVecA4, 21) void SetVecA4(f32 x, f32 y, f32 z); // CCamera_SetVecA4: vec_b
    GAME_SLOT(22)
    GC_VIRTUAL(SetVecC4, 23) void SetVecC4(f32 x, f32 y, f32 z); // CCamera_SetVecC4
};

// Four 8-bit components, red first (GXColor of the graphics library).
struct GXColor {
    BE(u8) r, g, b, a;

    void Set(u8 red, u8 green, u8 blue, u8 alpha)
    {
        r = red;
        g = green;
        b = blue;
        a = alpha;
    }
};

class CColor {
public:
    GXColor color;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CColor);
    GAME_DESTRUCTOR(CColor)
};

// The shadow of a light, drawn from a camera of its own (0x1F8 bytes).
class CShadow {
public:
    PTR(HSD_Shadow) hsd_shadow; // the shadow of the light, or null
    BE(s32) in_use;             // not zero when the shadow is in use [hypothesis]
    BE(u32) viewing_rect[0x54 / 4]; // HSD_ViewingRect of sysdolphin/baselib/shadow.h: what the shadow covers
    CCamera camera;
    BE(u8) byte_1f0; // set to 0x80 by CShadow_Init; role not known yet
    BE(u8) fields_not_used_here[3];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CShadow);
    GAME_DESTRUCTOR(CShadow)
};

// A light (0x358 bytes); it starts with its HSD light object (CLight_SetInterest).
class CLight {
public:
    BE(u8) fields_not_used_here[0xC];
    PTR(CLight) next; // lights are in lists; the field of its HSD light object [hypothesis]
    BE(u8) fields_not_used_here_b[0xD4 - 0x10];
    PTR(HSD_LObj) source; // the HSD light object this one was made from, or null (CLight_Detach)
    CVec vec_a;    // the light's position
    CVec interest; // the point the light aims at
    CVec vec_b;
    CColor color_a;
    CColor color_b;
    BE(u32) position_object[0x20 / 4]; // the light's own HSD_WObj objects (CLight_Init)
    BE(u32) interest_object[0x20 / 4];
    BE(u32) word_158; // cleared by CLight_Init; role not known yet
    CShadow shadow;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CLight);
    GAME_DESTRUCTOR(CLight)
    GAME_SLOT(2) GAME_SLOT(3)
    GC_VIRTUAL(SetPosition, 4) void SetPosition(f32 x, f32 y, f32 z); // CLight_SetPosition
    GAME_SLOT(5)
    GC_VIRTUAL(SetInterest, 6) void SetInterest(f32 x, f32 y, f32 z); // CLight_SetInterest
};

// A texture (0x100 bytes).
class CTexObj {
public:
    BE(u32) gx_texture[8]; // the graphics library's texture object (GXTexObj, 0x20 bytes)
    PTR(struct TextureHeader) image_header;          // both are in the image file (system/ctpl.h)
    PTR(struct ColorTableHeader) color_table_header; // null: the image has no table of colours
    BE(u32) gx_color_table[3]; // the graphics library's object for that table (GXTlutObj)
    BE(u32) color_table_id;    // the place that library loads the table into
    BE(u32) reset_word; // cleared by CTexObj_Init; role not known yet
    Mtx34 matrices[4]; // identity at first (CTexObj_Init)
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CTexObj);
    GAME_DESTRUCTOR(CTexObj)
};

// The part of CPrimitive built before its vtable pointer is stored [hypothesis on the class, which has no name].
struct PrimitiveImage {
    CTexObj texture;
    BE(u8) fields_not_used_here[0x264 - 0x100];

    GC_CONSTRUCTOR(PrimitiveImage);
};

class CPrimitive : public PrimitiveImage {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CPrimitive);
    GAME_DESTRUCTOR(CPrimitive)
};

class CSprite : public CPrimitive {
public:
    GC_CONSTRUCTOR(CSprite);
    GAME_DESTRUCTOR(CSprite)
};

// An effect drawn from the frame buffer copied into a texture; then the mirror, which adds its camera (0x2BC bytes).
class CFbTexEff {
public:
    BE(u8) fields_not_used_here[0x1C];
    CTexObj texture;
    BE(u32) fields_not_used_here_b;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CFbTexEff);
    GAME_DESTRUCTOR(CFbTexEff)
};

// A part of the screen drawn apart; only what the code reaches is described.
class FbSubwin : public CFbTexEff {
public:
    BE(s32) word_124; // role not known yet
    BE(u8) fields_not_used_here_c[0x130 - 0x128];
    BE(f32) float_130; // the same

    GAME_DESTRUCTOR(FbSubwin)
};

class FbMirror : public CFbTexEff {
public:
    BE(u32) fields_not_used_here_c;
    CCamera camera;

    GC_CONSTRUCTOR(FbMirror);
    GAME_DESTRUCTOR(FbMirror)
};

class FbMirrorEx : public FbMirror {
public:
    GC_CONSTRUCTOR(FbMirrorEx);
    GAME_DESTRUCTOR(FbMirrorEx)
};

// Settings of the graphics processor: a colour channel, a texture environment stage.
class CGsChannel {
public:
    BE(u8) fields_not_used_here[0x34];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CGsChannel);
    GAME_DESTRUCTOR(CGsChannel)
};

class CGsTevStage {
public:
    BE(u8) fields_not_used_here[0x94];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CGsTevStage);
    GAME_DESTRUCTOR(CGsTevStage)
};

// --- files, generators, time ----------------------------------------------------------------------------------------

// An archive of joints and the file it is read from (0x138 bytes).
class CObjArchive {
public:
    BE(u8) fields_not_used_here[0x44]; // the size of an HSD_Archive [hypothesis]
    CFile file;
    BE(s32) loaded; // [hypothesis]
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CObjArchive);
    GAME_DESTRUCTOR(CObjArchive)
};

// A particle generator [hypothesis, from the class's name].
class CGenerator {
public:
    BE(s32) id;        // -1: none
    PTR(struct HSD_Generator) generator; // null: none
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CGenerator);
    GAME_DESTRUCTOR(CGenerator)
};

class CStopwatch {
public:
    BE(u8) fields_not_used_here[0x38];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CStopwatch);
    GAME_DESTRUCTOR(CStopwatch)
};

// --- interpolations -------------------------------------------------------------------------------------------------

// What the interpolations have in common: four pure virtual functions in the original (null slots 1 to 4), which are,
// from CInterpolationEaseOutDivide's: start, one step, a role not known yet, the current value. The fields of the
// derived classes other than CInterpolationEaseOutDivide are not described, so their sizes are not known here.
class CInterfaceInterpolation {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CInterfaceInterpolation) { GC_SET_VTABLE(CInterfaceInterpolation_vtable); }
    GC_VIRTUAL_DESTRUCTOR(CInterfaceInterpolation)
    // Starts from a value toward a target, in a time; 0 when the time is not positive.
    GC_VIRTUAL(Start, 1) s32 Start(f32 value, f32 target, f32 duration);
    GC_VIRTUAL(Update, 2) u8 Update(f32 elapsed); // one step; 1 when the target is reached
    GC_VIRTUAL(UpdateSteps, 3) u8 UpdateSteps(u32 steps, f32 elapsed);
    GC_VIRTUAL(GetValue, 4) f32 GetValue();
};

class CInterpolationNone : public CInterfaceInterpolation {
public:
    GC_CONSTRUCTOR(CInterpolationNone);
    GAME_DESTRUCTOR(CInterpolationNone)
};

class CInterpolationLinear : public CInterfaceInterpolation {
public:
    GC_CONSTRUCTOR(CInterpolationLinear);
    GAME_DESTRUCTOR(CInterpolationLinear)
};

class CInterpolationEaseOut : public CInterfaceInterpolation {
public:
    GC_CONSTRUCTOR(CInterpolationEaseOut);
    GAME_DESTRUCTOR(CInterpolationEaseOut)
};

class CInterpolationEaseInOut : public CInterfaceInterpolation {
public:
    GC_CONSTRUCTOR(CInterpolationEaseInOut)
    {
        GC_CONSTRUCT(CInterfaceInterpolation, *this);
        GC_SET_VTABLE(CInterpolationEaseInOut_vtable);
    }
    GAME_DESTRUCTOR(CInterpolationEaseInOut)
};

// At each step, `value` goes 1 / `divisor` of the way that separates it from `target` (0x10 bytes).
class CInterpolationEaseOutDivide : public CInterfaceInterpolation {
public:
    BE(f32) value;
    BE(f32) target;
    BE(f32) divisor;

    GC_CONSTRUCTOR(CInterpolationEaseOutDivide);
    GAME_DESTRUCTOR(CInterpolationEaseOutDivide)
};

// --- camera actions, records of the game ----------------------------------------------------------------------------

// What the camera does (CCameraActionDefault, ...Anim and ...Area derive from it [hypothesis]): three vectors, taken
// for CVec objects because they are 0x10 bytes apart [hypothesis], and three values whose roles are not known yet.
struct CCameraAction {
    CVec vec_a;
    CVec vec_b;
    CVec vec_c;
    BE(f32) float_a;
    BE(f32) float_b;
    BE(s32) result; // what CCameraAction_GetResult returns
};

// The root of the classes of the camera's actions (its name is the game's, RTTI): its vtable pointer comes after the
// fields of CCameraAction, a name the game does not have. Its constructor is in xobjleticker.h. Its table has 23
// places: the next ones, from 23, are those of the classes derived from it.
class CInterfaceCameraAction : public CCameraAction {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CInterfaceCameraAction);
    GAME_DESTRUCTOR(CInterfaceCameraAction)
    GAME_SLOT(2) GAME_SLOT(3) GAME_SLOT(4) GAME_SLOT(5)
    GC_VIRTUAL(NoOp6, 6) void NoOp6(); // CCameraActionAnim_NoOp6; role not known yet
    GAME_SLOT(7) GAME_SLOT(8)
    GC_VIRTUAL(SetVecA, 9) void SetVecA(f32 x, f32 y, f32 z); // CCameraAction_SetVecA
    GC_VIRTUAL(SetVecB, 10) void SetVecB(f32 x, f32 y, f32 z);
    GC_VIRTUAL(SetVecC, 11) void SetVecC(f32 x, f32 y, f32 z);
    // These three give the vector's components to the functions of the places 9, 10 and 11 (CCameraAction_SetVecA...).
    GC_VIRTUAL(SetVecAFrom, 12) void SetVecAFrom(PTR(const Vec) vec);
    GC_VIRTUAL(SetVecBFrom, 13) void SetVecBFrom(PTR(const Vec) vec);
    GC_VIRTUAL(SetVecCFrom, 14) void SetVecCFrom(PTR(const Vec) vec);
    GC_VIRTUAL(SetFloat30, 15) void SetFloat30(f32 value); // CCameraAction_SetFloat30: float_a
    GC_VIRTUAL(SetFloat34, 16) void SetFloat34(f32 value); // CCameraAction_SetFloat34: float_b
    GAME_SLOT(17) GAME_SLOT(18) GAME_SLOT(19) GAME_SLOT(20) GAME_SLOT(21) GAME_SLOT(22)
};

// A box whose sides are walls [hypothesis on the name].
struct WallBox {
    BE(u8) fields_not_used_here[4];
    BE(s32) corners[8]; // x and z of each of its four corners on the ground, in hundredths
    BE(u8) fields_not_used_here_b[0x34 - 0x24];
};

// The game's state (0x3C34 bytes); only what the camera's actions read is described here.
struct GameWork {
    BE(u8) fields_not_used_here[0x10];
    BE(f32) camera_area_distance;
    BE(u8) fields_not_used_here_b[0x1C - 0x14];
    PTR(WallBox) wall_boxes;
    BE(u8) fields_not_used_here_c[0x2034 - 0x20];
    BE(s32) word_2034; // copied into the action of an area when it starts; role not known yet
};

// A record constructed when the program starts (0x18 bytes); roles of the fields not known yet.
struct GameRecord {
    BE(s32) state;
    BE(s32) number; // -1: none [hypothesis]
    BE(f32) value;
    BE(s32) not_set_by_constructor;
    BE(s32) first_count;
    BE(s32) second_count;

    GC_CONSTRUCTOR(GameRecord)
    {
        state = 0;
        number = -1;
        value = 0.0f;
        first_count = 0;
        second_count = 0;
    }
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(ObjectCoord, position_x) == 0x4 && offsetof(ObjectCoord, position_y) == 0x8 &&
                  offsetof(ObjectCoord, position_z) == 0xC && offsetof(ObjectCoord, angle_x) == 0x10 &&
                  offsetof(ObjectCoord, angle_y) == 0x14 && offsetof(ObjectCoord, angle_z) == 0x18,
              "guest layout of ObjectCoord");
static_assert(offsetof(ObjectAttribute, shadow_size) == 0xC && offsetof(ObjectAttribute, type) == 0x14,
              "guest layout of ObjectAttribute");
static_assert(offsetof(CEvt, message_window) == 0x50 && offsetof(CEvt, word_54) == 0x54,
              "guest layout of CEvt");
static_assert(offsetof(CCamera, view_matrix) == 0xE8 && offsetof(CCamera, scale) == 0x118,
              "guest layout of CCamera");
static_assert(offsetof(CTexObj, image_header) == 0x20 && offsetof(CTexObj, color_table_header) == 0x24 &&
                  offsetof(CTexObj, gx_color_table) == 0x28 && offsetof(CTexObj, color_table_id) == 0x34 &&
                  offsetof(CTexObj, reset_word) == 0x38,
              "guest layout of CTexObj");
static_assert(offsetof(CInterfaceCameraAction, gc_vtable) == 0x3C,
              "guest layout of CInterfaceCameraAction");
static_assert(offsetof(GameWork, word_2034) == 0x2034,
              "guest layout of GameWork");
#pragma clang diagnostic pop
#endif

#endif
