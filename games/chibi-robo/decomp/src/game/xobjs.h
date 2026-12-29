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

    GC_CONSTRUCTOR(CStatus)
    {
        GC_SET_VTABLE(CStatus_vtable);
        flags = 0;
    }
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
    BE(u8) fields_not_used_here[0x988 - 0x980];
    XObjHBoxMember member;

    GC_CONSTRUCTOR(XObjHBox);
    GAME_DESTRUCTOR(XObjHBox)
};

// What the objects of one kind (dust, items, coins) share; only its address is used here. The records of the items and
// of the coins are 0xC bytes longer.
struct XObjSharedData {
    BE(u8) fields_not_used_here[0x204];
};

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
    BE(u8) fields_not_used_here_b[0xAA4 - 0x9BC];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpiderBoss);
    GAME_DESTRUCTOR(XObjSpiderBoss)
};

// Two vectors and flags; the small spider holds one such record, the spider two (0x3C bytes; the name is [hypothesis]).
struct SpiderVecs {
    CVec vec_a;
    CVec vec_b;
    BE(u8) fields_not_used_here[0x10];
    CStatus status;
    BE(u32) fields_not_used_here_b;

    GC_CONSTRUCTOR(SpiderVecs)
    {
        GC_CONSTRUCT(CVec, vec_a);
        GC_CONSTRUCT(CVec, vec_b);
        GC_CONSTRUCT(CStatus, status);
    }
};

class XObjSpiderSmall : public XObj {
public:
    BE(u8) fields_not_used_here[0x9B4 - 0x980];
    CStatus status;
    BE(u8) fields_not_used_here_b[0xA4C - 0x9BC];
    SpiderVecs vecs;
    BE(u8) fields_not_used_here_c[0xAD4 - 0xA88];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpiderSmall);
    GAME_DESTRUCTOR(XObjSpiderSmall)
};

// The European version has one more word somewhere between the flags and the vectors (its exact place is
// [hypothesis]).
class XObjSpider : public XObj {
public:
    BE(u8) fields_not_used_here[0x9B0 - 0x980];
    CStatus status;
    BE(u8) fields_not_used_here_b[0x9BC - 0x9B8];
    // version-differs: ct_10_x_obj_spider_fv (the members after this one are 4 bytes further in the European version)
#if VERSION == 1
    // European version only: the animation frame its code compares with the current one, to see which frames were
    // passed [hypothesis on the role]. The members before it are at the same offsets in both versions.
    BE(f32) previous_animation_frame;
#endif
    BE(u8) fields_not_used_here_d[0xA8C - 0x9BC]; // offsets of the US version, here and below
    SpiderVecs vecs_a;
    SpiderVecs vecs_b;
    BE(u8) fields_not_used_here_c[0xBB4 - 0xB04];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjSpider);
    GAME_DESTRUCTOR(XObjSpider)
};

// A character. Its size is [hypothesis]: a multiple of 8, and XObjActorToy has a field at 0xC84.
class XObjActor : public XObj {
public:
    BE(u8) fields_not_used_here[0x998 - 0x980];
    CStatus status;
    BE(u8) fields_not_used_here_b[0xA98 - 0x9A0];
    AnimSfx anim_sfx;
    BE(u8) fields_not_used_here_c[0xC80 - 0xA9C];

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
    BE(u8) fields_not_used_here[0xC90 - 0xC80];
    CStatus status_a;
    CStatus status_b;

    GC_CONSTRUCTOR(XObjActorDeca);
    GAME_DESTRUCTOR(XObjActorDeca)
};

class XObjActorTao : public XObjActor {
public:
    BE(u8) fields_not_used_here[0xC8C - 0xC80];
    CStatus actor_status;

    GC_CONSTRUCTOR(XObjActorTao);
    GAME_DESTRUCTOR(XObjActorTao)
};

class XObjActorPapa : public XObjActor {
public:
    BE(u8) fields_not_used_here[0xC8C - 0xC80];
    CStatus actor_status;

    GC_CONSTRUCTOR(XObjActorPapa);
    GAME_DESTRUCTOR(XObjActorPapa)
};

class XObjActorMama : public XObjActor {
public:
    BE(u8) fields_not_used_here[0xC8C - 0xC80];
    CStatus actor_status;

    GC_CONSTRUCTOR(XObjActorMama);
    GAME_DESTRUCTOR(XObjActorMama)
};

class XObjActorJenny : public XObjActor {
public:
    BE(u8) fields_not_used_here[0xC90 - 0xC80];
    CStatus status_a;
    CStatus status_b;

    GC_CONSTRUCTOR(XObjActorJenny);
    GAME_DESTRUCTOR(XObjActorJenny)
};

// A character that holds two other objects.
class XObjActorToy : public XObjActor {
public:
    BE(u32) fields_not_used_here;
    CStatus status_a;
    BE(u32) padding; // the next object starts on a multiple of 8
    XObj object_a;
    XObj object_b;
    BE(u32) fields_not_used_here_b;
    CVec vec;
    BE(u8) fields_not_used_here_c[0x2098 - 0x1FA4];
    CStatus status_b;

    GC_CONSTRUCTOR(XObjActorToy);
    GAME_DESTRUCTOR(XObjActorToy)
};

class XObjLeticker : public XObj {
public:
    BE(u8) fields_not_used_here[0xA48 - 0x980];
    AnimSfx anim_sfx;

    GC_CONSTRUCTOR(XObjLeticker);
    GAME_DESTRUCTOR(XObjLeticker)
};

class XObjSound : public XObj {
public:
    BE(u8) fields_not_used_here[0x98C - 0x980];
    AnimSfx anim_sfx;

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
    GC_CONSTRUCTOR(XObjAttachment)
    {
        GC_CONSTRUCT(XObj, *this);
        GC_SET_VTABLE(XObjAttachment_vtable);
    }
    GAME_DESTRUCTOR(XObjAttachment)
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
    GC_CONSTRUCTOR(XObjWireEff);
    GAME_DESTRUCTOR(XObjWireEff)
};

class XObjCamera : public XObj {
public:
    CCamera camera;

    GC_CONSTRUCTOR(XObjCamera);
    GAME_DESTRUCTOR(XObjCamera)
};

// --- particles, effects ---------------------------------------------------------------------------------------------

// One particle: three vectors. Its constructor is only seen inside those of the dust particles.
class CPtclOne {
public:
    BE(u32) fields_not_used_here;
    CVec vec_a;
    CVec vec_b;
    CVec vec_c;
    BE(u8) fields_not_used_here_b[0x4C - 0x34];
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
    BE(u8) fields_not_used_here[0x28];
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

#endif
