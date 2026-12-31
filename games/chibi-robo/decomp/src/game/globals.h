// The game's data files (class Globals) and the current stage (class Stage), as game/globals.cpp reads them: two files
// kept in memory, whose tables give places in the file as numbers in the PC's byte order.
//
// One header for two compilers, as game.h, whose rules hold here too. Globals, Stage, EnvInfo, CoordInfo and CModule
// are the names of the game's type descriptors (RTTI); the other type names and every field name are [hypothesis]: they
// say what the code decompiled so far does with them. fields_not_used_here holds the bytes this code does not reach.
// Written from the disassembly of both versions; the layouts are the same in US and PAL, except NamedEntry.
//
// Under clang, the companion declares before this header the vtables game.h asks for and those of the classes below.
#ifndef GAME_GLOBALS_H
#define GAME_GLOBALS_H

#include "main_game.h"
#include "system/loadedmodule.h"

// --- numbers and tables of the files --------------------------------------------------------------------------------

// A number of the files, lowest byte first: most often a place, from the start of a block.
struct LittleWord {
    BE(u8) bytes[4];
};

// The start of the block at 0xEC: only one place of it is read here, the size of the block at 0xF8.
struct BlockSizes {
    BE(u8) fields_not_used_here[0x14];
    LittleWord block_f8_size;
};

// The start of the block at 0xF0: where its sections are, from the start of the block. Roles not known yet.
struct SectionTable {
    LittleWord section_00;
    BE(u8) fields_not_used_here[4];
    LittleWord section_08;
    BE(u8) fields_not_used_here_b[4];
    LittleWord section_10;
    BE(u8) fields_not_used_here_c[4];
    LittleWord section_18;
    BE(u8) fields_not_used_here_d[0x2C - 0x1C];
    LittleWord section_2c;
    BE(u8) fields_not_used_here_e[0x38 - 0x30];
    LittleWord section_38;
    BE(u8) fields_not_used_here_f[0x4C - 0x3C];
    LittleWord section_4c;
};

// An entry of two of these sections.
struct Section38Entry {
    LittleWord offset;
    BE(u8) fields_not_used_here[4];
};
struct Section4CEntry {
    BE(u32) value; // in the console's byte order
    BE(u8) fields_not_used_here[8];
};
struct Section4C {
    BE(u8) fields_not_used_here[8];
    Section4CEntry entries[1]; // as many as the file holds
};

// --- constant tables of the unit ------------------------------------------------------------------------------------

struct GameRecord38 {
    BE(s32) number;
    BE(u8) fields_not_used_here[0x34];
};
struct GameInfo18 {
    BE(u8) fields_not_used_here[0x18];
};
// What Globals_GetInfoOfRecord receives: the address of a record comes first.
struct RecordHolder {
    PTR(GameRecord38) record;
};

// An entry without a name ends the table. The European version has one more word.
struct NamedEntry {
    PTR(const BE(char)) name;
#if VERSION == 1
    BE(u32) words[3];
#else
    BE(u32) words[2];
#endif
};

// A list of numbers, each with the number of an object of the game.
struct ObjectPair {
    BE(s16) number;
    BE(s16) object;
};
struct ObjectPairs {
    BE(s32) count;
    ObjectPair pairs[(0x450 - 4) / 4]; // fewer in fact: other data starts before this end
};

// --- the two objects ------------------------------------------------------------------------------------------------

struct EnvData {
    GXColor background_color;
    BE(u8) fields_not_used_here[0xA - 4];
    BE(s16) slots[1]; // as many as the file holds
};

class EnvInfo {
public:
    PTR(EnvData) data;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(EnvInfo);
    GAME_DESTRUCTOR(EnvInfo)
};

class CModule {
public:
    CFileA file;
    BE(u32) word_ec; // zeros at first; roles not known yet
    BE(u32) word_f0;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CModule);
    GAME_DESTRUCTOR(CModule)
};

class Stage {
public:
    BE(u8) fields_not_used_here[0x80];
    BE(u32) word_80; // zero at first
    CFile file;
    EnvInfo env_info;
    CoordInfo coord_info; // its entries: StageCoord
    PTR(LittleWord) entry_offsets; // places in the file, 0: none
    BE(u32) word_184;
    BE(u32) word_188;
    BE(u8) fields_not_used_here_b[0x19C - 0x18C];
    BE(u32) word_19c;
    BE(u32) word_1a0;
    BE(u32) word_1a4;
    BE(u32) word_1a8;
    BE(u8) loaded_module_start[0x1F8 - 0x1AC]; // a LoadedModule starts here; its last two fields are those of `module`
    CModule module;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(Stage);
    GAME_DESTRUCTOR(Stage)
};

// An entry of the stage's CoordInfo.
struct StageCoord {
    BE(u8) fields_not_used_here[0x38];
};

class Globals {
public:
    CFile file;
    PTR(BlockSizes) block_ec;   // the four blocks of the loaded file
    PTR(SectionTable) block_f0;
    PTR(LittleWord) block_f4;   // both start with a table of places
    PTR(LittleWord) block_f8;
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(Globals);
    GAME_DESTRUCTOR(Globals)
};

// The video state of the HSD library (HSD_VIInfo of sysdolphin/baselib/video.h), up to the field used here.
struct VideoState {
    BE(u8) fields_not_used_here[0x48];
    GXColor clear_color; // what the copy of an image leaves behind it: the background of the next one
};

#endif // GAME_GLOBALS_H
