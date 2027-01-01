// Files of textures (game/system/ctpl.cpp): CTpl, a file whose textures are ready once it is read.
//
// Class name: the game's type descriptors (RTTI). Field names are [hypothesis]: what the unit does with the field.
// Written from the disassembly of both versions.
#ifndef GAME_SYSTEM_CTPL_H
#define GAME_SYSTEM_CTPL_H

#include "decomp/gcsrc.h"
// A unit of game/ includes "game.h" before this header: see game.h.
#ifndef GAME_GAME_H
#include "cfile.h"
#include "../game.h"
#endif

// The contents of a texture file: a table of textures, each with its color table or none. In the file, a pointer is a
// distance from the start of the file; CTpl_ReadCheck turns it into an address.
struct ColorTableHeader {
    BE(u16) entry_count;
    BE(u8) relocated; // 1 once `data` is an address (two textures may share a header)
    BE(u8) field_not_used_here;
    BE(u32) format;
    PTR(char) data;
};
struct TextureHeader {
    BE(u16) height;
    BE(u16) width;
    BE(u32) format;
    PTR(char) data;
    BE(u32) wrap_s;
    BE(u32) wrap_t;
    BE(u32) min_filter;
    BE(u32) mag_filter;
    BE(f32) lod_bias;
    BE(u8) edge_lod;
    BE(u8) min_lod; // the same as max_lod: the texture has only one level
    BE(u8) max_lod;
    BE(u8) relocated; // the same as in ColorTableHeader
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
    CTexObj texture; // the last one asked for, made of an entry of the file (CTexObj_InitFromEntry)
    BE(s32) ready;   // 1 once the file is read and its pointers are addresses
};

#ifndef __MWERKS__
#include <cstddef>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
static_assert(offsetof(CTpl, texture) == 0xEC && offsetof(CTpl, ready) == 0x1EC && sizeof(CTpl) == 0x1F0,
              "guest layout of CTpl");
#pragma clang diagnostic pop
#endif

#endif
