// Types of game/xobjdemo.cpp: the object of the demo scenes (XObjDemo) and the screen that reads the memory card.
//
// One header for two compilers, as game.h, whose rules hold here too; field names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_XOBJDEMO_H
#define GAME_XOBJDEMO_H

#include "main_game.h"

#if GC_ORIGINAL_COMPILER
typedef signed long long s64;
#else
using gc::s64;
#endif

class XObjDemo : public XObj {
public:
    BE(s32) word_980; // reset to 0, 0, -1 and 0; roles not known yet
    BE(s32) word_984;
    BE(u8) fields_not_used_here[0xB1C - 0x988];
    BE(s32) word_b1c;
    BE(s32) word_b20;
    BE(u8) fields_not_used_here_b[0x25E4 - 0xB24];
    BE(s32) words_25e4[8]; // reset to -1

    GAME_DESTRUCTOR(XObjDemo)
};

// The screen that shows the save file's slots. It is not an XObj: its second word is a state [hypothesis on the name].
struct CardScreen {
    BE(u8) fields_not_used_here[4];
    BE(s32) state;
    BE(u8) fields_not_used_here_b[0x37A8 - 8];
    BE(s32) selects_latest; // not zero: the slot of the latest save is selected first [hypothesis on the name]
    BE(u8) fields_not_used_here_e[0x37CC - 0x37AC];
    BE(f32) message_offset; // set with a message's state; role not known yet
    BE(s32) card_free_files;
    BE(s32) card_free_blocks;
    BE(s32) card_result;
    BE(u8) fields_not_used_here_c[0x37E1 - 0x37DC];
    BE(u8) byte_37e1; // set to 1 with the two states an error can be got out of [hypothesis]
    BE(u8) fields_not_used_here_d[0x37E8 - 0x37E2];
    BE(f32) float_37e8;
    BE(s32) previous_state;
    BE(s32) state_step; // reset at each change of state
    BE(s32) frames_left;
    BE(s32) selected_slot;
    BE(s32) word_37fc;
};

// What the screen shows of a slot (roles not known for the numbered words, which SaveSlot numbers too).
struct SaveSlotSummary {
    BE(s32) in_use;
    BE(u32) word_90;
    BE(f32) float_98;
    BE(f32) float_9c;
    BE(u32) word_a0;
    BE(u32) word_8c;
    BE(u32) word_a4;
    BE(u32) word_94;
    BE(s32) hours;
    BE(s32) minutes;
    BE(u32) word_7c;
    BE(u32) word_80;
    BE(u8) fields_not_used_here[0x40 - 0x30];
    BE(s32) word_40;
    BE(u8) has_word_a8;
    BE(u8) fields_not_used_here_b[3];
};

// A date, as the console's library divides it (OSCalendarTime, public name).
struct OSCalendarTime {
    BE(s32) sec;
    BE(s32) min;
    BE(s32) hour;
    BE(s32) mday;
    BE(s32) mon;
    BE(s32) year;
    BE(s32) wday;
    BE(s32) yday;
    BE(s32) msec;
    BE(s32) usec;
};

// A pointer to a member function, as the original compiler stores it.
struct MemberFunction {
    BE(s32) this_offset;
    BE(s32) vtable_offset;
    BE(u32) function;
};

// The methods of the demo's states: the program holds their values in one table and copies them to another one when it
// starts, before anything runs. What precedes them is other data of the unit.
struct DemoStateMethods {
    BE(u8) fields_not_used_here[0x7C];
    MemberFunction values[26];
    MemberFunction methods[26];
};

#endif
