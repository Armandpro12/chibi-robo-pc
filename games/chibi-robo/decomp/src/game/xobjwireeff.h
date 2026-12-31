// What the unit game/xobjwireeff.cpp works with: wires, and the robot's plug.
//
// The class name is the game's (RTTI).
#ifndef GAME_XOBJWIREEFF_H
#define GAME_XOBJWIREEFF_H

#include "wire.h"
#include "xobjs.h"

// The fields' names are [hypothesis]; the class ends here after the last field reached, its full size is not known.
class XObjPlug : public XObj {
public:
    Wire wire;
    Vec wire_start; // what the wire's first end is tied to
    BE(u8) fields_not_used_here[0xD38 - 0xD20];
    BE(s32) word_d38; // reset to 0, 0 and -1; roles not known yet
    BE(s32) word_d3c;
    BE(u8) fields_not_used_here_b[0xD48 - 0xD40];
    XObj second_object; // reset with the plug
    BE(u8) fields_not_used_here_c[0x16D8 - 0x16C8];
    BE(s32) word_16d8;

    GC_CONSTRUCTOR(XObjPlug);
    GAME_DESTRUCTOR(XObjPlug)
};

#endif // GAME_XOBJWIREEFF_H
