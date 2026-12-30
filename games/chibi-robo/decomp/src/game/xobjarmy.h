// The toys' army. The class name is the game's (RTTI), the field names are [hypothesis].
#ifndef GAME_XOBJARMY_H
#define GAME_XOBJARMY_H

#include "main_game.h"
#include "xobjs.h"

// Five records of which only one word is reached here.
#define ARMY_RECORD_COUNT 5
struct ArmyRecord {
    BE(u8) fields_not_used_here[0x2C];
    BE(s32) word_2c;
};

class XObjArmy : public XObj {
public:
    StateMethod state_method;
    BE(u8) fields_not_used_here[0x990 - 0x98C];
    ArmyRecord records[ARMY_RECORD_COUNT];
    BE(u8) fields_not_used_here_b[0xAAC - 0xA80];
    PTR(AnimSfxLine) anim_sfx_lines;

    GC_CONSTRUCTOR(XObjArmy);
    GAME_DESTRUCTOR(XObjArmy)
};

#endif // GAME_XOBJARMY_H
