// What the unit game/xobjleticker.cpp works with: the leticker (its class is in xobjs.h) and what the camera does for
// it.
//
// The class names are the game's (RTTI); how the fields are shared between the three classes is [hypothesis].
#ifndef GAME_XOBJLETICKER_H
#define GAME_XOBJLETICKER_H

#include "xobjs.h"

class CInterfaceCameraAction : public CCameraAction {
public:
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CInterfaceCameraAction)
    {
        GC_SET_VTABLE(CInterfaceCameraAction_vtable);
    }
    GAME_DESTRUCTOR(CInterfaceCameraAction)
};

class CCameraActionLadr : public CInterfaceCameraAction {
public:
    BE(u32) fields_not_used_here;

    GC_CONSTRUCTOR(CCameraActionLadr)
    {
        GC_CONSTRUCT(CInterfaceCameraAction, *this);
        GC_SET_VTABLE(CCameraActionLadr_vtable);
        GC_CONSTRUCT(CVec, vec_a);
        GC_CONSTRUCT(CVec, vec_b);
        GC_CONSTRUCT(CVec, vec_c);
    }
    GAME_DESTRUCTOR(CCameraActionLadr)
};

class CCameraActionLeticker : public CCameraActionLadr {
public:
    BE(s32) word_44; // role not known yet

    GC_CONSTRUCTOR(CCameraActionLeticker)
    {
        GC_CONSTRUCT(CCameraActionLadr, *this);
        GC_SET_VTABLE(CCameraActionLeticker_vtable);
        word_44 = 0;
    }
    GAME_DESTRUCTOR(CCameraActionLeticker)
};

#endif // GAME_XOBJLETICKER_H
