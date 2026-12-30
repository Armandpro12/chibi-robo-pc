// Types of game/system/loadedmodule.cpp: a loaded module and its header.
//
// LoadedModule is [hypothesis]: no type descriptor of the game names it. The fields of the header are named by the texts
// the program prints. Written from the disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SYSTEM_LOADEDMODULE_H
#define GAME_SYSTEM_LOADEDMODULE_H

#include "decomp/gcsrc.h"

// The header of a relocatable module.
struct ModuleHeader {
    BE(u32) id;
    BE(u8) fields_not_used_here[0xC - 4];
    BE(u32) numSections;
    BE(u32) sectionInfoOffset;
    BE(u32) nameOffset;
    BE(u32) nameSize;
    BE(u32) version;
    BE(u32) bssSize;
    BE(u32) relOffset;
    BE(u32) impOffset;
    BE(u32) impSize;
    BE(u8) fields_not_used_here_b[4];
    BE(u32) prolog;
    BE(u32) epilog;
    BE(u32) unresolved;
    BE(u32) align;    // from version 2 on
    BE(u32) bssAlign; // the same
    BE(u32) fixSize;  // from version 3 on
};

// What a loaded module is held by.
struct LoadedModule {
    BE(u8) fields_not_used_here[0x138];
    PTR(ModuleHeader) module; // null when nothing is loaded
    PTR(void) bss;
};

#endif
