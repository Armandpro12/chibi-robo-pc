// A character that swings. The class name is the game's (RTTI), the field names are [hypothesis].
#ifndef GAME_XOBJACTOR3_H
#define GAME_XOBJACTOR3_H

#include "main_game.h"
#include "xobjs.h"
#include "cptcldust.h"
#include "xobjchr.h"

struct HudState;

// A record of the character: only its first two words are known here (0x68 bytes, the name is [hypothesis]).
struct Actor3Record {
    BE(s32) first_word;
    BE(s32) second_word;
    BE(u8) fields_not_used_here[0x68 - 8];
};

#define ACTOR3_RECORD_COUNT 8
#define ACTOR3_PARTICLE_SIZE 0x50
#define ACTOR3_PARTICLE_COUNT 50

// The role of a field named after its offset is not known yet: the first state only clears it.
class XObjActor3 : public XObj {
public:
    BE(u8) fields_not_used_here[0xB70 - 0x980];
    BE(f32) floats_b70[4];
    BE(s32) word_b80;
    BE(u8) fields_not_used_here_b[0xB88 - 0xB84];
    BE(s32) swing_frames; // since the start: one turn of the angle every 60
    CStatus status_b8c;
    BE(s32) request; // what the next update has to do, 0: nothing [hypothesis on the name]
    BE(s32) request_argument;
    BE(s32) words_b9c[9];
    BE(f32) floats_bc0[3];
    CVec vec_bcc;
    BE(f32) floats_bdc[3];
    BE(u8) fields_not_used_here_c[0xBEC - 0xBE8];
    BE(s32) word_bec;
    BE(f32) floats_bf0[2];
    BE(u8) byte_bf8;
    BE(s32) word_bfc;
    BE(f32) float_c00;
    BE(s32) word_c04;
    BE(u8) byte_c08;
    ParticleSet particle_set;
    BE(u8) fields_not_used_here_d[0xC20 - 0xC1C];
    BE(u8) particles[ACTOR3_PARTICLE_COUNT * ACTOR3_PARTICLE_SIZE];
    BE(u8) fields_not_used_here_e[0x1DC0 - 0x1BC0];
    BE(s32) words_1dc0[10];
    BE(s32) word_1de8; // starts at -1
    PTR(AnimSfxLine) anim_sfx_lines;
    BE(u8) fields_not_used_here_f[0x1DF8 - 0x1DF0];
    AnimSfx anim_sfx;
    Actor3Record records[ACTOR3_RECORD_COUNT];

    GC_CONSTRUCTOR(XObjActor3);
    GAME_DESTRUCTOR(XObjActor3)
};

// The sounds of the animations of the model 0x31B (the number of lines goes up to the next data of the unit
// [hypothesis]), then the methods of the character's states: the program holds the methods' values in one table and
// copies them to another one when it starts, before anything runs. The rest is other data of the unit.
#define ACTOR3_STATE_COUNT 20
struct Actor3StateMethods {
    BE(u8) fields_not_used_here[0x68];
    AnimSfxLine anim_sfx_lines[7];
    BE(u8) fields_not_used_here_b[0x130 - 0x110];
    StateMethod values[ACTOR3_STATE_COUNT];
    StateMethod methods[ACTOR3_STATE_COUNT];
};

#endif // GAME_XOBJACTOR3_H
