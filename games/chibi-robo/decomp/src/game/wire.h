// A wire made of points, as the plug's (game/xobjwireeff.cpp, game/xobjeffect.cpp).
//
// The names are [hypothesis]: they say what the code decompiled so far does. Written from the disassembly of both
// versions; the layouts are the same in US and PAL.
#ifndef GAME_WIRE_H
#define GAME_WIRE_H

#include "xobjs.h"

// One point: three vectors, constructed without any value.
struct WirePoint {
    CVec position;
    CVec previous_position;
    CVec velocity;

    GC_CONSTRUCTOR(WirePoint);
};

// Ten records of a wire of which only one word is reached here.
#define WIRE_RECORD_COUNT 10
struct WireRecord {
    BE(u8) fields_not_used_here[0x44];
    BE(s32) word_44;
    BE(u8) fields_not_used_here_b[4];
};

struct Wire {
    BE(s32) point_count;
    PTR(WirePoint) points;
    BE(u8) fields_not_used_here[0xC - 8];
    Vec ends[2];
    BE(u8) fields_not_used_here_b[0x30 - 0x24];
    PTR(const Vec) end_sources[2]; // what each end was given; NULL: nothing
    BE(u8) fields_not_used_here_c[0x64 - 0x38];
    BE(u8) dst_alpha;
    BE(u8) fields_not_used_here_d[3];
    BE(u32) flags;
    BE(u8) fields_not_used_here_e[0x88 - 0x6C];
    BE(s32) word_88; // this one and those after the records: reset to zero, roles not known yet
    WireRecord records[WIRE_RECORD_COUNT];
    BE(s32) word_384;
    BE(s32) word_388;
    BE(s32) word_38c;
    BE(s32) word_390;
};

#endif // GAME_WIRE_H
