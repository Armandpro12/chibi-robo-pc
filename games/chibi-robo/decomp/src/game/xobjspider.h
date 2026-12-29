// What the unit game/xobjspider.cpp works with: the spiders (their classes are in xobjs.h). The field names are
// [hypothesis].
#ifndef GAME_XOBJSPIDER_H
#define GAME_XOBJSPIDER_H

#include "main_game.h"
#include "xobjs.h"

// The sounds of the animations, then the methods of the states: the program holds their values in one table and copies
// them to another one when it starts, before anything runs.
#define SPIDER_STATE_COUNT 10
struct SpiderTable {
    AnimSfxLine sounds[3];
    StateMethod values[SPIDER_STATE_COUNT];
    StateMethod methods[SPIDER_STATE_COUNT];
};

// Records shared by the spiders; only the words reset here are described.
#define SPIDER_RECORD_COUNT 11
struct SpiderRecord {
    BE(s32) word_0;
    BE(u8) fields_not_used_here[0x10 - 4];
    BE(s32) word_10;
    BE(s32) word_14;
    BE(u8) fields_not_used_here_b[0x24 - 0x18];
};

#endif // GAME_XOBJSPIDER_H
