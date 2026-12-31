// Types of game/cxobj.cpp: the joint of a game object and its transformation (CXObj, in game.h).
//
// One header for two compilers, as game.h, whose rules hold here too. Written from the disassembly of both versions;
// the layouts are the same in US and PAL.
#ifndef GAME_CXOBJ_H
#define GAME_CXOBJ_H

#include "main_game.h"

// A record with no vtable, which holds up to 31 vectors, then one more [hypothesis: read from its size and from what is
// cleared]; the name is [hypothesis] too.
struct VecHistory {
    BE(s32) count;
    BE(u8) fields_not_used_here[0x1F4 - 4];
    Vec last;
};

// A file of textures, as system/ctpl.h describes it: only what is reached here. The original compiler does not find the
// headers ctpl.h includes from a unit of this folder (see game.h).
struct TextureEntry {
    PTR(struct TextureHeader) texture;
    PTR(struct ColorTableHeader) color_table;
};
struct TextureTable {
    BE(u8) fields_not_used_here[8];
    PTR(TextureEntry) entries;
};

// A picture shown in the middle of the screen, that fades [hypothesis on the name]. From the second word, a CTpl of
// system/ctpl.h.
struct NoticeScreen {
    BE(s32) state; // from 1 to 14: something is drawn; three values for each picture
    BE(u8) fields_not_used_here[0xD0 - 4];
    PTR(TextureTable) textures;
    BE(u8) fields_not_used_here_b[0xF0 - 0xD4];
    CTexObj texture; // the last one asked for
    BE(s32) ready;   // 1 once the file is read
    BE(f32) opacity; // from 0 to 1
    BE(f32) angle;   // its sine gives the strength of the second picture of the first three states
};

#endif
