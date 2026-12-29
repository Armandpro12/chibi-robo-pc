// Types of game/system/cprimitive.cpp: the two classes of the controllers, seen from their constructors.
//
// Class names: the game's type descriptors (RTTI), except PadSet [hypothesis]. Field names are [hypothesis]. Written
// from the disassembly of both versions; the layouts are the same in US and PAL. cpad.h describes the fields of CPadOne
// its methods use, but not its vtable pointer: the two headers are not included together.
#ifndef GAME_SYSTEM_CPRIMITIVE_H
#define GAME_SYSTEM_CPRIMITIVE_H

#include "cfile.h"
#include "../game.h"

// One controller (0x54 bytes).
class CPadOne {
public:
    BE(u8) fields_not_used_here[0x50];
    GC_VTABLE_POINTER

    GC_CONSTRUCTOR(CPadOne);
    GAME_DESTRUCTOR(CPadOne)
};

// The object CurrentPad designates; the number of its controllers is [hypothesis]: the console's four ports.
struct PadSet {
    BE(u8) fields_not_used_here[0xB4];
    CPadOne controllers[4];
};

// What a function uses to read one of the current controllers.
class CPad {
public:
    PTR(CPadOne) controller;
    GC_VTABLE_POINTER

    // The constructor from the controller's number, which the macros of gcsrc.h have no form for.
#if GC_ORIGINAL_COMPILER
    CPad(u8 number);
#else
    void gc_construct_CPad(u8 number);
#endif
    GAME_DESTRUCTOR(CPad)
};

#endif
