// Classes of the game's second C++ unit (game/xobjs.cpp): the game objects derived from XObj (characters, items,
// spiders, tools...), a few particles and effects, and the threads constructed when the program starts.
//
// One header for two compilers, as game.h, whose rules hold here too: names of classes from the game's type descriptors
// (RTTI) except the ones marked [hypothesis]; field names are [hypothesis]; fields_not_used_here holds the bytes this
// unit does not reach, and which of two neighbours they belong to is [hypothesis]. A class ends here after the last
// field this unit reaches: its full size is not known. Under clang, the companion declares the vtables first.
//
// Written from the disassembly of both versions. The layouts are the same in US and PAL, except XObjSpider's.
#ifndef GAME_XOBJS_H
#define GAME_XOBJS_H

#include "game.h"

#ifndef VERSION
#error "VERSION: the game version, 0 GGTE01, 1 GGTP01"
#endif

// --- members --------------------------------------------------------------------------------------------------------

// 32 flags (sister of CStatus64).
class CStatus {
public:
    BE(u32) flags;
    GC_VTABLE_POINTER

#ifdef CSTATUS_CONSTRUCTOR_IN_UNIT
    GC_CONSTRUCTOR(CStatus); // the unit that holds the original's copy of this inline constructor defines it
#else
    GC_CONSTRUCTOR(CStatus)
    {
        GC_SET_VTABLE(CStatus_vtable);
        flags = 0;
    }
#endif
    GAME_DESTRUCTOR(CStatus)
};

// Sounds played with an animation [hypothesis, from the class's name]. Its constructor stores the vtable only;
// where the object starts is [hypothesis].
class AnimSfx {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(AnimSfx) { GC_SET_VTABLE(AnimSfx_vtable); }
    GAME_DESTRUCTOR(AnimSfx)
};

// One line of the tables the AnimSfx objects use: from the first frame to the last one of an animation, a sound
// [hypothesis on every name]. The table's address is 0xC bytes before the vtable pointer of the AnimSfx, so it may be
// the first field of that class; it is described here as a field of the objects that hold one.
struct AnimSfxLine {
    BE(s32) animation; // -1: end of the table
    BE(f32) first_frame;
    BE(f32) last_frame;
    BE(u32) count;
    BE(u32) sound;
    BE(u32) flags;
};

// A pointer to a method, as the original compiler lays it out: what to add to the object's address, the place in the
// vtable of a virtual one (-1: not virtual), then the function, or the place of the vtable pointer.
#if GC_ORIGINAL_COMPILER
class XObj;
typedef void (XObj::*StateMethod)();
#else
struct StateMethod {
    BE(s32) object_offset;
    BE(s32) vtable_offset;
    BE(u32) function;
};
#endif

// Two vectors after two words (no vtable of its own; the name is [hypothesis]).
struct CVecPair {
    BE(u8) fields_not_used_here[8];
    CVec vec_a;
    CVec vec_b;

    GC_CONSTRUCTOR(CVecPair);
};

// --- objects of the game --------------------------------------------------------------------------------------------

class XObjFree : public XObj {
public:
    GC_CONSTRUCTOR(XObjFree);
    GAME_DESTRUCTOR(XObjFree)
};

// The object inside an XObjHBox: an XObj without a vtable of its own, so taken for a record that holds
// one [hypothesis].
struct XObjHBoxMember {
    XObj object;

    GC_CONSTRUCTOR(XObjHBoxMember);
};

class XObjHBox : public XObj {
public:
    BE(s32) word_980; // these four: reset to 0, 0, 0 and 5; roles not known yet
    BE(f32) float_984;
    XObjHBoxMember member;
    BE(f32) float_1308;
    BE(u8) fields_not_used_here[0x1310 - 0x130C];
    BE(f32) float_1310;

    GC_CONSTRUCTOR(XObjHBox);
    GAME_DESTRUCTOR(XObjHBox)
};

// What the objects of one kind (dust, items, coins) share: words XObjFlags_ClearSharedFlags clears. The records of the
// items and of the coins are 0xC bytes longer.
#define EVT_FLAG_WORD_COUNT 128
class CEvtFlags {
public:
    BE(u32) words[EVT_FLAG_WORD_COUNT];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CEvtFlags); // inline, in xobjitem.cpp, which holds the objects
    GAME_DESTRUCTOR(CEvtFlags)
};
typedef CEvtFlags XObjSharedData;

// An object with data shared by all the objects of its kind; none in this class itself.
class XObjFlags : public XObj {
public:
    PTR(XObjSharedData) shared_data;

    GC_CONSTRUCTOR(XObjFlags)
    {
        GC_CONSTRUCT(XObj, *this);
        GC_SET_VTABLE(XObjFlags_vtable);
        shared_data = NULL;
    }
    GAME_DESTRUCTOR(XObjFlags)
};

class XObjDust : public XObjFlags {
public:
    GC_CONSTRUCTOR(XObjDust);
    GAME_DESTRUCTOR(XObjDust)
};

class XObjItem : public XObjFlags {
public:
    GC_CONSTRUCTOR(XObjItem);
    GAME_DESTRUCTOR(XObjItem)
};

class XObjCoin : public XObjFlags {
public:
    GC_CONSTRUCTOR(XObjCoin);
    GAME_DESTRUCTOR(XObjCoin)
};

class XObjSpiderBoss : public XObj {
public:
    BE(u8) fields_not_used_here[0x9B4 - 0x980];
    CStatus status;
    BE(u8) fields_not_used_here_b[0xA98 - 0x9BC];
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here_c[0xAA4 - 0xA9C];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpiderBoss);
    GAME_DESTRUCTOR(XObjSpiderBoss)
};

// Two vectors and flags; the small spider holds one such record, the spider two (0x3C bytes; the name is [hypothesis]).
struct SpiderVecs {
    CVec vec_a;
    CVec vec_b;
    BE(f32) float_20; // these five are reset to 0; roles not known yet
    BE(f32) float_24;
    BE(s32) word_28;
    BE(s32) word_2c;
    CStatus status;
    BE(s32) word_38;

    GC_CONSTRUCTOR(SpiderVecs)
    {
        GC_CONSTRUCT(CVec, vec_a);
        GC_CONSTRUCT(CVec, vec_b);
        GC_CONSTRUCT(CStatus, status);
    }
};

// The numbered fields are those the reset gives a value to (the function of its vtable's place 35, and the one it
// calls); roles not known yet, unless a comment says more.
class XObjSpiderSmall : public XObj {
public:
    BE(f32) float_980;
    BE(f32) float_984;
    BE(f32) float_988;
    BE(f32) float_98c;
    BE(u8) fields_not_used_here[0x994 - 0x990];
    BE(f32) float_994;
    BE(f32) float_998;
    BE(f32) float_99c;
    BE(f32) float_9a0;
    BE(f32) float_9a4;
    BE(s32) word_9a8; // a state [hypothesis]: word_9bc takes its value before it changes
    BE(s32) word_9ac;
    BE(s32) word_9b0;
    CStatus status;
    BE(s32) word_9bc;
    BE(s32) word_9c0;
    BE(f32) float_9c4;
    BE(f32) float_9c8;
    Vec vec_9cc; // this vector and the numbered ones below are reset to constant vectors
    Vec vec_9d8;
    BE(f32) float_9e4;
    union {
        BE(s32) word_9e8; // a count [hypothesis]: starts from word_9ec, goes down by one, never under 0
        // XObjSpider_ClearSharedRecords clears this byte alone, in the objects of the model 0x104, which may be of
        // another class [hypothesis].
        BE(u8) byte_9e8;
    };
    BE(s32) word_9ec;
    Vec vec_9f0;
    Vec vec_9fc;
    Vec vec_a08;
    BE(f32) float_a14;
    BE(f32) float_a18;
    Vec vec_a1c;
    BE(f32) float_a28;
    BE(s32) word_a2c;
    BE(s32) word_a30;
    BE(s32) word_a34;
    BE(u8) fields_not_used_here_b[0xA48 - 0xA38];
    BE(s32) word_a48;
    SpiderVecs vecs;
    BE(u8) byte_a88;
    BE(u8) fields_not_used_here_c[3];
    BE(f32) float_a8c;
    BE(f32) float_a90;
    BE(s32) word_a94;
    BE(f32) float_a98;
    Vec vec_a9c;
    BE(u8) byte_aa8;
    BE(u8) fields_not_used_here_d[3];
    BE(s32) word_aac;
    BE(u8) fields_not_used_here_e[0xAB4 - 0xAB0];
    BE(s32) word_ab4;
    BE(s32) word_ab8; // a copy of word_e5d28 of the game's state (main_game.h)
    BE(s32) word_abc;
    BE(s32) word_ac0;
    BE(s32) word_ac4;
    BE(u8) fields_not_used_here_f[0xAD4 - 0xAC8];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpiderSmall);
    GAME_DESTRUCTOR(XObjSpiderSmall)
};

// The European version has one more word somewhere between the flags and the vectors (its exact place is
// [hypothesis]).
class XObjSpider : public XObj {
public:
    BE(u8) fields_not_used_here[0x9A4 - 0x980];
    BE(s32) word_9a4; // a state [hypothesis]: word_9b8 takes its value before it changes
    BE(s32) word_9a8;
    BE(s32) word_9ac;
    CStatus status;
    BE(s32) word_9b8;
    // version-differs: ct_10_x_obj_spider_fv (the members after this one are 4 bytes further in the European version)
#if VERSION == 1
    // European version only: the animation frame its code compares with the current one, to see which frames were
    // passed [hypothesis on the role]. The members before it are at the same offsets in both versions.
    BE(f32) previous_animation_frame;
#endif
    BE(u8) fields_not_used_here_d[0xA8C - 0x9BC]; // offsets of the US version, here and below
    SpiderVecs vecs_a;
    SpiderVecs vecs_b;
    BE(u8) fields_not_used_here_c[0xBA8 - 0xB04];
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here_e[0xBB4 - 0xBAC];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpider);
    GAME_DESTRUCTOR(XObjSpider)
};

// A sequence of a character: eight of them, only cleared here (0x38 bytes; the name is [hypothesis]).
struct ActorSequence {
    BE(u32) fields_not_used_here;
    BE(s32) first_word;
    BE(s32) second_word;
    BE(u8) fields_not_used_here_b[0x38 - 0xC];
};

// A character. XObjActor_ResetState resets almost every field and tells the numbers, the vectors and the words apart;
// their roles are not known yet, except the motion's (XObjActor_ClearMotion) [hypothesis]. Its size is [hypothesis]: a
// multiple of 8, and the characters of the family have a pointer to one of their own methods at 0xC78.
class XObjActor : public XObj {
public:
    BE(f32) number_a;
    BE(f32) motion_speed;
    BE(f32) number_b;
    BE(f32) half_turn; // reset to 180 degrees
    BE(s32) motion_word_a;
    BE(s32) motion_word_b;
    CStatus status;
    BE(s32) words_a[2];
    BE(f32) factor_a; // two factors reset to 1
    BE(f32) factor_b;
    Vec vec_c; // reset to constant vectors
    Vec vec_d;
    Vec vec_e;
    Vec vec_f;
    BE(s32) words_b[2];
    BE(s32) words_c[16];
    BE(s32) word_after_c;
    BE(s32) word_a2c;
    BE(u8) fields_not_used_here[0xA38 - 0xA30];
    BE(f32) number_c;
    BE(f32) number_d;
    Vec vec_g;
    BE(s16) short_a4c; // -1: none
    BE(s16) fields_not_used_here_b;
    BE(s32) word_a50;
    BE(u8) fields_not_used_here_c[0xA84 - 0xA54];
    BE(s32) words_d[2];
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here_d[0xA98 - 0xA90];
    AnimSfx anim_sfx;
    BE(s32) request; // set to 1 by XObjActor_RequestValue, with the last two fields of the four after it
    BE(f32) request_number_a;
    BE(f32) request_number_b;
    BE(f32) requested_value;
    BE(s32) request_argument;
    ActorSequence sequences[8];
    BE(u8) fields_not_used_here_e[0xC78 - 0xC70];

    GC_CONSTRUCTOR(XObjActor)
    {
        GC_CONSTRUCT(XObj, *this);
        GC_SET_VTABLE(XObjActor_vtable);
        GC_CONSTRUCT(CStatus, status);
        GC_CONSTRUCT(AnimSfx, anim_sfx);
    }
    GAME_DESTRUCTOR(XObjActor)
};

class XObjActorDeca : public XObjActor {
public:
    BE(u8) fields_not_used_here[0xC90 - 0xC78];
    CStatus status_a;
    CStatus status_b;

    GC_CONSTRUCTOR(XObjActorDeca);
    GAME_DESTRUCTOR(XObjActorDeca)
};

// The characters of the family: the method of their present state, then the same reset fields (roles not known yet).
class XObjActorTao : public XObjActor {
public:
    StateMethod state_method;
    BE(f32) copied_number; // number_b, as it is after a reset
    BE(s32) word_c88;
    CStatus actor_status;
    BE(u8) fields_not_used_here[0xCF4 - 0xC94];
    BE(s16) voice; // [hypothesis on the three names]: a number, -1 for none, and its state
    BE(s16) fields_not_used_here_b;
    BE(s32) voice_state;
    BE(s32) voice_word;

    GC_CONSTRUCTOR(XObjActorTao);
    GAME_DESTRUCTOR(XObjActorTao)
};

class XObjActorPapa : public XObjActor {
public:
    StateMethod state_method;
    BE(f32) copied_number;
    BE(s32) word_c88;
    CStatus actor_status;
    BE(u8) byte_c94;

    GC_CONSTRUCTOR(XObjActorPapa);
    GAME_DESTRUCTOR(XObjActorPapa)
};

class XObjActorMama : public XObjActor {
public:
    StateMethod state_method;
    BE(f32) copied_number;
    BE(s32) word_c88;
    CStatus actor_status;

    GC_CONSTRUCTOR(XObjActorMama);
    GAME_DESTRUCTOR(XObjActorMama)
};

class XObjActorJenny : public XObjActor {
public:
    StateMethod state_method;
    BE(f32) copied_number;
    BE(f32) number_c88;
    BE(s32) word_c8c;
    CStatus status_a;
    CStatus status_b;
    BE(u8) byte_ca0;

    GC_CONSTRUCTOR(XObjActorJenny);
    GAME_DESTRUCTOR(XObjActorJenny)
};

// One of the four records of a toy, only reset by the code read so far (every name is [hypothesis]).
#define TOY_RECORD_COUNT 4
struct ToyRecord {
    BE(s16) number; // -1: none
    BE(u8) fields_not_used_here[2];
    BE(s32) first_word;
    BE(s32) second_word;
    BE(u8) fields_not_used_here_b[0x3C - 0xC];
};

// A character that holds two other objects. The numbered words are reset to 0; roles not known yet.
class XObjActorToy : public XObjActor {
public:
    StateMethod state_method;
    CStatus status_a;
    BE(s32) word_c8c;
    XObj object_a;
    XObj object_b;
    BE(s32) word_1f90;
    CVec vec;
    BE(s32) word_1fa4;
    ToyRecord records[TOY_RECORD_COUNT];
    CStatus status_b;

    GC_CONSTRUCTOR(XObjActorToy);
    GAME_DESTRUCTOR(XObjActorToy)
};

// Its fields are only reset by the code decompiled so far; roles not known yet.
class XObjLeticker : public XObj {
public:
    StateMethod state_method;
    BE(u8) fields_not_used_here[0x998 - 0x98C];
    BE(s32) word_998;
    BE(s32) word_99c;
    BE(u8) fields_not_used_here_b[0x9B4 - 0x9A0];
    BE(s32) word_9b4;
    BE(s16) short_9b8; // -1: none
    BE(u8) fields_not_used_here_c[0x9D8 - 0x9BA];
    BE(s16) short_9d8; // -1: none
    BE(u8) fields_not_used_here_d[0x9F8 - 0x9DA];
    BE(f32) number_9f8;
    BE(u32) fields_not_used_here_e;
    BE(f32) number_a00;
    BE(u8) fields_not_used_here_f[0xA28 - 0xA04];
    BE(f32) number_a28;
    BE(u8) byte_a2c;
    BE(u8) byte_a2d;
    BE(u8) fields_not_used_here_g[2];
    BE(s32) word_a30;
    BE(u32) fields_not_used_here_h;
    BE(s32) word_a38;
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here_i[0xA48 - 0xA40];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjLeticker);
    GAME_DESTRUCTOR(XObjLeticker)
};

class XObjSound : public XObj {
public:
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here[0x98C - 0x984];
    AnimSfx anim_sfx;
    BE(s32) word_990; // reset to zero; roles not known yet
    BE(s32) word_994;

    GC_CONSTRUCTOR(XObjSound);
    GAME_DESTRUCTOR(XObjSound)
};

// A record that holds an object after four words (no vtable of its own; the name is [hypothesis]).
struct XObjHolder {
    BE(u8) fields_not_used_here[0x10];
    XObj object;

    GC_CONSTRUCTOR(XObjHolder);
};

// What Chibi-Robo can be equipped with [hypothesis, from the class's name].
class XObjAttachment : public XObj {
public:
    BE(s32) value; // role not known yet
    BE(s32) shown; // cleared when the attachment is hidden

    GC_CONSTRUCTOR(XObjAttachment)
    {
        GC_CONSTRUCT(XObj, *this);
        GC_SET_VTABLE(XObjAttachment_vtable);
    }
    GAME_DESTRUCTOR(XObjAttachment)
    // Called when the state is reset; what this class does there is to hide the attachment.
    GC_VIRTUAL(OnReset, 81) void OnReset();
};

class XObjOX : public XObjAttachment {
public:
    GC_CONSTRUCTOR(XObjOX);
    GAME_DESTRUCTOR(XObjOX)
};

class XObjRadar : public XObjAttachment {
public:
    GC_CONSTRUCTOR(XObjRadar);
    GAME_DESTRUCTOR(XObjRadar)
};

class XObjPopper : public XObjAttachment {
public:
    GC_CONSTRUCTOR(XObjPopper);
    GAME_DESTRUCTOR(XObjPopper)
};

class XObjCopter : public XObjAttachment {
public:
    GC_CONSTRUCTOR(XObjCopter);
    GAME_DESTRUCTOR(XObjCopter)
};

class XObjWireEff : public XObj {
public:
    BE(s32) word_980; // reset to -1, -1 and 0; roles not known yet
    BE(u32) fields_not_used_here;
    BE(s32) word_988;
    BE(s32) word_98c;

    GC_CONSTRUCTOR(XObjWireEff);
    GAME_DESTRUCTOR(XObjWireEff)
};

class XObjCamera : public XObj {
public:
    CCamera camera;
    BE(s32) number; // reset to -1: none [hypothesis]

    GC_CONSTRUCTOR(XObjCamera);
    GAME_DESTRUCTOR(XObjCamera)
};

// --- particles, effects ---------------------------------------------------------------------------------------------

// One particle: three vectors. Its constructor is only seen inside those of the dust particles.
class CPtclOne {
public:
    BE(s32) in_use; // 0: the particle is free [hypothesis]
    CVec vec_a;
    CVec vec_b;
    CVec vec_c;
    BE(u8) fields_not_used_here_b[0x48 - 0x34];
    BE(s32) word_48; // cleared with `in_use`, role not known yet
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CPtclOne)
    {
        GC_SET_VTABLE(CPtclOne_vtable);
        GC_CONSTRUCT(CVec, vec_a);
        GC_CONSTRUCT(CVec, vec_b);
        GC_CONSTRUCT(CVec, vec_c);
    }
    GAME_DESTRUCTOR(CPtclOne)
};

class CPtclDust3 : public CPtclOne {
public:
    GC_CONSTRUCTOR(CPtclDust3);
    GAME_DESTRUCTOR(CPtclDust3)
};

class CPtclDust2 : public CPtclOne {
public:
    GC_CONSTRUCTOR(CPtclDust2);
    GAME_DESTRUCTOR(CPtclDust2)
};

// An interpolation and the two vectors around it, taken for its ends [hypothesis]; no vtable of its own, the name is
// [hypothesis].
struct CInterpolationEaseInOutHolder {
    BE(u32) fields_not_used_here;
    CVec vec_a;
    CInterpolationEaseInOut interpolation;
    BE(u8) fields_not_used_here_b[0x34 - 0x18]; // the rest of the interpolation first, not described in game.h
    CVec vec_b;

    GC_CONSTRUCTOR(CInterpolationEaseInOutHolder);
};

// Four numbers, taken for a colour [hypothesis].
struct ScreenColorValue {
    BE(f32) red, green, blue, alpha;

    void Set(f32 new_red, f32 new_green, f32 new_blue, f32 new_alpha)
    {
        red = new_red;
        green = new_green;
        blue = new_blue;
        alpha = new_alpha;
    }

    void Clear()
    {
        red = 0.0f;
        green = 0.0f;
        blue = 0.0f;
        alpha = 0.0f;
    }
};

// A colour over the whole screen [hypothesis, from the class's name]; roles of the three values not known yet.
class CScrnColor {
public:
    ScreenColorValue value_a;
    ScreenColorValue value_b;
    ScreenColorValue value_c;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CScrnColor);
    GAME_DESTRUCTOR(CScrnColor)
};

class CTrigon {
public:
    BE(s32) first_word; // role not known yet
    BE(u8) fields_not_used_here[0x18 - 4];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CTrigon);
    GAME_DESTRUCTOR(CTrigon)
};

// --- threads --------------------------------------------------------------------------------------------------------

// A queue of messages between threads; where the object starts is [hypothesis].
class CMsgQueue {
public:
    BE(u8) fields_not_used_here[0x20]; // the SDK's queue
    PTR(void) messages;                // the memory of its messages (CMsgQueue_Create)
    BE(u32) fields_not_used_here_b;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CMsgQueue) { GC_SET_VTABLE(CMsgQueue_vtable); }
    GAME_DESTRUCTOR(CMsgQueue)
};

// A thread; the first part holds the SDK's thread [hypothesis].
class CThread {
public:
    BE(u8) fields_not_used_here[0x318];
    BE(s32) cleared_word; // role not known yet
    BE(u32) fields_not_used_here_b;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CThread) { GC_SET_VTABLE(CThread_vtable); }
    GAME_DESTRUCTOR(CThread)
};

// A thread that reads the files of objects [hypothesis, from the class's name], with its queue of messages (0x390
// bytes); then the three threads of the unit. Which class clears the word is [hypothesis].
class XObjRead : public CThread {
public:
    CMsgQueue queue;
    BE(u8) fields_not_used_here_c[0x390 - 0x350];

    GC_CONSTRUCTOR(XObjRead)
    {
        GC_CONSTRUCT(CThread, *this);
        GC_SET_VTABLE(XObjRead_vtable);
        GC_CONSTRUCT(CMsgQueue, queue);
        cleared_word = 0;
    }
    GAME_DESTRUCTOR(XObjRead)
};

class XObjReadAll : public XObjRead {
public:
    GC_CONSTRUCTOR(XObjReadAll)
    {
        GC_CONSTRUCT(XObjRead, *this);
        GC_SET_VTABLE(XObjReadAll_vtable);
    }
    GAME_DESTRUCTOR(XObjReadAll)
};

class XObjReadOne : public XObjRead {
public:
    GC_CONSTRUCTOR(XObjReadOne)
    {
        GC_CONSTRUCT(XObjRead, *this);
        GC_SET_VTABLE(XObjReadOne_vtable);
    }
    GAME_DESTRUCTOR(XObjReadOne)
};

class XObjReadAnm : public XObjRead {
public:
    GC_CONSTRUCTOR(XObjReadAnm)
    {
        GC_CONSTRUCT(XObjRead, *this);
        GC_SET_VTABLE(XObjReadAnm_vtable);
    }
    GAME_DESTRUCTOR(XObjReadAnm)
};

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(SpiderVecs, float_20) == 0x20 && offsetof(SpiderVecs, float_24) == 0x24 &&
                  offsetof(SpiderVecs, word_28) == 0x28 && offsetof(SpiderVecs, word_2c) == 0x2C &&
                  offsetof(SpiderVecs, status) == 0x30 && offsetof(SpiderVecs, word_38) == 0x38,
              "guest layout of SpiderVecs");
static_assert(offsetof(XObjSpiderSmall, float_980) == 0x980 && offsetof(XObjSpiderSmall, float_984) == 0x984 &&
                  offsetof(XObjSpiderSmall, float_988) == 0x988 && offsetof(XObjSpiderSmall, float_98c) == 0x98C &&
                  offsetof(XObjSpiderSmall, float_994) == 0x994 && offsetof(XObjSpiderSmall, float_998) == 0x998 &&
                  offsetof(XObjSpiderSmall, float_99c) == 0x99C && offsetof(XObjSpiderSmall, float_9a0) == 0x9A0 &&
                  offsetof(XObjSpiderSmall, float_9a4) == 0x9A4 && offsetof(XObjSpiderSmall, word_9a8) == 0x9A8 &&
                  offsetof(XObjSpiderSmall, word_9ac) == 0x9AC && offsetof(XObjSpiderSmall, word_9b0) == 0x9B0 &&
                  offsetof(XObjSpiderSmall, status) == 0x9B4 && offsetof(XObjSpiderSmall, word_9bc) == 0x9BC &&
                  offsetof(XObjSpiderSmall, word_9c0) == 0x9C0 && offsetof(XObjSpiderSmall, float_9c4) == 0x9C4 &&
                  offsetof(XObjSpiderSmall, float_9c8) == 0x9C8 && offsetof(XObjSpiderSmall, vec_9cc) == 0x9CC &&
                  offsetof(XObjSpiderSmall, vec_9d8) == 0x9D8 && offsetof(XObjSpiderSmall, float_9e4) == 0x9E4 &&
                  offsetof(XObjSpiderSmall, word_9e8) == 0x9E8 && offsetof(XObjSpiderSmall, byte_9e8) == 0x9E8 &&
                  offsetof(XObjSpiderSmall, word_9ec) == 0x9EC && offsetof(XObjSpiderSmall, vec_9f0) == 0x9F0 &&
                  offsetof(XObjSpiderSmall, vec_9fc) == 0x9FC && offsetof(XObjSpiderSmall, vec_a08) == 0xA08 &&
                  offsetof(XObjSpiderSmall, float_a14) == 0xA14 && offsetof(XObjSpiderSmall, float_a18) == 0xA18 &&
                  offsetof(XObjSpiderSmall, vec_a1c) == 0xA1C && offsetof(XObjSpiderSmall, float_a28) == 0xA28 &&
                  offsetof(XObjSpiderSmall, word_a2c) == 0xA2C && offsetof(XObjSpiderSmall, word_a30) == 0xA30 &&
                  offsetof(XObjSpiderSmall, word_a34) == 0xA34 && offsetof(XObjSpiderSmall, word_a48) == 0xA48 &&
                  offsetof(XObjSpiderSmall, vecs) == 0xA4C && offsetof(XObjSpiderSmall, byte_a88) == 0xA88 &&
                  offsetof(XObjSpiderSmall, float_a8c) == 0xA8C && offsetof(XObjSpiderSmall, float_a90) == 0xA90 &&
                  offsetof(XObjSpiderSmall, word_a94) == 0xA94 && offsetof(XObjSpiderSmall, float_a98) == 0xA98 &&
                  offsetof(XObjSpiderSmall, vec_a9c) == 0xA9C && offsetof(XObjSpiderSmall, byte_aa8) == 0xAA8 &&
                  offsetof(XObjSpiderSmall, word_aac) == 0xAAC && offsetof(XObjSpiderSmall, word_ab4) == 0xAB4 &&
                  offsetof(XObjSpiderSmall, word_ab8) == 0xAB8 && offsetof(XObjSpiderSmall, word_abc) == 0xABC &&
                  offsetof(XObjSpiderSmall, word_ac0) == 0xAC0 && offsetof(XObjSpiderSmall, word_ac4) == 0xAC4 &&
                  offsetof(XObjSpiderSmall, anim_sfx) == 0xAD4,
              "guest layout of XObjSpiderSmall");
static_assert(offsetof(XObjSpider, word_9a4) == 0x9A4 && offsetof(XObjSpider, word_9a8) == 0x9A8 &&
                  offsetof(XObjSpider, word_9ac) == 0x9AC && offsetof(XObjSpider, status) == 0x9B0 &&
                  offsetof(XObjSpider, word_9b8) == 0x9B8,
              "guest layout of XObjSpider");
static_assert(offsetof(XObjActorToy, word_c8c) == 0xC8C && offsetof(XObjActorToy, object_a) == 0xC90 &&
                  offsetof(XObjActorToy, word_1f90) == 0x1F90 && offsetof(XObjActorToy, vec) == 0x1F94 &&
                  offsetof(XObjActorToy, word_1fa4) == 0x1FA4 && offsetof(XObjActorToy, records) == 0x1FA8 &&
                  offsetof(XObjActorToy, status_b) == 0x2098,
              "guest layout of XObjActorToy");
static_assert(offsetof(XObjAttachment, value) == 0x980 && offsetof(XObjAttachment, shown) == 0x984,
              "guest layout of XObjAttachment");
static_assert(offsetof(XObjHBox, word_980) == 0x980 && offsetof(XObjHBox, float_984) == 0x984 &&
                  offsetof(XObjHBox, member) == 0x988 && offsetof(XObjHBox, float_1308) == 0x1308 &&
                  offsetof(XObjHBox, float_1310) == 0x1310,
              "guest layout of XObjHBox");
#pragma clang diagnostic pop
#endif

#endif
