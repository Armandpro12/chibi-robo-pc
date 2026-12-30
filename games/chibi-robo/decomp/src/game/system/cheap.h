// The game's memory heap (game/system/cheap.cpp): the table of its blocks.
//
// Field names are [hypothesis]: what the unit does with the field. Written from the disassembly of both versions; the
// layout is the same in US and PAL.
#ifndef GAME_SYSTEM_CHEAP_H
#define GAME_SYSTEM_CHEAP_H

#include "decomp/gcsrc.h"

enum { HEAP_BLOCK_COUNT = 1024 };

// A block of the heap (0x90 bytes). An entry whose `start` is null is not in use; one whose `address` only is null is a
// free block.
struct HeapBlock {
    PTR(char) address; // given to the block's owner; null: nobody has the block
    PTR(char) start;
    BE(u32) size;
    BE(char) name[0x80]; // who allocated it
    BE(s32) kept_whole;  // not zero: given again without being divided; the unit only clears it
};

#endif
