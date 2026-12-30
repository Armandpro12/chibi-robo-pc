// Types of game/sound.cpp: which sounds are played, and how loud. The object the functions receive (GameSound) is a
// part of the game's state (main_game.h).
//
// One header for two compilers, as game.h, whose rules hold here too; names are [hypothesis]. Written from the
// disassembly of both versions; the layouts are the same in US and PAL.
#ifndef GAME_SOUND_H
#define GAME_SOUND_H

#include "main_game.h"

// How far a kind of sound is heard: its volume goes down from one distance to the next one, by steps of 64 (of 255),
// and nothing is heard beyond the last one.
struct SoundDistances {
    BE(f32) silent;
    BE(f32) far_away;
    BE(f32) middle;
    BE(f32) full_volume;
};

#endif
