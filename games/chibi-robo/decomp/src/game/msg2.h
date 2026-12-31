// Types of game/msg2.cpp: the saves on the memory card, and the thread that works on the card.
//
// CThread is a name of the game's type descriptors (RTTI), CARDStat and its fields are the SDK's; every other name is
// [hypothesis], by what the code does with it. Written from the disassembly of both versions; the layouts are the same
// in US and PAL.
#ifndef GAME_MSG2_H
#define GAME_MSG2_H

#include "game.h"
#include "system/cmemcard.h"

// A thread (0x328 bytes, at an address that is a multiple of 8); the first part holds the SDK's thread, with the
// saved floating-point registers that give this alignment [hypothesis].
class CThread {
public:
    BE(f64) fields_not_used_here[0x318 / 8];
    BE(s32) cleared_word; // role not known yet
    BE(u32) fields_not_used_here_b;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CThread)
    {
        GC_SET_VTABLE(CThread_vtable);
        cleared_word = 0;
    }
    GAME_DESTRUCTOR(CThread)
};

// What the memory card says about a file (0x6C bytes).
struct CARDStat {
    BE(u8) fileName[32];
    BE(u32) length;
    BE(u32) time;
    BE(u8) gameName[4];
    BE(u8) company[2];
    BE(u8) bannerFormat;
    BE(u8) padding;
    BE(u32) iconAddr; // this place and the next ones are in the file
    BE(u16) iconFormat;
    BE(u16) iconSpeed;
    BE(u32) commentAddr;
    BE(u32) offsetBanner;
    BE(u32) offsetBannerTlut;
    BE(u32) offsetIcon[8];
    BE(u32) offsetIconTlut;
    BE(u32) offsetData;
};

// The start of a save's data (0x58 bytes), which the menus show. From first_word on, the values are in the order of
// RobotStats (robot_stats.h) [hypothesis].
struct SaveHeader {
    BE(u32) magic;   // SAVE_MAGIC
    BE(u32) version; // of the format
    BE(s32) stage;   // where the save was made
    BE(u8) fields_not_used_here[0x18 - 0xC];
    BE(s32) first_word;  // from 0 to 99999
    BE(s32) second_word; // from 0 to 30
    BE(s32) rank;        // from 0 to 1000000
    BE(f32) energy;      // from 0 to 999.9, like full_energy
    BE(f32) full_energy;
    BE(s32) words[2]; // from 0 to 99999
    BE(u8) fields_not_used_here_b[0x58 - 0x34];
};

// The data of a save, all of it under the checksum.
#define SAVE_DATA_SIZE 0x2CF0
union SaveData {
    SaveHeader header;
    BE(u8) bytes[SAVE_DATA_SIZE];
};

// One of the two copies a save file holds, one after the other.
#define SAVE_COPY_COUNT 2
#define SAVE_COPY_SIZE 0x6000
struct SaveCopy {
    BE(u8) banner_and_icon[0x2040];
    BE(u32) checksum; // the sum of the bytes of data
    BE(u8) fields_not_used_here[0x2200 - 0x2044];
    SaveData data;
    BE(u8) fields_not_used_here_b[SAVE_COPY_SIZE - 0x2200 - SAVE_DATA_SIZE];
};
#define SAVE_FILE_SIZE (SAVE_COPY_COUNT * SAVE_COPY_SIZE)

// What the menus know of the save file of a slot (0xCC bytes).
#define SAVE_SLOT_COUNT 10
struct SaveSlot {
    BE(s32) fields_not_used_here[2];
    CARDStat status;
    SaveHeader header;
};

// The work in progress: SaveManager.step.
enum {
    SAVE_STEP_NONE = 0,
    SAVE_STEP_CREATE = 7,
    SAVE_STEP_OPEN = 8,
    SAVE_STEP_READ_STATUS = 10,
    SAVE_STEP_READ = 12
};

// The memory card and the saves on it.
#define CARD_WORK_AREA_SIZE 0xA000
struct SaveManager {
    BE(s32) step;
    BE(u8) fields_not_used_here[0x20 - 4];
    CMemCard card;
    BE(u8) work_area_rest[CARD_WORK_AREA_SIZE - 4]; // after the first word, which CMemCard holds
    BE(u8) fields_not_used_here_b[0xA068 - 0xA040];
    CARDStat status; // of the open file
    BE(u8) fields_not_used_here_c[0xA200 - 0xA0D4];
    SaveCopy copies[SAVE_COPY_COUNT];
    SaveSlot slots[SAVE_SLOT_COUNT];
    BE(s32) cleared_word; // role not known yet
    BE(u8) fields_not_used_here_d[0x16A08 - 0x169FC];
    BE(s32) thread_is_running;
    BE(s32) cleared_word_b; // role not known yet
    BE(u8) fields_not_used_here_e[0x16A1C - 0x16A10];
    BE(s32) reports_results; // not zero: the name of each result is looked up, for a report this version leaves out
};

#endif
