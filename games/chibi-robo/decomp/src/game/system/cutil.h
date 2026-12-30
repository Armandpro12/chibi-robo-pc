// Types of game/system/cutil.cpp: the records of the HSD library its functions go through.
//
// Names from doldecomp/melee's sysdolphin (names only) and from sysdolphin/baselib's headers here, which describe these
// records whole (the original compiler does not find those headers' own includes from this folder); HSD_JObj, Vec and
// Quaternion are in game.h. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CUTIL_H
#define GAME_SYSTEM_CUTIL_H

#include "cfile.h"
#include "../game.h"

struct HSD_AObj; // an animation, reached only by address

// A joint with the fields this unit reaches beside those of game.h.
struct AnimatedJoint : public HSD_JObj {
    BE(u8) fields_not_used_here_e[0x7C - 0x44];
    PTR(HSD_AObj) aobj;
};

// The description of a joint in the game's files.
struct HSD_Joint {
    BE(u8) fields_not_used_here[8];
    PTR(HSD_Joint) child; // its first child
    PTR(HSD_Joint) next;  // its next sister
    BE(u8) fields_not_used_here_b[4];
    Vec rotation; // angles
    Vec scale;
    Vec position;
};

struct HSD_TObj {
    BE(u8) fields_not_used_here[0x64];
    PTR(HSD_AObj) aobj;
};
struct HSD_MObj {
    BE(u8) fields_not_used_here[0x14];
    PTR(HSD_AObj) aobj;
};
struct HSD_PObj {
    BE(u8) fields_not_used_here[0x18];
    PTR(HSD_AObj) aobj;
};
struct HSD_DObj {
    BE(u8) fields_not_used_here[4];
    PTR(HSD_DObj) next; // the next one of the same joint
    PTR(HSD_MObj) mobj;
    PTR(HSD_PObj) pobj;
};

// Flags of a joint (sysdolphin/baselib/jobj.h), and two whose names come from their effect here [hypothesis].
#define JOBJ_MTX_DIRTY 0x00000040u        // its matrix has to be computed again
#define JOBJ_INSTANCE 0x00001000u         // what is under it belongs to another joint
#define JOBJ_USE_QUATERNION 0x00020000u   // its rotation is a quaternion, otherwise three angles
#define JOBJ_USER_DEF_MTX 0x00800000u     // its matrix is set by the game, never computed
#define JOBJ_MTX_NOT_FROM_SRT 0x02000000u // a new scale, rotation or translation does not change its matrix

#endif
