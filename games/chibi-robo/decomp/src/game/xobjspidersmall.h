// What the unit game/xobjspidersmall.cpp works with: the small spiders and the class CStatus (both in xobjs.h), whose
// constructor the unit defines.
#ifndef GAME_XOBJSPIDERSMALL_H
#define GAME_XOBJSPIDERSMALL_H

#define CSTATUS_CONSTRUCTOR_IN_UNIT
#include "main_game.h"
#include "xobjs.h"

// The constants of the unit; only the first values of seven vectors are used here.
struct SpiderSmallConstants {
    BE(u8) fields_not_used_here[0x48];
    Vec vec_9cc;
    Vec vec_9d8;
    Vec vec_9f0;
    Vec vec_9fc;
    Vec vec_a9c;
    Vec vec_a08;
    Vec vec_a1c;
};

// Entries the small spiders share, in groups [hypothesis]; only their first word is reached here.
#define SPIDER_SMALL_GROUP_COUNT 39
#define SPIDER_SMALL_GROUP_SIZE 16
struct SpiderSmallEntry {
    BE(s32) word_0;
    BE(u32) fields_not_used_here;
};

#endif // GAME_XOBJSPIDERSMALL_H
