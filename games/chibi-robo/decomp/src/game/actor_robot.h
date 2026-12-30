// What the first state of several characters does to the robot (game/xobjactorjenny.cpp, game/xobjactormama.cpp,
// game/xobjactorpapa.cpp).
//
// The names are [hypothesis]. Written from the disassembly of both versions.
#ifndef GAME_ACTOR_ROBOT_H
#define GAME_ACTOR_ROBOT_H

#include "main_game.h"
#include "xobjchr.h"

#if GC_ORIGINAL_COMPILER
extern CGame MainGame;
#endif

#define CHR_FLAG_HELD 0x40000000u        // the robot takes part in a character's action [hypothesis]
#define CHR_FLAG_FREED 0x20000000u       // set when it no longer does [hypothesis]
#define CHR_FLAGS_FIRST_VALUE 0x00000007u

// Gives the robot its first flags back if a character's action held it.
static inline void FreeRobot()
{
    PTR(XObjChr) robot = GC_PTR_CAST(XObjChr, MainGame.object_bc);
    if (GC_FALLS_THROUGH((robot->chr_flags & CHR_FLAG_HELD) != 0)) {
        robot->chr_flags = 0;
        robot->chr_flags |= CHR_FLAG_FREED;
        robot->chr_flags |= CHR_FLAGS_FIRST_VALUE;
        robot->flags_reset = 1;
    }
}

#endif // GAME_ACTOR_ROBOT_H
