// What the unit game/xobjspiderboss.cpp works with: the class is in xobjs.h.
#ifndef GAME_XOBJSPIDERBOSS_H
#define GAME_XOBJSPIDERBOSS_H

#include "xobjs.h"

// The sounds of the animations, then the methods of the states: the program holds their values in one table and copies
// them to another one when it starts, before anything runs.
#define SPIDER_BOSS_STATE_COUNT 5
struct SpiderBossTable {
    AnimSfxLine sounds[15];
    StateMethod values[SPIDER_BOSS_STATE_COUNT];
    StateMethod methods[SPIDER_BOSS_STATE_COUNT];
};

#endif // GAME_XOBJSPIDERBOSS_H
