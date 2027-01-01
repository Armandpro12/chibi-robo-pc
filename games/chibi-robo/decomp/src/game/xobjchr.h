// The robot (class XObjChr) and the small types its unit (game/xobjchr.cpp) works with: the path to a joint, the state
// word its actions test, a group of three vectors, two streaks of points.
//
// One header for two compilers, as game.h, whose rules hold here too. XObjChr is the name of the game's type descriptor
// (RTTI); the other type names, except those of game.h, and every field name are [hypothesis]: they say what the code
// decompiled so far does with them. fields_not_used_here holds the bytes this code does not reach. A class ends after
// the last field reached: the full size of XObjChr is not known. Written from the disassembly of both versions; the
// layouts are the same in US and PAL.
//
// Under clang, the companion declares before this header the vtables game.h asks for.
#ifndef GAME_XOBJCHR_H
#define GAME_XOBJCHR_H

#include "game.h"
#include "robot_stats.h"

// What a function of the unit that answers yes or no returns: a byte, 1 or 0 (the original masks its results).
typedef u8 GameBool;

// --- the robot ------------------------------------------------------------------------------------------------------

class XObjChr : public XObj {
public:
    BE(u32) chr_flags; // tested by mask
    BE(u8) fields_not_used_here[0x9D4 - 0x984];
    BE(s32) floor_object; // the number of the object under the robot, negative: none [hypothesis]
    BE(u8) fields_not_used_here_l[0x9E4 - 0x9D8];
    BE(s32) linked_object; // the number of an object of the scene, negative: none [hypothesis]
    BE(u8) fields_not_used_here_i[0xA44 - 0x9E8];
    PTR(XObjChr) target_action; // the start of the action on the robot's target (ChrTarget of xobjchrmove.h)
    BE(s32) target_action_state;
    BE(u8) fields_not_used_here_m[0xAC4 - 0xA4C];
    BE(s32) word_ac4; // when this one or the next one is not zero, an action stays as it is; roles not known yet
    BE(u8) fields_not_used_here_j[0xAE0 - 0xAC8];
    PTR(XObj) object_ae0; // the object of the action whose state is word_ac4 [hypothesis]
    BE(u8) fields_not_used_here_n[0xB14 - 0xAE4];
    BE(s32) word_b14;
    BE(u8) fields_not_used_here_k[0xB68 - 0xB18];
    BE(s32) word_b68; // the state of another action, then its object [hypothesis]
    BE(u8) fields_not_used_here_o[0xB84 - 0xB6C];
    PTR(XObj) object_b84;
    BE(u8) fields_not_used_here_p[0xBAC - 0xB88];
    BE(s32) action_kind; // 1 to 8: the sliding value goes to zero
    BE(u8) fields_not_used_here_b[0xBC8 - 0xBB0];
    PTR(XObj) action_object; // the object of the action whose state is action_kind [hypothesis]
    BE(u8) fields_not_used_here_q[0xBEC - 0xBCC];
    BE(s32) slide_mode; // 1 or 2: slide_direction chooses where the sliding value goes
    BE(u32) fields_not_used_here_c;
    BE(s32) slide_direction; // 1, -1 or another value: none
    BE(u8) fields_not_used_here_d[0xC44 - 0xBF8];
    BE(s32) stops_ring; // not zero: the ring of an action fades out [hypothesis]
    BE(u8) fields_not_used_here_f[0xD3C - 0xC48];
    BE(u32) word_d3c; // role not known yet
    BE(u8) fields_not_used_here_e[0x95D0 - 0xD40];
    BE(s32) tool; // what the robot holds: the second one if it is not negative, else the first one [hypothesis]
    BE(s32) next_tool;
    BE(u8) fields_not_used_here_g[0x9688 - 0x95D8];
    ItemList items; // the end of a RobotStats [hypothesis]
    BE(u8) fields_not_used_here_items[0x12DF4 - 0x9A8C];
    BE(s32) flags_reset; // set to 1 when chr_flags goes back to its first value [hypothesis]
    BE(u8) fields_not_used_here_h[0x158B0 - 0x12DF8];
    BE(f32) sliding_value; // goes to a target at each update
    BE(s32) was_unblocked; // set the first time the game's blocking word is seen at zero

    GC_CONSTRUCTOR(XObjChr);
    GAME_DESTRUCTOR(XObjChr)
};

// --- small types ----------------------------------------------------------------------------------------------------

// The word that the rules of the robot's actions test; the word before it is not used here.
struct ChrState {
    BE(s32) fields_not_used_here;
    BE(s32) state;
};

// The pair of numbers whose length ChrInput_GetStickLength gives.
struct ChrInput {
    BE(u8) fields_not_used_here[0x34];
    BE(f32) stick_x;
    BE(f32) stick_y;
};

// One of the three groups of three vectors of a CXObj.
struct VecGroup {
    CObjVec object_vec;
    CVec vec_a;
    CVec vec_b;
};

// A table of nine keys, each one with its value.
#define KEYED_VALUE_COUNT 9
struct KeyedValue {
    BE(s32) key;
    BE(s32) value;
};
struct KeyedValues {
    KeyedValue entries[KEYED_VALUE_COUNT];
};

// Two streaks of points that turn while they rise and fade. The first point of a streak moves; at each update the
// others take the place of the one before them.
#define STREAK_POINT_COUNT 10
#define STREAK_COUNT 2
struct StreakPoint {
    Vec position;
    BE(f32) strength; // from 1 to 0
    BE(u32) color; // red, green, blue; the last byte is added when the point is drawn
    BE(f32) angle;
};
struct Streak {
    StreakPoint points[STREAK_POINT_COUNT];
};
struct SpiralStreaks {
    BE(s32) active;
    Streak streaks[STREAK_COUNT];
};

// Something that appears, turns once it is there, then fades: its strength goes from 0 to 1 and back.
struct SpinEffect {
    BE(s32) active;
    BE(u8) fields_not_used_here[0x24 - 0x4];
    BE(f32) strength;
    BE(f32) angle; // in degrees, from 0 to 360
    BE(f32) phase; // from 0 to 2; the same as the strength while it appears
};

// Three numbers of the stage, of two bits each in one byte: 0 when the stage does not say, else the number plus one.
struct StageData {
    BE(s32) stage; // two options of the command line (CGame_ParseStageData): the stage, then the slot, from 0
    BE(s32) slot;
    BE(u8) packed_numbers;
};

// Where a pointer to a table of shapes is kept (in an XObj, its field `shapes` [hypothesis]).
struct ShapeTable {
    PTR(ObjectShape) shapes;
};

// The path to a joint: at each step, the first child, then as many of its next sisters as the number says.
struct JointPath2 {
    BE(s32) steps[2];
};
#define PART_PATH_DEPTH 5
struct JointPath5 {
    BE(s32) steps[PART_PATH_DEPTH];
};

// The constants of the unit's functions: the paths of three of the robot's parts, the angles of the discs drawn for the
// two streaks.
struct RobotConstants {
    BE(u8) fields_not_used_here[0x75C];
    JointPath5 part_paths[3];
    BE(u8) fields_not_used_here_b[0xF44 - 0x798];
    Vec inner_disc_angles;
    Vec outer_disc_angles;
    Vec halo_angles;
    Vec point_angles;
};

// What a command of an event script receives: only the sound's number is used here.
struct EvtCommandArguments {
    BE(u8) fields_not_used_here[0x14];
    BE(s32) sound_id;
};

#endif // GAME_XOBJCHR_H
