// Types of game/system/cmemcard.cpp: the memory card, and a record whose unit is not known yet.
//
// CMemCard and StartRecord are [hypothesis]: no type descriptor of the game names them. The memory card's names are the
// SDK's. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_CMEMCARD_H
#define GAME_SYSTEM_CMEMCARD_H

#include "decomp/gcsrc.h"

// Results of the SDK's memory card functions.
enum {
    CARD_RESULT_UNLOCKED = 1,
    CARD_RESULT_READY = 0,
    CARD_RESULT_BUSY = -1,
    CARD_RESULT_WRONGDEVICE = -2,
    CARD_RESULT_NOCARD = -3,
    CARD_RESULT_NOFILE = -4,
    CARD_RESULT_IOERROR = -5,
    CARD_RESULT_BROKEN = -6,
    CARD_RESULT_EXIST = -7,
    CARD_RESULT_NOENT = -8,
    CARD_RESULT_INSSPACE = -9,
    CARD_RESULT_NOPERM = -10,
    CARD_RESULT_LIMIT = -11,
    CARD_RESULT_NAMETOOLONG = -12,
    CARD_RESULT_ENCODING = -13,
    CARD_RESULT_CANCELED = -14,
    CARD_RESULT_FATAL_ERROR = -128
};

// An open file of a memory card, for the SDK (0x14 bytes).
struct CARDFileInfo {
    BE(s32) chan;
    BE(s32) fileNo;
    BE(u8) fields_not_used_here[0x14 - 8];
};

// A memory card: the slot it is in, its open file, and the result of the last request. The size of the work area is not
// known from this unit.
struct CMemCard {
    BE(s32) channel;
    CARDFileInfo file;
    BE(s32) result;               // a CARD_RESULT_* value
    BE(u8) fields_not_used_here[4];
    BE(u32) work_area[1];         // start of the area CARDMount works in
};

// An object whose role is not known yet: only the words StartRecord_Init sets.
struct StartRecord {
    BE(s32) word_0;
    BE(u8) fields_not_used_here[0x84 - 4];
    BE(s32) word_84;
    BE(u8) fields_not_used_here_b[0xA8 - 0x88];
    BE(s32) word_a8;
    BE(s32) word_ac;
};

#endif
