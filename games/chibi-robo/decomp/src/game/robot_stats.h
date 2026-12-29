// The robot's numbers and the list of its items, reached by several units (game/xobjsound.cpp, game/xobjeffect.cpp).
//
// The type names and the field names are [hypothesis]: they say what the code decompiled so far does with them. Written
// from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_ROBOT_STATS_H
#define GAME_ROBOT_STATS_H

#include "decomp/gcsrc.h"

// Items and how many there are of each one, without holes: an entry whose count falls to zero is removed.
#define ITEM_LIST_COUNT 256
struct ItemEntry {
    BE(s16) id; // -1: none
    BE(s16) count;
};
struct ItemList {
    ItemEntry entries[ITEM_LIST_COUNT];
    BE(s32) removes_empty; // not zero: ItemList_RemoveEmpty does its work
};

#define ROBOT_STATS_WORD_COUNT 10
struct RobotStats {
    BE(s32) first_word; // reset to zero; roles not known yet
    BE(s32) second_word;
    BE(s32) rank; // from 1, the best one, to 1000000
    BE(f32) energy;
    BE(f32) full_energy;
    BE(s32) words[ROBOT_STATS_WORD_COUNT]; // reset to zero; roles not known yet
    ItemList items;
};

#endif // GAME_ROBOT_STATS_H
