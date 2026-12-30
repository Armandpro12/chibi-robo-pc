// Files of textures (game/system/ctpl.cpp): CTpl, a file whose textures are ready once it is read.
//
// Class name: the game's type descriptors (RTTI). Field names are [hypothesis]: what the unit does with the field.
// Written from the disassembly of both versions.
#ifndef GAME_SYSTEM_CTPL_H
#define GAME_SYSTEM_CTPL_H

#include "decomp/gcsrc.h"
#include "cfile.h"
#include "../game.h"

// The contents of a texture file: a table of textures, each with its color table or none. In the file, a pointer is a
// distance from the start of the file; CTpl_ReadCheck turns it into an address.
struct ColorTableHeader {
    BE(u8) fields_not_used_here[2];
    BE(u8) relocated; // 1 once `data` is an address (two textures may share a header)
    BE(u8) fields_not_used_here_b[5];
    PTR(char) data;
};
struct TextureHeader {
    BE(u8) fields_not_used_here[8];
    PTR(char) data;
    BE(u8) fields_not_used_here_b[0x23 - 0xC];
    BE(u8) relocated; // the same
};
struct TextureEntry {
    PTR(TextureHeader) texture;
    PTR(ColorTableHeader) color_table;
};
struct TextureTable {
    BE(u8) fields_not_used_here[4];
    BE(u32) count;
    PTR(TextureEntry) entries;
};

class CTpl : public CFile {
public:
    BE(u8) fields_not_used_here[0x1EC - 0xEC]; // a texture (CTexObj, 0x100 bytes)? [hypothesis]
    BE(s32) ready;                             // 1 once the file is read and its pointers are addresses
};

#endif
