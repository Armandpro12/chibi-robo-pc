// What the unit game/xobjwireeff.cpp works with: wires, and the robot's plug.
//
// The class name is the game's (RTTI).
#ifndef GAME_XOBJWIREEFF_H
#define GAME_XOBJWIREEFF_H

#include "wire.h"
#include "xobjs.h"

class XObjPlug : public XObj {
public:
    GC_CONSTRUCTOR(XObjPlug);
    GAME_DESTRUCTOR(XObjPlug)
};

#endif // GAME_XOBJWIREEFF_H
